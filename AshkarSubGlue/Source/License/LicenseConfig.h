#pragma once

// ASHKAR SUB-GLUE Product 003 Identity Constants
// Unique identifiers — never reuse Product 001 or 002 IDs.
#ifndef ASHKAR_PRODUCT_ID
  #define ASHKAR_PRODUCT_ID "ASHKAR_SUB_GLUE"
#endif

#ifndef ASHKAR_PRODUCT_NUMBER
  #define ASHKAR_PRODUCT_NUMBER "003"
#endif

#ifndef ASHKAR_PRODUCT_NAME
  #define ASHKAR_PRODUCT_NAME "ASHKAR SUB-GLUE"
#endif

#ifndef ASHKAR_PRODUCT_VERSION
  #define ASHKAR_PRODUCT_VERSION "1.0.0"
#endif

// Replace via CMake -DASHKAR_LICENSE_API_URL="https://ashkar-license-center.<your-subdomain>.workers.dev"
#ifndef ASHKAR_LICENSE_API_URL
  #define ASHKAR_LICENSE_API_URL "https://ashkar-license-center.YOUR_SUBDOMAIN.workers.dev"
#endif

// Replace via CMake -DASHKAR_ED25519_PUBKEY_HEX="<64-hex-chars>"
// ONLY the 32-byte PUBLIC verification key belongs in the VST3 binary.
// NEVER place the Ed25519 private signing key in C++ source code.
#ifndef ASHKAR_ED25519_PUBKEY_HEX
  #define ASHKAR_ED25519_PUBKEY_HEX "0000000000000000000000000000000000000000000000000000000000000000"
#endif

#ifndef ASHKAR_PURCHASE_URL
  #define ASHKAR_PURCHASE_URL "https://ashkaraudio.com/products/ashkar-sub-glue"
#endif

#ifndef ASHKAR_SUPPORT_URL
  #define ASHKAR_SUPPORT_URL "https://ashkaraudio.com/support"
#endif
