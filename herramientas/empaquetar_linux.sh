#!/usr/bin/env bash
# 打 Linux 安装包（PLAN_PORTADO.md 第 4 阶段）：
# - Lineage-<版本>-linux-<架构>.AppImage：单个可执行文件，内含 .desktop 和图标（linuxdeploy）；
# - Lineage-<版本>-linux-<架构>.tar.gz：lineage、datos/、LICENSE 和 LEEME.txt（给没有 FUSE 的系统）。
# 用法：herramientas/empaquetar_linux.sh [版本]   （架构取本机：x64 或 arm64）
# 两个包都放在 dist/，最后两行打印它们的路径。由 .github/workflows/release.yml 调用。
#
# - 用 release preset（不带实时控制通道）编译到 build/empaquetado-<架构>。
# - SDL3 静态链接；系统库（X11/Wayland、Vulkan、ALSA/PulseAudio）由 SDL 在运行时
#   打开。二进制要求编译机上的 glibc（CI 里是 Ubuntu 24.04）。
# - datos/ 放在可执行文件旁边：SDL_GetBasePath() 返回的正是这个目录。
# - 不含游戏资源：由玩家自己选目录。
set -euo pipefail
cd "$(dirname "$0")/.."
VERSION="${1:-0.0.0}"
case "$(uname -m)" in
    x86_64) ARQ=x64 MAQ=x86_64 ;;
    aarch64 | arm64) ARQ=arm64 MAQ=aarch64 ;;
    *) echo "该架构没有对应的包：$(uname -m)" >&2; exit 1 ;;
esac

BUILD="build/empaquetado-$ARQ"
cmake --preset release -B "$BUILD" "-DLIN_VERSION=$VERSION" >&2
cmake --build "$BUILD" --target lineage >&2

NOMBRE="Lineage-$VERSION-linux-$ARQ"
RAIZ="dist/$NOMBRE"
rm -rf "$RAIZ"
mkdir -p "$RAIZ"
cp "$BUILD/lineage" "$RAIZ/"
cp -R datos "$RAIZ/datos"
cp LICENSE "$RAIZ/LICENSE.txt"
cp herramientas/linux/LEEME.txt "$RAIZ/"
tar -C dist -czf "dist/$NOMBRE.tar.gz" "$NOMBRE"
rm -rf "$RAIZ"

# AppImage：可执行文件在 usr/bin，datos/ 在它旁边（SDL_GetBasePath() 就是可执行文件所在目录）。
# linuxdeploy 会复制不属于系统基础库的动态库；glibc、Vulkan、X11/Wayland 和音频
# 都用本机自带的。没有 FUSE 时（容器、CI）它先自解压再运行。
# 捷径：linuxdeploy 用 "continuous" 发布版而非固定版本；如果它某次更新弄坏了包，再锁定版本。
LD="build/linuxdeploy-$MAQ.AppImage"
if [[ ! -x "$LD" ]]; then
    curl -fsSL -o "$LD" "https://github.com/linuxdeploy/linuxdeploy/releases/download/continuous/linuxdeploy-$MAQ.AppImage"
    chmod +x "$LD"
fi
APPDIR="$BUILD/AppDir"
rm -rf "$APPDIR"
mkdir -p "$APPDIR/usr/bin"
cp -R datos "$APPDIR/usr/bin/datos"
APPIMAGE="dist/$NOMBRE.AppImage"
rm -f "$APPIMAGE"
APPIMAGE_EXTRACT_AND_RUN=1 ARCH="$MAQ" LINUXDEPLOY_OUTPUT_VERSION="$VERSION" OUTPUT="$APPIMAGE" "$LD" \
    --appdir "$APPDIR" --executable "$BUILD/lineage" \
    --desktop-file herramientas/linux/lineage.desktop --icon-file herramientas/linux/lineage.png \
    --output appimage >&2
[[ -f "$APPIMAGE" ]] || { echo "linuxdeploy 没有产出 $APPIMAGE" >&2; exit 1; }

echo "dist/$NOMBRE.tar.gz"
echo "$APPIMAGE"
