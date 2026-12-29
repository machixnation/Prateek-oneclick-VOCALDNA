#!/bin/bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"
VERSION="1.6.0"
BUILD_DIR="$REPO_ROOT/build-mac"
STAGE_DIR="$REPO_ROOT/build-pkg-stage"
DIST_DIR="$REPO_ROOT/dist"
SKIP_BUILD=0
UNIVERSAL=1

for arg in "$@"; do
  case "$arg" in
    --skip-build) SKIP_BUILD=1 ;;
    --native-only) UNIVERSAL=0 ;;
    --build-dir=*) BUILD_DIR="${arg#*=}" ;;
  esac
done

echo "============================================================"
echo "  Prateek oneclick VOCALDNA v${VERSION} — macOS PKG & DMG Builder"
echo "  (AU + VST3 + Standalone + Official User Guide)"
echo "============================================================"

if [ "$SKIP_BUILD" -eq 0 ]; then
  if ! xcode-select -p >/dev/null 2>&1; then
    echo "[ERROR] Xcode Command Line Tools required."
    exit 1
  fi
  CMAKE_ARGS=(
    -B "$BUILD_DIR"
    -S "$REPO_ROOT"
    -DCMAKE_BUILD_TYPE=Release
    -DALCHEMY_COPY_PLUGIN_AFTER_BUILD=OFF
    -DALCHEMY_BUILD_TESTS=OFF
  )
  if [ "$UNIVERSAL" -eq 1 ]; then
    CMAKE_ARGS+=(-DALCHEMY_MACOS_UNIVERSAL=ON)
  fi
  cmake "${CMAKE_ARGS[@]}"
  CPU_CORES="$(sysctl -n hw.ncpu 2>/dev/null || echo 4)"
  cmake --build "$BUILD_DIR" --config Release -j"${CPU_CORES}"
fi

ARTEFACTS_DIR="$BUILD_DIR/PrateekVocalAlchemy_artefacts/Release"
AU_SRC="$ARTEFACTS_DIR/AU/Prateek oneclick VOCALDNA.component"
VST3_SRC="$ARTEFACTS_DIR/VST3/Prateek oneclick VOCALDNA.vst3"
APP_SRC="$ARTEFACTS_DIR/Standalone/Prateek oneclick VOCALDNA.app"
GUIDE_SRC="$REPO_ROOT/docs/Prateek_oneclick_VOCALDNA_User_Guide.html"

for required in "$AU_SRC" "$VST3_SRC" "$APP_SRC"; do
  if [ ! -d "$required" ]; then
    echo "[ERROR] Built bundle not found: $required"
    exit 1
  fi
done

if [ ! -f "$GUIDE_SRC" ]; then
  echo "[ERROR] User Guide not found: $GUIDE_SRC"
  exit 1
fi

rm -rf "$STAGE_DIR"
mkdir -p \
  "$STAGE_DIR/au_root/Library/Audio/Plug-Ins/Components" \
  "$STAGE_DIR/vst3_root/Library/Audio/Plug-Ins/VST3" \
  "$STAGE_DIR/app_root/Applications" \
  "$STAGE_DIR/guide_root/Applications/Prateek Audio" \
  "$STAGE_DIR/components" \
  "$STAGE_DIR/resources" \
  "$STAGE_DIR/scripts" \
  "$STAGE_DIR/dmg_root" \
  "$DIST_DIR"

cp -R "$AU_SRC"   "$STAGE_DIR/au_root/Library/Audio/Plug-Ins/Components/"
cp -R "$VST3_SRC" "$STAGE_DIR/vst3_root/Library/Audio/Plug-Ins/VST3/"
cp -R "$APP_SRC"  "$STAGE_DIR/app_root/Applications/"
cp "$GUIDE_SRC"   "$STAGE_DIR/guide_root/Applications/Prateek Audio/Prateek oneclick VOCALDNA User Guide.html"

SIGN_IDENTITY="${DEVELOPER_ID_APP:--}"
for bundle in \
  "$STAGE_DIR/au_root/Library/Audio/Plug-Ins/Components/Prateek oneclick VOCALDNA.component" \
  "$STAGE_DIR/vst3_root/Library/Audio/Plug-Ins/VST3/Prateek oneclick VOCALDNA.vst3" \
  "$STAGE_DIR/app_root/Applications/Prateek oneclick VOCALDNA.app"; do
  xattr -cr "$bundle" 2>/dev/null || true
  if [ "$SIGN_IDENTITY" = "-" ]; then
    codesign --force --deep --sign - "$bundle"
  else
    codesign --force --deep --options runtime --timestamp --sign "$SIGN_IDENTITY" "$bundle"
  fi
done

cp "$SCRIPT_DIR/resources/welcome.html"    "$STAGE_DIR/resources/"
cp "$SCRIPT_DIR/resources/conclusion.html" "$STAGE_DIR/resources/"
cp "$REPO_ROOT/installer/license.txt"      "$STAGE_DIR/resources/license.txt"
cp "$SCRIPT_DIR/scripts/postinstall"       "$STAGE_DIR/scripts/postinstall"
chmod +x "$STAGE_DIR/scripts/postinstall"

make_nonrelocatable_plist() {
  local root_dir="$1"
  local plist_out="$2"
  pkgbuild --analyze --root "$root_dir" "$plist_out"
  /usr/libexec/PlistBuddy -c "Set :0:BundleIsRelocatable false" "$plist_out" 2>/dev/null || true
}

make_nonrelocatable_plist "$STAGE_DIR/au_root"   "$STAGE_DIR/au_comp.plist"
make_nonrelocatable_plist "$STAGE_DIR/vst3_root" "$STAGE_DIR/vst3_comp.plist"
make_nonrelocatable_plist "$STAGE_DIR/app_root"  "$STAGE_DIR/app_comp.plist"

pkgbuild \
  --root "$STAGE_DIR/au_root" \
  --component-plist "$STAGE_DIR/au_comp.plist" \
  --identifier "com.prateekaudio.prateekoneclickvocaldna.au.pkg" \
  --version "$VERSION" \
  --scripts "$STAGE_DIR/scripts" \
  --install-location "/" \
  "$STAGE_DIR/components/Prateek_oneclick_VOCALDNA_AU.pkg"

pkgbuild \
  --root "$STAGE_DIR/vst3_root" \
  --component-plist "$STAGE_DIR/vst3_comp.plist" \
  --identifier "com.prateekaudio.prateekoneclickvocaldna.vst3.pkg" \
  --version "$VERSION" \
  --scripts "$STAGE_DIR/scripts" \
  --install-location "/" \
  "$STAGE_DIR/components/Prateek_oneclick_VOCALDNA_VST3.pkg"

pkgbuild \
  --root "$STAGE_DIR/app_root" \
  --component-plist "$STAGE_DIR/app_comp.plist" \
  --identifier "com.prateekaudio.prateekoneclickvocaldna.standalone.pkg" \
  --version "$VERSION" \
  --install-location "/" \
  "$STAGE_DIR/components/Prateek_oneclick_VOCALDNA_Standalone.pkg"

pkgbuild \
  --root "$STAGE_DIR/guide_root" \
  --identifier "com.prateekaudio.prateekoneclickvocaldna.guide.pkg" \
  --version "$VERSION" \
  --install-location "/" \
  "$STAGE_DIR/components/Prateek_oneclick_VOCALDNA_Guide.pkg"

PKG_OUT="$DIST_DIR/Prateek_oneclick_VOCALDNA_${VERSION}_macOS_Installer.pkg"
rm -f "$PKG_OUT"

PRODUCTBUILD_ARGS=(
  --distribution "$SCRIPT_DIR/distribution.xml"
  --package-path "$STAGE_DIR/components"
  --resources "$STAGE_DIR/resources"
)
if [ -n "${DEVELOPER_ID_INSTALLER:-}" ]; then
  PRODUCTBUILD_ARGS+=(--sign "$DEVELOPER_ID_INSTALLER")
fi
productbuild "${PRODUCTBUILD_ARGS[@]}" "$PKG_OUT"

DMG_OUT="$DIST_DIR/Prateek_oneclick_VOCALDNA_${VERSION}_macOS.dmg"
rm -f "$DMG_OUT"
cp "$PKG_OUT" "$STAGE_DIR/dmg_root/"
cp "$GUIDE_SRC" "$STAGE_DIR/dmg_root/Prateek oneclick VOCALDNA User Guide.html"
cp "$SCRIPT_DIR/Uninstall_Prateek_oneclick_VOCALDNA.command" "$STAGE_DIR/dmg_root/"
chmod +x "$STAGE_DIR/dmg_root/Uninstall_Prateek_oneclick_VOCALDNA.command"

DMG_OK=0
for attempt in 1 2 3; do
  if hdiutil create -volname "Prateek oneclick VOCALDNA ${VERSION}" -srcfolder "$STAGE_DIR/dmg_root" -ov -format UDZO "$DMG_OUT"; then
    DMG_OK=1
    break
  fi
  sleep 4
done
[ "$DMG_OK" -eq 1 ] || exit 1
echo "Created All-in-One macOS Installers: $PKG_OUT and $DMG_OUT"
