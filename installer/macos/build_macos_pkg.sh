#!/usr/bin/env bash
set -euo pipefail
VERSION="${PLUGIN_VERSION:-1.0.0}"
BUILD_DIR="${1:-build/AshkarSubGlue_artefacts/Release}"
OUT_DIR="${2:-installer/output}"
STAGE_DIR="$(mktemp -d)"
trap 'rm -rf "$STAGE_DIR"' EXIT
mkdir -p "$OUT_DIR" "$STAGE_DIR/pkgs" "$STAGE_DIR/resources"
cp "installer/LICENSE.txt" "$STAGE_DIR/resources/LICENSE.txt"
cp "installer/macos/welcome.html" "$STAGE_DIR/resources/welcome.html"
mkdir -p "$STAGE_DIR/vst3_root/Library/Audio/Plug-Ins/VST3" "$STAGE_DIR/au_root/Library/Audio/Plug-Ins/Components"
ditto "$BUILD_DIR/VST3/ASHKAR SUB-GLUE.vst3" "$STAGE_DIR/vst3_root/Library/Audio/Plug-Ins/VST3/ASHKAR SUB-GLUE.vst3"
ditto "$BUILD_DIR/AU/ASHKAR SUB-GLUE.component" "$STAGE_DIR/au_root/Library/Audio/Plug-Ins/Components/ASHKAR SUB-GLUE.component"
pkgbuild --root "$STAGE_DIR/vst3_root" --identifier "com.ashkaraudio.subglue.vst3.pkg" --version "$VERSION" --ownership recommended "$STAGE_DIR/pkgs/AshkarSubGlue-VST3.pkg"
pkgbuild --root "$STAGE_DIR/au_root" --identifier "com.ashkaraudio.subglue.au.pkg" --version "$VERSION" --ownership recommended "$STAGE_DIR/pkgs/AshkarSubGlue-AU.pkg"
python3 -c 'import sys; x=open("installer/macos/distribution.xml").read().replace("__AAX_CHOICE_LINE__","").replace("__AAX_CHOICE_DEF__","").replace("__AAX_PKGREF__",""); open(sys.argv[1],"w").write(x)' "$STAGE_DIR/distribution.xml"
productbuild --distribution "$STAGE_DIR/distribution.xml" --resources "$STAGE_DIR/resources" --package-path "$STAGE_DIR/pkgs" "$OUT_DIR/ASHKAR-SUB-GLUE-macOS-Universal-v1.0.0.pkg"
echo "Built $OUT_DIR/ASHKAR-SUB-GLUE-macOS-Universal-v1.0.0.pkg"
