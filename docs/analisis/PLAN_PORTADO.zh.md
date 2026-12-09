# 移植计划：Windows（x64 与 arm64）与 Linux（x64 与 arm64）

撰写时的状态（2026-11-09）：客户端只在 macOS 上能跑（Apple Silicon，打包后也支持 Intel）。缺的部分在代码里用 `MULTIPLATAFORMA` 标记（`grep -rn MULTIPLATAFORMA src tools CMakeLists.txt cmake`）。本计划把这项工作排成可分别合并的阶段；每个阶段都让 `main` 在 macOS 上可编译、测试全绿。

**决定：** 在 GitHub Actions 的原生机器上编译（`windows-latest`、`windows-11-arm`、`ubuntu-latest`、`ubuntu-24.04-arm`），不从 Mac 交叉编译。这样每个平台都能跑测试。交叉编译（Windows 用 mingw-w64 或 llvm-mingw，Linux 用 Docker）只作为本地快速验证的选项，不用于发布。

## 进展

- **阶段 0：** `.github/workflows/compilar.yml`（分支 `agente/plan-portado`）。在此之前 Linux 已因两个缺失的 `#include <string>`（`sonidos.cpp`、`test_cifrado.cpp`）和两个 gcc 警告而编译失败。
- **阶段 2：** Winsock2、带 UTF-16 路径的 `MapViewOfFile`、`release` 里的 `WIN32_EXECUTABLE`（带 `SDL_main.h`），以及 127.0.0.1 上走 TCP 的实时控制（`LIN_CONTROL=tcp:<端口>`，Windows 上唯一的形式；`lin_ctl.py` 只用它）。已用 MinGW 验证，`tests/test_socket.cpp` 在 Linux 与 CI 中通过；还缺在真实 Windows 机器上验证。
- **阶段 1（第 1 到 3 步）：** 6 个 shader 改成 HLSL（`src/render/shaders/sprite|brillo|mundo.hlsl`）。`cmake/shaders.cmake` 在每次构建时编译它们：DXIL 用 Windows SDK 的 `dxc.exe`，SPIR-V 用 glslang（`--auto-sampled-textures` 把纹理与 sampler 合并，SDL 的 Vulkan 后端要求如此），并嵌入 `generado/shaders.h`。不需要 SDL_shadercross。`Gpu::iniciar` 按平台要格式。`tests/test_gpu.cpp` 用三套 pipeline 绘制并读回截图：Vulkan（lavapipe，在 Xvfb 下，CI 里也跑）通过，无 GPU 时跳过。**第 4 步已完成（2026-11-18）**：macOS 上用 glslang（`-DLIN_MSL`）与 `spirv-cross --msl --msl-decoration-binding` 生成 MSL，手写的那份已删。SPIR-V 的 binding 变成 Metal 的索引；SDL 要求 uniform 在 storage buffer 之前，所以 `LIN_MSL` 下 `sprite.hlsl` 把 `instancias` 放在 binding 1（= `buffer(1)`）。前后截图（登录、白天与夜晚的广场、夜晚带火盆的 Giran）：除会动的东西（NPC、火、光标）外一致。`test_gpu.cpp` 在 Metal 下通过。D3D12 也还没在真实机器上测过。
- **CI 在 5 个平台全绿**（自 `0ccf85a` 起），没有 `continue-on-error`。Windows arm64 与 x64 上 GPU 测试用 D3D12 绘制（在没有物理 GPU 的 runner 上；还缺真实机器验证）。另外需要：`DOCTEST_CONFIG_USE_STD_HEADERS`（MSVC 在 CHECK 里无法打印 `std::string_view`），以及 `test_asignaciones.cpp` 里接受 MSVC 迭代器代理在 Debug 下的额外预留。
- **首次在真实 Windows 上试（2026-11-18）：Mac 上 UTM 里的 Windows 11 arm64。** 用 Visual Studio 与 Windows SDK 编译，进游戏并用 D3D12 绘制。那台 VM 有两个特殊点：
  - UTM 通过 **WebDAV**（`Z:` 盘）共享 Mac 的目录，打不开超过约 50 MB 的文件（`.pak` 报 223 错）：把游戏拷到 VM 的本地盘（README，"WebDAV"）。
  - UTM 不给 Windows 3D 加速：D3D12 走 **WARP**（`Microsoft Basic Render Driver`，软件渲染），约 30 fps，每帧 3 ms CPU。能验证功能，不能验性能；性能留给有 GPU 的机器（日志的 `GPU:` 行会说要哪个；`LIN_VSYNC=0` 可测无显示器上限）。
- **MSVC（CI）：** `std::aligned_alloc` 在 Windows 不存在（`core/asignaciones.cpp` 用 `_aligned_malloc`/`_aligned_free`）。`/W4` 的 65 个警告已修（几乎全是 C4244：`Graficos::texto` 里的 `int` 坐标，现在接受整数），CI 用 `LIN_AVISOS_ERROR=ON`（`/WX`、`-Werror`）编译。
- **阶段 3，第 1 步（2026-11-19）：** `ruta_real`（`plataforma/archivo_mapeado.cpp`）在 Linux 上按组件、忽略大小写地在内存里的目录列表中查找名字；macOS 与 Windows 原样返回。使用者：`ArchivoMapeado::abrir` 与 `leer_archivo`（pak、地图、字体）、`carpeta_juego_valida`、`mundo.cpp` 里找 `.seg`、缺地图提示与音频（WAV 与 MP3）。测试在 `test_ajustes.cpp`（磁盘上是 `MAP/`，请求 `map/`），跑在 CI 的 Linux job 里。还缺在 Linux 上完整试玩（第 2 到 4 步）。
- **阶段 4（Windows，第一部分）：** `herramientas/empaquetar_windows.ps1` 打 `.zip`（x64 与 arm64），含最终版 `.exe`、`datos/`、`LICENSE.txt` 与 `herramientas/windows/LEEME.txt`。`.exe` 里有图标与版本（`cmake/windows.rc.in`、`tools/generar_iconos.py --ico` 生成的 `datos/iconos/*.ico`、`LIN_VERSION`），C++ 运行时静态（`/MT`，用 `dumpbin` 核对）。CI 每次 push 都会打（artifact），`release.yml` 随 tag 发布。缺：安装器（Inno Setup 或 WiX）与代码签名（没签名时 SmartScreen 会警告）。
- **阶段 4（Linux，2026-11-22）：** `herramientas/empaquetar_linux.sh` 为 x64 与 arm64 打 AppImage（`linuxdeploy`，用 `herramientas/linux/lineage.desktop` 与 256 px 图标；`datos/` 放 `usr/bin/`，与可执行同目录）以及 `.tar.gz`（含 `lineage`、`datos/`、`LICENSE.txt`、`herramientas/linux/LEEME.txt`），给没有 FUSE 的系统。SDL3 静态链接；二进制要求 Ubuntu 24.04 的 glibc（2.39）。`release.yml` 随 tag 发布，并把 `latest` 移到该版本。`instalar.sh`（根目录）在 Linux、macOS 与 BSD 上下载、编译、安装（BSD 未测）。
  缺：被要求时加 Flatpak 或 .deb/.rpm 包，以及在更老的发行版上编译以降低 glibc 要求。

## 阶段 0：4 个平台的编译 CI（半天）

在移植任何东西之前，先看哪里断。新增 workflow `.github/workflows/compilar.yml`（每个 PR 与 `main`）配矩阵：

| Job | Runner | 编译器 |
|---|---|---|
| macOS | `macos-latest` | clang（已可用） |
| Linux x64 | `ubuntu-latest` | gcc 或 clang；SDL3 依赖包：`libx11-dev libxext-dev libwayland-dev libxkbcommon-dev libasound2-dev libpulse-dev libvulkan-dev` |
| Linux arm64 | `ubuntu-24.04-arm` | 同上 |
| Windows x64 | `windows-latest` | MSVC（`ilammy/msvc-dev-cmd`）或 clang-cl，配 Ninja |
| Windows arm64 | `windows-11-arm` | 同上，`-A ARM64` / `vcvarsall arm64` |

- 步骤：`cmake --preset debug`、`cmake --build`、`lin_tests`（没有 `LINEAGE_DIR` 时会跳过需要游戏资源的那些）。新增的 4 个先带 `continue-on-error: true`。
- **完成标准：** 矩阵能跑并显示出各平台的真实错误。

## 阶段 1：shader 改 HLSL → SPIR-V 与 DXIL（最大的一块：1 到 2 天）

它同时解锁 Windows 与 Linux：今天 `src/render/gpu.cpp` 只有一份 MSL shader（`SHADER_MSL`，6 个函数：`vs_sprite`/`fs_sprite`、`vs_brillo`/`fs_brillo`、`vs_mundo`/`fs_mundo`），并用 `SDL_GPU_SHADERFORMAT_MSL` 创建设备（约第 134 行）。

1. 把 6 个 shader 写成 HLSL，放 `src/render/shaders/*.hlsl`，每个阶段一个。遵守 SDL_GPU 的资源约定（见 `SDL_CreateGPUShader` 文档）：
   - 顶点：storage buffer 在 `t[n], space0`，uniform 在 `b[n], space1`；
   - 片元：纹理与 sampler 在 `t[n]/s[n], space2`，uniform 在 `b[n], space3`。
   语义与 MSL 保持一致：预乘 alpha、alpha 为 0 时 `discard`、输出 alpha 为 0 的加性混合（`fs_sprite`）、按格辉光与乘法遍（`fs_mundo`）。
2. 编译成 SPIR-V、DXIL **与 MSL**，用 **SDL_shadercross**（`shadercross x.hlsl -o x.spv`），作为 CMake 步骤（`add_custom_command`）或一次生成后存成 `src/render/shaders/generados/` 的 `const unsigned char[]` 数组。建议在 CMake 里生成，不入库。
   - SDL_shadercross 需要 DirectXShaderCompiler（DXC）与 SPIRV-Cross；CI 里用它的二进制 release。
   - 不用 shadercross 的替代方案：`dxc -spirv` 出 SPIR-V，`dxc` 出 DXIL，MSL 仍手写。
3. `Gpu::iniciar` 里请求 `MSL | SPIRV | DXIL`，用 `SDL_GetGPUShaderFormats(dev_)` 看 SDL 选了哪个，传对应格式的代码与 `entrypoint`（SPIR-V/DXIL 一般为 `main`）。
4. 用手写 MSL 换成从 HLSL 生成的那份，只留一个来源。
- **验证：** macOS 上前后截图逐像素（或几乎）一致，场景为登录、夜晚村庄（光）、水面与加性特效（Giran 火盆、gfx 1171）。`tests/test_asignaciones.cpp` 仍绿。
- **完成标准：** macOS 用生成的 shader 看起来一样，且 Linux job 能绘制（阶段 3）。

## 阶段 2：Windows（1 天）

文件小且孤立；今天是 `#error`。

1. **`src/plataforma/socket.cpp` / `socket.h`**（86 行）：Winsock2。
   - `WSAStartup(MAKEWORD(2, 2))` 一次（在 `Socket::conectar` 用 `static`，或在 `main`）；
   - 用 `SOCKET` 而非 `int`（`socket.h:19`），`INVALID_SOCKET`、`closesocket`、`ioctlsocket` 设非阻塞、`WSAGetLastError()`；`send` 不带 `MSG_NOSIGNAL`（Windows 没有 SIGPIPE）。
   - 读线程与写线程不变。
2. **`src/plataforma/archivo_mapeado.cpp`**（78 行）：`CreateFileW` + `CreateFileMappingW` + `MapViewOfFile`（关闭时 `UnmapViewOfFile`/`CloseHandle`）；UTF-8 → UTF-16 用 `MultiByteToWideChar`；第 55 行用 `PrefetchVirtualMemory` 代替 `madvise`；`leer_archivo`（第 67 行）用 `_wfopen`。
3. **`CMakeLists.txt:25`：** 与 `-fno-exceptions -fno-rtti` 等价的 MSVC 开关（`/EHs-c- /GR-`）与 `/W4`；链接 `ws2_32`。检查被当错误的警告。
4. **`src/app/control.cpp:14`**（仅 `debug`）：AF_UNIX 自 Windows 10 1803 起存在（`afunix.h`、`closesocket`、`ioctlsocket`）。若麻烦，先编一个不带 `LIN_CONTROL` 的 Windows。
5. 检查 Windows 上的 `main`：GUI 子系统（`WIN32_EXECUTABLE`），release 下不开控制台。
- **验证：** 在 VM 或真实 Windows 上，连本地服务器登录并走动；CI 里 `lin_tests`。

## 阶段 3：Linux（半天）

1. **路径大小写**（Linux 区分，macOS 与 Windows 不区分）：`plataforma/rutas.cpp` 里一个函数（第 230 行已有注释），若 `carpeta/Nombre` 不存在，就在目录里忽略大小写找同名条目。用于：
   - `Recursos::abrir`（`Sprite*.pak/.idx`、`Text.pak`、`Tile.pak`）；
   - `src/mundo/mundo.cpp:532`（`map` / `Map` 目录）；
   - `src/audio/audio.cpp:175`（音效与音乐）；
   - `carpeta_juego_valida`。
2. 自绘窗口标题栏（`src/ui/ui.cpp:197`、`ui.h:92`）：Linux 与 Windows 上按钮放右侧；已预留，缺测试。
3. `SDL_GetPrefPath` 已给 `~/.local/share`（`rutas.h:70`）：只需确认 `settings.ini` 落在哪。
- **验证：** CI 里 `lin_tests`；手动在带 Vulkan（或 `lavapipe`）的 Ubuntu VM 上登录并走动。

## 阶段 4：打包与发布（1 天）

扩展 `.github/workflows/release.yml`（今天只有 macOS），每个平台一个 job，各自的包附到同一个 release：

| 平台 | 包 | 做法 |
|---|---|---|
| Windows x64 / arm64 | `.zip` 含 `lineage.exe`、`datos/`，必要时带 MSVC 运行时；再做安装器（Inno Setup 或 WiX） | 从 `datos/iconos/*.png` 生成 `.ico`（给 `tools/generar_iconos.py` 加 `--ico`）以及带图标和版本的 `.rc` |
| Linux x64 / arm64 | AppImage（`linuxdeploy`），带 `.desktop` 与 PNG 图标 | AppImage 内 `datos/` 与可执行同目录 |

- 程序用 `SDL_GetBasePath()` 找 `datos/`：Windows 与 AppImage 里就是可执行所在目录，拷到旁边即可。
- Windows 签名（代码证书）和 macOS 的公证一样，可选。

## 阶段 5：Homebrew（阶段 4 之后）

已在 `PLAN_CLIENTE.md` 详述（交付项 11，"打包"）：用 `.dmg` 的 cask 与从源码的 formula（离线：依赖如 `resource`，`datos/` 放 `share/lineage/datos`，私有仓库需要 token）。Linux 上同一个 formula 也可用于 Linux 的 Homebrew。

## macOS：打包还缺什么

`.dmg` 已经能打（`herramientas/empaquetar_macos.sh`，release `v0.1.0`）。以下出自旧计划 `PLAN_EMPAQUETADO.md`（分支 `worktree-plan-empaquetado-macos`，从未合并），仍然有效：

1. **脚本里的检查**（要失败，不是警告）：
   - 每个可执行文件的 `otool -L`：只应有 `/System/Library/...` 与 `/usr/lib/...`；任何 `/opt/homebrew` 或未解析的 `@rpath` 都是错误；
   - `codesign --verify --deep --strict`（今天手工核对过）；
   - 从别的目录启动（`cd / && open Lineage.app`），确认 `datos/` 是靠 `.app` 内的 `SDL_GetBasePath()` 找到，而不是当前目录。**尚未验证。**
   - 每个版本前跑一遍 `debug-asan` 的登录与地图。
2. **Developer ID 签名与公证：**
   - `codesign --force --options runtime --timestamp --sign "Developer ID Application: …"`（hardened runtime，不需要就不加 entitlements；要验证 Metal 与音频仍可用）；
   - `xcrun notarytool submit … --wait`、对 `.dmg` 做 `xcrun stapler staple` 并 `spctl -a -vv -t install`；
   - CI 里用仓库 secret（`.p12` 证书与 App Store Connect 的 API key），绝不进代码；要求签名但身份缺失时脚本必须失败，不能退回 ad hoc 签名；
   - 需要 Apple Developer 账号（每年 99 美元）。
3. **首次启动：**
   - 一个没有 `settings.ini` 的新 macOS 账号上，应出现选择游戏目录的界面，缺 `Sprite.pak`、`Text.pak`、`Tile.pak` 时报错；
   - 无管理员权限的账号上，一切都在 `~/Library` 下；
   - 不要请求用不到的权限；
   - `.dmg` 里一个短 README：需要哪个游戏目录、游戏本体不随包提供。
4. **所有者决定（非技术）：**
   - **GPLv3 许可：** 分发二进制必须提供源码；`Resources/` 里放 `LICENSE` 与 `datos/sprite_table.txt`（l1j-client）的来源说明。私有仓库下得决定如何提供源码。
   - **品牌：** "Lineage" 属原游戏；旧计划提议把包叫 "Lineage Cliente"。今天 `.app` 叫 `Lineage`（设置是游戏的一个窗口）。
   - **最低版本：** `Info.plist` 声明 macOS 13.0，但只在当前版本上测过。
   - **更新：** 没有机制；下新版本。

## 风险

| 风险 | 缓解 |
|---|---|
| 生成的 shader 与手写 MSL 不一致 | 已解决：macOS 截图一致（阶段 1 第 4 步） |
| SDL_shadercross 或 DXC 不在所有 runner 上 | CI 里下载其二进制，或一次性生成并把 shader 入库 |
| CI 里 Linux 无真实 GPU | 测试不绘制；窗口用手动或 `lavapipe` 验证 |
| Windows arm64：依赖没有官方构建 | SDL3、stb、dr_mp3 与 doctest 都从源码编译（FetchContent），应该不缺 |

## 与本计划无关的待办

- **发布：** `v0.1.0` 已随 macOS 的 `.dmg` 发布（tag `v0.1` 已删除：它早于 runner 修复）。之后：`git tag -a vX.Y.Z -m ... && git push origin vX.Y.Z`。
- **macOS 公证：** 需要 Apple Developer 账号，并把其 secret 放进仓库。
- **真实精灵表**（`list.spz`）：见 `docs/DESCUBRIMIENTOS.md`，"表里没有行的 Gfx"。
