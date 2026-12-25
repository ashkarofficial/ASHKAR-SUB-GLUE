-- ASHKAR LICENSE CENTER - Seed Product 003 (ASHKAR SUB-GLUE)
-- Safe to run multiple times (INSERT OR IGNORE)

INSERT OR IGNORE INTO products (
  product_number,
  product_id,
  name,
  product_type,
  version,
  status,
  download_url,
  activation_limit,
  license_type,
  requires_hardware_activation,
  entitlements_json,
  release_date,
  created_at,
  updated_at
) VALUES (
  '003',
  'ASHKAR_SUB_GLUE',
  'ASHKAR SUB-GLUE',
  'vst3',
  '1.0.0',
  'active',
  'https://downloads.example.com/ASHKAR-SUB-GLUE-Setup-v1.0.0-x64.exe',
  1,
  'perpetual',
  1,
  '["sub_glue_vst3_full","auto_mode","manual_mode","phase_aligner"]',
  '2026-12-16',
  '2026-12-16T00:00:00.000Z',
  '2026-12-16T00:00:00.000Z'
);

INSERT OR IGNORE INTO product_entitlements (
  product_id,
  entitlement_key,
  target_product_id,
  description,
  created_at
) VALUES (
  'ASHKAR_SUB_GLUE',
  'sub_glue_vst3_full',
  'ASHKAR_SUB_GLUE',
  'Commercial perpetual license entitlement for ASHKAR SUB-GLUE v1.x Windows x64 VST3',
  '2026-12-16T00:00:00.000Z'
);
