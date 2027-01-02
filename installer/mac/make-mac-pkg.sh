#!/bin/bash
set -euo pipefail
export COPYFILE_DISABLE=1

ROOT_DIR="$(cd "$(dirname "$0")/../.." && pwd)"
BUILD_DIR="${1:-$ROOT_DIR/build}"
NAME="Don - Key Limiter"
PKG_ID="com.DonKeyAudio.DonKeyLimiter.vst3"
VERSION="$(sed -nE 's/^project\(ApexLimiter VERSION ([0-9.]+).*/\1/p' "$ROOT_DIR/CMakeLists.txt")"
VST3="$BUILD_DIR/ApexLimiter_artefacts/Release/VST3/$NAME.vst3"
OUT_DIR="$ROOT_DIR/dist"
OUT="$OUT_DIR/$NAME $VERSION (Mac).pkg"

[ -d "$VST3" ] || { echo "No existe $VST3"; exit 1; }

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$WORK/root" "$WORK/resources" "$OUT_DIR"

ditto --norsrc --noextattr --noacl "$VST3" "$WORK/root/$NAME.vst3"
codesign --force --deep --sign - "$WORK/root/$NAME.vst3"
xattr -cr "$WORK/root" 2>/dev/null || true

pkgbuild --analyze --root "$WORK/root" "$WORK/component.plist" >/dev/null
/usr/libexec/PlistBuddy -c "Delete :0:BundleIsRelocatable" "$WORK/component.plist" 2>/dev/null || true
/usr/libexec/PlistBuddy -c "Add :0:BundleIsRelocatable bool false" "$WORK/component.plist"
pkgbuild --root "$WORK/root" --component-plist "$WORK/component.plist" \
         --identifier "$PKG_ID" --version "$VERSION" \
         --install-location "/Library/Audio/Plug-Ins/VST3" \
         "$WORK/component.pkg" >/dev/null

cat > "$WORK/resources/Welcome.txt" <<EOF
$NAME $VERSION
by Don-Key Audio (Manuel Camargo)

Se instalará "$NAME.vst3" en /Library/Audio/Plug-Ins/VST3.
EOF

cat > "$WORK/Distribution.xml" <<EOF
<?xml version="1.0" encoding="utf-8"?>
<installer-gui-script minSpecVersion="2">
    <title>$NAME $VERSION</title>
    <welcome file="Welcome.txt"/>
    <options customize="never" require-scripts="false" hostArchitectures="arm64,x86_64"/>
    <domains enable_localSystem="true" enable_currentUserHome="false" enable_anywhere="false"/>
    <choices-outline><line choice="vst3"/></choices-outline>
    <choice id="vst3" visible="false"><pkg-ref id="$PKG_ID"/></choice>
    <pkg-ref id="$PKG_ID" version="$VERSION" onConclusion="none">component.pkg</pkg-ref>
</installer-gui-script>
EOF

rm -f "$OUT"
productbuild --distribution "$WORK/Distribution.xml" --resources "$WORK/resources" \
             --package-path "$WORK" "$OUT"
echo "Listo: $OUT"
