#!/bin/bash
# 打包 Lineage.app（通用二进制：arm64 与 x86_64）以及装着它的 .dmg。
# 用法：herramientas/empaquetar_macos.sh [版本]   （默认 0.0.0）
# 产物都放在 dist/。由 .github/workflows/release.yml 调用，也可以手工运行。
#
# - 用 release preset（不带实时控制通道）编译到 build/empaquetado。
# - datos/ 放在 Contents/Resources：在 .app 里 SDL_GetBasePath() 返回的就是这个目录。
# - 临时签名（ad hoc）：没有 Apple Developer 账号时，macOS 会提示无法验证
#   开发者（首次打开要右键 > 打开）。正式签名和公证还没做。
# - 不含游戏资源：玩家首次启动（或在设置里）自己选目录。
# - LIN_ARQS="arm64"（或 "x86_64"）只编译该架构；LIN_SOLO_APP=1 只留 dist/dmg/Lineage.app，
#   不打 .dmg（instalar.sh 用它）。
set -euo pipefail
cd "$(dirname "$0")/.."
VERSION="${1:-0.0.0}"
BUILD=build/empaquetado
DIST=dist

cmake --preset release -B "$BUILD" -DCMAKE_OSX_ARCHITECTURES="${LIN_ARQS:-arm64;x86_64}" -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0
cmake --build "$BUILD" --target lineage
python3 tools/generar_iconos.py --icns "$BUILD/iconos" >/dev/null

rm -rf "$DIST"
mkdir -p "$DIST/dmg"

# app 名称 可执行文件 ID 图标
app() {
    local nombre="$1" ejecutable="$2" id="$3" icono="$4"
    local raiz="$DIST/dmg/$nombre.app/Contents"
    mkdir -p "$raiz/MacOS" "$raiz/Resources"
    cp "$BUILD/$ejecutable" "$raiz/MacOS/"
    cp -R datos "$raiz/Resources/"
    cp "$BUILD/iconos/$icono.icns" "$raiz/Resources/"
    cat > "$raiz/Info.plist" <<PLIST
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
    <key>CFBundleName</key><string>$nombre</string>
    <key>CFBundleDisplayName</key><string>$nombre</string>
    <key>CFBundleExecutable</key><string>$ejecutable</string>
    <key>CFBundleIdentifier</key><string>$id</string>
    <key>CFBundleIconFile</key><string>$icono</string>
    <key>CFBundlePackageType</key><string>APPL</string>
    <key>CFBundleShortVersionString</key><string>$VERSION</string>
    <key>CFBundleVersion</key><string>$VERSION</string>
    <key>LSMinimumSystemVersion</key><string>13.0</string>
    <key>NSHighResolutionCapable</key><true/>
</dict>
</plist>
PLIST
    codesign --force --deep --sign - "$DIST/dmg/$nombre.app"
}

app "Lineage" lineage cl.lineage.cliente lineage
if [[ "${LIN_SOLO_APP:-}" == 1 ]]; then
    echo "$DIST/dmg/Lineage.app"
    exit 0
fi
ln -s /Applications "$DIST/dmg/Applications"

hdiutil create -volname "Lineage $VERSION" -srcfolder "$DIST/dmg" -ov -format UDZO "$DIST/Lineage-$VERSION-macos.dmg" >/dev/null
rm -rf "$DIST/dmg"
echo "$DIST/Lineage-$VERSION-macos.dmg"
