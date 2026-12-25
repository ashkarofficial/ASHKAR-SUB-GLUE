-- ASHKAR LICENSE CENTER - Initial Cloudflare D1 (SQLite) Schema
-- Optimized for Free-Tier (minimal indexed reads, atomic device binding, compact audit logs)

PRAGMA foreign_keys = ON;

CREATE TABLE IF NOT EXISTS products (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  product_number TEXT NOT NULL UNIQUE,               -- e.g. '003'
  product_id TEXT NOT NULL UNIQUE,                   -- e.g. 'ASHKAR_SUB_GLUE'
  name TEXT NOT NULL,                                -- e.g. 'ASHKAR SUB-GLUE'
  product_type TEXT NOT NULL DEFAULT 'vst3',         -- 'vst3' | 'audio_software' | 'bundle' | 'preset_pack' | 'sample_pack' | 'digital_product'
  version TEXT NOT NULL DEFAULT '1.0.0',
  status TEXT NOT NULL DEFAULT 'active',             -- 'active' | 'disabled' | 'archived'
  download_url TEXT NOT NULL DEFAULT '',
  activation_limit INTEGER NOT NULL DEFAULT 1,
  license_type TEXT NOT NULL DEFAULT 'perpetual',    -- 'perpetual' | 'subscription' | 'timed'
  requires_hardware_activation INTEGER NOT NULL DEFAULT 1, -- 1 = yes, 0 = digital download only
  entitlements_json TEXT NOT NULL DEFAULT '[]',
  release_date TEXT NOT NULL,
  created_at TEXT NOT NULL,
  updated_at TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS customers (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  email TEXT NOT NULL,
  email_normalized TEXT NOT NULL UNIQUE,
  name TEXT NOT NULL DEFAULT '',
  notes TEXT NOT NULL DEFAULT '',
  created_at TEXT NOT NULL,
  updated_at TEXT NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_customers_email_norm ON customers(email_normalized);

CREATE TABLE IF NOT EXISTS licenses (
  id TEXT PRIMARY KEY,                               -- UUIDv4
  product_id TEXT NOT NULL,                          -- FK -> products.product_id
  customer_id INTEGER NOT NULL,                      -- FK -> customers.id
  customer_email TEXT NOT NULL,                      -- normalized lowercase email
  license_key_hash TEXT NOT NULL UNIQUE,             -- SHA-256 hex of canonical uppercase key
  key_prefix TEXT NOT NULL DEFAULT 'ASG',
  key_last4 TEXT NOT NULL,                           -- last 4 chars for masked display only
  license_type TEXT NOT NULL DEFAULT 'perpetual',    -- 'perpetual' | 'subscription' | 'timed'
  status TEXT NOT NULL DEFAULT 'active',             -- 'active' | 'revoked' | 'expired'
  purchase_date TEXT NOT NULL,
  order_reference TEXT NOT NULL DEFAULT '',
  max_devices INTEGER NOT NULL DEFAULT 1,
  activation_status TEXT NOT NULL DEFAULT 'unused',  -- 'unused' | 'activated'
  authorized_device_fingerprint TEXT,                -- NULL until first atomic activation
  activation_date TEXT,
  last_verification_date TEXT,
  revoked_at TEXT,
  revoke_reason TEXT NOT NULL DEFAULT '',
  expires_at TEXT,                                   -- NULL for perpetual
  offline_permanent INTEGER NOT NULL DEFAULT 1,      -- 1 = permanent offline perpetual token
  created_at TEXT NOT NULL,
  updated_at TEXT NOT NULL,
  FOREIGN KEY (product_id) REFERENCES products(product_id),
  FOREIGN KEY (customer_id) REFERENCES customers(id)
);

CREATE INDEX IF NOT EXISTS idx_licenses_key_hash ON licenses(license_key_hash);
CREATE INDEX IF NOT EXISTS idx_licenses_customer_email ON licenses(customer_email);
CREATE INDEX IF NOT EXISTS idx_licenses_product_status ON licenses(product_id, status);

CREATE TABLE IF NOT EXISTS activations (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  license_id TEXT NOT NULL,
  product_id TEXT NOT NULL,
  device_fingerprint TEXT NOT NULL,
  hwid_version TEXT NOT NULL DEFAULT 'v1',
  plugin_version TEXT NOT NULL DEFAULT '1.0.0',
  os_info TEXT NOT NULL DEFAULT 'Windows x64',
  status TEXT NOT NULL DEFAULT 'active',             -- 'active' | 'deactivated' | 'transferred'
  activated_at TEXT NOT NULL,
  last_seen_at TEXT NOT NULL,
  deactivated_at TEXT,
  FOREIGN KEY (license_id) REFERENCES licenses(id)
);

CREATE UNIQUE INDEX IF NOT EXISTS idx_activations_license_device
  ON activations(license_id, device_fingerprint);

CREATE TABLE IF NOT EXISTS orders (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  external_order_id TEXT NOT NULL UNIQUE,            -- Idempotency key from website checkout
  customer_id INTEGER NOT NULL,
  customer_email TEXT NOT NULL,
  product_id TEXT NOT NULL,
  payment_reference TEXT NOT NULL,
  amount_minor INTEGER NOT NULL DEFAULT 0,           -- e.g. paise/cents
  currency TEXT NOT NULL DEFAULT 'INR',
  source TEXT NOT NULL DEFAULT 'website',            -- 'website' | 'manual'
  status TEXT NOT NULL DEFAULT 'fulfilled',
  license_id TEXT NOT NULL UNIQUE,
  purchased_at TEXT NOT NULL,
  created_at TEXT NOT NULL,
  FOREIGN KEY (customer_id) REFERENCES customers(id),
  FOREIGN KEY (product_id) REFERENCES products(product_id),
  FOREIGN KEY (license_id) REFERENCES licenses(id)
);

CREATE INDEX IF NOT EXISTS idx_orders_customer ON orders(customer_email);

CREATE TABLE IF NOT EXISTS product_entitlements (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  product_id TEXT NOT NULL,                          -- Product granting entitlement (e.g. bundle or plugin)
  entitlement_key TEXT NOT NULL,                     -- e.g. 'sub_glue_vst3_full'
  target_product_id TEXT NOT NULL,                   -- Target unlocked product_id
  description TEXT NOT NULL DEFAULT '',
  created_at TEXT NOT NULL,
  UNIQUE(product_id, target_product_id),
  FOREIGN KEY (product_id) REFERENCES products(product_id),
  FOREIGN KEY (target_product_id) REFERENCES products(product_id)
);

CREATE TABLE IF NOT EXISTS device_transfer_requests (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  license_id TEXT NOT NULL,
  product_id TEXT NOT NULL,
  customer_email TEXT NOT NULL,
  old_device_fingerprint TEXT,
  new_device_fingerprint TEXT NOT NULL,
  reason TEXT NOT NULL DEFAULT '',
  status TEXT NOT NULL DEFAULT 'pending',            -- 'pending' | 'approved' | 'rejected'
  requested_at TEXT NOT NULL,
  reviewed_by TEXT,
  reviewed_at TEXT,
  admin_notes TEXT NOT NULL DEFAULT '',
  FOREIGN KEY (license_id) REFERENCES licenses(id)
);

CREATE INDEX IF NOT EXISTS idx_transfers_status ON device_transfer_requests(status, requested_at);

CREATE TABLE IF NOT EXISTS admin_accounts (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  username TEXT NOT NULL UNIQUE,
  email TEXT NOT NULL UNIQUE,
  password_hash TEXT NOT NULL,
  password_salt TEXT NOT NULL,
  totp_secret TEXT,                                  -- Base32 secret (optional 2FA)
  totp_enabled INTEGER NOT NULL DEFAULT 0,
  role TEXT NOT NULL DEFAULT 'owner',
  created_at TEXT NOT NULL,
  last_login_at TEXT
);

CREATE TABLE IF NOT EXISTS admin_sessions (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  admin_id INTEGER NOT NULL,
  token_hash TEXT NOT NULL UNIQUE,
  expires_at TEXT NOT NULL,
  created_at TEXT NOT NULL,
  ip_hash TEXT NOT NULL DEFAULT '',
  user_agent TEXT NOT NULL DEFAULT '',
  FOREIGN KEY (admin_id) REFERENCES admin_accounts(id)
);

CREATE INDEX IF NOT EXISTS idx_admin_sessions_token ON admin_sessions(token_hash);

CREATE TABLE IF NOT EXISTS audit_logs (
  id INTEGER PRIMARY KEY AUTOINCREMENT,
  actor_type TEXT NOT NULL,                          -- 'admin' | 'customer' | 'website' | 'system'
  actor_id TEXT NOT NULL DEFAULT '',
  action TEXT NOT NULL,                              -- compact event code
  target_type TEXT NOT NULL DEFAULT '',
  target_id TEXT NOT NULL DEFAULT '',
  details_json TEXT NOT NULL DEFAULT '{}',
  ip_hash TEXT NOT NULL DEFAULT '',
  created_at TEXT NOT NULL
);

CREATE INDEX IF NOT EXISTS idx_audit_created ON audit_logs(created_at);

CREATE TABLE IF NOT EXISTS rate_limits (
  bucket_key TEXT PRIMARY KEY,
  window_start INTEGER NOT NULL,
  count INTEGER NOT NULL DEFAULT 1
);
