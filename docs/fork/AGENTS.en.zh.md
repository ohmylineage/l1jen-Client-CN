# AGENTS.md（fork 指南，已归档）

> 仅作参考。现行指南是 [AGENTS.md](../../AGENTS.md)（西班牙语）：新代码与注释使用西语；只有 README 保持英文。

给参与本 fork 的人和编码代理的指南。动代码前先读它。

- **它是什么：** 一个用 C++23 + SDL3（SDL_GPU）写的新 Lineage 1 客户端。它读取原版游戏安装的资源，
  并通过协议档 `jp363`（日服 3.63c）、`tw380`（台服 3.80C）和 `s3ep1`（美服 2009，即原始 UI 所复刻的那个）
  说 L1J 协议。
- **本 fork：** 支持 Linux 与 macOS，并追求与 2009 美服客户端一致的观感（默认就是原始 UI，`ui_simple=0`）。
  fork 专属的文档在 [docs/fork/](docs/fork/README.md)。
- **上游：** [javiercorrea/lineage-cliente](https://github.com/javiercorrea/lineage-cliente)，GPL-3.0。
  它的指南是 [AGENTS.md](../../AGENTS.md)。

## 1. 规则

1. **语言。** 所有新代码（标识符、注释）、提交信息和文档都用**英语**。已有西语代码逐步翻译，
   只在该处被改动或重构时翻译。不要批量改名。
2. **只用本地服务器。** 对 127.0.0.1 上的本地服务器测试：`servidor_classic/`（l1j-en，美服 2009，
   `s3ep1`，2002 端口）是主用；还有 `servidor_local/`（日服，2000）、`servidor_380/`（Whale，7001）。
   绝不要把客户端连到公网或私人的第三方服务器。
3. **仓库里不放游戏资源。** 不放 `.pak`、`.idx`、地图、精灵、音效或提取出的图像。它们在运行时从
   用户的安装读取。只有用于记录工作的截图是例外。
4. **GPL-3.0**（[LICENSE](LICENSE)）。格式代码来自 l1j-client（GPLv3），`datos/sprite_table.txt` 也是。
   保留上游的版权声明。
5. **帧循环内不做内存分配。** `tests/test_asignaciones.cpp` 会强制检查。使用帧级 `Arena`、
   `TablaSoa` 和复用缓冲。
6. **服务器改动必须可复现：** 步骤写进服务器的 `instalar.sh`，服务器文件写成它的 `*.patch`
   （`servidor_classic/patches/`），数据库修正写进它的 `corregir_db.sql`（幂等）。只手工做过的改动等于不存在。
7. **玩家可选的所有 `settings.ini` 选项都要在设置窗口里有一行**（`src/app/ajustes_ui.cpp`，简易 UI）：
   `Config` 里的字段（`plataforma/rutas.h`，在 `rutas.cpp` 里读取）、标签页里的行、
   `src/i18n/catalogo.def`（五种语言）里的文本，以及 README 选项表里的一行。
8. **每次提交前：** 零警告且全部测试通过（第 4 节）。

## 2. 环境

```sh
cmake --preset debug && cmake --build --preset debug     # 还有：release、debug-asan
servidor_classic/instalar.sh                              # 一次：JDK、3309 上的 MariaDB、数据库、补丁
(cd servidor_classic && nohup setsid ./arrancar.sh > servidor.log 2>&1 < /dev/null &)
LINEAGE_DIR="/path/to/game/" build/debug/lin_tests        # 不给 LINEAGE_DIR 则跳过资源测试
```

- **Linux：** SDL3 需要 README 里列的 X11/Wayland/ALSA/Pulse 开发包；只有在重新生成着色器时才需要
  `glslangValidator`（`herramientas/compilar_shaders.sh`）。
- **可执行文件：** `build/<preset>/lineage`，无参数。游戏目录与服务器来自 `settings.ini`
  （`SDL_GetPrefPath`：Linux 上是 `~/.local/share/Lineage/LineageCliente/`，
  macOS 上是 `~/Library/Application Support/Lineage/LineageCliente/`）。
- **测试时不要覆盖用户的设置：** 用 `LIN_CONFIG=/path/own.ini`（仅 debug 构建）。它需要 `juego=`；
  不给 `servidor=` 就用 `127.0.0.1:2000 jp363`，所以连 classic 服务器时要设
  `servidor=Name|127.0.0.1|2002|s3ep1|`（以及 `servidor_elegido=`）。`ui_simple` 默认 0（原始 UI）；
  `juego_extra=` 追加回退游戏目录。
- **账号**在首次登录时用当时输入的密码创建。
- **GM 权限**（servidor_local；用于 `.item`、`.level`、`.spawn`、`.move`...）：通过本地 MariaDB 套接字
  `servidor_local/datos/mysql.sock`、库 `l1jdb_363`，给账号及其角色都设 `access_level=200`。
  命令检查角色的等级；下次登录生效。
- **服务器：** `servidor_classic/`（l1j-en classic，美服 2009，2002，MariaDB 3309）、
  `servidor_local/`（L1J-JP，2000，3307）、`servidor_380/`（L1JGO-Whale，台服 3.80C，7001，PostgreSQL 5433）、
  `servidor_classic363/`（l1j-en 3.63 分支，2001，3310）。仅本地。每个都有 `instalar.sh`、
  `arrancar.sh`、`detener.sh`；评估见 `docs/fork/`。

## 3. 架构

```
socket ─► 读取线程（解密）─► SPSC 环 ─► decodificar() ─► POD Evento（帧 Arena）
                                                                     │
                     aplicar_eventos()（世界：SoA 表、玩家、聊天、背包）
                     + app 处理函数：eventos_npc、eventos_forma、eventos_social...
                                                                     │
界面（app/pantalla_*.cpp）─► 绘制列表 ─► 基数排序 ─► 1 次实例化绘制（SDL_GPU）
命令（proto/comandos.h: Escritor）─► 环 ─► 写入线程（加密）─► socket
```

| 模块 | 职责 | 依赖 |
|---|---|---|
| `src/core` | 类型、`Arena`、`MapaHash`、`TablaSoa`、`AnilloBytes`、分配计数 | 无 |
| `src/plataforma` | 映射文件、套接字、路径与 `settings.ini` | core、SDL |
| `src/proto` | 加密、opcode 表、解码器、事件、命令、网络线程 | core、plataforma |
| `src/recursos` | `.pak/.idx`、Text.pak 的 DES、图像、地块、精灵、地图、字体、文本、HTML | core、plataforma |
| `src/mundo` | 游戏状态：对象（SoA）、玩家、背包、聊天、地图段（在线程上加载） | core、proto、recursos |
| `src/render` | SDL_GPU、带 LRU 的纹理数组图集、高层绘制、着色器 | core、recursos、SDL |
| `src/audio` | SDL3 音频：MP3 音乐（dr_mp3）、WAV 音效、环境音 | core、SDL |
| `src/ui` | 立即模式 UI（按钮、文本框） | render |
| `src/app` | 主循环、界面、窗口，每个游戏功能一个 `*_ui.cpp` | 全部 |

值得知道的事实：

- **Opcode：** 代码用内部 id（`proto/opcodes.h` 里的 `Srv`、`Cli`）；线上编号来自 `opcodes.cpp`
  里按版本分的表。
- **解码器：** `decodificar.cpp` 里的 `TABLA[]` 是函数指针数组，**顺序必须与 `enum class Srv` 一致**。
  `static_assert` 只检查长度，不检查顺序。
- **事件：** `Evento`（`proto/eventos.h`）是 POD：`e.tipo`（枚举 `Ev`）、数值在 `e.v[]`（有具名索引）、
  字符串在 `e.s[0..1]`，指向帧 Arena（只在该帧有效）。
- **App 状态：** 一切都挂在 `App`（`app/app.h`）上。新字段按功能归到各自的 `struct` 里。
- **平台代码**留在 `plataforma/` 和 `render/`。另一平台缺失的部分用 `// MULTIPLATFORM: ...` 标注
  （上游用 `MULTIPLATAFORMA`；两个都 grep）。

### 配方：新增一个服务器包

1. `opcodes.h`：把 id 加在 `Srv` 的**末尾**，`CANTIDAD` 之前；在 `opcodes.cpp` 里给每个版本表加线上编号，
   并在 `nombre_srv` 里加名字（顺序相同）。
2. `decodificar.cpp`：写函数（一行注释写格式），并把它**追加到 `TABLA[]` 末尾**，与枚举位置对应。
3. `eventos.h`：`Ev` 值以及用到的 `v[]` 索引。
4. 在 `mundo.cpp`（游戏状态）或对应的 app 处理函数里应用它。
5. 在 `tests/test_proto.cpp` 里用真实字节写解码测试（用实时控制的 `traza on` 抓包）。

### 配方：新增一个客户端命令

`opcodes.h` 里的 `Cli`（加在末尾）、`opcodes.cpp` 里的编号、`comandos.h` 里的 `inline` 函数，
以及 `test_proto.cpp` 里的字节测试。精确格式来自服务器源码：
`servidor_local/l1j-jp/src/jp/l1j/server/packets/client/C_*.java`（以及 `server/S_*.java`）。
**服务器是协议的权威来源。**

### 配方：新增窗口或 UI 功能

新文件 `src/app/<功能>_ui.cpp`（加进 `CMakeLists.txt`，按字母序），在 `app.h` 里加 `IdVentana`，
在 `ventanas.cpp` 里加名字与矩形，并在 `pantalla_juego.cpp` 里调用它的 `dibujar_*` / `procesar_*`。
逻辑留在自己的文件里；共享文件只加一行钩子。

## 4. 验证

- **测试：** `cmake --build --preset debug && LINEAGE_DIR=... build/debug/lin_tests`。大改动前也跑
  `debug-asan` 预设。
- **UI 图像：** 查看某张图前先 grep `docs/fork/UI_IMAGES.tsv`（id、尺寸、描述、使用位置、二进制引用）；
  查看后就补全或追加该行。
- **测试实例必须不可见：** 只能用 `herramientas/lanzar_prueba.sh <自己的.ini> [log]` 启动
  （Xvfb + lavapipe；会打印 pid）。绝不启动可见窗口、绝不抢用户焦点、绝不 `pkill`
  （用户可能在玩）：用自己的 `kill <pid>` 停掉实例。
- **实时控制（debug 构建）：** 客户端会打开一个 Unix 套接字（`LIN_CONTROL=/path` 或
  `$TMPDIR/lineage-control-<pid>.sock`），接受单行命令（`ayuda` 列出全部）。
  - 从 Python：`herramientas/lin_ctl.py` —— `c = Control.arrancar(config=...)`，然后 `c("login ...")`、
    `c("personaje ...")`、`c("esperar ...")`、`c("captura ...")`、`c.cerrar()`。现有现场测试在
    `herramientas/pruebas/`（`todas.py` 跑全部）。
  - 从 shell：`python3 herramientas/lin_ctl.py <socket> estado`。
  - 一开始先 `mudo on`（否则会在用户机器上出声），结尾总是 `c.cerrar()` / `salir`。
  - 用 `esperar`（屏幕、包、html、窗口、对话框、聊天）而不是数帧。
  - `release` 构建不能包含控制套接字（`cmake/sin_control.cmake` 会让构建失败）。
- **跟踪：** `traza on`（每个包，前 16 字节）、`traza-html on`、`perf on`、`paquetes`。
- **从脚本停客户端：** `pkill -x lineage`（不要 `pkill -f`，那会匹配到执行命令的 shell）。

## 5. Git

- 每个任务一个分支，`fork/<主题>`。`main` 必须始终可构建且测试通过。
- 提交信息用英语、祈使句、带范围：`render: add SPIR-V shaders for Vulkan`。
- 从上游拉取是可选的，且可能与已翻译的代码冲突；要有意识地做。

## 6. 代码风格

- C++23、4 空格、约 120 列。构建时关闭异常与 RTTI：用 `std::expected` 的 `has_value()` / `*`，
  绝不用 `.value()`。
- **新代码用英语：** 函数与变量 `snake_case`、类型 `PascalCase`、枚举值与常量 `UPPER_CASE`
  （与现有西语代码同形）。
- **注释**解释*为什么*以及包格式（`// S_Trade: s with whom`）。密度与周围代码一致。
- **面向数据：** 热路径上不做继承或动态多态。用纯数据、表、自由函数。
- **依赖：** 只用 `cmake/dependencias.cmake` 里的（SDL3、stb_image、dr_mp3、doctest，均已锁定）。
  没有硬理由不要加别的。
- **文件要小：** 宁可把变大的文件按职责拆开，也不要往 `pantalla_juego.cpp`、`decodificar.cpp`、
  `control.cpp` 或 `app.h` 里堆。

## 7. 文档

| 文档 | 用途 |
|---|---|
| `README.md` | fork 首页：功能、构建、配置、服务器、已知差距（英语） |
| `docs/fork/README.md` | fork 约定、变更日志、fork 文档索引（英语） |
| `docs/fork/REFERENCE.md` | 设置键、操作、实时控制命令（英语） |
| `docs/fork/AUDIT_ORIGINAL_UI.md` | 原始 UI 与 2009 客户端的差异 |
| `docs/DESCUBRIMIENTOS.md` | 对数据格式、协议与服务端的认识（上游，西语） |
| `docs/analisis/PROTOCOLO_RED.md`、`docs/analisis/opcodes/` | 加密、各版本 opcode（上游，西语） |
| `docs/upstream/README.md`、`docs/upstream/ENTREGABLES.md` | 上游的 README 与状态跟踪表，仅作历史 |
| `docs/analisis/PLAN_CLIENTE.md` | 上游计划（西语） |
