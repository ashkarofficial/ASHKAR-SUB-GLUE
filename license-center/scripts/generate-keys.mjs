#!/usr/bin/env node
import { generateKeyPairSync, randomBytes } from 'node:crypto';

// Generates:
// 1. Ed25519 signing keypair:
//    - Private key (PKCS#8 DER Base64) -> Cloudflare Worker secret ONLY
//    - Public key (raw 32-byte Hex)    -> CMake ASHKAR_ED25519_PUBKEY_HEX + optional Worker var
// 2. Random 256-bit WEBSITE_FULFILL_SECRET
// 3. Random 256-bit ADMIN_BOOTSTRAP_SECRET

const { publicKey, privateKey } = generateKeyPairSync('ed25519');

const pkcs8Der = privateKey.export({ type: 'pkcs8', format: 'der' });
const spkiDer = publicKey.export({ type: 'spki', format: 'der' });

// Ed25519 SPKI DER is always 12-byte ASN.1 header + 32-byte raw public key
const rawPubKey = spkiDer.subarray(spkiDer.length - 32);

const ed25519PrivatePkcs8B64 = Buffer.from(pkcs8Der).toString('base64');
const ed25519PublicHex = Buffer.from(rawPubKey).toString('hex');
const websiteFulfillSecret = randomBytes(32).toString('hex');
const adminBootstrapSecret = randomBytes(24).toString('hex');

console.log('====================================================================');
console.log('ASHKAR LICENSE CENTER - ZERO-COST CRYPTOGRAPHIC KEY GENERATOR');
console.log('====================================================================\n');

console.log('1) PUBLIC VERIFICATION KEY (Safe to embed in C++ / CMake / GitHub Vars):');
console.log(`ASHKAR_ED25519_PUBKEY_HEX=${ed25519PublicHex}\n`);

console.log('2) PRIVATE SIGNING KEY (KEEP SECRET - Cloudflare Worker Secret ONLY):');
console.log(`ED25519_PRIVATE_KEY_PKCS8_B64=${ed25519PrivatePkcs8B64}\n`);

console.log('3) WEBSITE FULFILLMENT SECRET (KEEP SECRET - Worker + Your Website Backend):');
console.log(`WEBSITE_FULFILL_SECRET=${websiteFulfillSecret}\n`);

console.log('4) ONE-TIME ADMIN BOOTSTRAP SECRET (KEEP SECRET - Delete after creating Admin):');
console.log(`ADMIN_BOOTSTRAP_SECRET=${adminBootstrapSecret}\n`);

console.log('--------------------------------------------------------------------');
console.log('Next Cloudflare Wrangler Secret Commands (run inside license-center/):');
console.log('  npx wrangler secret put ED25519_PRIVATE_KEY_PKCS8_B64');
console.log('  npx wrangler secret put WEBSITE_FULFILL_SECRET');
console.log('  npx wrangler secret put ADMIN_BOOTSTRAP_SECRET');
console.log('--------------------------------------------------------------------');
console.log('NEVER commit private keys or secrets to Git or C++ plugin source code.');
