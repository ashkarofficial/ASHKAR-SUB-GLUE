export interface D1PreparedStatement {
  bind(...values: unknown[]): D1PreparedStatement;
  first<T = Record<string, unknown>>(colName?: string): Promise<T | null>;
  all<T = Record<string, unknown>>(): Promise<{ results: T[]; success: boolean }>;
  run(): Promise<{ success: boolean; meta: { changes: number; last_row_id?: number } }>;
}

export interface D1Database {
  prepare(query: string): D1PreparedStatement;
  batch<T = unknown>(statements: D1PreparedStatement[]): Promise<T[]>;
}

export interface Env {
  DB: D1Database;
  ED25519_PRIVATE_KEY_PKCS8_B64?: string;
  ED25519_PUBLIC_KEY_HEX?: string;
  WEBSITE_FULFILL_SECRET?: string;
  ADMIN_BOOTSTRAP_SECRET?: string;
  ALLOWED_DASHBOARD_ORIGIN?: string;
  ASSETS?: {
    fetch(request: Request): Promise<Response>;
  };
}

export interface ProductRow {
  id: number;
  product_number: string;
  product_id: string;
  name: string;
  product_type: string;
  version: string;
  status: string;
  download_url: string;
  activation_limit: number;
  license_type: string;
  requires_hardware_activation: number;
  entitlements_json: string;
  release_date: string;
  created_at: string;
  updated_at: string;
}

export interface LicenseRow {
  id: string;
  product_id: string;
  customer_id: number;
  customer_email: string;
  license_key_hash: string;
  key_prefix: string;
  key_last4: string;
  license_type: string;
  status: string;
  purchase_date: string;
  order_reference: string;
  max_devices: number;
  activation_status: string;
  authorized_device_fingerprint: string | null;
  activation_date: string | null;
  last_verification_date: string | null;
  revoked_at: string | null;
  revoke_reason: string;
  expires_at: string | null;
  offline_permanent: number;
  created_at: string;
  updated_at: string;
}
