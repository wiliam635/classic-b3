#!/bin/bash
# Assina ad hoc e gera o instalador .pkg (app, VST3 e AU) e um .zip do aplicativo.
set -euo pipefail
VERSION="$1"
BUILD="${2:-build}"
OUT="$BUILD/ClassicB3_artefacts/Release"
ROOT="$BUILD/pkgroot"
rm -rf "$ROOT" && mkdir -p "$ROOT/Applications" "$ROOT/Library/Audio/Plug-Ins/VST3" "$ROOT/Library/Audio/Plug-Ins/Components" dist
ditto "$OUT/Standalone/Classic B3.app" "$ROOT/Applications/Classic B3.app"
ditto "$OUT/VST3/Classic B3.vst3" "$ROOT/Library/Audio/Plug-Ins/VST3/Classic B3.vst3"
ditto "$OUT/AU/Classic B3.component" "$ROOT/Library/Audio/Plug-Ins/Components/Classic B3.component"
for item in "$ROOT/Applications/Classic B3.app" "$ROOT/Library/Audio/Plug-Ins/VST3/Classic B3.vst3" "$ROOT/Library/Audio/Plug-Ins/Components/Classic B3.component"; do
    codesign --force --deep --sign - "$item"
    codesign --verify --deep --strict "$item"
    archs=" $(lipo -archs "$item/Contents/MacOS/Classic B3") "
    [[ "$archs" == *" arm64 "* && "$archs" == *" x86_64 "* ]] || { echo "Não é universal: $item"; exit 1; }
done
# Sem relocação: o aplicativo vai sempre para /Applications.
pkgbuild --analyze --root "$ROOT" "$BUILD/components.plist"
i=0
while /usr/libexec/PlistBuddy -c "Set :$i:BundleIsRelocatable false" "$BUILD/components.plist" 2>/dev/null; do i=$((i+1)); done
pkgbuild --root "$ROOT" --component-plist "$BUILD/components.plist" --identifier com.classickeys.classicb3.pkg \
    --version "$VERSION" --install-location / "dist/Classic-B3-$VERSION-macOS-Instalador.pkg"
ditto -c -k --sequesterRsrc --keepParent "$ROOT/Applications/Classic B3.app" "dist/Classic-B3-$VERSION-macOS-App.zip"
