# Building ASHKAR SUB-GLUE (Windows x64 & macOS Universal 2)

## Phase A — Windows x64 VST3 + Setup.exe
Prerequisites: Windows 10/11 (64-bit), Visual Studio 2022 (C++ Desktop workload), CMake 3.22+, Git, Inno Setup 6.
```powershell
cmake -B build -G "Visual Studio 17 2022" -A x64 `
  -DASHKAR_LICENSE_API_URL="https://ashkar-license-center.<your-subdomain>.workers.dev" `
  -DASHKAR_ED25519_PUBKEY_HEX="<64-HEX-CHAR-PUBLIC-KEY>"
cmake --build build --config Release --target AshkarSubGlue_VST3 --parallel
"C:\Program Files (x86)\Inno Setup 6\ISCC.exe" "installer\AshkarSubGlue.iss"
```
Output installer: `installer\output\ASHKAR-SUB-GLUE-Windows-Setup-v1.0.0-x64.exe`

## Phase B — macOS Universal 2 (ARM64 + x86_64) VST3 + AUv2 + PKG
Prerequisites: macOS 12+ with Xcode 14+, CMake 3.22+, Apple Audio Unit `auval`.
```bash
cmake -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET="11.0" \
  -DASHKAR_LICENSE_API_URL="https://ashkar-license-center.<your-subdomain>.workers.dev" \
  -DASHKAR_ED25519_PUBKEY_HEX="<64-HEX-CHAR-PUBLIC-KEY>"
cmake --build build --config Release --target AshkarSubGlue_VST3 AshkarSubGlue_AU --parallel
auval -v aufx Asg3 Ashk
chmod +x installer/macos/build_macos_pkg.sh
./installer/macos/build_macos_pkg.sh build/AshkarSubGlue_artefacts/Release installer/output
```
Output installer: `installer/output/ASHKAR-SUB-GLUE-macOS-Universal-v1.0.0.pkg`

## Phase C — Optional AAX Native (Pro Tools)
Requires official Avid Developer account, signed Avid AAX SDK, and PACE Eden/iLok signing before commercial release:
```bash
cmake -B build -DASHKAR_ENABLE_AAX=ON -DASHKAR_AAX_SDK_PATH="/path/to/Avid_AAX_SDK" ...
```

## Code Signing & Gatekeeper Notice
- Unsigned Windows Setup.exe triggers SmartScreen "Unknown Publisher" until signed with an Authenticode certificate.
- Unsigned macOS PKG/bundles are blocked by Gatekeeper for internet downloads unless signed with Apple Developer ID Application & Developer ID Installer certificates ($99/year Apple Developer Program) and notarized via `xcrun notarytool`.
