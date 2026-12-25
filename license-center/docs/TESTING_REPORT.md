# ASHKAR SUB-GLUE & ASHKAR LICENSE CENTER — Verification & Testing Report

## 1. Automated & Cryptographic Tests Executed in This Environment (Passed)

1. **D1 SQLite Schema, Seed & Worker Backend End-to-End Suite (`bun test license-center/tests/licensing.test.ts` — 5 tests, 73 assertions passed)**
   - Applied `migrations/0001_init.sql` and `migrations/0002_seed_products.sql` against real SQLite (`bun:sqlite` D1 adapter).
   - Verified Product `003` (`ASHKAR_SUB_GLUE`, `1.0.0`, `perpetual`, `activation_limit = 1`) and `GET /api/v1/health`.
   - Verified first-time admin bootstrap, bootstrap secret validation, duplicate bootstrap blocking (`409`), PBKDF2-SHA256 login, TOTP 2FA verification, unauthenticated `401` blocking, and brute-force IP rate limiting (`429` after 10 attempts).
   - Verified manual sale license generation (`ASG-XXXX-XXXX-XXXX-XXXX-XXXX-XXXX`) and confirmed plaintext keys are never stored in the `licenses` table (SHA-256 hash + `key_last4` only).
   - Verified activation errors: `INVALID_LICENSE_KEY` (`404`), `EMAIL_MISMATCH` (`403`), `PRODUCT_MISMATCH` against a second Product `001` (`403`), `LICENSE_REVOKED` (`403`), and `PRODUCT_UNAVAILABLE` (`403`).
   - Verified atomic single-computer hardware locking with concurrent activation race (`Promise.all` for two computers -> 1 succeeds `200`, 1 fails `409 DEVICE_LIMIT_REACHED`).
   - Verified same-PC reinstall recovery (`/api/v1/licenses/recover`), hardware transfer request + admin approval invalidating the old PC (`403 DEVICE_MISMATCH`) and unlocking the new PC (`200`).
   - Verified server-to-server `POST /api/v1/orders/fulfill` Bearer + HMAC signature verification, browser `Origin` rejection (`403`), and duplicate `orderId` idempotency (`200 duplicate: true`).
   - Verified full JSON backup export (`GET /api/v1/admin/backup/export`).

2. **Cross-Language Ed25519 Signature Verification (`g++ -std=c++20 -Wall -Wextra -O2` — Passed, 0 warnings)**
   - Extracted `Source/License/Ed25519Verify.h` directly from `src/juce/licensingCppFiles.ts`.
   - Signed a canonical `tokenJson` payload with Worker `signPayloadEd25519` (WebCrypto Ed25519 PKCS#8).
   - Confirmed C++20 `ashkar::crypto::verifyEd25519Hex` returns `true` for the valid signature and `false` when either the payload or signature is altered.

3. **Key Generator & Admin Dashboard Syntax (`node` — Passed)**
   - Ran `node license-center/scripts/generate-keys.mjs`: confirmed clean Ed25519 keypair + secret generation.
   - Ran `node --check license-center/dashboard/app.js`: confirmed valid browser JavaScript syntax with zero errors.

4. **Web App TypeScript Check & Production Vite Build (`tsc --noEmit` + `vite build`)**
   - Verified full TypeScript integrity across React web studio, JUCE ZIP generator, and Worker TypeScript backend.

---

## 2. Items Not Executed Here (Require Windows / GitHub Actions / Your Cloudflare Account)

Because this preview sandbox runs on Linux without MSVC, the JUCE SDK repository checkout, Windows SDK (`wincrypt`/`winhttp`/SMBIOS), Inno Setup (`ISCC.exe`), Windows DAWs, or your Cloudflare credentials, the following steps were **not** executed here and must be run following `docs/DEPLOYMENT_AND_KEYGEN_GUIDE.md`:

- Compiling the Windows x64 `ASHKAR SUB-GLUE.vst3` binary via CMake + Visual Studio 2022 or `.github/workflows/build-windows-vst3.yml`.
- Compiling `ASHKAR-SUB-GLUE-Setup-v1.0.0-x64.exe` via Inno Setup 6 (`installer/AshkarSubGlue.iss`).
- Installing and testing on a physical Windows 10/11 PC inside FL Studio, Ableton Live, Reaper, etc. (Windows DPAPI `CryptProtectData`, SMBIOS `GetSystemFirmwareTable`, `WinHttp` live HTTPS calls, offline reboot persistence, and DAW sidechain routing).
- Running `npx wrangler d1 create`, `npx wrangler secret put`, and `npx wrangler deploy` against your live Cloudflare account.
