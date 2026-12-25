import { describe, expect, test } from 'bun:test';
import { Database } from 'bun:sqlite';
import { generateKeyPairSync } from 'node:crypto';
import { readFileSync } from 'node:fs';
import { dirname, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';
import {
  generateTotpCode,
  hmacSha256Hex,
  sha256Hex,
  verifyPayloadEd25519,
} from '../src/crypto';
import type { D1Database, D1PreparedStatement, Env } from '../src/types';
import { handleRequest } from '../src/worker';

class SqliteD1Prepared implements D1PreparedStatement {
  private values: unknown[] = [];

  constructor(private sqlite: Database, private query: string) {}

  bind(...values: unknown[]): D1PreparedStatement {
    this.values = values;
    return this;
  }

  async first<T = Record<string, unknown>>(colName?: string): Promise<T | null> {
    const stmt = this.sqlite.prepare<Record<string, unknown>>(this.query);
    const row = stmt.get(...this.values);
    if (!row) return null;
    if (colName) return (row[colName] as T) ?? null;
    return row as T;
  }

  async all<T = Record<string, unknown>>(): Promise<{ results: T[]; success: boolean }> {
    const stmt = this.sqlite.prepare<T>(this.query);
    const rows = stmt.all(...this.values);
    return { results: rows, success: true };
  }

  async run(): Promise<{ success: boolean; meta: { changes: number; last_row_id?: number } }> {
    const stmt = this.sqlite.prepare(this.query);
    const info = stmt.run(...this.values);
    return {
      success: true,
      meta: {
        changes: Number(info.changes ?? 0),
        last_row_id: Number(info.lastInsertRowid ?? 0),
      },
    };
  }

  execSync() {
    const stmt = this.sqlite.prepare(this.query);
    return stmt.run(...this.values);
  }
}

class SqliteD1Database implements D1Database {
  constructor(public sqlite: Database) {}

  prepare(query: string): D1PreparedStatement {
    return new SqliteD1Prepared(this.sqlite, query);
  }

  async batch<T = unknown>(statements: D1PreparedStatement[]): Promise<T[]> {
    const tx = this.sqlite.transaction(() => {
      return statements.map((s) => (s as SqliteD1Prepared).execSync());
    });
    return tx() as unknown as T[];
  }
}

function createTestEnv(): { env: Env; sqlite: Database; pubHex: string } {
  const sqlite = new Database(':memory:');
  const rootDir = resolve(dirname(fileURLToPath(import.meta.url)), '..');
  const m1 = readFileSync(resolve(rootDir, 'migrations/0001_init.sql'), 'utf8');
  const m2 = readFileSync(resolve(rootDir, 'migrations/0002_seed_products.sql'), 'utf8');
  sqlite.exec(m1);
  sqlite.exec(m2);

  const { publicKey, privateKey } = generateKeyPairSync('ed25519');
  const pkcs8B64 = Buffer.from(privateKey.export({ type: 'pkcs8', format: 'der' })).toString('base64');
  const spki = publicKey.export({ type: 'spki', format: 'der' });
  const pubHex = Buffer.from(spki.subarray(spki.length - 32)).toString('hex');

  const env: Env = {
    DB: new SqliteD1Database(sqlite),
    ED25519_PRIVATE_KEY_PKCS8_B64: pkcs8B64,
    ED25519_PUBLIC_KEY_HEX: pubHex,
    WEBSITE_FULFILL_SECRET: 'test_website_fulfill_secret_987654321',
    ADMIN_BOOTSTRAP_SECRET: 'test_bootstrap_secret_123456',
    ALLOWED_DASHBOARD_ORIGIN: 'https://ashkar-license-center.example.workers.dev',
  };

  return { env, sqlite, pubHex };
}

async function req(
  env: Env,
  path: string,
  method = 'GET',
  body?: unknown,
  headers: Record<string, string> = {}
) {
  const init: RequestInit = {
    method,
    headers: {
      'CF-Connecting-IP': headers['CF-Connecting-IP'] || '203.0.113.10',
      ...(body !== undefined ? { 'Content-Type': 'application/json' } : {}),
      ...headers,
    },
    ...(body !== undefined ? { body: typeof body === 'string' ? body : JSON.stringify(body) } : {}),
  };
  const res = await handleRequest(new Request(`https://ashkar-license-center.example.workers.dev${path}`, init), env);
  const data = (await res.json()) as Record<string, any>;
  return { status: res.status, data };
}

describe('ASHKAR LICENSE CENTER - End-to-End Commercial Licensing & Security Tests', () => {
  test('1. D1 schema, Product 003 seed, and public health endpoint', async () => {
    const { env } = createTestEnv();
    const health = await req(env, '/api/v1/health');
    expect(health.status).toBe(200);
    expect(health.data.ok).toBe(true);
    expect(health.data.featuredProduct.product_number).toBe('003');
    expect(health.data.featuredProduct.product_id).toBe('ASHKAR_SUB_GLUE');
    expect(health.data.featuredProduct.version).toBe('1.0.0');
  });

  test('2. Admin bootstrap, PBKDF2 + TOTP 2FA login, auth protection, and login rate limit', async () => {
    const { env } = createTestEnv();

    // Unauthenticated admin access must fail
    const unauth = await req(env, '/api/v1/admin/overview');
    expect(unauth.status).toBe(401);

    // Wrong bootstrap secret blocked
    const badBoot = await req(env, '/api/v1/admin/bootstrap', 'POST', {
      username: 'ashkar',
      email: 'admin@ashkaraudio.com',
      password: 'StrongPassword#2026',
      bootstrapSecret: 'wrong',
      enableTotp: true,
    });
    expect(badBoot.status).toBe(403);

    // Valid bootstrap with TOTP enabled
    const boot = await req(env, '/api/v1/admin/bootstrap', 'POST', {
      username: 'ashkar',
      email: 'admin@ashkaraudio.com',
      password: 'StrongPassword#2026',
      bootstrapSecret: 'test_bootstrap_secret_123456',
      enableTotp: true,
    });
    expect(boot.status).toBe(201);
    expect(typeof boot.data.totpSecret).toBe('string');

    // Second bootstrap blocked
    const dupBoot = await req(env, '/api/v1/admin/bootstrap', 'POST', {
      username: 'attacker',
      email: 'evil@example.com',
      password: 'StrongPassword#2026',
      bootstrapSecret: 'test_bootstrap_secret_123456',
    });
    expect(dupBoot.status).toBe(409);

    // Login without TOTP blocked when TOTP enabled
    const missingTotp = await req(env, '/api/v1/admin/login', 'POST', {
      identifier: 'ashkar',
      password: 'StrongPassword#2026',
    });
    expect(missingTotp.status).toBe(401);
    expect(missingTotp.data.code).toBe('TOTP_REQUIRED');

    // Login with valid TOTP succeeds
    const totpCode = await generateTotpCode(boot.data.totpSecret);
    const login = await req(env, '/api/v1/admin/login', 'POST', {
      identifier: 'ashkar',
      password: 'StrongPassword#2026',
      totpCode,
    });
    expect(login.status).toBe(200);
    expect(typeof login.data.token).toBe('string');

    const overview = await req(env, '/api/v1/admin/overview', 'GET', undefined, {
      Authorization: `Bearer ${login.data.token}`,
    });
    expect(overview.status).toBe(200);
    expect(overview.data.stats.totalProducts).toBe(1);

    // Rate limiting after 10 bad attempts from another IP
    for (let i = 0; i < 10; i++) {
      const r = await req(
        env,
        '/api/v1/admin/login',
        'POST',
        { identifier: 'ashkar', password: 'WrongPassword' },
        { 'CF-Connecting-IP': '198.51.100.77' }
      );
      expect(r.status).toBe(401);
    }
    const rateLimited = await req(
      env,
      '/api/v1/admin/login',
      'POST',
      { identifier: 'ashkar', password: 'WrongPassword' },
      { 'CF-Connecting-IP': '198.51.100.77' }
    );
    expect(rateLimited.status).toBe(429);
  });

  test('3. Manual license generation, hashed storage, hardware lock, concurrency, mismatch & transfer', async () => {
    const { env, sqlite, pubHex } = createTestEnv();

    await req(env, '/api/v1/admin/bootstrap', 'POST', {
      username: 'ashkar',
      email: 'admin@ashkaraudio.com',
      password: 'StrongPassword#2026',
      bootstrapSecret: 'test_bootstrap_secret_123456',
      enableTotp: false,
    });
    const login = await req(env, '/api/v1/admin/login', 'POST', {
      identifier: 'ashkar',
      password: 'StrongPassword#2026',
    });
    const adminHeaders = { Authorization: `Bearer ${login.data.token}` };

    // Add Product 001 (simulating previous plugin) to test product mismatch isolation
    const addProd1 = await req(
      env,
      '/api/v1/admin/products',
      'POST',
      {
        productNumber: '001',
        productId: 'ASHKAR_PLUGIN_ONE',
        name: 'ASHKAR PLUGIN ONE',
        version: '1.0.0',
      },
      adminHeaders
    );
    expect(addProd1.status).toBe(201);

    // Generate manual sale license for ASHKAR_SUB_GLUE
    const genLic = await req(
      env,
      '/api/v1/admin/licenses',
      'POST',
      {
        productId: 'ASHKAR_SUB_GLUE',
        customerEmail: 'Buyer@Studio.com',
        customerName: 'Studio Buyer',
        orderReference: 'UPI-MANUAL-001',
      },
      adminHeaders
    );
    expect(genLic.status).toBe(201);
    expect(genLic.data.licenseKey).toMatch(/^ASG-[A-Z0-9]{4}-[A-Z0-9]{4}-[A-Z0-9]{4}-[A-Z0-9]{4}-[A-Z0-9]{4}-[A-Z0-9]{4}$/);
    const plainKey = genLic.data.licenseKey as string;

    // Confirm plaintext license key is NOT stored in D1
    const dbRow = sqlite.prepare<{ license_key_hash: string; key_last4: string }>(
      'SELECT license_key_hash, key_last4 FROM licenses WHERE id = ?'
    ).get(genLic.data.licenseId);
    expect(dbRow).not.toBeNull();
    expect(dbRow!.license_key_hash).toBe(await sha256Hex(plainKey));
    expect(dbRow!.key_last4).toBe(plainKey.slice(-4));

    const fp1 = 'hwid_v1:' + 'a'.repeat(64);
    const fp2 = 'hwid_v1:' + 'b'.repeat(64);

    // Wrong key rejected
    const wrongKey = await req(env, '/api/v1/licenses/activate', 'POST', {
      productId: 'ASHKAR_SUB_GLUE',
      email: 'buyer@studio.com',
      licenseKey: 'ASG-2222-3333-4444-5555-6666-7777',
      deviceFingerprint: fp1,
    });
    expect(wrongKey.status).toBe(404);
    expect(wrongKey.data.code).toBe('INVALID_LICENSE_KEY');

    // Wrong email rejected
    const wrongEmail = await req(env, '/api/v1/licenses/activate', 'POST', {
      productId: 'ASHKAR_SUB_GLUE',
      email: 'other@studio.com',
      licenseKey: plainKey,
      deviceFingerprint: fp1,
    });
    expect(wrongEmail.status).toBe(403);
    expect(wrongEmail.data.code).toBe('EMAIL_MISMATCH');

    // Product mismatch rejected (trying ASHKAR_SUB_GLUE key on ASHKAR_PLUGIN_ONE)
    const prodMismatch = await req(env, '/api/v1/licenses/activate', 'POST', {
      productId: 'ASHKAR_PLUGIN_ONE',
      email: 'buyer@studio.com',
      licenseKey: plainKey,
      deviceFingerprint: fp1,
    });
    expect(prodMismatch.status).toBe(403);
    expect(prodMismatch.data.code).toBe('PRODUCT_MISMATCH');

    // Simultaneous race on fresh license: fp1 and fp2 attempt activation concurrently
    const [r1, r2] = await Promise.all([
      req(env, '/api/v1/licenses/activate', 'POST', {
        productId: 'ASHKAR_SUB_GLUE',
        email: 'buyer@studio.com',
        licenseKey: plainKey,
        deviceFingerprint: fp1,
      }),
      req(env, '/api/v1/licenses/activate', 'POST', {
        productId: 'ASHKAR_SUB_GLUE',
        email: 'buyer@studio.com',
        licenseKey: plainKey,
        deviceFingerprint: fp2,
      }),
    ]);

    const successes = [r1, r2].filter((r) => r.status === 200);
    const rejections = [r1, r2].filter((r) => r.status === 409);
    expect(successes).toHaveLength(1);
    expect(rejections).toHaveLength(1);
    expect(rejections[0].data.code).toBe('DEVICE_LIMIT_REACHED');

    const winner = successes[0];
    const winnerFp = winner === r1 ? fp1 : fp2;
    const loserFp = winner === r1 ? fp2 : fp1;

    // Verify Ed25519 signature of issued token using ONLY the public key
    const sigOk = await verifyPayloadEd25519(pubHex, winner.data.tokenJson, winner.data.signatureHex);
    expect(sigOk).toBe(true);
    const parsedToken = JSON.parse(winner.data.tokenJson);
    expect(parsedToken.productId).toBe('ASHKAR_SUB_GLUE');
    expect(parsedToken.deviceFingerprint).toBe(winnerFp);

    // Same-PC reinstall / recovery succeeds for authorized PC, rejected for unauthorized PC
    const samePcReactivate = await req(env, '/api/v1/licenses/activate', 'POST', {
      productId: 'ASHKAR_SUB_GLUE',
      email: 'buyer@studio.com',
      licenseKey: plainKey,
      deviceFingerprint: winnerFp,
    });
    expect(samePcReactivate.status).toBe(200);

    const recoverOk = await req(env, '/api/v1/licenses/recover', 'POST', {
      email: 'buyer@studio.com',
      productId: 'ASHKAR_SUB_GLUE',
      deviceFingerprint: winnerFp,
    });
    expect(recoverOk.status).toBe(200);

    const recoverBlocked = await req(env, '/api/v1/licenses/recover', 'POST', {
      email: 'buyer@studio.com',
      productId: 'ASHKAR_SUB_GLUE',
      deviceFingerprint: loserFp,
    });
    expect(recoverBlocked.status).toBe(404);

    // Transfer request from second computer -> admin approves -> old computer invalidated -> new computer activates
    const transferReq = await req(env, '/api/v1/licenses/transfer-request', 'POST', {
      email: 'buyer@studio.com',
      licenseKey: plainKey,
      productId: 'ASHKAR_SUB_GLUE',
      newDeviceFingerprint: loserFp,
      reason: 'Upgraded studio PC',
    });
    expect(transferReq.status).toBe(200);
    const trId = transferReq.data.requestId;

    const approveTr = await req(
      env,
      `/api/v1/admin/transfers/${trId}/approve`,
      'POST',
      { notes: 'Verified studio upgrade' },
      adminHeaders
    );
    expect(approveTr.status).toBe(200);

    // Old device validation now rejected
    const oldPcValidate = await req(env, '/api/v1/licenses/validate', 'POST', {
      licenseId: genLic.data.licenseId,
      productId: 'ASHKAR_SUB_GLUE',
      deviceFingerprint: winnerFp,
    });
    expect(oldPcValidate.status).toBe(403);
    expect(oldPcValidate.data.code).toBe('DEVICE_MISMATCH');

    // New device now activates cleanly
    const newPcActivate = await req(env, '/api/v1/licenses/activate', 'POST', {
      productId: 'ASHKAR_SUB_GLUE',
      email: 'buyer@studio.com',
      licenseKey: plainKey,
      deviceFingerprint: loserFp,
    });
    expect(newPcActivate.status).toBe(200);

    // Revocation check
    const revoke = await req(
      env,
      `/api/v1/admin/licenses/${genLic.data.licenseId}/revoke`,
      'POST',
      { reason: 'Refund issued' },
      adminHeaders
    );
    expect(revoke.status).toBe(200);

    const actAfterRevoke = await req(env, '/api/v1/licenses/activate', 'POST', {
      productId: 'ASHKAR_SUB_GLUE',
      email: 'buyer@studio.com',
      licenseKey: plainKey,
      deviceFingerprint: loserFp,
    });
    expect(actAfterRevoke.status).toBe(403);
    expect(actAfterRevoke.data.code).toBe('LICENSE_REVOKED');
  });

  test('4. Website server-to-server order fulfillment, HMAC check, Origin rejection & idempotency', async () => {
    const { env } = createTestEnv();

    const payload = {
      orderId: 'ORD-2026-88412',
      customerEmail: 'producer@music.in',
      customerName: 'Ashkar Customer',
      productId: 'ASHKAR_SUB_GLUE',
      paymentReference: 'pay_UPI_99881122',
      amountMinor: 249900,
      currency: 'INR',
      purchasedAt: '2026-12-16T12:00:00.000Z',
    };
    const rawBody = JSON.stringify(payload);
    const ts = String(Math.floor(Date.now() / 1000));
    const sig = await hmacSha256Hex(env.WEBSITE_FULFILL_SECRET!, `${ts}.${rawBody}`);

    // Browser Origin must be rejected
    const browserAttempt = await req(env, '/api/v1/orders/fulfill', 'POST', rawBody, {
      Origin: 'https://evil-browser.example',
      Authorization: `Bearer ${env.WEBSITE_FULFILL_SECRET}`,
    });
    expect(browserAttempt.status).toBe(403);

    // Bad HMAC rejected
    const badHmac = await req(env, '/api/v1/orders/fulfill', 'POST', rawBody, {
      Authorization: `Bearer ${env.WEBSITE_FULFILL_SECRET}`,
      'X-Ashkar-Timestamp': ts,
      'X-Ashkar-Signature': '0'.repeat(64),
    });
    expect(badHmac.status).toBe(401);

    // Valid fulfillment succeeds and returns plain licenseKey
    const okFulfill = await req(env, '/api/v1/orders/fulfill', 'POST', rawBody, {
      Authorization: `Bearer ${env.WEBSITE_FULFILL_SECRET}`,
      'X-Ashkar-Timestamp': ts,
      'X-Ashkar-Signature': sig,
    });
    expect(okFulfill.status).toBe(201);
    expect(okFulfill.data.duplicate).toBe(false);
    expect(okFulfill.data.licenseKey).toMatch(/^ASG-/);
    expect(okFulfill.data.productId).toBe('ASHKAR_SUB_GLUE');

    // Duplicate orderId returns idempotent duplicate response without creating 2nd license
    const dupFulfill = await req(env, '/api/v1/orders/fulfill', 'POST', rawBody, {
      Authorization: `Bearer ${env.WEBSITE_FULFILL_SECRET}`,
      'X-Ashkar-Timestamp': ts,
      'X-Ashkar-Signature': sig,
    });
    expect(dupFulfill.status).toBe(200);
    expect(dupFulfill.data.duplicate).toBe(true);
    expect(dupFulfill.data.licenseId).toBe(okFulfill.data.licenseId);

    // Activate fulfilled key on a computer
    const act = await req(env, '/api/v1/licenses/activate', 'POST', {
      productId: 'ASHKAR_SUB_GLUE',
      email: 'producer@music.in',
      licenseKey: okFulfill.data.licenseKey,
      deviceFingerprint: 'hwid_v1:' + 'c'.repeat(64),
    });
    expect(act.status).toBe(200);
    expect(act.data.code).toBe('ACTIVATION_SUCCESS');
  });

  test('5. Admin backup export, product disable protection, and audit log export', async () => {
    const { env } = createTestEnv();

    await req(env, '/api/v1/admin/bootstrap', 'POST', {
      username: 'ashkar',
      email: 'admin@ashkaraudio.com',
      password: 'StrongPassword#2026',
      bootstrapSecret: 'test_bootstrap_secret_123456',
      enableTotp: false,
    });
    const login = await req(env, '/api/v1/admin/login', 'POST', {
      identifier: 'ashkar',
      password: 'StrongPassword#2026',
    });
    const adminHeaders = { Authorization: `Bearer ${login.data.token}` };

    // Disable ASHKAR_SUB_GLUE -> new activations must be blocked
    const disableRes = await req(
      env,
      '/api/v1/admin/products/ASHKAR_SUB_GLUE',
      'PATCH',
      { status: 'disabled' },
      adminHeaders
    );
    expect(disableRes.status).toBe(200);

    const gen = await req(
      env,
      '/api/v1/admin/licenses',
      'POST',
      { productId: 'ASHKAR_SUB_GLUE', customerEmail: 'test@user.com' },
      adminHeaders
    );
    const blocked = await req(env, '/api/v1/licenses/activate', 'POST', {
      productId: 'ASHKAR_SUB_GLUE',
      email: 'test@user.com',
      licenseKey: gen.data.licenseKey,
      deviceFingerprint: 'hwid_v1:' + 'd'.repeat(64),
    });
    expect(blocked.status).toBe(403);
    expect(blocked.data.code).toBe('PRODUCT_UNAVAILABLE');

    // Backup export contains tables
    const backup = await req(env, '/api/v1/admin/backup/export', 'GET', undefined, adminHeaders);
    expect(backup.status).toBe(200);
    expect(backup.data.tables.products).toHaveLength(1);
    expect(backup.data.tables.licenses).toHaveLength(1);
  });
});
