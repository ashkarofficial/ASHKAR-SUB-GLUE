// Pure WebCrypto (Cloudflare Workers & Node 20+ compatible) cryptographic helpers
// - CSPRNG License Key generation (120+ bits entropy)
// - SHA-256 & HMAC-SHA256
// - PBKDF2-SHA256 password hashing (100,000 iterations)
// - RFC 6238 TOTP (HMAC-SHA1)
// - Ed25519 signing & verification

const KEY_ALPHABET = '23456789ABCDEFGHJKLMNPQRSTUVWXYZ'; // 32 chars (5 bits/char), no 0/O/1/I
const BASE32_ALPHABET = 'ABCDEFGHIJKLMNOPQRSTUVWXYZ234567';

export function bytesToHex(bytes: Uint8Array): string {
  return Array.from(bytes, (b) => b.toString(16).padStart(2, '0')).join('');
}

export function hexToBytes(hex: string): Uint8Array {
  const clean = hex.trim().toLowerCase();
  if (clean.length % 2 !== 0 || !/^[0-9a-f]*$/.test(clean)) {
    throw new Error('Invalid hex string');
  }
  const out = new Uint8Array(clean.length / 2);
  for (let i = 0; i < out.length; i++) {
    out[i] = parseInt(clean.slice(i * 2, i * 2 + 2), 16);
  }
  return out;
}

export function base64ToBytes(b64: string): Uint8Array {
  const bin = atob(b64.trim());
  const out = new Uint8Array(bin.length);
  for (let i = 0; i < bin.length; i++) out[i] = bin.charCodeAt(i);
  return out;
}

export function bytesToBase64(bytes: Uint8Array): string {
  let bin = '';
  for (let i = 0; i < bytes.length; i++) bin += String.fromCharCode(bytes[i]);
  return btoa(bin);
}

export function timingSafeEqual(a: Uint8Array, b: Uint8Array): boolean {
  if (a.length !== b.length) return false;
  let diff = 0;
  for (let i = 0; i < a.length; i++) {
    diff |= a[i] ^ b[i];
  }
  return diff === 0;
}

export function timingSafeEqualStr(a: string, b: string): boolean {
  const enc = new TextEncoder();
  return timingSafeEqual(enc.encode(a), enc.encode(b));
}

export async function sha256Hex(input: string | Uint8Array): Promise<string> {
  const data = typeof input === 'string' ? new TextEncoder().encode(input) : input;
  const buf = await crypto.subtle.digest('SHA-256', data as BufferSource);
  return bytesToHex(new Uint8Array(buf));
}

export async function hmacSha256Hex(secret: string, message: string): Promise<string> {
  const enc = new TextEncoder();
  const key = await crypto.subtle.importKey(
    'raw',
    enc.encode(secret),
    { name: 'HMAC', hash: 'SHA-256' },
    false,
    ['sign']
  );
  const sig = await crypto.subtle.sign('HMAC', key, enc.encode(message));
  return bytesToHex(new Uint8Array(sig));
}

export function normalizeEmail(email: string): string {
  return email.trim().toLowerCase();
}

export function normalizeLicenseKey(rawKey: string): string {
  return rawKey.trim().toUpperCase().replace(/\s+/g, '');
}

export function generateLicenseKey(prefix = 'ASG'): string {
  const cleanPrefix = prefix.replace(/[^A-Z0-9]/gi, '').toUpperCase().slice(0, 6) || 'ASG';
  const rand = new Uint8Array(24);
  crypto.getRandomValues(rand);
  const groups: string[] = [];
  for (let g = 0; g < 6; g++) {
    let chunk = '';
    for (let c = 0; c < 4; c++) {
      chunk += KEY_ALPHABET[rand[g * 4 + c] & 31];
    }
    groups.push(chunk);
  }
  return `${cleanPrefix}-${groups.join('-')}`;
}

export function generateRandomTokenHex(byteCount = 32): string {
  const bytes = new Uint8Array(byteCount);
  crypto.getRandomValues(bytes);
  return bytesToHex(bytes);
}

export function generateUuid(): string {
  return crypto.randomUUID();
}

export async function hashPasswordPBKDF2(
  password: string,
  saltHex?: string
): Promise<{ hashHex: string; saltHex: string }> {
  const actualSaltHex = saltHex || generateRandomTokenHex(16);
  const keyMaterial = await crypto.subtle.importKey(
    'raw',
    new TextEncoder().encode(password),
    'PBKDF2',
    false,
    ['deriveBits']
  );
  const derived = await crypto.subtle.deriveBits(
    {
      name: 'PBKDF2',
      salt: hexToBytes(actualSaltHex) as BufferSource,
      iterations: 100000,
      hash: 'SHA-256',
    },
    keyMaterial,
    256
  );
  return { hashHex: bytesToHex(new Uint8Array(derived)), saltHex: actualSaltHex };
}

export async function verifyPasswordPBKDF2(
  password: string,
  expectedHashHex: string,
  saltHex: string
): Promise<boolean> {
  const { hashHex } = await hashPasswordPBKDF2(password, saltHex);
  return timingSafeEqualStr(hashHex, expectedHashHex);
}

// RFC 6238 TOTP (Base32 secret, 6 digits, 30s period)
export function generateTotpSecret(): string {
  const bytes = new Uint8Array(20);
  crypto.getRandomValues(bytes);
  let bits = 0;
  let value = 0;
  let out = '';
  for (const byte of bytes) {
    value = (value << 8) | byte;
    bits += 8;
    while (bits >= 5) {
      out += BASE32_ALPHABET[(value >>> (bits - 5)) & 31];
      bits -= 5;
    }
  }
  if (bits > 0) {
    out += BASE32_ALPHABET[(value << (5 - bits)) & 31];
  }
  return out;
}

function decodeBase32(secret: string): Uint8Array {
  const clean = secret.toUpperCase().replace(/=+$/g, '').replace(/[^A-Z2-7]/g, '');
  let bits = 0;
  let value = 0;
  const bytes: number[] = [];
  for (const ch of clean) {
    const idx = BASE32_ALPHABET.indexOf(ch);
    if (idx < 0) continue;
    value = (value << 5) | idx;
    bits += 5;
    if (bits >= 8) {
      bytes.push((value >>> (bits - 8)) & 0xff);
      bits -= 8;
    }
  }
  return new Uint8Array(bytes);
}

export async function generateTotpCode(secret: string, counterOffset = 0, nowMs = Date.now()): Promise<string> {
  const keyBytes = decodeBase32(secret);
  const counter = Math.floor(nowMs / 1000 / 30) + counterOffset;
  const msg = new Uint8Array(8);
  let tmp = counter;
  for (let i = 7; i >= 0; i--) {
    msg[i] = tmp & 0xff;
    tmp = Math.floor(tmp / 256);
  }
  const key = await crypto.subtle.importKey(
    'raw',
    keyBytes as BufferSource,
    { name: 'HMAC', hash: 'SHA-1' },
    false,
    ['sign']
  );
  const hmac = new Uint8Array(await crypto.subtle.sign('HMAC', key, msg));
  const offset = hmac[hmac.length - 1] & 0x0f;
  const binCode =
    ((hmac[offset] & 0x7f) << 24) |
    ((hmac[offset + 1] & 0xff) << 16) |
    ((hmac[offset + 2] & 0xff) << 8) |
    (hmac[offset + 3] & 0xff);
  return String(binCode % 1_000_000).padStart(6, '0');
}

export async function verifyTotpCode(secret: string, code: string, nowMs = Date.now()): Promise<boolean> {
  const clean = code.trim();
  if (!/^\d{6}$/.test(clean)) return false;
  for (const offset of [-1, 0, 1]) {
    const expected = await generateTotpCode(secret, offset, nowMs);
    if (timingSafeEqualStr(expected, clean)) return true;
  }
  return false;
}

// Ed25519 signing using PKCS#8 DER private key (Base64)
export async function importEd25519PrivateKey(pkcs8B64: string): Promise<CryptoKey> {
  const der = base64ToBytes(pkcs8B64);
  return crypto.subtle.importKey('pkcs8', der as BufferSource, { name: 'Ed25519' }, false, ['sign']);
}

// Ed25519 verification using raw 32-byte public key (hex) wrapped in SPKI DER header
const ED25519_SPKI_PREFIX = hexToBytes('302a300506032b6570032100');

export async function importEd25519PublicKeyHex(pubHex: string): Promise<CryptoKey> {
  const raw = hexToBytes(pubHex);
  if (raw.length !== 32) {
    throw new Error('Ed25519 public key must be 32 bytes (64 hex chars)');
  }
  const spki = new Uint8Array(ED25519_SPKI_PREFIX.length + 32);
  spki.set(ED25519_SPKI_PREFIX, 0);
  spki.set(raw, ED25519_SPKI_PREFIX.length);
  return crypto.subtle.importKey('spki', spki as BufferSource, { name: 'Ed25519' }, false, ['verify']);
}

export async function signPayloadEd25519(pkcs8B64: string, canonicalPayload: string): Promise<string> {
  const key = await importEd25519PrivateKey(pkcs8B64);
  const sig = await crypto.subtle.sign(
    'Ed25519',
    key,
    new TextEncoder().encode(canonicalPayload) as BufferSource
  );
  return bytesToHex(new Uint8Array(sig));
}

export async function verifyPayloadEd25519(
  pubHex: string,
  canonicalPayload: string,
  signatureHex: string
): Promise<boolean> {
  const key = await importEd25519PublicKeyHex(pubHex);
  return crypto.subtle.verify(
    'Ed25519',
    key,
    hexToBytes(signatureHex) as BufferSource,
    new TextEncoder().encode(canonicalPayload) as BufferSource
  );
}
