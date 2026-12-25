# ASHKAR LICENSE CENTER — Security Architecture & Free-Tier Capacity Estimates

## 1. Cryptographic & Hardware-Locking Security Architecture
- **Asymmetric Offline Proof (Ed25519):**
  - The Worker backend holds the **private** signing key in encrypted Cloudflare Worker Secrets (`ED25519_PRIVATE_KEY_PKCS8_B64`).
  - The Windows `.vst3` binary embeds **only** the 32-byte **public** key (`ASHKAR_ED25519_PUBKEY_HEX`) and verifies signatures with self-contained RFC 8032 Ed25519 C++20 code (`Ed25519Verify.h`).
  - Even if an attacker extracts every constant from the compiled `.vst3`, they cannot forge valid activation tokens for another computer.
- **License Key Storage:**
  - Plaintext `ASG-XXXX-XXXX-XXXX-XXXX-XXXX-XXXX` keys have 120 bits of CSPRNG entropy (`crypto.getRandomValues`) and are never stored in D1. Only SHA-256 hashes + masked `last4` characters are stored.
- **One-Computer Atomic Binding:**
  - Activation runs an atomic conditional SQL update (`WHERE authorized_device_fingerprint IS NULL OR authorized_device_fingerprint = ?`) so simultaneous activation requests from two computers cannot both claim the single seat.
  - The Windows fingerprint combines SMBIOS System UUID, Baseboard Serial, and Windows `MachineGuid` -> SHA-256 (`hwid_v1:<hash>`), deliberately excluding volatile components (RAM, GPU, IP, MAC, external drives) to survive normal upgrades while preventing cross-PC sharing.
- **Encrypted Local Token Container:**
  - On Windows, the signed JSON token is sealed inside `%APPDATA%\AshkarAudio\AshkarSubGlue\license.dat` using **Windows DPAPI (`CryptProtectData`)** so copying the file to another machine fails decryption AND fails the hardware-fingerprint + Ed25519 signature checks.
- **Honest Offline Limitation Disclosure:**
  - Because perpetual offline licenses do not phone home on every DAW launch, **a license revoked on the server after a machine is already activated offline cannot be remotely deactivated on an air-gapped computer**. It will only be blocked on re-activation, recovery, device transfer, or optional online validation.

---

## 2. Verified Cloudflare Free-Tier Limits (Commercial Use Permitted)
*(Verified against Cloudflare's published Workers Free, D1 Free, and Pages/Assets Free documentation.)*

| Service | Free Tier Limit | Behavior at Limit |
|---|---|---|
| **Cloudflare Workers Free** | **100,000 requests/day**, max **10 ms CPU/request**, 128 MB RAM | Requests return HTTP error until daily reset (**no automatic billing** on Free plan) |
| **Cloudflare D1 Free** | **5,000,000 rows read/day**, **100,000 rows written/day**, **5 GB total storage** (500 MB/DB, max 10 DBs) | Operations fail at quota (**no automatic upgrade** on Free plan) |
| **Workers Static Assets / Pages Free** | **Unlimited static bandwidth & requests**, 500 builds/month | Serves the static Admin Dashboard at zero bandwidth cost |

---

## 3. Exact Operation Cost & Capacity Math (100 / 1,000 / 10,000 Customers)

### Operations Per Event
- **One Website Order Fulfillment (`POST /api/v1/orders/fulfill`):**
  - 1 request, ~6 D1 row reads (idempotency + product + customer lookup), ~4–5 D1 row writes (`customers`, `licenses`, `orders`, `audit_logs`).
- **One First-Time Plugin Activation (`POST /api/v1/licenses/activate`):**
  - 1 request, ~6 D1 row reads (rate limit + license by key hash + product + entitlement + re-read), ~4–5 D1 row writes (`rate_limits`, `licenses`, `activations`, `audit_logs`).
- **Routine DAW Offline Sessions After Activation:**
  - **0 requests, 0 D1 reads, 0 D1 writes** (100% local DPAPI + Ed25519 verification).

### Daily Quota Headroom Scenarios
| Customer Scale | Typical Peak Daily Activity | Worker Requests/Day | D1 Reads/Day | D1 Writes/Day | Estimated D1 Storage | Free-Tier Status |
|---|---|---|---|---|---|---|
| **100 Customers** | ~5 sales + 10 activations/reinstalls + admin checks | ~40 / 100,000 (**0.04%**) | ~300 / 5,000,000 (**0.006%**) | ~120 / 100,000 (**0.12%**) | < 1 MB / 500 MB | **Well within Free Tier** |
| **1,000 Customers** | ~25 sales + 40 activations + transfers + admin checks | ~150 / 100,000 (**0.15%**) | ~1,200 / 5,000,000 (**0.02%**) | ~500 / 100,000 (**0.50%**) | ~3 MB / 500 MB | **Well within Free Tier** |
| **10,000 Customers** | ~150 sales + 250 activations/transfers + dashboard queries | ~800 / 100,000 (**0.80%**) | ~8,000 / 5,000,000 (**0.16%**) | ~2,500 / 100,000 (**2.50%**) | ~25 MB / 500 MB | **Well within Free Tier** (CPU spikes during heavy PBKDF2 admin logins stay minimal as customer endpoints use fast SHA-256 + Ed25519) |

### Keeping Usage Zero-Cost Long Term
1. Do **not** add polling intervals or heartbeat checks on every DAW startup.
2. Periodically click **Prune Logs (>90 days)** in the Admin Dashboard **Backup / Audit** tab to keep `audit_logs` compact.
3. Export monthly JSON backups to your local computer for safety at zero cloud storage cost.
