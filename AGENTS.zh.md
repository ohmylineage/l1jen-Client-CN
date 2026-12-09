# 客户端工作指南（面向人和智能体）

本指南写给没有前序对话上下文、重新接手这个项目的人，包括多个**并行**工作、往同一个仓库推送的智能体。
动代码之前请完整读一遍。代码标识符沿用**西班牙语**（与既有代码一致），**注释一律用中文**。

- **是什么：** 用 C++23 + SDL3（SDL_GPU）重写的 Lineage 1 客户端，数据驱动设计。
  它读取原版游戏安装目录里的资源，讲 L1J 协议（JP 3.63c 版本）。
- **状态：** 交付项 1 到 10 已完成。详情、证据和遗留事项见
  [docs/upstream/ENTREGABLES.md](docs/upstream/ENTREGABLES.md)。
- **计划：** [docs/analisis/PLAN_CLIENTE.md](docs/analisis/PLAN_CLIENTE.md)（11 个可玩交付项）。
- **3D 计划**（精灵旁边放动画模型）：[docs/analisis/PLAN_3D.md](docs/analisis/PLAN_3D.md)。
- **移植计划**（Windows 与 Linux，x64 与 arm64）：[docs/analisis/PLAN_PORTADO.md](docs/analisis/PLAN_PORTADO.md)。
- **协议：** [docs/analisis/PROTOCOLO_RED.md](docs/analisis/PROTOCOLO_RED.md) 与 `docs/analisis/opcodes/`。
- **用法、开关与操作：** [README.md](README.md)（英文，是 fork 的首页）。
- **fxd0h fork 的贡献**（Linux、2009 美服原版界面、`tw380` 与 `s3ep1` 协议档）：
  [docs/fork/](docs/fork/README.md)；其原始英文指南在 [docs/fork/AGENTS.en.md](docs/fork/AGENTS.en.md)。
  以本指南为准：代码标识符沿用西语，注释用中文，只有 README 保留英文。
- **发现与决策**（格式、精灵时序、绘制顺序、透明度、服务端特性、界面为什么这么设计）：
  [docs/DESCUBRIMIENTOS.md](docs/DESCUBRIMIENTOS.md)。动渲染、移动或战斗之前先读它。

## 1. 不可商量的规则

1. **只用本地服务器。** 所有测试都针对 `servidor_local/`（127.0.0.1:2000）。
   绝不连真实私服，也不连其他任何公共服务器。
2. **不上传游戏资源。** 包括 `.pak`、`.idx`、地图、精灵、音效和提取出的图片。
   资源在运行时从用户自己的安装目录读取。`docs/capturas/` 里的截图是唯一例外，因为它们记录工作成果。
   仓库是**公开的**：传上去的东西谁都能看到。
3. **GPLv3 许可**（[LICENSE](LICENSE)）：格式解析代码是读 l1j-client（GPLv3）写出来的，
   `datos/sprite_table.txt` 也来自那里。
4. **帧循环里不许分配内存。** `tests/test_asignaciones.cpp` 会检查。请用帧内的 `Arena`、
   `TablaSoa` 和复用缓冲区。
5. **对服务端的改动必须可复现。** `servidor_local/l1j-jp/` 不在仓库里，由 `instalar.sh` 下载。
   对该服务端的任何改动都要落到：
   - `servidor_local/instalar.sh`（步骤）；
   - `servidor_local/*.patch`（服务端文件；参考 `teleporter.patch`）；
   - `servidor_local/corregir_db.sql`（数据库数据，幂等）。

   只在数据库或服务端手工改的东西，对其他人来说等于不存在。
6. **每次推送之前：** 编译无警告且测试通过（见第 4 节）。
7. **每个 `settings.ini` 选项都要在设置窗口里有对应项**（`src/app/ajustes_ui.cpp`）。
   玩家可选的新键（某个特效、某个音量、某个路径）不能只加到文件里：还要加到对应标签页，
   在 `src/i18n/catalogo.def` 里补五种语言的文案，并在 README 的选项表里加一行。
   参见第 3 节“添加 settings.ini 选项”的做法。游戏自己保存的数据（窗口位置、快捷栏、热键、
   自动增益、背包顺序）不算选项，但“角色”标签页必须能清除它们。

## 2. 环境准备

```sh
# 依赖（macOS，Apple Silicon）：Xcode CLT，brew install cmake ninja
cmake --preset debug && cmake --build --preset debug        # 还有：release、debug-asan
servidor_local/instalar.sh                                   # 只需一次（OpenJDK、3307 端口 MariaDB、建库、打补丁）
servidor_local/arrancar.sh                                   # 前台运行服务器；日志 servidor.log
export LINEAGE_DIR="/ruta/a/la/instalación/del/juego"        # 含 Sprite*.pak、Text.pak、map/ 的目录
LINEAGE_DIR="$LINEAGE_DIR" build/debug/lin_tests             # 62 个用例；无 LINEAGE_DIR 则跳过 7 个
```

- **可执行文件：** `build/<preset>/lineage`，不带参数（游戏目录和服务器都从 `settings.ini` 来）。
  用户配置位于 `~/Library/Application Support/Lineage/LineageCliente/settings.ini`。
- **3.80C 服务器**（`tw380` 协议）：`servidor_380/instalar.sh` 与 `arrancar.sh`（L1JGO-Whale，端口
  7001；见 ENTREGABLES.md 的“Servidor 3.80C”）。和 3.63 一样只用本地。
- **测试时不要覆盖用户配置：** 用 `LIN_CONFIG=/ruta/propia.ini`（见第 5 节；仅 `debug` 版有效）。
  该 `.ini` 需要 `juego=`，连本地服务器时其余不用写：没有 `servidor=` 时默认
  `127.0.0.1:2000 jp363`。
- **账号：** 首次登录时自动创建（用户名即密码）。
- **已有的测试角色**（在原开发机的本地库里，不在仓库）：
  - 账号 `prueba`：Prueba（1 级王子）、Maga（法师）、Caballero（骑士）、Exploradora；
  - 账号 `prueba2`（GM）：Charla（81 级王子，血盟 Prueberos 盟主）和 Aprendiz（法师，在
    说话之岛 Gereng 老师旁）。Hermione 和 Mago 属于该用户：不要动。
- **把账号改成 GM**，以便使用 `.item`、`.level`、`.spawn`、`.addskill`、`.allbuff` 和 `.move`：

  ```sh
  "$(brew --prefix mariadb)/bin/mariadb" --socket=servidor_local/datos/mysql.sock -uroot l1jdb_363 \
    -e "UPDATE accounts SET access_level=200 WHERE name='micuenta';
        UPDATE characters c JOIN accounts a ON a.id = c.account_id SET c.access_level=200 WHERE a.name='micuenta'"
  ```

  点命令看的是**角色**的 `access_level`，不是账号的：所以两条都要改。改动在下次登录时生效。
  数据库 socket 在主检出里（`servidor_local/datos/`），不在各个 worktree 里。

## 3. 一页架构

```
socket ─► 读线程（解密）─► SPSC 环 ─► decodificar() ─► Evento POD（放在帧 Arena 里）
                                                                     │
                     aplicar_eventos()（世界：SoA 表、玩家、聊天、背包）
                     + 应用层处理器：eventos_npc、eventos_forma、eventos_social...
                                                                     │
屏幕（app/pantalla_*.cpp）─► 绘制列表 ─► 基数排序 ─► 一次实例化调用（SDL_GPU）
命令（proto/comandos.h: Escritor）─► 环 ─► 写线程（加密）─► socket
```

| 模块 | 职责 | 依赖 |
|---|---|---|
| `src/core` | 类型、`Arena`、`MapaHash`、`TablaSoa`、`AnilloBytes`、分配计数 | 无 |
| `src/plataforma` | 内存映射文件、socket、路径与 `settings.ini` | core、SDL |
| `src/proto` | 加密、opcode 表、解码器、事件、命令、网络线程 | core、plataforma |
| `src/recursos` | `.pak/.idx`、Text.pak 的 DES、图像、地块、精灵、地图、字体、文本、HTML | core、plataforma |
| `src/mundo` | 游戏状态：对象（SoA）、玩家、背包、聊天、地图（分段在单独线程加载）；应用事件 | core、proto、recursos |
| `src/render` | SDL_GPU、图集（带 LRU 的 texture array）、高层图形 | core、recursos、SDL |
| `src/audio` | SDL3 设备与流：MP3 音乐（dr_mp3）、WAV 音效、环境音 | core、SDL |
| `src/ui` | 即时模式 UI（按钮、文本框） | render |
| `src/app` | 主循环、屏幕、窗口，以及每个玩法功能一个 `*_ui.cpp` | 全部 |

值得记住的几点：

- **Opcode：** 代码里用内部 id（`proto/opcodes.h` 的 `Srv`、`Cli`）。线上报文号来自
  `opcodes.cpp` 里的 `jp363` 表。
- **解码器：** `decodificar.cpp` 里的 `TABLA[]` 是函数指针数组，**顺序必须与 `enum class Srv`
  一致**。`static_assert` 只校验长度，不校验顺序。
- **事件：** `Evento`（`proto/eventos.h`）是 POD。类型在 `e.tipo`（枚举 `Ev`），数字放在
  `e.v[]` 里并用具名下标（`IT_GFX`、`PR_NUMERO` 等），文本在 `e.s[0..1]`，指向帧的 Arena。
  这些文本活不过当前帧。
- **`Escritor`：** 用 `cmd::...(tabla, ...)` 组装。使用其 `cuerpo()` 期间要保持它存活。
- **应用状态：** `App`（`app/app.h`）持有全部状态。自动化开关在 `App::aut`，在 `app.cpp` 里解析。
- **窗口：** `IdVentana` 在 `app.h`；名称、默认 rect 和 `abierta()` 在 `ventanas.cpp`。
  由 `pantalla_juego.cpp` 绘制。

### 做法：新增一个服务端包

1. `opcodes.h`：把 id 加到 `Srv` 的**末尾**，在 `CANTIDAD` 之前。`opcodes.cpp`：在 `jp363` 表里补
   线上号，在 `nombre_srv` 里补名称（顺序一致）。
2. `decodificar.cpp`：写解码函数（一行注释说明格式），并放到 **`TABLA[]` 的末尾**，
   位置与枚举一致。
3. `eventos.h`：加上需要的 `Ev` 值和 `v[]` 下标。
4. 在 `mundo.cpp`（游戏状态）或对应的应用层处理器里应用它。
5. 在 `tests/test_proto.cpp` 加解码测试，用真实字节，可通过实时控制命令 `traza on` 抓取。

### 做法：新增一个客户端命令

`opcodes.h` 里的 `Cli`（加到末尾）、`opcodes.cpp` 里的报文号、`comandos.h` 里一个 `inline` 函数，
以及 `test_proto.cpp` 里的字节测试。确切格式由服务端决定：
`servidor_local/l1j-jp/src/jp/l1j/server/packets/client/C_*.java`（服务端包看 `server/S_*.java`）。
**这是协议的唯一真相来源。**

### 做法：新增一个窗口或 UI 功能

新建 `src/app/<主题>_ui.cpp`（并加到 `CMakeLists.txt`）。然后：
- 在 `app.h` 加 `IdVentana`，在 `ventanas.cpp` 补名称和 rect；
- 加它的按钮（原版面板和文字按钮各一套）；
- 在 `pantalla_juego.cpp` 里调用它的 `dibujar_*` 和 `procesar_*`。

逻辑放自己的文件里；共享文件里只放挂钩。

### 做法：新增一个 settings.ini 选项

1. `src/plataforma/rutas.h`：在 `Config` 里加字段，带默认值和标明键名的注释。
   `rutas.cpp`：在 `aplicar()` 里读取，在 `escribir_config()` 里写出。
2. `src/app/ajustes_ui.cpp`：加到对应标签页的行（`si_no`、`campo` 或 `lista`）；
   数字在 `volcar()` 里校验。
3. 若不能热生效（只在启动时读取），让 `aplicar()` 比较后返回 `true`：
   提示会告诉玩家重启客户端后才生效。若能热生效但需要比复制 `a.cfg` 更多动作（调 SDL、音频等），
   就在 `aplicar()` 里做。
4. 标签文案写进 `src/i18n/catalogo.def`，五种语言；如果它是左列标签，
   还要加到 `tests/test_textos.cpp` 的清单里（需能塞进 210 像素）。
5. 在 README 的选项表里加一行。

## 4. 验证

- **测试：** `cmake --build --preset debug && LINEAGE_DIR=... build/debug/lin_tests`。
  大改动推送前再跑一遍 `debug-asan`。
- **对服务器实测：实时控制。** 客户端没有命令行参数。`debug` 版会开一个 socket
  （`LIN_CONTROL=/路径` 或 `$TMPDIR/lineage-control-<pid>.sock`），接收按行发送的命令
  （`ayuda` 会列出全部，README 里有表）。
  - **用 Python：** `herramientas/lin_ctl.py`：`c = Control.arrancar(config=...)`，然后
    `c("login ...")`、`c("personaje ...")`、`c("esperar ...")`、`c("captura ...")`、`c.cerrar()`。
    写好的实测脚本在 `herramientas/pruebas/`（`comun.py` 负责启动、进入、把角色送回原位并关闭；
    `servidor.py` 重启服务器并还原数据库，供会改库的测试使用）。`todas.py` 跑全部；
    加 `--servidor` 连房屋、城堡和攻城一起跑。**大改动推送前跑 `todas.py`
    （若动了那部分就加 `--servidor`）。** 新增测试：复制最接近的那个。
  - **从终端：** `herramientas/lin_ctl.py <socket> estado`，或进交互模式。
  - **总是先 `mudo on`**：否则会在用户机器上出声。
  - **总是以 `c.cerrar()`（或 `salir` 命令）结束**，否则进程会一直挂着。
  - **用 `esperar`**（等屏幕、包、html、窗口、对话、聊天），不要数帧。
  - **要点击某对象时先查位置：** `objetos` 给出屏幕坐标；`clic-objeto` 直接用它。
  - **`release` 不编译控制功能：** 有一道 CMake 步骤（`cmake/sin_control.cmake`）会拦住漏进来的代码。
- **跟踪**（控制命令）：
  - `traza on`：每个收发包，附前 16 字节；
  - `traza-html on`：HTML 页面及其数据；
  - `perf on`：性能；
  - `paquetes`：最近收到的包，不带跟踪。
- **同时开两个客户端**（组队、交易、血盟）：两个 `Control.arrancar` 用不同 `config`。
  用 `girar <0-7>` 让它们面对面。
- **数据库：** 要核实实际效果（物品、金币），用上面的 socket 查。
- **证据：** 每个交付项在 `docs/capturas/<n>_<主题>.png` 留截图（PNG，用
  `sips -s format png x.bmp --out y.png` 转换），并在 ENTREGABLES.md 里写一节：
  做了什么、怎么验证的（包、数据库、截图）以及“遗留或已知问题”。

## 5. 并行工作（多个智能体）

### Git

- `main` 始终可编译、测试通过。不要把半成品直接推到 main。
- 一个任务一个分支：`agente/<主题>`（如 `agente/clima`、`agente/windows-socket`）。
- 经常同步：`git fetch && git rebase origin/main`。完成后用 `gh pr create` 向 `main` 提 PR
  （描述写明：做了什么、怎么验证、还剩什么）。若没人评审，同一智能体可以在变基并通过测试后自行合并。
- **账号：始终用 `javiercorrea`。** 仓库属于这个账号，在里面做的一切都记在它名下：
  提交、推送、PR 和 issue。这台机器上还有其他身份（全局 git 配置、macOS 钥匙串、`gh` 当前账号），
  这里一律不用。
  - **提交：** 作者 `javiercorrea <58250+javiercorrea@users.noreply.github.com>`（该账号的 GitHub
    noreply 邮箱）。全局配置可能是别人：用 `git config user.email` 检查，若不符就用
    `git -c user.name=javiercorrea -c user.email=58250+javiercorrea@users.noreply.github.com commit ...`
    提交。
  - **推送：** 用仓库专用密钥走 SSH：远端 `origin` 是
    `git@github-personal:javiercorrea/lineage-cliente.git`（`~/.ssh/config` 里的 `github-personal` 主机）。
    不要把远端改成 HTTPS 或 `github.com`。
  - **`gh`（PR、issue）：** 当前账号可能不是本人（报 "must be a collaborator" 或
    "Repository not found" 就是这种情况）。用 `javiercorrea` 的 token 而不切换当前账号：
    `GH_TOKEN="$(gh auth token -u javiercorrea)" gh pr create ...`。
- 在同一台机器上并行且不互相踩：
  - `git worktree add ../cliente-<主题> -b agente/<主题>`；
  - 每个 worktree 用自己的 `build/`。
- **提交信息：** 西语、祈使句、带范围前缀：`social: contar miembros en la página del clan`。
- **版本：** 发布版本的 PR 在 `CHANGES.md` 最上方加一节（自上个 tag 以来合并的 PR）。合并后，
  在合并提交上打 `vX.Y.Z` 标签并推送：`release.yml` 会编译、发布（macOS、Windows、Linux），
  并把 `latest` 标签**移动**到该版本。`latest` 永远指向最新发布版本，也是 `instalar.sh` 下载的对象
  （README 里的 `curl ... | sh`）：不要手工移动或删除它，也不要在新版本之后补推旧版本标签
  （否则工作流会把 `latest` 往回挪）。

### 分工

- **领任务：** 在 GitHub 开或认领 issue（`gh issue create` / `gh issue edit --add-assignee @me`），
  带上所属领域的标签（`proto`、`render`、`ui`、`mundo`、`servidor`、`docs`）。
- **开工前：** 看一轮未关的 issue 和 `agente/*` 分支（`git branch -r`），避免重复劳动。
- **好的切分**（彼此几乎不冲突）：
  - **交付项 10 遗留：** 画面平移、装备音效与语音；
  - **可移植性：** Windows 与 Linux（`grep -rn MULTIPLATAFORMA`；README 里有表）；
  - **交付项 11：** 打包与其他协议版本（opcode 表见 `docs/analisis/opcodes`）；
  - **ENTREGABLES.md 中的遗留：** `S_Paralysis`、`S_Poison`、`S_CurseBlind`、传送标记、
    徽章选择器、联盟。

### 容易撞车的文件（以及怎么避开）

| 文件 | 为什么撞 | 怎么做 |
|---|---|---|
| `src/proto/opcodes.h/.cpp`、`decodificar.cpp`（`TABLA[]`） | 每个新包都会改 | 永远**加在末尾**；冲突时两边都保留，并核对 `TABLA[]` 顺序仍与枚举一致 |
| `src/proto/eventos.h` | `Ev` 值与下标 | 加在枚举末尾；下标用各自的前缀 |
| `src/app/app.h` | 状态与开关 | 新增字段收进该主题自己的 `struct` |
| `src/app/pantalla_juego.cpp`、`ventanas.cpp`、`app.cpp` | 挂钩点 | 只放一行调用；逻辑放 `<主题>_ui.cpp` |
| `CMakeLists.txt` | 源文件清单 | 一个文件一行，按字母序 |
| `ENTREGABLES.md`、`README.md`（选项表） | 文档 | 各人只改自己那一节或那一行；新选项行加在表尾 |

### 机器上的共享资源

- **服务器：** 只有**一台**本地服务器（端口 2000）和**一个**数据库。
  - 非必要不重启、不改库。需要重启就在 issue 里说一声。
  - 如果已经在跑（`lsof -i :2000`），不要再起一个。
- **账号：** 每个智能体用自己的账号，避免干扰别人的角色：`agente<N>`、`agente<N>b`……
  （会自动创建）。`prueba`/`prueba2` 是共享测试号；别把它们留在奇怪状态（不存在的地图、没血）。
- **`settings.ini`：** 是用户的。测试时用 `LIN_CONFIG=$TMPDIR/<智能体>.ini`。
- **临时文件：** 各自放自己的临时目录，不要直接丢到 `/tmp`。

## 6. 代码风格

- C++23，4 空格缩进，约 120 列。命名用西班牙语：函数和变量用 `minusculas_con_guion`，
  类型用 `PascalCase`，枚举与常量用 `MAYUSCULAS`。
- **注释：** 中文。说明**为什么**以及包的格式（如 `// S_Trade：s 交易对象`）。
  跟随改动周围代码的注释密度。
- **数据：** 热路径上不用继承和动态多态。用扁平数据、表驱动和自由函数。
- **依赖：** 只用 `cmake/dependencias.cmake` 里的（SDL3、stb_image、dr_mp3、doctest，版本固定）。
  没有充分理由不要加别的。
- **可移植性：** 平台特有的东西放在 `plataforma/` 和 `render/`。其他平台还缺的部分用
  `// MULTIPLATAFORMA: ...` 标出来。
- 动手之前先列出需要的文件，一次性读完。改完再跑测试。

## 7. 文档地图

| 文档 | 用途 |
|---|---|
| `README.md` | 编译、运行、操作、自动化开关 |
| `docs/DESCUBRIMIENTOS.md` | 关于数据、协议和服务端查到了什么，以及据此做的决策 |
| `ENTREGABLES.md` | 每个交付项的状态、验证与遗留 |
| `docs/analisis/PLAN_CLIENTE.md` | 完整计划、架构与预算 |
| `docs/analisis/PROTOCOLO_RED.md`、`docs/analisis/opcodes/` | 加密、各版本 opcode、格式 |
| `docs/analisis/scripts/` | 协议与原版客户端分析（Python；`requirements.txt`） |
| `servidor_local/` | 安装、启动与打补丁测试服务器 |
| `herramientas/prueba_login.py` | 用于调协议的最小 Python 客户端 |

## 智能体技能

### Issue 跟踪

GitHub 上 `javiercorrea/lineage-cliente` 的 issue，用 `gh`。见 `docs/agents/issue-tracker.md`。

### 分诊标签

默认五种角色（`needs-triage`、`needs-info`、`ready-for-agent`、`ready-for-human`、`wontfix`）。
见 `docs/agents/triage-labels.md`。

### 领域文档

单上下文：仓库根目录的 `GLOSSARY.md` 与 `docs/adr/`。见 `docs/agents/domain.md`。
