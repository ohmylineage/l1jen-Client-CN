# Lineage 客户端：Linux、macOS、Windows，还原 2009 年原版外观（C++23 + SDL3）

一个从零实现的 Lineage 1 客户端，C++23 + SDL3（SDL_GPU）。它读取原版游戏安装目录里的资源，讲 L1J 协议。
原生运行在 **Linux、macOS 和 Windows**（x64 与 arm64），外观与手感忠实还原 **2009 年美服客户端**（`S3EP1U`）——
该客户端经过逆向分析，以求窗口、布局、字体和配色都对得上。原版客户端界面和 Linux 移植来自
[fxd0h 的 fork](https://github.com/fxd0h/lineage-cliente)，于 v0.2.0 合回。

本仓库不含任何游戏素材：你需要自己拥有一份 Lineage 安装（即包含 `Sprite*.pak`、`Tile.pak`、
`Text.pak`、`map/`、`font/` 的那个目录）。

![原版 2009 UI 配 HD 文字，运行在 l1j-en classic 服务器上](docs/capturas/fork_2026-11-17.png)

## 安装

在 **Linux、macOS 或 BSD** 上，一条命令即可下载最新版本、编译并为当前用户安装
（不需要 root，只会在缺少构建工具时先用 sudo 询问安装）：

```sh
curl -fsSL https://raw.githubusercontent.com/javiercorrea/lineage-cliente/latest/instalar.sh | sh
```

再执行一次即可更新。它会安装 `~/.local/bin/lineage`，在 Linux 和 BSD 上还会装一个桌面快捷方式，
在 macOS 上装 `~/Applications/Lineage.app`。可选项（环境变量）在
[instalar.sh](instalar.sh) 顶部有说明，例如 `LIN_REF=v0.2.1` 指定版本。BSD 未做测试。

### 分步安装

也就是手动版的同样流程：

1. **安装构建工具：** CMake 3.25+、Ninja、Git、支持 C++23 的编译器（GCC 13+ 或 Clang 17+），
   在 Linux 和 BSD 上还需要 SDL3 编译所依赖的 X11/Wayland、ALSA/PulseAudio 与 Vulkan 头文件。

   ```sh
   # Debian、Ubuntu
   sudo apt-get install build-essential cmake ninja-build git pkg-config libx11-dev libxext-dev libxrandr-dev \
     libxcursor-dev libxi-dev libxss-dev libxfixes-dev libxtst-dev libwayland-dev libxkbcommon-dev \
     libasound2-dev libpulse-dev libvulkan-dev
   # Fedora
   sudo dnf install gcc-c++ cmake ninja-build git pkgconf libX11-devel libXext-devel libXrandr-devel \
     libXcursor-devel libXi-devel libXScrnSaver-devel libXfixes-devel libXtst-devel wayland-devel \
     libxkbcommon-devel alsa-lib-devel pulseaudio-libs-devel vulkan-loader-devel
   # Arch
   sudo pacman -S --needed base-devel cmake ninja git libx11 libxext libxrandr libxcursor libxi libxss \
     libxfixes libxtst wayland libxkbcommon alsa-lib libpulse vulkan-icd-loader vulkan-headers
   # FreeBSD
   sudo pkg install cmake ninja git pkgconf libX11 libXext libXrandr libXcursor libXi libXScrnSaver libXfixes \
     libXtst wayland libxkbcommon vulkan-loader vulkan-headers
   # macOS（Xcode 命令行工具 + Homebrew）
   xcode-select --install
   brew install cmake ninja git
   ```

2. **下载源码**，取最新版本（`latest` 始终指向它，也可指定 `v0.2.1` 这类版本号）：

   ```sh
   git clone --depth 1 --branch latest https://github.com/javiercorrea/lineage-cliente.git
   cd lineage-cliente
   ```

3. **编译**（SDL3 等依赖由 CMake 自动下载并按固定版本编译）：

   ```sh
   cmake --preset release
   cmake --build --preset release
   ```

4. **为用户安装**（要给所有用户装就用 `sudo` 加 `--prefix /usr/local`）：

   ```sh
   cmake --install build/release --prefix ~/.local
   ```

   这会装上 `~/.local/bin/lineage`，把客户端和 `datos/` 放到 `~/.local/share/lineage-cliente/`，
   在 Linux 和 BSD 上还会加桌面快捷方式和图标。macOS 上则改用
   `herramientas/empaquetar_macos.sh` 生成 `Lineage.app`（输出到 `dist/`）。

5. **运行** `lineage`（若 `~/.local/bin` 不在 `PATH` 中就用 `~/.local/bin/lineage`）。
   首次启动会要求你选择 Lineage 安装目录。

卸载：删掉 `~/.local/bin/lineage`、`~/.local/share/lineage-cliente/`、
`~/.local/share/applications/lineage.desktop` 和 `~/.local/share/icons/hicolor/256x256/apps/lineage.png` 即可。

### 预编译包

[Releases](https://github.com/javiercorrea/lineage-cliente/releases/latest) 页面对每个版本提供：

- **macOS：** `.dmg`（Apple Silicon 和 Intel）。未公证：首次运行请右键点应用选“打开”。
- **Windows**（x64 与 arm64）：`.zip`。解压到任意位置运行 `lineage.exe`。未签名：首次会被 SmartScreen 拦截，
  点“更多信息”再点“仍要运行”。要求 Windows 10 或 11 且支持 DirectX 12。
- **Linux**（x64 与 arm64）：AppImage（`chmod +x` 后直接运行）或 `.tar.gz`。
  要求 glibc 2.39 以上（Ubuntu 24.04、Debian 13、Fedora 40）并具备 Vulkan 驱动。

游戏本体不随包提供：首次启动时客户端会问你要 Lineage 安装目录。

## 功能

- **平台：** Linux（Vulkan，GLSL 编译出的 SPIR-V 着色器）、macOS（Metal，每个着色器都手写了对应的 MSL 版本）
  和 Windows（Direct3D 12，HLSL 编译为 DXIL；Winsock2、支持 UTF-16 路径的内存映射文件）。
  各平台均为 x64 与 arm64。CI 在每个 PR 上编译并测试全部五种组合。实际跑在 Intel Iris Xe（Mesa）
  和 Apple M5 Pro 上；Windows 在虚拟机里的 Windows 11 arm64 上测过。
- **默认就是原版 2009 客户端 UI**（`ui_simple=0`）：带边框的背包、状态、魔法书、选项、音量、宠物、
  组队/血盟/好友、私人商店窗口，商店列表与提示，三页 F 键栏，HP/MP 悬浮窗，
  原生 GDI 风格字体的 NPC HTML 页面，原版鼠标指针，增益图标，头顶血条，升级特效，游戏时间球，区域类型标签。
  层级、偏移、配色和字体都取自 2009 年二进制。简化的文字界面也仍在（`ui_simple=1`，按 F2 切换）。
- **原版窗口行为：** 窗口只能拖标题栏，最多同时开四个，Esc 全部关闭（或弹出 Esc/重开菜单，死亡时也会弹），
  右键双击关一个；原版默认位置、状态页数值条、各职业的魔法书分页与槽位、交易窗口和是/否条、
  背包双击使用、25 像素拖拽阈值与装备/封印标记、告示牌信息卡、Ctrl+T 聊天字号。
- **原版精灵绘制：** 精灵属性表的混合模式（50% 半透明、叠加、正片叠底、淡出、脉冲）、
  “衣服”覆盖层、大型怪物（巴拉卡斯、安塔瑞斯等）的半步交替行走、地图数据带来的可透视房屋与渐隐屋顶、
  中毒脉冲、精确的隐身规则、变身效果、逐帧音效以及闪电/陨石的光闪。
- **原版 HUD 细节：** 聊天与名字配色、鼠标悬停显示名字、用描边颜色表示怪物等级、气泡对话、鼠标指针、
  带原版提示与结束语的增益图标（来自二进制的 154 槽表）、喊话方向图标、原版写信窗口、Ctrl+P
  截图到 `Capture/`、Alt+1..4 表情、`/rank`、`/propose`、`/divorce`、`/duel`、`/checkpk`、`/loc`、`/telcon`
  以及原版命令别名。
- **画面铺满窗口、底部面板铺满左右两侧**（`vista=amplia`，默认；界面按系统缩放，窗口越大看到越多地图，底部面板带始终从屏幕左沿到右沿），
  也可选固定 640x480（`vista=fija`），并带滤镜：
  整数缩放、xBR、FSR（默认）、CRT、Anime4K（`escalado=`，Shift+F5 切换）。
- **HD 文字**（`texto_hd=1`，默认）：UI 与世界文字在缩放滤镜之后按输出分辨率绘制，
  任意缩放下都清晰且布局一致（见 [docs/fork/hd_text.md](docs/fork/hd_text.md)）。
  另有可选的 4 倍 HD UI 图像包（`hd=<目录>`，不随发布分发）。
- **协议配置档：** `jp363`（L1J-JP 3.63c）、`tw380`（台服 3.80C，服务器 Big5 文本会解码为 UTF-8）
  和 `s3ep1`（美服 2009）。
- **多目录游戏数据：** `juego_extra=` 作为回退目录，用于补齐主安装缺失的精灵、地块、地图、音效、
  HTML 页面和精灵列表；`lista_sprites=` / `list.spz` 支持新版 gfx。
- **玩法与社交：** 血盟徽章（上传、缓存、头顶显示）、联盟（`C_Rank`）、船只到港（`C_Ship`）、战斗音乐、
  变身分页、宠物与召唤、玩家商店、邮件、布告栏、自动增益与自动喝药、粘滞攻击。
- **三个本地测试服务器**，都带可复现的安装脚本（见下）。
- **测试工具：** 实时控制 socket（调试版）、Python 驱动与脚本化实机测试、
  在 Xvfb 上的隐形测试实例（`herramientas/lanzar_prueba.sh`）。

- **核心玩法：** 登录、选人建人、移动、聊天、战斗、背包、法术、NPC 与交易、组队/交易/血盟、房屋、
  城堡与攻城、布告栏与邮件、商店、天气、区域音乐、五种界面语言、游戏内设置窗口和资源浏览器。
  这些功能的状态说明在 [docs/upstream/](docs/upstream/README.md)。

## 开发构建

构建工具与[分步安装](#分步安装)相同（CMake 3.25+、Ninja、C++23 编译器；SDL3 3.4.18、stb、
dr_mp3 和 doctest 由 CMake 拉取并固定版本）。**Windows** 上要在 Visual Studio 开发者命令行
（x64 或 arm64）里用 Ninja 构建（`pip install ninja`）：着色器由 Windows SDK 的 `dxc.exe` 编译。

```sh
cmake --preset debug          # 或 release / debug-asan
cmake --build --preset debug
LINEAGE_DIR="/path/to/game" ctest --preset debug   # 不设 LINEAGE_DIR 则跳过资源相关测试
```

改着色器要同时改三份：GLSL 源（`src/render/shaders/*.frag`、`*.vert`）、对应的 HLSL
（`*.hlsl`）和 MSL（`src/render/gpu.cpp` 或 `shaders_msl_anime4k.h`）；
`herramientas/compilar_shaders.sh`（需要 `glslangValidator`）负责重新生成内嵌的 SPIR-V。
每个着色器及其开销的评审见
[docs/analisis/REVISION_SHADERS.md](docs/analisis/REVISION_SHADERS.md)。

可执行程序：`build/<preset>/lineage`（游戏本体，设置项在游戏内改）、`explorador`（资源浏览器）、
`lin_tests`。打包：`herramientas/empaquetar_macos.sh [VERSION]`（生成 `Lineage.app` 和 `.dmg`，未公证，
右键打开）、`herramientas/empaquetar_windows.ps1`（`.zip`）和 `herramientas/empaquetar_linux.sh`（AppImage 与 `.tar.gz`）。
打 `v*` 标签会触发 `.github/workflows/release.yml`，把全部产物（macOS、Windows 与 Linux x64/arm64）发布出去。

## 配置

客户端不接受命令行参数，一切都来自 `settings.ini`：Linux 和 BSD 在
`~/.local/share/Lineage/LineageCliente/settings.ini`，macOS 在
`~/Library/Application Support/Lineage/LineageCliente/settings.ini`，Windows 在
`%APPDATA%\Lineage\LineageCliente\settings.ini`。所有选项都可在设置窗口里改（登录界面是 Settings，
游戏内是 Options），改完立即生效或提示需要重启；也可以在关闭游戏后手工编辑该文件。
调试版接受 `LIN_CONFIG=/path/own.ini` 以改用其他配置文件。

```ini
juego=/path/to/Lineage-US-2009
juego_extra=/path/to/newer-client-data
servidor=Classic|127.0.0.1|2002|s3ep1|fx
servidor=JP|127.0.0.1|2000|jp363|
servidor=Whale|127.0.0.1|7001|tw380|
servidor_elegido=Classic
ui_simple=0
texto_hd=1
```

| 键 | 含义 |
|---|---|
| `juego` | 主游戏目录 |
| `juego_extra` | 回退游戏目录，可写多行，按顺序依次尝试 |
| `servidor`、`servidor_elegido` | 每个服务器一行：`名称\|主机\|端口\|协议档\|最后账号[\|启动器]`；协议档为 `jp363`、`tw380` 或 `s3ep1`。选中的那行是 `servidor_elegido`。可选的启动器是一条命令（该行剩余内容），用于通过玩家自己的启动器开本地代理再连服的场景：登录时客户端会执行它，并连到 `主机` 上它打印出来的端口（取 `port` 之后的数字，否则取形如 `127.0.0.1:` 之后的数字，再否则取最后一个数字；限时 30 秒）。切换到另一个启动器时以及退出时会用 `stop` 参数再执行上一个；此时 `port` 只用于标识服务器。该命令通过系统 shell 执行，所以只使用你信任的 `settings.ini` |
| `ui_simple` | `0`（默认）：原版 2009 UI；`1`：简化文字 UI（F2 切换） |
| `texto_hd` | `1`（默认）：HD 文字通道；`0`：640x480 帧内像素文字 |
| `fuente_original` | `1`（默认）：ASCII 用游戏自带 `eng.fnt`；`0`：用 Departure Mono |
| `vista`、`escalado` | `amplia`（默认，铺满窗口）或 `fija`（640x480 加黑边）；`fsr`（默认）、`entero`、`xbr`、`crt` 或 `anime4k` |
| `hd`、`lista_sprites`、`idioma`、`logo` | HD UI 包目录、明文 `list.spz` 路径、界面语言、简洁登录页 logo |

完整清单（音量、特效、自动增益、快捷栏等）见 [docs/fork/REFERENCE.md](docs/fork/REFERENCE.md)。

## 本地测试服务器

开发与测试只用本地服务器；永远不要把客户端连到第三方服务器。
每个目录都有 `instalar.sh`（只需执行一次；下载固定版本服务端、打上我们的补丁、建库）、
`arrancar.sh` 和 `detener.sh`。Linux 用 apt，macOS 用 Homebrew（`servidor_local/comun.sh`）。

| 目录 | 服务器 | 端口 | 协议档 | 数据库 |
|---|---|---|---|---|
| `servidor_classic/` | l1j-en classic，美服 2009（**主力**） | 2002 | `s3ep1` | MariaDB 3309 |
| `servidor_local/` | L1J-JP 3.63c | 2000 | `jp363` | MariaDB 3307 |
| `servidor_380/` | L1JGO-Whale，台服 3.80C/3.81C | 7001 | `tw380` | PostgreSQL 5433 |
| `servidor_classic363/` | l1j-en classic，3.63 分支（[说明](servidor_classic363/README.md)） | 2001 | `jp363` | MariaDB 3310 |

```sh
servidor_classic/instalar.sh                      # 只需一次
(cd servidor_classic && nohup setsid ./arrancar.sh > servidor.log 2>&1 < /dev/null &)
build/debug/lineage
servidor_classic/detener.sh
```

账号在首次登录时按当时输入的密码自动创建。服务端的改动都以 `*.patch` 文件、幂等的 `corregir_db.sql`
和迁移脚本（如 `migrar_fx.py`）的形式保持可复现。评估文档：
[l1j-en classic](docs/fork/SERVER_L1JEN_EVALUATION.md)、[Whale 3.80C](docs/fork/SERVER_380_EVALUATION.md)、
[3.81C 数据覆盖](docs/fork/DATA_COVERAGE_381.md)。classic 服务器还带我们对联盟、吉伦熊赛跑
以及若干 l1j-en 问题的补丁；Whale 服务器则带 Linux 支持、联盟和英文物品名。

## 操作

F1 在游戏内列出所有按键（简化 UI 下）。要点（原版客户端热键）：Tab 背包（新增，等同 Ctrl+I 的开关）、
M 地图（新增，整幅等比例放大；再按一次关闭）、Ctrl+I 背包、Ctrl+A 状态、Ctrl+S 魔法、
Ctrl+C 社交、Ctrl+V 选项、Ctrl+Q 重开/退出、F5-F12 法术/物品、Ctrl+1..8 等于 F5..F12、Ctrl+R 悬浮
HP/MP、Ctrl+T 聊天字号、Ctrl+X 攻击模式、Ctrl+P 截图。按住左键走路或攻击；Ctrl+点击强制攻击 NPC/玩家；
F2 切换 UI 模式；Shift+F5 轮换缩放滤镜；Alt+Enter 切换全屏（Mac 上也可 Cmd+Enter 或 Ctrl+Cmd+F）。
完整清单：[docs/fork/REFERENCE.md](docs/fork/REFERENCE.md)。

## 逆向分析笔记

2009 客户端做了什么、做在哪里（地址针对 `S3EP1U.bin`）都记录在 [docs/fork/](docs/fork/README.md)：
精灵与渲染（`RE_SPRITES_RENDER.md`）、协议（`RE_PROTOCOL.md`）、窗口（`RE_WINDOWS.md`）、HUD
（`RE_HUD.md`）以及后续各轮（`RE_ROUND3.md`、`RE_ROUND4.md` 等）。与原版 UI 仍存的差异记录在
[docs/fork/AUDIT_ORIGINAL_UI.md](docs/fork/AUDIT_ORIGINAL_UI.md)。

## 开发与测试

面向人和编码代理的规则、架构与操作手册在 [AGENTS.md](AGENTS.md)。测试：doctest
（`lin_tests`）。调试版会开一个实时控制 socket（Unix socket；Windows 上是 TCP），由
`herramientas/lin_ctl.py` 和 `herramientas/pruebas/` 里的脚本驱动；Linux 上
`herramientas/lanzar_prueba.sh <own.ini>` 会在隐形显示器上跑测试客户端。`perf on` 会打印帧、CPU 与 GPU 耗时。
版本历史：[CHANGES.md](CHANGES.md)。原版 UI 相关工作的笔记、改动与审计：[docs/fork/](docs/fork/README.md)。

## 已知差距

- 商店和选项窗口部分仍来自简化 UI；与 2009 UI 的完整差异清单在
  [docs/fork/AUDIT_ORIGINAL_UI.md](docs/fork/AUDIT_ORIGINAL_UI.md)。
- 加密 `list.spz` 中的新怪物动画尚未解码。
- 安装包未签名：macOS 首次启动要确认，Windows 会弹 SmartScreen 警告；Windows 暂无安装程序（只有 `.zip`）。
- BSD 构建未经测试。
- 仍未对齐原版的点：时间球闪光叠加、鼠标指针状态 14 / 16 及 8 的选中法术变体、烹饪进度条
  （l1j-en 服务器从不触发它）（见审计文档、`RE_ROUND5.md` 与 `RE_ROUND6.md`）。
- 属于推测的点：气泡文本块在其矩形内的位置，以及气泡在顶部被裁切时的向下翻转
  （推断而来，见 RE_ROUND7 第 1 节）。
- 界面翻译（es、en、pt、de、fr）只覆盖登录、选人和设置窗口。
- `tw380` 的服务器文本依赖 Whale 的 Big5 输出和游戏目录里的数据，详见上面的评估文档。

## 问题反馈

缺陷报告、功能请求和安装问题请提到
[Issues](https://github.com/javiercorrea/lineage-cliente/issues)。反馈与原版客户端的 UI 差异时，
附上双方截图会非常有帮助。游戏素材一律不接受。

## 致谢与许可

客户端作者 Javier Correa；原版 2009 界面、Linux 移植以及 `tw380`/`s3ep1` 协议档由 fxd0h 完成
（[fork](https://github.com/fxd0h/lineage-cliente)，于 v0.2.0 合入）。早期 README 与状态跟踪文档保留在
[docs/upstream/](docs/upstream/README.md)。格式解析代码源自
[l1j-client](https://github.com/uglyoldbob/l1j-client)（GPLv3），`datos/sprite_table.txt` 同样如此，
因此客户端以 **GPL-3.0** 分发（见 [LICENSE](LICENSE)）。服务器：L1J-JP、l1j-en（classic）和 L1JGO-Whale
（eddy7697 fork），各自遵循自己的许可。界面字体 Departure Mono：SIL OFL 1.1
（`licencias/DepartureMono-OFL.txt`）。
