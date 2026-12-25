import {
  generateLicenseKey,
  generateRandomTokenHex,
  generateTotpSecret,
  generateUuid,
  hashPasswordPBKDF2,
  hmacSha256Hex,
  normalizeEmail,
  normalizeLicenseKey,
  sha256Hex,
  signPayloadEd25519,
  timingSafeEqualStr,
  verifyPasswordPBKDF2,
  verifyTotpCode,
} from './crypto';
import { D1Database, Env, LicenseRow, ProductRow } from './types';

function json(data: unknown, status = 200, extraHeaders: Record<string, string> = {}): Response {
  return new Response(JSON.stringify(data), {
    status,
    headers: {
      'Content-Type': 'application/json; charset=utf-8',
      'Cache-Control': 'no-store',
      'X-Content-Type-Options': 'nosniff',
      ...extraHeaders,
    },
  });
}

function getCorsHeaders(request: Request, env: Env, allowCredentials = false): Record<string, string> {
  const origin = request.headers.get('Origin');
  if (!origin) return {};
  const reqOrigin = new URL(request.url).origin;
  const configured = env.ALLOWED_DASHBOARD_ORIGIN?.trim();
  const isAllowed =
    origin === reqOrigin ||
    (configured && origin === configured) ||
    (!configured && /^https?:\/\/(localhost|127\.0\.0\.1)(:\d+)?$/.test(origin));
  if (!isAllowed) return {};
  const headers: Record<string, string> = {
    'Access-Control-Allow-Origin': origin,
    'Access-Control-Allow-Methods': 'GET, POST, PATCH, DELETE, OPTIONS',
    'Access-Control-Allow-Headers': 'Content-Type, Authorization',
    Vary: 'Origin',
  };
  if (allowCredentials) headers['Access-Control-Allow-Credentials'] = 'true';
  return headers;
}

async function getIpHash(request: Request): Promise<string> {
  const ip =
    request.headers.get('CF-Connecting-IP') ||
    request.headers.get('X-Forwarded-For')?.split(',')[0]?.trim() ||
    'unknown';
  return (await sha256Hex(ip)).slice(0, 24);
}

async function checkRateLimit(
  db: D1Database,
  bucketKey: string,
  maxRequests: number,
  windowSec: number,
  nowSec = Math.floor(Date.now() / 1000)
): Promise<boolean> {
  const existing = await db
    .prepare('SELECT window_start, count FROM rate_limits WHERE bucket_key = ?')
    .bind(bucketKey)
    .first<{ window_start: number; count: number }>();

  if (!existing || nowSec - existing.window_start >= windowSec) {
    await db
      .prepare(
        'INSERT INTO rate_limits (bucket_key, window_start, count) VALUES (?, ?, 1) ' +
          'ON CONFLICT(bucket_key) DO UPDATE SET window_start = excluded.window_start, count = 1'
      )
      .bind(bucketKey, nowSec)
      .run();
    return true;
  }

  if (existing.count >= maxRequests) {
    return false;
  }

  await db
    .prepare('UPDATE rate_limits SET count = count + 1 WHERE bucket_key = ?')
    .bind(bucketKey)
    .run();
  return true;
}

async function writeAudit(
  db: D1Database,
  actorType: string,
  actorId: string,
  action: string,
  targetType: string,
  targetId: string,
  details: Record<string, unknown>,
  ipHash: string
): Promise<void> {
  const compactDetails = JSON.stringify(details).slice(0, 500);
  await db
    .prepare(
      'INSERT INTO audit_logs (actor_type, actor_id, action, target_type, target_id, details_json, ip_hash, created_at) ' +
        'VALUES (?, ?, ?, ?, ?, ?, ?, ?)'
    )
    .bind(actorType, actorId, action, targetType, targetId, compactDetails, ipHash, new Date().toISOString())
    .run();
}

function isValidEmail(email: string): boolean {
  return /^[^\s@]+@[^\s@]+\.[^\s@]+$/.test(email) && email.length <= 180;
}

function isValidFingerprint(fp: string): boolean {
  return /^[a-f0-9]{64}$/i.test(fp) || /^hwid_v\d+:[a-f0-9]{64}$/i.test(fp);
}

async function hasProductEntitlement(
  db: D1Database,
  licenseProductId: string,
  requestedProductId: string
): Promise<{ allowed: boolean; entitlements: string[] }> {
  if (licenseProductId === requestedProductId) {
    const rows = await db
      .prepare('SELECT entitlement_key FROM product_entitlements WHERE product_id = ?')
      .bind(licenseProductId)
      .all<{ entitlement_key: string }>();
    const list = rows.results.map((r) => r.entitlement_key);
    return { allowed: true, entitlements: list.length ? list : ['full'] };
  }

  const bundleMatch = await db
    .prepare(
      'SELECT entitlement_key FROM product_entitlements WHERE product_id = ? AND target_product_id = ?'
    )
    .bind(licenseProductId, requestedProductId)
    .all<{ entitlement_key: string }>();

  if (bundleMatch.results.length > 0) {
    return { allowed: true, entitlements: bundleMatch.results.map((r) => r.entitlement_key) };
  }
  return { allowed: false, entitlements: [] };
}

async function buildSignedToken(
  env: Env,
  license: LicenseRow,
  product: ProductRow,
  entitlements: string[],
  deviceFingerprint: string
): Promise<{ tokenJson: string; signatureHex: string }> {
  if (!env.ED25519_PRIVATE_KEY_PKCS8_B64) {
    throw new Error('Server signing key is not configured');
  }
  const emailHash = await sha256Hex(license.customer_email);
  const nowIso = new Date().toISOString();
  // Deterministic key order for canonical Ed25519 verification across Worker and C++
  const tokenObj = {
    tokenVersion: 1,
    licenseId: license.id,
    productId: product.product_id,
    productNumber: product.product_number,
    emailHash,
    deviceFingerprint,
    licenseType: license.license_type,
    entitlements,
    issuedAt: nowIso,
    expiresAt: license.expires_at,
    offlinePermanent: Boolean(license.offline_permanent),
  };
  const tokenJson = JSON.stringify(tokenObj);
  const signatureHex = await signPayloadEd25519(env.ED25519_PRIVATE_KEY_PKCS8_B64, tokenJson);
  return { tokenJson, signatureHex };
}

async function ensureCustomer(db: D1Database, emailRaw: string, name = ''): Promise<{ id: number; email: string }> {
  const emailNorm = normalizeEmail(emailRaw);
  const existing = await db
    .prepare('SELECT id, email_normalized FROM customers WHERE email_normalized = ?')
    .bind(emailNorm)
    .first<{ id: number; email_normalized: string }>();

  if (existing) {
    return { id: existing.id, email: existing.email_normalized };
  }

  const now = new Date().toISOString();
  const res = await db
    .prepare(
      'INSERT INTO customers (email, email_normalized, name, notes, created_at, updated_at) VALUES (?, ?, ?, ?, ?, ?)'
    )
    .bind(emailRaw.trim(), emailNorm, name.trim(), '', now, now)
    .run();

  if (res.meta.last_row_id) {
    return { id: Number(res.meta.last_row_id), email: emailNorm };
  }
  const created = await db
    .prepare('SELECT id, email_normalized FROM customers WHERE email_normalized = ?')
    .bind(emailNorm)
    .first<{ id: number; email_normalized: string }>();
  if (!created) throw new Error('Failed to create customer record');
  return { id: created.id, email: created.email_normalized };
}

async function requireAdmin(
  request: Request,
  env: Env
): Promise<{ adminId: number; username: string; email: string } | null> {
  const auth = request.headers.get('Authorization') || '';
  if (!auth.startsWith('Bearer ')) return null;
  const rawToken = auth.slice(7).trim();
  if (!rawToken || rawToken.length < 24) return null;
  const tokenHash = await sha256Hex(rawToken);
  const now = new Date().toISOString();
  const row = await env.DB.prepare(
    'SELECT s.admin_id, s.expires_at, a.username, a.email FROM admin_sessions s ' +
      'JOIN admin_accounts a ON a.id = s.admin_id WHERE s.token_hash = ?'
  )
    .bind(tokenHash)
    .first<{ admin_id: number; expires_at: string; username: string; email: string }>();

  if (!row || row.expires_at <= now) return null;
  return { adminId: row.admin_id, username: row.username, email: row.email };
}

async function parseJsonBody<T = Record<string, unknown>>(request: Request): Promise<T | null> {
  try {
    const text = await request.text();
    if (!text || text.length > 65_536) return null;
    return JSON.parse(text) as T;
  } catch {
    return null;
  }
}

export async function handleRequest(request: Request, env: Env): Promise<Response> {
  const url = new URL(request.url);
  const path = url.pathname;
  const method = request.method.toUpperCase();

  if (method === 'OPTIONS') {
    const cors = getCorsHeaders(request, env, true);
    return new Response(null, { status: 204, headers: cors });
  }

  // Serve static Admin Dashboard assets when configured via Wrangler [assets]
  if (!path.startsWith('/api/')) {
    if (env.ASSETS) {
      return env.ASSETS.fetch(request);
    }
    return json({ service: 'ASHKAR LICENSE CENTER', status: 'ok' });
  }

  const ipHash = await getIpHash(request);

  // =========================================================================
  // 1. PUBLIC HEALTH
  // =========================================================================
  if (path === '/api/v1/health' && method === 'GET') {
    const product = await env.DB.prepare(
      'SELECT product_number, product_id, name, version, status FROM products WHERE product_id = ?'
    )
      .bind('ASHKAR_SUB_GLUE')
      .first();
    return json({ ok: true, service: 'ASHKAR LICENSE CENTER', featuredProduct: product });
  }

  // =========================================================================
  // 2. CUSTOMER LICENSING ENDPOINTS (Plugin -> Worker)
  // =========================================================================
  if (path === '/api/v1/licenses/activate' && method === 'POST') {
    const allowedRate = await checkRateLimit(env.DB, `act:${ipHash}`, 20, 60);
    if (!allowedRate) {
      return json(
        {
          ok: false,
          code: 'RATE_LIMITED',
          message: 'Too many activation attempts. Please wait a minute and try again.',
        },
        429
      );
    }

    const body = await parseJsonBody<{
      productId?: string;
      email?: string;
      licenseKey?: string;
      deviceFingerprint?: string;
      pluginVersion?: string;
      requestId?: string;
      timestamp?: number;
    }>(request);

    if (!body) {
      return json({ ok: false, code: 'INVALID_REQUEST', message: 'Invalid JSON request body.' }, 400);
    }

    const productId = (body.productId || '').trim();
    const emailNorm = normalizeEmail(body.email || '');
    const keyNorm = normalizeLicenseKey(body.licenseKey || '');
    const deviceFp = (body.deviceFingerprint || '').trim().toLowerCase();
    const pluginVersion = (body.pluginVersion || '1.0.0').trim().slice(0, 24);

    if (!productId || !isValidEmail(emailNorm) || keyNorm.length < 10 || !isValidFingerprint(deviceFp)) {
      return json(
        {
          ok: false,
          code: 'INVALID_INPUT',
          message: 'Please provide a valid Product ID, Email Address, License Key, and Device ID.',
        },
        400
      );
    }

    if (typeof body.timestamp === 'number') {
      const driftSec = Math.abs(Math.floor(Date.now() / 1000) - Math.floor(body.timestamp));
      if (driftSec > 900) {
        return json(
          {
            ok: false,
            code: 'REQUEST_EXPIRED',
            message: 'System clock mismatch or expired request. Check your Windows date/time.',
          },
          400
        );
      }
    }

    const keyHash = await sha256Hex(keyNorm);
    const license = await env.DB.prepare('SELECT * FROM licenses WHERE license_key_hash = ?')
      .bind(keyHash)
      .first<LicenseRow>();

    if (!license) {
      await writeAudit(env.DB, 'customer', emailNorm, 'ACTIVATE_INVALID_KEY', 'product', productId, {}, ipHash);
      return json(
        {
          ok: false,
          code: 'INVALID_LICENSE_KEY',
          message: 'Invalid License Key. Double-check the key from your order confirmation.',
        },
        404
      );
    }

    if (license.customer_email !== emailNorm) {
      await writeAudit(env.DB, 'customer', emailNorm, 'ACTIVATE_EMAIL_MISMATCH', 'license', license.id, {}, ipHash);
      return json(
        {
          ok: false,
          code: 'EMAIL_MISMATCH',
          message: 'Email Mismatch. Enter the exact email address used to purchase this license.',
        },
        403
      );
    }

    if (license.status === 'revoked') {
      return json(
        {
          ok: false,
          code: 'LICENSE_REVOKED',
          message: 'License Revoked. Contact ASHKAR support for assistance.',
        },
        403
      );
    }

    const nowIso = new Date().toISOString();
    if (license.expires_at && license.expires_at <= nowIso) {
      return json(
        {
          ok: false,
          code: 'LICENSE_EXPIRED',
          message: 'This timed license has expired.',
        },
        403
      );
    }

    const product = await env.DB.prepare('SELECT * FROM products WHERE product_id = ?')
      .bind(productId)
      .first<ProductRow>();

    if (!product || product.status !== 'active') {
      return json(
        {
          ok: false,
          code: 'PRODUCT_UNAVAILABLE',
          message: 'Requested product is not active in ASHKAR LICENSE CENTER.',
        },
        403
      );
    }

    const entitlementCheck = await hasProductEntitlement(env.DB, license.product_id, productId);
    if (!entitlementCheck.allowed) {
      await writeAudit(
        env.DB,
        'customer',
        emailNorm,
        'ACTIVATE_PRODUCT_MISMATCH',
        'license',
        license.id,
        { licenseProduct: license.product_id, requestedProduct: productId },
        ipHash
      );
      return json(
        {
          ok: false,
          code: 'PRODUCT_MISMATCH',
          message: 'Product Mismatch. This license key belongs to a different ASHKAR product.',
        },
        403
      );
    }

    if (product.requires_hardware_activation === 1) {
      // Atomic device binding: succeeds only if unbound (NULL) or already bound to THIS exact computer
      const bindRes = await env.DB.prepare(
        "UPDATE licenses SET authorized_device_fingerprint = ?, activation_status = 'activated', " +
          'activation_date = COALESCE(activation_date, ?), last_verification_date = ?, updated_at = ? ' +
          "WHERE id = ? AND status = 'active' AND (authorized_device_fingerprint IS NULL OR authorized_device_fingerprint = ?)"
      )
        .bind(deviceFp, nowIso, nowIso, nowIso, license.id, deviceFp)
        .run();

      if (bindRes.meta.changes === 0) {
        await writeAudit(
          env.DB,
          'customer',
          emailNorm,
          'ACTIVATE_DEVICE_LIMIT',
          'license',
          license.id,
          { attemptedDevice: deviceFp.slice(0, 16) },
          ipHash
        );
        return json(
          {
            ok: false,
            code: 'DEVICE_LIMIT_REACHED',
            message:
              'Device Limit Reached (1 authorized computer). This license is already activated on another computer. Request a hardware transfer or contact support.',
          },
          409
        );
      }

      await env.DB.prepare(
        "INSERT INTO activations (license_id, product_id, device_fingerprint, hwid_version, plugin_version, os_info, status, activated_at, last_seen_at) " +
          "VALUES (?, ?, ?, 'v1', ?, 'Windows x64', 'active', ?, ?) " +
          "ON CONFLICT(license_id, device_fingerprint) DO UPDATE SET last_seen_at = excluded.last_seen_at, plugin_version = excluded.plugin_version, status = 'active', deactivated_at = NULL"
      )
        .bind(license.id, productId, deviceFp, pluginVersion, nowIso, nowIso)
        .run();
    }

    const updatedLicense = await env.DB.prepare('SELECT * FROM licenses WHERE id = ?')
      .bind(license.id)
      .first<LicenseRow>();

    if (!updatedLicense) {
      return json({ ok: false, code: 'SERVER_ERROR', message: 'Activation Server Temporarily Unavailable.' }, 500);
    }

    const signed = await buildSignedToken(
      env,
      updatedLicense,
      product,
      entitlementCheck.entitlements,
      deviceFp
    );

    await writeAudit(
      env.DB,
      'customer',
      emailNorm,
      'ACTIVATE_SUCCESS',
      'license',
      license.id,
      { productId, devicePrefix: deviceFp.slice(0, 16), pluginVersion },
      ipHash
    );

    return json({
      ok: true,
      code: 'ACTIVATION_SUCCESS',
      message: 'Activation Successful.',
      tokenJson: signed.tokenJson,
      signatureHex: signed.signatureHex,
      licenseStatus: {
        productId: product.product_id,
        productNumber: product.product_number,
        productName: product.name,
        productVersion: product.version,
        registeredEmail: updatedLicense.customer_email,
        licenseType: updatedLicense.license_type,
        activationStatus: updatedLicense.activation_status,
        authorizedDeviceStatus: 'Authorized (1 of 1 Computer)',
        offlinePermanent: Boolean(updatedLicense.offline_permanent),
      },
    });
  }

  if (path === '/api/v1/licenses/validate' && method === 'POST') {
    const allowedRate = await checkRateLimit(env.DB, `val:${ipHash}`, 30, 60);
    if (!allowedRate) {
      return json({ ok: false, code: 'RATE_LIMITED', message: 'Rate limit exceeded.' }, 429);
    }

    const body = await parseJsonBody<{
      licenseId?: string;
      productId?: string;
      deviceFingerprint?: string;
    }>(request);

    const licenseId = (body?.licenseId || '').trim();
    const productId = (body?.productId || '').trim();
    const deviceFp = (body?.deviceFingerprint || '').trim().toLowerCase();

    if (!licenseId || !productId || !isValidFingerprint(deviceFp)) {
      return json({ ok: false, code: 'INVALID_INPUT', message: 'Missing validation fields.' }, 400);
    }

    const license = await env.DB.prepare('SELECT * FROM licenses WHERE id = ?')
      .bind(licenseId)
      .first<LicenseRow>();

    if (!license) return json({ ok: false, code: 'INVALID_LICENSE_KEY', message: 'License not found.' }, 404);
    if (license.status === 'revoked') {
      return json({ ok: false, code: 'LICENSE_REVOKED', message: 'License Revoked.' }, 403);
    }
    if (license.authorized_device_fingerprint !== deviceFp) {
      return json({ ok: false, code: 'DEVICE_MISMATCH', message: 'Device authorization changed or reset.' }, 403);
    }

    const product = await env.DB.prepare('SELECT * FROM products WHERE product_id = ?')
      .bind(productId)
      .first<ProductRow>();
    if (!product || product.status !== 'active') {
      return json({ ok: false, code: 'PRODUCT_UNAVAILABLE', message: 'Product unavailable.' }, 403);
    }

    const ent = await hasProductEntitlement(env.DB, license.product_id, productId);
    if (!ent.allowed) {
      return json({ ok: false, code: 'PRODUCT_MISMATCH', message: 'Product mismatch.' }, 403);
    }

    const nowIso = new Date().toISOString();
    await env.DB.prepare('UPDATE licenses SET last_verification_date = ?, updated_at = ? WHERE id = ?')
      .bind(nowIso, nowIso, license.id)
      .run();

    const signed = await buildSignedToken(env, license, product, ent.entitlements, deviceFp);
    return json({ ok: true, code: 'VALID', tokenJson: signed.tokenJson, signatureHex: signed.signatureHex });
  }

  if (path === '/api/v1/licenses/recover' && method === 'POST') {
    const allowedRate = await checkRateLimit(env.DB, `rec:${ipHash}`, 10, 300);
    if (!allowedRate) {
      return json({ ok: false, code: 'RATE_LIMITED', message: 'Too many recovery requests.' }, 429);
    }

    const body = await parseJsonBody<{
      email?: string;
      productId?: string;
      deviceFingerprint?: string;
    }>(request);

    const emailNorm = normalizeEmail(body?.email || '');
    const productId = (body?.productId || '').trim();
    const deviceFp = (body?.deviceFingerprint || '').trim().toLowerCase();

    if (!isValidEmail(emailNorm) || !productId || !isValidFingerprint(deviceFp)) {
      return json({ ok: false, code: 'INVALID_INPUT', message: 'Invalid recovery request.' }, 400);
    }

    // Only recovers if THIS exact computer is already the authorized computer for that email & product!
    const license = await env.DB.prepare(
      "SELECT * FROM licenses WHERE customer_email = ? AND product_id = ? AND status = 'active' AND authorized_device_fingerprint = ?"
    )
      .bind(emailNorm, productId, deviceFp)
      .first<LicenseRow>();

    if (!license) {
      return json(
        {
          ok: false,
          code: 'RECOVERY_NOT_FOUND',
          message:
            'No active authorization found for this email on this computer. Sign in to your website account or contact support with your Order ID.',
        },
        404
      );
    }

    const product = await env.DB.prepare('SELECT * FROM products WHERE product_id = ?')
      .bind(productId)
      .first<ProductRow>();
    if (!product) return json({ ok: false, code: 'PRODUCT_UNAVAILABLE', message: 'Product not found.' }, 404);

    const ent = await hasProductEntitlement(env.DB, license.product_id, productId);
    const signed = await buildSignedToken(env, license, product, ent.entitlements, deviceFp);
    await writeAudit(env.DB, 'customer', emailNorm, 'RECOVER_TOKEN_OK', 'license', license.id, {}, ipHash);

    return json({
      ok: true,
      code: 'RECOVERY_SUCCESS',
      message: 'Existing authorization restored for this computer.',
      tokenJson: signed.tokenJson,
      signatureHex: signed.signatureHex,
    });
  }

  if (path === '/api/v1/licenses/transfer-request' && method === 'POST') {
    const allowedRate = await checkRateLimit(env.DB, `trn:${ipHash}`, 5, 600);
    if (!allowedRate) {
      return json({ ok: false, code: 'RATE_LIMITED', message: 'Too many transfer requests. Wait 10 minutes.' }, 429);
    }

    const body = await parseJsonBody<{
      email?: string;
      licenseKey?: string;
      productId?: string;
      newDeviceFingerprint?: string;
      reason?: string;
    }>(request);

    const emailNorm = normalizeEmail(body?.email || '');
    const keyNorm = normalizeLicenseKey(body?.licenseKey || '');
    const productId = (body?.productId || '').trim();
    const newFp = (body?.newDeviceFingerprint || '').trim().toLowerCase();
    const reason = (body?.reason || '').trim().slice(0, 300);

    if (!isValidEmail(emailNorm) || keyNorm.length < 10 || !productId || !isValidFingerprint(newFp)) {
      return json({ ok: false, code: 'INVALID_INPUT', message: 'Invalid transfer request fields.' }, 400);
    }

    const keyHash = await sha256Hex(keyNorm);
    const license = await env.DB.prepare('SELECT * FROM licenses WHERE license_key_hash = ?')
      .bind(keyHash)
      .first<LicenseRow>();

    if (!license || license.customer_email !== emailNorm) {
      return json(
        { ok: false, code: 'INVALID_LICENSE_OR_EMAIL', message: 'License key and email did not match.' },
        403
      );
    }

    if (license.status !== 'active') {
      return json({ ok: false, code: 'LICENSE_REVOKED', message: 'License is not active.' }, 403);
    }

    const pending = await env.DB.prepare(
      "SELECT id FROM device_transfer_requests WHERE license_id = ? AND status = 'pending'"
    )
      .bind(license.id)
      .first<{ id: number }>();

    if (pending) {
      return json(
        {
          ok: true,
          code: 'TRANSFER_ALREADY_PENDING',
          requestId: pending.id,
          message: 'A hardware transfer request for this license is already awaiting administrator approval.',
        },
        200
      );
    }

    const nowIso = new Date().toISOString();
    const ins = await env.DB.prepare(
      'INSERT INTO device_transfer_requests (license_id, product_id, customer_email, old_device_fingerprint, new_device_fingerprint, reason, status, requested_at) ' +
        "VALUES (?, ?, ?, ?, ?, ?, 'pending', ?)"
    )
      .bind(license.id, productId, emailNorm, license.authorized_device_fingerprint, newFp, reason, nowIso)
      .run();

    await writeAudit(
      env.DB,
      'customer',
      emailNorm,
      'TRANSFER_REQUESTED',
      'license',
      license.id,
      { requestId: ins.meta.last_row_id },
      ipHash
    );

    return json({
      ok: true,
      code: 'TRANSFER_REQUEST_SUBMITTED',
      requestId: ins.meta.last_row_id,
      message: 'Hardware transfer request submitted for administrator review.',
    });
  }

  // =========================================================================
  // 3. WEBSITE SERVER-TO-SERVER ORDER FULFILLMENT
  // =========================================================================
  if (path === '/api/v1/orders/fulfill' && method === 'POST') {
    // Reject requests coming from a browser Origin
    if (request.headers.get('Origin')) {
      return json(
        { ok: false, code: 'FORBIDDEN_BROWSER_ORIGIN', message: 'Fulfillment endpoint is server-to-server only.' },
        403
      );
    }

    const configuredSecret = env.WEBSITE_FULFILL_SECRET?.trim();
    if (!configuredSecret) {
      return json({ ok: false, code: 'MISCONFIGURED', message: 'Website fulfillment secret not set.' }, 500);
    }

    const authHeader = request.headers.get('Authorization') || '';
    const bearerToken = authHeader.startsWith('Bearer ') ? authHeader.slice(7).trim() : '';
    if (!bearerToken || !timingSafeEqualStr(bearerToken, configuredSecret)) {
      await writeAudit(env.DB, 'website', 'unknown', 'FULFILL_UNAUTHORIZED', 'order', '', {}, ipHash);
      return json({ ok: false, code: 'UNAUTHORIZED', message: 'Invalid website backend credentials.' }, 401);
    }

    const rawBody = await request.text();
    if (!rawBody || rawBody.length > 65_536) {
      return json({ ok: false, code: 'INVALID_REQUEST', message: 'Invalid request payload.' }, 400);
    }

    // Optional strict HMAC body verification if website sends X-Ashkar-Timestamp + X-Ashkar-Signature
    const sigHeader = request.headers.get('X-Ashkar-Signature');
    const tsHeader = request.headers.get('X-Ashkar-Timestamp');
    if (sigHeader || tsHeader) {
      if (!sigHeader || !tsHeader) {
        return json({ ok: false, code: 'INVALID_SIGNATURE', message: 'Incomplete HMAC headers.' }, 401);
      }
      const drift = Math.abs(Math.floor(Date.now() / 1000) - Number(tsHeader));
      if (!Number.isFinite(drift) || drift > 300) {
        return json({ ok: false, code: 'SIGNATURE_EXPIRED', message: 'Request timestamp expired.' }, 401);
      }
      const expectedSig = await hmacSha256Hex(configuredSecret, `${tsHeader}.${rawBody}`);
      if (!timingSafeEqualStr(expectedSig, sigHeader.trim().toLowerCase())) {
        return json({ ok: false, code: 'INVALID_SIGNATURE', message: 'Invalid HMAC signature.' }, 401);
      }
    }

    let body: {
      orderId?: string;
      customerEmail?: string;
      customerName?: string;
      productId?: string;
      paymentReference?: string;
      amountMinor?: number;
      currency?: string;
      purchasedAt?: string;
    };
    try {
      body = JSON.parse(rawBody);
    } catch {
      return json({ ok: false, code: 'INVALID_JSON', message: 'Invalid JSON.' }, 400);
    }

    const orderId = (body.orderId || '').trim();
    const customerEmailNorm = normalizeEmail(body.customerEmail || '');
    const productId = (body.productId || '').trim();
    const paymentRef = (body.paymentReference || '').trim();
    const amountMinor = Number.isFinite(body.amountMinor) ? Math.max(0, Math.round(body.amountMinor!)) : 0;
    const currency = (body.currency || 'INR').trim().toUpperCase().slice(0, 8);
    const purchasedAt = (body.purchasedAt || new Date().toISOString()).trim();

    if (!orderId || !isValidEmail(customerEmailNorm) || !productId || !paymentRef) {
      return json(
        {
          ok: false,
          code: 'MISSING_FIELDS',
          message: 'orderId, customerEmail, productId, and paymentReference are required.',
        },
        400
      );
    }

    // Idempotency check: prevent duplicate fulfillment for the same verified order
    const existingOrder = await env.DB.prepare(
      'SELECT o.id, o.external_order_id, o.license_id, o.product_id, p.name AS product_name, p.version AS product_version, p.download_url, l.key_prefix, l.key_last4 ' +
        'FROM orders o JOIN products p ON p.product_id = o.product_id JOIN licenses l ON l.id = o.license_id ' +
        'WHERE o.external_order_id = ?'
    )
      .bind(orderId)
      .first<{
        id: number;
        external_order_id: string;
        license_id: string;
        product_id: string;
        product_name: string;
        product_version: string;
        download_url: string;
        key_prefix: string;
        key_last4: string;
      }>();

    if (existingOrder) {
      return json({
        ok: true,
        duplicate: true,
        orderId: existingOrder.external_order_id,
        licenseId: existingOrder.license_id,
        maskedLicenseKey: `${existingOrder.key_prefix}-****-****-****-****-****-${existingOrder.key_last4}`,
        productId: existingOrder.product_id,
        productName: existingOrder.product_name,
        productVersion: existingOrder.product_version,
        downloadUrl: existingOrder.download_url,
        message: 'Order already fulfilled. Duplicate license creation prevented.',
      });
    }

    const product = await env.DB.prepare('SELECT * FROM products WHERE product_id = ?')
      .bind(productId)
      .first<ProductRow>();

    if (!product || product.status !== 'active') {
      return json({ ok: false, code: 'PRODUCT_NOT_FOUND', message: 'Product not found or disabled.' }, 404);
    }

    const customer = await ensureCustomer(env.DB, body.customerEmail || customerEmailNorm, body.customerName || '');
    const keyPrefix = productId === 'ASHKAR_SUB_GLUE' ? 'ASG' : `A${product.product_number}`.slice(0, 4);
    const plainKey = generateLicenseKey(keyPrefix);
    const keyHash = await sha256Hex(plainKey);
    const licenseId = generateUuid();
    const nowIso = new Date().toISOString();

    await env.DB.batch([
      env.DB.prepare(
        'INSERT INTO licenses (id, product_id, customer_id, customer_email, license_key_hash, key_prefix, key_last4, license_type, status, purchase_date, order_reference, max_devices, activation_status, offline_permanent, created_at, updated_at) ' +
          "VALUES (?, ?, ?, ?, ?, ?, ?, ?, 'active', ?, ?, ?, 'unused', ?, ?, ?)"
      ).bind(
        licenseId,
        product.product_id,
        customer.id,
        customer.email,
        keyHash,
        keyPrefix,
        plainKey.slice(-4),
        product.license_type,
        purchasedAt,
        orderId,
        product.activation_limit,
        product.license_type === 'perpetual' ? 1 : 0,
        nowIso,
        nowIso
      ),
      env.DB.prepare(
        "INSERT INTO orders (external_order_id, customer_id, customer_email, product_id, payment_reference, amount_minor, currency, source, status, license_id, purchased_at, created_at) " +
          "VALUES (?, ?, ?, ?, ?, ?, ?, 'website', 'fulfilled', ?, ?, ?)"
      ).bind(
        orderId,
        customer.id,
        customer.email,
        product.product_id,
        paymentRef,
        amountMinor,
        currency,
        licenseId,
        purchasedAt,
        nowIso
      ),
    ]);

    await writeAudit(
      env.DB,
      'website',
      'checkout',
      'ORDER_FULFILLED',
      'order',
      orderId,
      { productId: product.product_id, licenseId, currency, amountMinor },
      ipHash
    );

    return json(
      {
        ok: true,
        duplicate: false,
        orderId,
        licenseId,
        licenseKey: plainKey,
        customerEmail: customer.email,
        productId: product.product_id,
        productNumber: product.product_number,
        productName: product.name,
        productVersion: product.version,
        downloadUrl: product.download_url,
        activationInstructions:
          'Download and run the Windows installer, open ASHKAR SUB-GLUE inside your DAW, then enter your purchase email and license key to authorize this computer.',
      },
      201
    );
  }

  // =========================================================================
  // 4. PROTECTED ADMINISTRATOR DASHBOARD ENDPOINTS
  // =========================================================================
  if (path.startsWith('/api/v1/admin/')) {
    const cors = getCorsHeaders(request, env, true);

    if (path === '/api/v1/admin/status' && method === 'GET') {
      const countRow = await env.DB.prepare('SELECT COUNT(*) AS cnt FROM admin_accounts').first<{ cnt: number }>();
      return json({ ok: true, initialized: (countRow?.cnt || 0) > 0 }, 200, cors);
    }

    if (path === '/api/v1/admin/bootstrap' && method === 'POST') {
      const allowedRate = await checkRateLimit(env.DB, `boot:${ipHash}`, 8, 600);
      if (!allowedRate) return json({ ok: false, message: 'Too many requests.' }, 429, cors);

      const countRow = await env.DB.prepare('SELECT COUNT(*) AS cnt FROM admin_accounts').first<{ cnt: number }>();
      if ((countRow?.cnt || 0) > 0) {
        return json({ ok: false, message: 'Administrator account already exists.' }, 409, cors);
      }

      const body = await parseJsonBody<{
        username?: string;
        email?: string;
        password?: string;
        bootstrapSecret?: string;
        enableTotp?: boolean;
      }>(request);

      if (!body) return json({ ok: false, message: 'Invalid JSON.' }, 400, cors);

      if (env.ADMIN_BOOTSTRAP_SECRET && env.ADMIN_BOOTSTRAP_SECRET.trim().length > 0) {
        if (!body.bootstrapSecret || !timingSafeEqualStr(body.bootstrapSecret.trim(), env.ADMIN_BOOTSTRAP_SECRET.trim())) {
          return json({ ok: false, message: 'Invalid bootstrap secret.' }, 403, cors);
        }
      }

      const username = (body.username || '').trim();
      const email = normalizeEmail(body.email || '');
      const password = body.password || '';
      if (username.length < 3 || !isValidEmail(email) || password.length < 10) {
        return json(
          { ok: false, message: 'Provide username (min 3 chars), valid email, and password (min 10 chars).' },
          400,
          cors
        );
      }

      const { hashHex, saltHex } = await hashPasswordPBKDF2(password);
      const totpSecret = body.enableTotp ? generateTotpSecret() : null;
      const nowIso = new Date().toISOString();

      await env.DB.prepare(
        'INSERT INTO admin_accounts (username, email, password_hash, password_salt, totp_secret, totp_enabled, role, created_at) ' +
          "VALUES (?, ?, ?, ?, ?, ?, 'owner', ?)"
      )
        .bind(username, email, hashHex, saltHex, totpSecret, body.enableTotp ? 1 : 0, nowIso)
        .run();

      await writeAudit(env.DB, 'admin', username, 'ADMIN_BOOTSTRAPPED', 'admin', username, {}, ipHash);

      return json(
        {
          ok: true,
          message: 'Administrator account created.',
          totpSecret,
          otpauthUri: totpSecret
            ? `otpauth://totp/ASHKAR%20LICENSE%20CENTER:${encodeURIComponent(email)}?secret=${totpSecret}&issuer=ASHKAR%20AUDIO`
            : null,
        },
        201,
        cors
      );
    }

    if (path === '/api/v1/admin/login' && method === 'POST') {
      const allowedRate = await checkRateLimit(env.DB, `login:${ipHash}`, 10, 900);
      if (!allowedRate) {
        return json({ ok: false, message: 'Too many login attempts. Wait 15 minutes.' }, 429, cors);
      }

      const body = await parseJsonBody<{ identifier?: string; password?: string; totpCode?: string }>(request);
      const identifier = (body?.identifier || '').trim().toLowerCase();
      const password = body?.password || '';
      if (!identifier || !password) {
        return json({ ok: false, message: 'Credentials required.' }, 400, cors);
      }

      const admin = await env.DB.prepare(
        'SELECT * FROM admin_accounts WHERE lower(username) = ? OR lower(email) = ?'
      )
        .bind(identifier, identifier)
        .first<{
          id: number;
          username: string;
          email: string;
          password_hash: string;
          password_salt: string;
          totp_secret: string | null;
          totp_enabled: number;
        }>();

      if (!admin || !(await verifyPasswordPBKDF2(password, admin.password_hash, admin.password_salt))) {
        await writeAudit(env.DB, 'admin', identifier, 'ADMIN_LOGIN_FAILED', 'admin', identifier, {}, ipHash);
        return json({ ok: false, message: 'Invalid username/email or password.' }, 401, cors);
      }

      if (admin.totp_enabled === 1 && admin.totp_secret) {
        const totpOk = body?.totpCode ? await verifyTotpCode(admin.totp_secret, body.totpCode) : false;
        if (!totpOk) {
          return json({ ok: false, code: 'TOTP_REQUIRED', message: 'Valid 6-digit 2FA code required.' }, 401, cors);
        }
      }

      const rawSession = generateRandomTokenHex(32);
      const tokenHash = await sha256Hex(rawSession);
      const now = new Date();
      const expires = new Date(now.getTime() + 12 * 3600 * 1000);

      await env.DB.batch([
        env.DB.prepare(
          'INSERT INTO admin_sessions (admin_id, token_hash, expires_at, created_at, ip_hash, user_agent) VALUES (?, ?, ?, ?, ?, ?)'
        ).bind(
          admin.id,
          tokenHash,
          expires.toISOString(),
          now.toISOString(),
          ipHash,
          (request.headers.get('User-Agent') || '').slice(0, 120)
        ),
        env.DB.prepare('UPDATE admin_accounts SET last_login_at = ? WHERE id = ?').bind(now.toISOString(), admin.id),
      ]);

      await writeAudit(env.DB, 'admin', admin.username, 'ADMIN_LOGIN_OK', 'admin', admin.username, {}, ipHash);

      return json(
        {
          ok: true,
          token: rawSession,
          expiresAt: expires.toISOString(),
          admin: { username: admin.username, email: admin.email, totpEnabled: Boolean(admin.totp_enabled) },
        },
        200,
        cors
      );
    }

    // All remaining /api/v1/admin/* routes require valid Bearer session token
    const session = await requireAdmin(request, env);
    if (!session) {
      return json({ ok: false, code: 'UNAUTHORIZED', message: 'Administrator authentication required.' }, 401, cors);
    }

    if (path === '/api/v1/admin/logout' && method === 'POST') {
      const rawToken = (request.headers.get('Authorization') || '').slice(7).trim();
      const tokenHash = await sha256Hex(rawToken);
      await env.DB.prepare('DELETE FROM admin_sessions WHERE token_hash = ?').bind(tokenHash).run();
      return json({ ok: true }, 200, cors);
    }

    if (path === '/api/v1/admin/overview' && method === 'GET') {
      const [productsCnt, customersCnt, licStats, pendingTransfers, productSales] = await Promise.all([
        env.DB.prepare('SELECT COUNT(*) AS cnt FROM products').first<{ cnt: number }>(),
        env.DB.prepare('SELECT COUNT(*) AS cnt FROM customers').first<{ cnt: number }>(),
        env.DB.prepare(
          'SELECT COUNT(*) AS total, ' +
            "SUM(CASE WHEN activation_status = 'activated' AND status = 'active' THEN 1 ELSE 0 END) AS activated, " +
            "SUM(CASE WHEN activation_status = 'unused' AND status = 'active' THEN 1 ELSE 0 END) AS unused, " +
            "SUM(CASE WHEN status = 'revoked' THEN 1 ELSE 0 END) AS revoked " +
            'FROM licenses'
        ).first<{ total: number; activated: number; unused: number; revoked: number }>(),
        env.DB.prepare("SELECT COUNT(*) AS cnt FROM device_transfer_requests WHERE status = 'pending'").first<{
          cnt: number;
        }>(),
        env.DB.prepare(
          'SELECT p.product_number, p.product_id, p.name, p.version, p.status, ' +
            'COUNT(l.id) AS total_licenses, ' +
            "SUM(CASE WHEN l.activation_status = 'activated' THEN 1 ELSE 0 END) AS activated_count " +
            'FROM products p LEFT JOIN licenses l ON l.product_id = p.product_id ' +
            'GROUP BY p.product_id ORDER BY p.product_number ASC'
        ).all(),
      ]);

      return json(
        {
          ok: true,
          stats: {
            totalProducts: productsCnt?.cnt || 0,
            totalCustomers: customersCnt?.cnt || 0,
            totalLicenses: licStats?.total || 0,
            activatedLicenses: licStats?.activated || 0,
            unusedLicenses: licStats?.unused || 0,
            revokedLicenses: licStats?.revoked || 0,
            pendingTransferRequests: pendingTransfers?.cnt || 0,
          },
          productSales: productSales.results,
          freeTierLimits: {
            workersRequestsPerDay: 100000,
            workersCpuMsPerRequest: 10,
            d1ReadsPerDay: 5000000,
            d1WritesPerDay: 100000,
            d1StorageGb: 5,
          },
        },
        200,
        cors
      );
    }

    // PRODUCTS
    if (path === '/api/v1/admin/products' && method === 'GET') {
      const rows = await env.DB.prepare('SELECT * FROM products ORDER BY product_number ASC').all();
      return json({ ok: true, products: rows.results }, 200, cors);
    }

    if (path === '/api/v1/admin/products' && method === 'POST') {
      const body = await parseJsonBody<Record<string, unknown>>(request);
      if (!body) return json({ ok: false, message: 'Invalid JSON.' }, 400, cors);
      const productNumber = String(body.productNumber || '').trim();
      const productId = String(body.productId || '').trim().toUpperCase();
      const name = String(body.name || '').trim();
      if (!productNumber || !productId || !name) {
        return json({ ok: false, message: 'productNumber, productId, and name are required.' }, 400, cors);
      }
      const nowIso = new Date().toISOString();
      await env.DB.prepare(
        'INSERT INTO products (product_number, product_id, name, product_type, version, status, download_url, activation_limit, license_type, requires_hardware_activation, entitlements_json, release_date, created_at, updated_at) ' +
          'VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)'
      )
        .bind(
          productNumber,
          productId,
          name,
          String(body.productType || 'vst3'),
          String(body.version || '1.0.0'),
          String(body.status || 'active'),
          String(body.downloadUrl || ''),
          Number(body.activationLimit ?? 1),
          String(body.licenseType || 'perpetual'),
          body.requiresHardwareActivation === false ? 0 : 1,
          JSON.stringify(Array.isArray(body.entitlements) ? body.entitlements : ['full']),
          String(body.releaseDate || nowIso.slice(0, 10)),
          nowIso,
          nowIso
        )
        .run();

      await writeAudit(env.DB, 'admin', session.username, 'PRODUCT_CREATED', 'product', productId, { name }, ipHash);
      return json({ ok: true, productId }, 201, cors);
    }

    if (path.startsWith('/api/v1/admin/products/') && method === 'PATCH') {
      const targetId = decodeURIComponent(path.slice('/api/v1/admin/products/'.length));
      const body = await parseJsonBody<Record<string, unknown>>(request);
      if (!body) return json({ ok: false, message: 'Invalid JSON.' }, 400, cors);
      const existing = await env.DB.prepare('SELECT * FROM products WHERE product_id = ?')
        .bind(targetId)
        .first<ProductRow>();
      if (!existing) return json({ ok: false, message: 'Product not found.' }, 404, cors);

      const nowIso = new Date().toISOString();
      await env.DB.prepare(
        'UPDATE products SET name = ?, version = ?, status = ?, download_url = ?, activation_limit = ?, license_type = ?, requires_hardware_activation = ?, updated_at = ? WHERE product_id = ?'
      )
        .bind(
          body.name !== undefined ? String(body.name) : existing.name,
          body.version !== undefined ? String(body.version) : existing.version,
          body.status !== undefined ? String(body.status) : existing.status,
          body.downloadUrl !== undefined ? String(body.downloadUrl) : existing.download_url,
          body.activationLimit !== undefined ? Number(body.activationLimit) : existing.activation_limit,
          body.licenseType !== undefined ? String(body.licenseType) : existing.license_type,
          body.requiresHardwareActivation !== undefined
            ? body.requiresHardwareActivation ? 1 : 0
            : existing.requires_hardware_activation,
          nowIso,
          targetId
        )
        .run();

      await writeAudit(env.DB, 'admin', session.username, 'PRODUCT_UPDATED', 'product', targetId, body, ipHash);
      return json({ ok: true }, 200, cors);
    }

    // CUSTOMERS
    if (path === '/api/v1/admin/customers' && method === 'GET') {
      const q = (url.searchParams.get('q') || '').trim().toLowerCase();
      const rows = q
        ? await env.DB.prepare(
            'SELECT c.*, COUNT(DISTINCT l.id) AS license_count, COUNT(DISTINCT o.id) AS order_count ' +
              'FROM customers c LEFT JOIN licenses l ON l.customer_id = c.id LEFT JOIN orders o ON o.customer_id = c.id ' +
              'WHERE c.email_normalized LIKE ? OR lower(c.name) LIKE ? GROUP BY c.id ORDER BY c.id DESC LIMIT 100'
          )
            .bind(`%${q}%`, `%${q}%`)
            .all()
        : await env.DB.prepare(
            'SELECT c.*, COUNT(DISTINCT l.id) AS license_count, COUNT(DISTINCT o.id) AS order_count ' +
              'FROM customers c LEFT JOIN licenses l ON l.customer_id = c.id LEFT JOIN orders o ON o.customer_id = c.id ' +
              'GROUP BY c.id ORDER BY c.id DESC LIMIT 100'
          ).all();
      return json({ ok: true, customers: rows.results }, 200, cors);
    }

    if (path === '/api/v1/admin/customers' && method === 'POST') {
      const body = await parseJsonBody<{ email?: string; name?: string }>(request);
      if (!body || !isValidEmail(normalizeEmail(body.email || ''))) {
        return json({ ok: false, message: 'Valid email is required.' }, 400, cors);
      }
      const customer = await ensureCustomer(env.DB, body.email!, body.name || '');
      return json({ ok: true, customer }, 201, cors);
    }

    if (path.startsWith('/api/v1/admin/customers/') && method === 'GET') {
      const cid = Number(path.slice('/api/v1/admin/customers/'.length));
      const [customer, licenses, orders] = await Promise.all([
        env.DB.prepare('SELECT * FROM customers WHERE id = ?').bind(cid).first(),
        env.DB.prepare(
          'SELECT id, product_id, key_prefix, key_last4, license_type, status, activation_status, order_reference, purchase_date, activation_date FROM licenses WHERE customer_id = ? ORDER BY created_at DESC'
        )
          .bind(cid)
          .all(),
        env.DB.prepare('SELECT * FROM orders WHERE customer_id = ? ORDER BY created_at DESC').bind(cid).all(),
      ]);
      if (!customer) return json({ ok: false, message: 'Customer not found.' }, 404, cors);
      return json({ ok: true, customer, licenses: licenses.results, orders: orders.results }, 200, cors);
    }

    // LICENSES & MANUAL SALES
    if (path === '/api/v1/admin/licenses' && method === 'GET') {
      const q = (url.searchParams.get('q') || '').trim().toLowerCase();
      const rows = q
        ? await env.DB.prepare(
            'SELECT id, product_id, customer_email, key_prefix, key_last4, license_type, status, purchase_date, order_reference, max_devices, activation_status, authorized_device_fingerprint, activation_date, last_verification_date, revoked_at ' +
              'FROM licenses WHERE customer_email LIKE ? OR lower(order_reference) LIKE ? OR lower(key_last4) LIKE ? OR lower(id) LIKE ? ' +
              'ORDER BY created_at DESC LIMIT 120'
          )
            .bind(`%${q}%`, `%${q}%`, `%${q}%`, `%${q}%`)
            .all()
        : await env.DB.prepare(
            'SELECT id, product_id, customer_email, key_prefix, key_last4, license_type, status, purchase_date, order_reference, max_devices, activation_status, authorized_device_fingerprint, activation_date, last_verification_date, revoked_at ' +
              'FROM licenses ORDER BY created_at DESC LIMIT 120'
          ).all();
      return json({ ok: true, licenses: rows.results }, 200, cors);
    }

    if (path === '/api/v1/admin/licenses' && method === 'POST') {
      const body = await parseJsonBody<{
        productId?: string;
        customerEmail?: string;
        customerName?: string;
        licenseType?: string;
        maxDevices?: number;
        orderReference?: string;
      }>(request);

      const productId = (body?.productId || '').trim();
      const emailNorm = normalizeEmail(body?.customerEmail || '');
      if (!productId || !isValidEmail(emailNorm)) {
        return json({ ok: false, message: 'Valid productId and customerEmail are required.' }, 400, cors);
      }

      const product = await env.DB.prepare('SELECT * FROM products WHERE product_id = ?')
        .bind(productId)
        .first<ProductRow>();
      if (!product) return json({ ok: false, message: 'Product not found.' }, 404, cors);

      const customer = await ensureCustomer(env.DB, body!.customerEmail!, body?.customerName || '');
      const keyPrefix = productId === 'ASHKAR_SUB_GLUE' ? 'ASG' : `A${product.product_number}`.slice(0, 4);
      const plainKey = generateLicenseKey(keyPrefix);
      const keyHash = await sha256Hex(plainKey);
      const licenseId = generateUuid();
      const nowIso = new Date().toISOString();
      const licType = (body?.licenseType || product.license_type).trim();
      const maxDevices = Number.isFinite(body?.maxDevices) ? Math.max(1, Number(body!.maxDevices)) : product.activation_limit;
      const orderRef = (body?.orderReference || `MANUAL-${Date.now()}`).trim();

      await env.DB.prepare(
        'INSERT INTO licenses (id, product_id, customer_id, customer_email, license_key_hash, key_prefix, key_last4, license_type, status, purchase_date, order_reference, max_devices, activation_status, offline_permanent, created_at, updated_at) ' +
          "VALUES (?, ?, ?, ?, ?, ?, ?, ?, 'active', ?, ?, ?, 'unused', ?, ?, ?)"
      )
        .bind(
          licenseId,
          product.product_id,
          customer.id,
          customer.email,
          keyHash,
          keyPrefix,
          plainKey.slice(-4),
          licType,
          nowIso,
          orderRef,
          maxDevices,
          licType === 'perpetual' ? 1 : 0,
          nowIso,
          nowIso
        )
        .run();

      await writeAudit(
        env.DB,
        'admin',
        session.username,
        'MANUAL_LICENSE_GENERATED',
        'license',
        licenseId,
        { productId: product.product_id, customerEmail: customer.email, orderRef },
        ipHash
      );

      // Plaintext key is returned ONCE so administrator can copy and send it manually
      return json(
        {
          ok: true,
          licenseId,
          licenseKey: plainKey,
          customerEmail: customer.email,
          productId: product.product_id,
          productName: product.name,
          orderReference: orderRef,
        },
        201,
        cors
      );
    }

    const licenseActionMatch = path.match(/^\/api\/v1\/admin\/licenses\/([^/]+)\/(revoke|restore|reset-device|activations)$/);
    if (licenseActionMatch) {
      const licenseId = decodeURIComponent(licenseActionMatch[1]);
      const action = licenseActionMatch[2];
      const nowIso = new Date().toISOString();

      if (action === 'activations' && method === 'GET') {
        const acts = await env.DB.prepare(
          'SELECT * FROM activations WHERE license_id = ? ORDER BY activated_at DESC'
        )
          .bind(licenseId)
          .all();
        return json({ ok: true, activations: acts.results }, 200, cors);
      }

      if (action === 'revoke' && method === 'POST') {
        const body = await parseJsonBody<{ reason?: string }>(request);
        await env.DB.prepare(
          "UPDATE licenses SET status = 'revoked', revoked_at = ?, revoke_reason = ?, updated_at = ? WHERE id = ?"
        )
          .bind(nowIso, (body?.reason || 'Revoked by admin').slice(0, 200), nowIso, licenseId)
          .run();
        await writeAudit(env.DB, 'admin', session.username, 'LICENSE_REVOKED', 'license', licenseId, {}, ipHash);
        return json({ ok: true }, 200, cors);
      }

      if (action === 'restore' && method === 'POST') {
        await env.DB.prepare(
          "UPDATE licenses SET status = 'active', revoked_at = NULL, revoke_reason = '', updated_at = ? WHERE id = ?"
        )
          .bind(nowIso, licenseId)
          .run();
        await writeAudit(env.DB, 'admin', session.username, 'LICENSE_RESTORED', 'license', licenseId, {}, ipHash);
        return json({ ok: true }, 200, cors);
      }

      if (action === 'reset-device' && method === 'POST') {
        await env.DB.batch([
          env.DB.prepare(
            "UPDATE licenses SET authorized_device_fingerprint = NULL, activation_status = 'unused', updated_at = ? WHERE id = ?"
          ).bind(nowIso, licenseId),
          env.DB.prepare(
            "UPDATE activations SET status = 'deactivated', deactivated_at = ? WHERE license_id = ? AND status = 'active'"
          ).bind(nowIso, licenseId),
        ]);
        await writeAudit(env.DB, 'admin', session.username, 'LICENSE_DEVICE_RESET', 'license', licenseId, {}, ipHash);
        return json({ ok: true }, 200, cors);
      }
    }

    // DEVICE TRANSFERS
    if (path === '/api/v1/admin/transfers' && method === 'GET') {
      const rows = await env.DB.prepare(
        'SELECT * FROM device_transfer_requests ORDER BY CASE WHEN status = \'pending\' THEN 0 ELSE 1 END, requested_at DESC LIMIT 100'
      ).all();
      return json({ ok: true, transfers: rows.results }, 200, cors);
    }

    const transferMatch = path.match(/^\/api\/v1\/admin\/transfers\/(\d+)\/(approve|reject)$/);
    if (transferMatch && method === 'POST') {
      const reqId = Number(transferMatch[1]);
      const decision = transferMatch[2];
      const body = await parseJsonBody<{ notes?: string }>(request);
      const tr = await env.DB.prepare('SELECT * FROM device_transfer_requests WHERE id = ?')
        .bind(reqId)
        .first<{ id: number; license_id: string; status: string }>();
      if (!tr) return json({ ok: false, message: 'Transfer request not found.' }, 404, cors);

      const nowIso = new Date().toISOString();
      if (decision === 'approve') {
        await env.DB.batch([
          env.DB.prepare(
            "UPDATE device_transfer_requests SET status = 'approved', reviewed_by = ?, reviewed_at = ?, admin_notes = ? WHERE id = ?"
          ).bind(session.username, nowIso, (body?.notes || '').slice(0, 250), reqId),
          env.DB.prepare(
            "UPDATE licenses SET authorized_device_fingerprint = NULL, activation_status = 'unused', updated_at = ? WHERE id = ?"
          ).bind(nowIso, tr.license_id),
          env.DB.prepare(
            "UPDATE activations SET status = 'transferred', deactivated_at = ? WHERE license_id = ? AND status = 'active'"
          ).bind(nowIso, tr.license_id),
        ]);
        await writeAudit(env.DB, 'admin', session.username, 'TRANSFER_APPROVED', 'transfer', String(reqId), {}, ipHash);
      } else {
        await env.DB.prepare(
          "UPDATE device_transfer_requests SET status = 'rejected', reviewed_by = ?, reviewed_at = ?, admin_notes = ? WHERE id = ?"
        )
          .bind(session.username, nowIso, (body?.notes || '').slice(0, 250), reqId)
          .run();
        await writeAudit(env.DB, 'admin', session.username, 'TRANSFER_REJECTED', 'transfer', String(reqId), {}, ipHash);
      }
      return json({ ok: true }, 200, cors);
    }

    // TOTP SETUP
    if (path === '/api/v1/admin/totp/setup' && method === 'POST') {
      const secret = generateTotpSecret();
      await env.DB.prepare('UPDATE admin_accounts SET totp_secret = ?, totp_enabled = 0 WHERE id = ?')
        .bind(secret, session.adminId)
        .run();
      return json(
        {
          ok: true,
          secret,
          otpauthUri: `otpauth://totp/ASHKAR%20LICENSE%20CENTER:${encodeURIComponent(session.email)}?secret=${secret}&issuer=ASHKAR%20AUDIO`,
        },
        200,
        cors
      );
    }

    if (path === '/api/v1/admin/totp/enable' && method === 'POST') {
      const body = await parseJsonBody<{ code?: string }>(request);
      const admin = await env.DB.prepare('SELECT totp_secret FROM admin_accounts WHERE id = ?')
        .bind(session.adminId)
        .first<{ totp_secret: string | null }>();
      if (!admin?.totp_secret || !body?.code || !(await verifyTotpCode(admin.totp_secret, body.code))) {
        return json({ ok: false, message: 'Invalid 6-digit verification code.' }, 400, cors);
      }
      await env.DB.prepare('UPDATE admin_accounts SET totp_enabled = 1 WHERE id = ?')
        .bind(session.adminId)
        .run();
      await writeAudit(env.DB, 'admin', session.username, 'TOTP_ENABLED', 'admin', session.username, {}, ipHash);
      return json({ ok: true }, 200, cors);
    }

    // AUDIT LOGS & BACKUP EXPORT
    if (path === '/api/v1/admin/audit-logs' && method === 'GET') {
      const rows = await env.DB.prepare('SELECT * FROM audit_logs ORDER BY id DESC LIMIT 150').all();
      return json({ ok: true, logs: rows.results }, 200, cors);
    }

    if (path === '/api/v1/admin/audit-logs/prune' && method === 'POST') {
      const body = await parseJsonBody<{ retainDays?: number }>(request);
      const days = Math.max(7, Math.min(365, Number(body?.retainDays ?? 90)));
      const cutoff = new Date(Date.now() - days * 86400 * 1000).toISOString();
      const res = await env.DB.prepare('DELETE FROM audit_logs WHERE created_at < ?').bind(cutoff).run();
      return json({ ok: true, deleted: res.meta.changes }, 200, cors);
    }

    if (path === '/api/v1/admin/backup/export' && method === 'GET') {
      const [products, customers, licenses, activations, orders, entitlements, transfers] = await Promise.all([
        env.DB.prepare('SELECT * FROM products').all(),
        env.DB.prepare('SELECT * FROM customers').all(),
        env.DB.prepare('SELECT * FROM licenses').all(),
        env.DB.prepare('SELECT * FROM activations').all(),
        env.DB.prepare('SELECT * FROM orders').all(),
        env.DB.prepare('SELECT * FROM product_entitlements').all(),
        env.DB.prepare('SELECT * FROM device_transfer_requests').all(),
      ]);
      await writeAudit(env.DB, 'admin', session.username, 'BACKUP_EXPORTED', 'database', 'd1', {}, ipHash);
      return json(
        {
          exportedAt: new Date().toISOString(),
          system: 'ASHKAR LICENSE CENTER',
          tables: {
            products: products.results,
            customers: customers.results,
            licenses: licenses.results,
            activations: activations.results,
            orders: orders.results,
            product_entitlements: entitlements.results,
            device_transfer_requests: transfers.results,
          },
        },
        200,
        cors
      );
    }

    return json({ ok: false, message: 'Admin route not found.' }, 404, cors);
  }

  return json({ ok: false, code: 'NOT_FOUND', message: 'Endpoint not found.' }, 404);
}

export default {
  fetch(request: Request, env: Env): Promise<Response> {
    return handleRequest(request, env);
  },
};
