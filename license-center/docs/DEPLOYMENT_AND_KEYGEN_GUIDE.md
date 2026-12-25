# ASHKAR SUB-GLUE — Complete Zero-Cost Deployment, Key Generation & Release Guide

This guide walks you step-by-step from zero to a live commercial licensing server, admin dashboard, Windows VST3 binary, and commercial Windows installer at **$0/month recurring infrastructure cost**.

---

## 1. Create a Free Cloudflare Account
1. Sign up at Cloudflare (free plan — no paid Workers Paid plan or VPS required).
2. Confirm you stay on the **Workers Free** and **D1 Free** tiers.
3. Do not enable paid Workers usage or auto-upgrade billing.

---

## 2. Create the Cloudflare D1 Database & Apply Schema
Open a terminal inside `license-center/`:

```bash
npm install -g wrangler   # or use npx wrangler
npx wrangler login
npx wrangler d1 create ashkar-license-center
```

Copy `wrangler.toml.example` to `wrangler.toml` and paste the printed `database_id` into `wrangler.toml`.

Run the initial schema and Product `003` (`ASHKAR_SUB_GLUE`) seed migrations:

```bash
npx wrangler d1 migrations apply ashkar-license-center --remote
```

Verify Product `003` was seeded:

```bash
npx wrangler d1 execute ashkar-license-center --remote --command "SELECT product_number, product_id, name, version, status FROM products;"
```

---

## 3. Generate Cryptographic Keys & Secrets (Zero Cost)
Inside `license-center/`, run:

```bash
node scripts/generate-keys.mjs
```

This prints:
- `ASHKAR_ED25519_PUBKEY_HEX` (64 hex chars — **PUBLIC**, safe to put in CMake / GitHub Variables)
- `ED25519_PRIVATE_KEY_PKCS8_B64` (**PRIVATE** — Worker secret only)
- `WEBSITE_FULFILL_SECRET` (**SECRET** — Worker + your website backend only)
- `ADMIN_BOOTSTRAP_SECRET` (**SECRET** — one-time secret for creating the first Admin account)

Upload the **private** secrets to Cloudflare (never put them in `wrangler.toml`, C++ code, or Git):

```bash
npx wrangler secret put ED25519_PRIVATE_KEY_PKCS8_B64
npx wrangler secret put WEBSITE_FULFILL_SECRET
npx wrangler secret put ADMIN_BOOTSTRAP_SECRET
```

*(Optional)* Store your public hex key as a non-secret var in `wrangler.toml` or `.dev.vars` for reference.

---

## 4. Deploy Worker Backend + Static Admin Dashboard (Free Tier)
`wrangler.toml` already configures `[assets] directory = "./dashboard"`, so a single Worker Free deployment serves **both** the `/api/v1/*` licensing API **and** the static Administrator Dashboard from the same origin (zero separate hosting bill).

Deploy from `license-center/`:

```bash
npx wrangler deploy
```

Note your deployed URL, e.g.:
`https://ashkar-license-center.<your-subdomain>.workers.dev`

Verify health in your browser or terminal:
`https://ashkar-license-center.<your-subdomain>.workers.dev/api/v1/health`

---

## 5. Create Your First Administrator Account & Enable 2FA
1. Open `https://ashkar-license-center.<your-subdomain>.workers.dev/` in your browser.
2. The first-time **Bootstrap Administrator Account** form appears automatically.
3. Enter your username, email, strong password (10+ characters), your `ADMIN_BOOTSTRAP_SECRET`, and check **Enable TOTP 2FA**.
4. Save the printed TOTP Base32 secret / `otpauth://` URI into any free authenticator app (e.g. Aegis, Ente Auth, Google Authenticator).
5. **Security Best Practice:** Once bootstrapped, you may run `npx wrangler secret delete ADMIN_BOOTSTRAP_SECRET`.
6. Sign in on the Admin Dashboard and check the **Products** tab to confirm `003 — ASHKAR_SUB_GLUE` is `active`.

---

## 6. Build the Commercial Windows x64 VST3 & Installer (Free GitHub Actions)
You can build on a Windows 11 PC directly OR use the included free **GitHub Actions** workflow (`.github/workflows/build-windows-vst3.yml`):

1. Push `CMakeLists.txt`, `Source/`, `installer/`, `BUILD_WINDOWS_VST3.md`, and `.github/workflows/build-windows-vst3.yml` to your GitHub repository (`ASHKAR-SUB-GLUE`).
2. In GitHub Repository **Settings -> Secrets and variables -> Actions -> Variables**, add:
   - `ASHKAR_LICENSE_API_URL` = `https://ashkar-license-center.<your-subdomain>.workers.dev`
   - `ASHKAR_ED25519_PUBKEY_HEX` = `<your 64-hex public key>`
   - `ASHKAR_PURCHASE_URL` = your product purchase page URL
   - `ASHKAR_SUPPORT_URL` = your support page URL
   *(Never upload `ED25519_PRIVATE_KEY_PKCS8_B64` or `WEBSITE_FULFILL_SECRET` to the plugin repository.)*
3. Open the **Actions** tab -> **Build Windows x64 VST3 & Setup.exe** -> **Run workflow**.
4. Download the workflow artifact `ASHKAR-SUB-GLUE-Setup-v1.0.0-x64` containing `ASHKAR-SUB-GLUE-Setup-v1.0.0-x64.exe`.

### Note on Windows SmartScreen & Optional Future Code Signing
- Generating an installer without a paid Authenticode certificate is 100% free and legal, but Windows SmartScreen may show an "Unknown Publisher" prompt to early buyers until reputation builds or you later sign the installer.
- Never attempt to disable or bypass Windows SmartScreen. When revenue justifies a paid EV/OV Authenticode certificate in the future, configure `SignTool` in `installer/AshkarSubGlue.iss` using `/DSignToolName=...`.

---

## 7. Generate a Test License & Verify Activation on Windows
1. In the Admin Dashboard -> **Licenses / Manual Sales**, enter your test customer email and click **Generate Key**.
2. Copy the `ASG-XXXX-XXXX-XXXX-XXXX-XXXX-XXXX` key (shown once cleanly in the modal).
3. Install `ASHKAR-SUB-GLUE-Setup-v1.0.0-x64.exe` on Windows 10/11 and open a DAW (FL Studio / Ableton Live / Reaper).
4. Before activation, verify audio passes through safely and the plugin shows the **Activation Screen**.
5. Enter your email + test key -> click **ACTIVATE LICENSE** -> confirm the full plugin unlocks.
6. Disconnect from the internet and reopen the DAW -> confirm ASHKAR SUB-GLUE remains unlocked offline.
7. Attempt the **same** email + key on a second Windows computer -> confirm `Device Limit Reached (1 authorized computer)` blocks the second PC while keeping the first PC working.
8. Approve the device reset/transfer in Admin Dashboard -> confirm the second PC can now activate.

---

## 8. Connect Your Future Website Checkout (Card / UPI)
When your separate e-commerce site finishes verifying a Card or UPI payment webhook:
1. Call `POST https://ashkar-license-center.<your-subdomain>.workers.dev/api/v1/orders/fulfill` from your **website backend server** (reference implementation in `docs/SAMPLE_WEBSITE_BACKEND.mjs`).
2. Pass `Authorization: Bearer <WEBSITE_FULFILL_SECRET>` plus `X-Ashkar-Timestamp` and `X-Ashkar-Signature` (HMAC-SHA256 over `${timestamp}.${rawBody}`).
3. Show the returned `licenseKey`, `downloadUrl`, and `activationInstructions` directly on the customer's post-payment order/downloads page (zero paid email service required).

---

## 9. Adding Future Products (004, 005, Digital Packs)
1. In Admin Dashboard -> **Products**, click **Add Product** (e.g. `004`, `ASHKAR_TAPE_BASS`, `requires_hardware_activation = true` for plugins or `false` for sample/preset packs).
2. No database migration or Worker redeployment is needed.

---

## 10. Backups & Free-Tier Monitoring
- Open Admin Dashboard -> **Backup / Audit** -> click **Download JSON Backup** weekly to save a local snapshot of all products, customers, licenses, orders, and transfers.
- Check **Overview -> Cloudflare Free Tier Limits** and your Cloudflare Dashboard analytics periodically to monitor daily D1 reads/writes and Worker requests.
