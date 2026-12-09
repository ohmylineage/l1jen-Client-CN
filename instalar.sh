#!/bin/sh
# 在 Linux、macOS 或 BSD 上下载、编译并安装 Lineage 客户端（装在用户目录下，不需要 root）。
#
#   curl -fsSL https://raw.githubusercontent.com/javiercorrea/lineage-cliente/latest/instalar.sh | sh
#
# 再次运行即升级到最新版本。可选环境变量：
#   LIN_REF=v0.2.0        要安装的版本（tag 或分支）；默认 `latest`，即最新发布版
#   LIN_SRC=<目录>        源码放在哪里；默认 ~/.local/src/lineage-cliente
#   LIN_PREFIX=<目录>     Linux 和 BSD 上安装到哪里；默认 ~/.local
#   LIN_SI=1              缺依赖时不询问直接安装（用 sudo，BSD 上用 doas）
#
# 安装内容：
#   Linux 与 BSD：<prefix>/share/lineage-cliente/（可执行文件和 datos/）、<prefix>/bin/lineage，
#                 以及 <prefix>/share/applications 和 icons 里的桌面快捷方式与图标。
#   macOS：       ~/Applications/Lineage.app。
# 游戏本体（Sprite.pak、map/ 等）不会下载：它属于用户自己。客户端首次启动时会
# 询问原版游戏的安装目录。
set -eu

REPO="https://github.com/javiercorrea/lineage-cliente.git"
REF="${LIN_REF:-latest}"
SRC="${LIN_SRC:-$HOME/.local/src/lineage-cliente}"
PREFIX="${LIN_PREFIX:-$HOME/.local}"

dice() { printf '\033[1m==> %s\033[0m\n' "$*"; }
falla() { printf 'error: %s\n' "$*" >&2; exit 1; }
tiene() { command -v "$1" >/dev/null 2>&1; }

# ---- 依赖 ------------------------------------------------------------------------------------
SO="$(uname -s)"
PAQUETES="" INSTALAR=""
case "$SO" in
    Linux)
        if tiene apt-get; then
            INSTALAR="apt-get install -y"
            PAQUETES="build-essential cmake ninja-build git pkg-config libx11-dev libxext-dev libxrandr-dev
                libxcursor-dev libxi-dev libxss-dev libxfixes-dev libxtst-dev libwayland-dev libxkbcommon-dev
                libasound2-dev libpulse-dev libvulkan-dev"
        elif tiene dnf; then
            INSTALAR="dnf install -y"
            PAQUETES="gcc-c++ cmake ninja-build git pkgconf libX11-devel libXext-devel libXrandr-devel
                libXcursor-devel libXi-devel libXScrnSaver-devel libXfixes-devel libXtst-devel wayland-devel
                libxkbcommon-devel alsa-lib-devel pulseaudio-libs-devel vulkan-loader-devel"
        elif tiene pacman; then
            INSTALAR="pacman -S --needed --noconfirm"
            PAQUETES="base-devel cmake ninja git libx11 libxext libxrandr libxcursor libxi libxss libxfixes
                libxtst wayland libxkbcommon alsa-lib libpulse vulkan-icd-loader vulkan-headers"
        elif tiene zypper; then
            INSTALAR="zypper install -y"
            PAQUETES="gcc-c++ cmake ninja git pkgconf libX11-devel libXext-devel libXrandr-devel libXcursor-devel
                libXi-devel libXss-devel libXfixes-devel libXtst-devel wayland-devel libxkbcommon-devel
                alsa-devel libpulse-devel vulkan-devel"
        fi ;;
    FreeBSD | DragonFly)
        INSTALAR="pkg install -y"
        PAQUETES="cmake ninja git pkgconf libX11 libXext libXrandr libXcursor libXi libXScrnSaver libXfixes
            libXtst wayland libxkbcommon vulkan-loader vulkan-headers" ;;
    OpenBSD) INSTALAR="pkg_add"; PAQUETES="cmake ninja git" ;;
    NetBSD) INSTALAR="pkgin -y install"; PAQUETES="cmake ninja-build git pkgconf" ;;
    Darwin)
        xcode-select -p >/dev/null 2>&1 || { xcode-select --install || true; falla "请先安装 Xcode 命令行工具（安装器已打开），装完再运行本脚本"; }
        if tiene brew; then INSTALAR="brew install"; PAQUETES="cmake ninja git"; fi ;;
    *) falla "不支持的系统：$SO（仅 Linux、macOS 或 BSD）" ;;
esac

# 缺 cmake、ninja 或 git（或 Linux/BSD 上缺 X11/Wayland 头文件）时，安装系统包。
falta_algo() {
    for p in cmake ninja git; do tiene "$p" || tiene "$p-build" || return 0; done
    [ "$SO" = Darwin ] && return 1
    [ -e /usr/include/X11/Xlib.h ] || [ -e /usr/local/include/X11/Xlib.h ] || [ -e /usr/X11R7/include/X11/Xlib.h ] || return 0
    return 1
}
if falta_algo; then
    [ -n "$INSTALAR" ] || falla "缺少工具（cmake 3.25+、ninja、git、C++23 编译器和 X11/Wayland、ALSA、Vulkan 头文件），请手工安装"
    raiz=""
    if [ "$SO" != Darwin ] && [ "$(id -u)" != 0 ]; then
        if tiene sudo; then raiz=sudo; elif tiene doas; then raiz=doas; else falla "安装需要 sudo 或 doas：$INSTALAR $PAQUETES"; fi
    fi
    dice "缺少依赖，将执行："
    echo "  $raiz $INSTALAR $(echo $PAQUETES)"
    if [ "${LIN_SI:-}" != 1 ]; then
        # 用 `curl | sh` 时标准输入是脚本本身：回答从终端读取。
        [ -r /dev/tty ] || falla "没有可询问的终端：请用 LIN_SI=1 运行，或手工安装这些包"
        printf '是否安装？[y/N] '
        read -r resp </dev/tty
        case "$resp" in s* | S* | y* | Y*) ;; *) falla "已取消" ;; esac
    fi
    [ "$INSTALAR" != "apt-get install -y" ] || $raiz apt-get update -q
    # shellcheck disable=SC2086
    $raiz $INSTALAR $PAQUETES
fi
tiene cmake || falla "找不到 cmake"
tiene ninja || tiene ninja-build || falla "找不到 ninja"

# ---- 源码 -----------------------------------------------------------------------------------------
if [ -d "$SRC/.git" ]; then
    dice "正在更新 $SRC 里的源码（$REF）"
    git -C "$SRC" fetch --depth 1 --force origin "+refs/tags/$REF:refs/tags/$REF" 2>/dev/null ||
        git -C "$SRC" fetch --depth 1 --force origin "$REF"
    git -C "$SRC" checkout --force -q FETCH_HEAD
else
    dice "正在下载源码（$REF）到 $SRC"
    mkdir -p "$(dirname "$SRC")"
    git clone --depth 1 --branch "$REF" "$REPO" "$SRC"
fi
cd "$SRC"
VERSION="$(sed -n 's/^## v\([0-9][0-9.]*\).*/\1/p' CHANGES.md | head -1)"
[ -n "$VERSION" ] || VERSION="0.0.0"

# ---- 编译与安装 ---------------------------------------------------------------------
if [ "$SO" = Darwin ]; then
    dice "正在编译 Lineage $VERSION（macOS）"
    LIN_SOLO_APP=1 LIN_ARQS="$(uname -m)" herramientas/empaquetar_macos.sh "$VERSION" >/dev/null
    mkdir -p "$HOME/Applications"
    rm -rf "$HOME/Applications/Lineage.app"
    cp -R dist/dmg/Lineage.app "$HOME/Applications/"
    rm -rf dist/dmg
    dice "完成：~/Applications/Lineage.app（从 Finder 打开，或运行：open ~/Applications/Lineage.app）"
    exit 0
fi

dice "正在编译 Lineage $VERSION（$SO）"
BUILD=build/instalado
cmake --preset release -B "$BUILD" "-DLIN_VERSION=$VERSION" >/dev/null
cmake --build "$BUILD" --target lineage
rm -rf "$PREFIX/share/lineage-cliente"  # 清掉旧版本的残留
cmake --install "$BUILD" --prefix "$PREFIX" >/dev/null
# 桌面菜单的 PATH 里不一定有 <prefix>/bin：快捷方式里写完整路径。
sed "s|^Exec=.*|Exec=$PREFIX/share/lineage-cliente/lineage|" herramientas/linux/lineage.desktop > "$PREFIX/share/applications/lineage.desktop"

dice "完成：$PREFIX/bin/lineage（应用菜单里也有 Lineage 项）"
case ":$PATH:" in *":$PREFIX/bin:"*) ;; *) echo "提示：$PREFIX/bin 不在 PATH 里；请加入 PATH，或直接运行 $PREFIX/share/lineage-cliente/lineage。" ;; esac
