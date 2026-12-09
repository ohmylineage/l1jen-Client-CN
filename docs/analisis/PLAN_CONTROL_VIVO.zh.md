# 计划：去掉参数、登录里的服务器列表，以及用于测试的实时控制

**状态：** 已完成（2026-10-31），除了把其余在线测试也改成脚本（第 4 步：已有 `herramientas/pruebas/subastas.py`）。细节见 `ENTREGABLES.md` 的"无参数：登录里的服务器与实时控制"一节。

目标：
1. 客户端不再需要 `--某` 形式的参数，服务器也一样。一切来自 `settings.ini` 与界面本身。
2. 登录界面有一个下拉菜单，列出 `settings.ini` 里登记的服务器。
3. 测试使用**实时**接口——Unix domain socket——给已在运行的客户端发命令并查询状态。
4. 该接口只在开发版里编译（`#if LIN_CONTROL`）。最终版不含它：连代码和 socket 都没有。

---

## 1. 现状

- **53 个参数** 在 `iniciar_app`（`src/app/app.cpp`），另有 3 个服务器与游戏目录的，在 `cargar_config`（`src/plataforma/rutas.cpp`）。此外，`settings.ini` 的任何键都能以 `--键=值` 传入。
  - **服务器与目录：** `--juego`、`--host`、`--puerto`（以及按通用规则的 `--protocolo`、`--usuario`、`--clave`）。
  - **用户与调试：** `--ventana=AxB`、`--perf`、`--depuracion`、`--mudo`。
  - **打开窗口：** `--inventario`、`--estado`、`--hechizos`、`--opciones`、`--teclas`、`--social`、`--salida`。
  - **自动化（约 40 个）：**
    - `--auto`、`--personaje`、`--crear`、`--clase`；
    - `--captura*`、`--salir`；
    - `--decir`、`--pulsar`、`--arrastrar`、`--mantener*`、`--medio`、`--ctrl`；
    - `--hablar`、`--npc-accion`、`--tienda*`、`--cantidad`、`--aceptar`；
    - `--atacar`、`--lanzar`、`--usar*`、`--soltar`、`--dar`、`--borrar`、`--recoger`；
    - `--pasos`、`--ruta`、`--girar`、`--ofrecer`、`--forma`、`--destino`、`--subir`、`--alt`；
    - `--reiniciar*`、`--captura-proyectil`。
- **环境变量：**
  - `LIN_CONFIG`（另一个 `settings.ini`）；
  - `LINEAGE_DIR`、`LINEAGE_HOST`、`LINEAGE_PORT`；
  - `LIN_TRAZA`（包）、`LIN_HTML`（页）；
  - `LIN_ATLAS_PAGINAS`、`LIN_ATLAS_TAM`。
- **自动化** 是结构体 `Automatizacion`（`app.h`）。在 **16 个文件的约 114 处**（`a.aut.*`）被查询：每个系统每帧检查"有没有我要做的事"，计时以帧为单位（`--captura-espera`、`--pulsar` 的 `_`、每 180 帧一次的 `--arrastrar`）。
- **根本问题：** 测试是盲写。
  - 得猜窗口会在第几帧打开。机器速度不同（60 或 120 fps）。
  - 来得过早的点击会毁掉测试（布告栏与房屋名就出过）。
  - 不看截图或跟踪就看不到状态。
  - 每个测试都新起一个客户端并重做登录（约 5 s）。
- **服务器：** `settings.ini` 里的 `host`、`puerto` 与 `protocolo`。opcode 表在启动时选定（`app.cpp`），连接在点 "login" 时打开（`iniciar_login`）。

---

## 2. `settings.ini` 与登录里的服务器

### 格式

每行一个服务器，顺序即菜单里的顺序：

```ini
servidor=Local de pruebas|127.0.0.1|2000|jp363
servidor=Otro|play.ejemplo.com|2000|s3ep1
servidor_elegido=Local de pruebas
```

- **字段：** 名字、host、端口与协议，用 `|` 分隔。名字不能含 `|`；这个分隔符允许名字里有空格。
- **`servidor_elegido`：** 最后使用的那个。连接时保存。
- **迁移：** 若 `settings.ini` 有 `host=`/`puerto=`/`protocolo=` 且没有 `servidor=`，转换成 `servidor=Servidor|host|puerto|protocolo` 并按新格式保存。
- **一个都没有**（首次启动）：加 `Local|127.0.0.1|2000|jp363`。
- **代码里：** `Config` 把 `host`、`puerto` 与 `protocolo` 换成 `std::vector<Servidor>` 与选中索引。`guardar_config` 每服务器写一行。

### opcode 表在连接时选

今天只在启动时选一次。改为在 `iniciar_login` 里、`a.red.iniciar(...)` 之前调 `tabla_opcodes(servidor.protocolo, a.op)`。协议不存在时，登录显示 "Unknown protocol version" 而不是关掉客户端。

### 登录界面

- **服务器菜单：** 一个新的控件 `ui::desplegable`，在 `src/ui/`。
  - 未展开显示选中的；展开时列表在最上层（`nivel_ventana`）。点击选择，Esc 关闭。
  - 菜单下面小字显示选中项的 `host:puerto · protocolo`。今天这在简单 UI 的页脚。
- **"Reducida" = 简化 UI**（已确认）。两个界面都放：简单界面在账号上方一行 "Server"；原版在 59.img 框上方，下面 `host:puerto protocolo`。
- **密码**（已确认）：`settings.ini` 的 `clave=` 不再读写。账号按服务器记忆（`servidor=` 的第五个字段），在成功进入时保存。
- **编辑服务器列表** 不在本计划：靠编辑 `settings.ini`。以后需要的话，在同一登录页做 "Add / Edit"。

---

## 3. 实时控制（仅开发版）

### 编译

- **CMake 选项** `LIN_CONTROL`，在 `debug` 与 `debug-asan` 预设里为 `ON`，`release` 为 `OFF`。定义 `LIN_CONTROL=1` 或 `0`。
- **`src/app/control.cpp`** 只在 `LIN_CONTROL` 下编译，与它替代的 `Automatizacion` 表一样。其余代码里的钩子放在 `#if LIN_CONTROL` 之间。力求少（§3.4）。
- **防泄漏检查：** 一个 CMake 步骤（或 `release` 预设的测试）用 `strings` 在最终可执行文件里找 socket 的文本（`"lineage-control"`）。找到就失败。

### socket

- **Unix domain socket**（`AF_UNIX`、`SOCK_STREAM`）。macOS、Linux 与 Windows 10（1803）或更新都有（`afunix.h`）。代码相同，只在 include 与 `closesocket` 上用 `#ifdef _WIN32`。`MULTIPLATAFORMA`。
- **路径：** 定义了 `$LIN_CONTROL` 就用它；否则 `$TMPDIR/lineage-control-<pid>.sock`。启动时打印（`Control en vivo: /路径`），让多客户端测试知道该找谁。
  - macOS 路径限 104 字节：放不下就提示并不打开。
- **权限：** `0600`，仅本人。只本地：不开 TCP 端口。
- **不新开线程：** socket 与连接非阻塞，每帧一次在 `frame_juego` 开头检查（`poll`，或带 `O_NONBLOCK` 的 `accept`/`recv`）。命令在主线程、网络事件与绘制之间跑，无锁。可同时多连接（最多 4 个）。
- **关闭时：** 删除 socket 文件。

### 协议：文本行

一行一个请求；回复是以 `ok` 或 `error <原因>` 结尾的行。数据是空格分隔的 `键=值`；带空格的值加引号。

```
> estado
pantalla=juego personaje=Charla mapa=4 x=33421 y=32826 hp=995/995 mp=211/211 nivel=81
ok
> hablar Auction
ok
> esperar ventana=subastas 5000
ok
> clic 300 101
ok
> esperar html=agsel 3000
ok
> captura /tmp/x.bmp
ok
```

需要等待的命令（`esperar`、`login`、`entrar`）不阻塞游戏：连接进入"等待"，在条件满足或超时的那个帧回复。

### 命令

每条替代今天的一个或多个参数。

| 组 | 命令 | 替代 |
|---|---|---|
| 会话 | `login [服务器] 用户 密码`、`personaje <名>`、`crear <名> <职业>`、`salir`、`volver-login` | `--auto --usuario --clave --personaje --crear --clase --salir` |
| 原始输入 | `clic x y [右\|中]`、`arrastrar x1 y1 x2 y2`、`mantener x y ms`、`tecla <名>`（可带 `ctrl+`、`alt+`、`shift+`）、`texto "..."` | `--arrastrar --mantener --medio --pulsar --ctrl --alt` |
| 游戏 | `decir "..."`、`mover x y`、`ruta 0123`、`girar d`、`atacar <名\|#gfx>`、`lanzar <法术> [目标]`、`recoger` | `--decir --pasos --ruta --girar --atacar --lanzar --recoger` |
| NPC 与交易 | `hablar <名>`、`accion <链接>`、`tienda <行:N...>`、`cantidad N`、`responder 是\|否\|"文本"` | `--hablar --npc-accion --tienda --cantidad --aceptar` |
| 物品 | `usar <物品> [sobre <物品>]`、`soltar <物品>`、`dar <物品> <给谁>`、`borrar <物品>`、`ofrecer <物品>` | `--usar --usar-sobre --soltar --dar --borrar --ofrecer` |
| 窗口 | `abrir <inventario\|estado\|hechizos\|opciones\|social\|teclas\|salida>`、`cerrar <...>` | `--inventario --estado ...` |
| 查询 | `estado`、`objetos [半径]`、`inventario`、`ventanas`、`html`、`chat [n]`、`paquetes [n]` | 截图与 `LIN_TRAZA` 来观察 |
| 等待 | `esperar pantalla=X\|ventana=X\|html=X\|paquete=OPCODE\|chat~"文本"\|objeto=名 [ms]` | `--captura-espera` 与 `--pulsar` 的 `_` |
| 截图 | `captura <路径.bmp> [区域 x y w h]` | `--captura --captura-pantalla --captura-proyectil` |
| 调试 | `traza on\|off`、`html-traza on\|off`、`perf on\|off`、`depuracion on\|off`、`mudo on\|off`、`ventana AxB`、`config 键=值` | `LIN_TRAZA`、`LIN_HTML`、`--perf`、`--depuracion`、`--mudo`、`--ventana` |

- **没有对应命令的**，因为它们是为某次测试临时加的快捷（`--reiniciar-atributos`、`--tienda-propia`、`--subir`、`--forma`、`--destino`、`--captura-proyectil`）：用上面的命令做（点窗口、`accion`、`decir "/shop ..."`），必要时加个小命令。
- **查询** 返回今天靠看截图猜的东西：位置、生命、打开的窗口、带链接的 HTML 页、带 id 与名的物品、附近对象的 id/gfx/名/屏幕位置。这样测试就能点对象所在处，不用固定坐标。

### 与游戏怎么接（那 114 个 `a.aut.*`）

思路是把方向反过来：
- **今天：** 每个系统每帧问"自动化要不要我做什么？"
- **改为：** `control.cpp` 调用界面用的同一批函数：
  - `activar`（`npc_ui`）、`dar_item` 与 `borrar_item`（`cantidad_ui`）；
  - `enviar_chat`、`abrir_pagina`、`responder_pregunta`、`elegir_personaje`；
  - 输入队列（把点击与按键注入 `EntradaFrame`，同今天的 `--arrastrar`）。

后果：
- 大多数 `a.aut.*` 消失。今天内部、但需要的函数在 `app.h` 里声明，如 `adena_inventario`。
- `#if LIN_CONTROL` 之间只剩少数钩子：
  - 帧开头的 socket `poll`；
  - `leer_entrada` 里的输入注入；
  - 为 `esperar` 的事件通知（画面、窗口、HTML 页、收到包、聊天行）。
- **事件通知** 是函数 `control_evento(App&, const Evento&)`，由 `app.cpp` 里分发事件的同一个循环调用。另加切屏时的 `control_pantalla(App&)`。
- **自动应答**（`--aceptar`、`--cantidad`）变成显式：`esperar pregunta` 然后 `responder 是`。这样测试能看到服务器问了什么。

### 测试侧工具

`herramientas/lin_ctl.py`，无依赖，两种用法：
- **终端里：** `lin_ctl.py /路径.sock estado`，或交互式，一行一个命令。
- **作为模块** 写 Python 测试：

  ```python
  c = Control.arrancar(config="...", juego="...")  # 启动客户端并读 socket 路径
  c.login("prueba2", "prueba2")
  c.personaje("Charla")
  c.hablar("Auction")
  c.esperar(ventana="subastas")
  c.clic_en_objeto(...)
  ```

今天靠手重复的在线测试（布告栏、邮件、房屋、攻城…）变成 `herramientas/pruebas/` 的脚本，可重复跑。

---

## 4. 哪些仍留作参数或环境变量

- **最终版：** **没有任何参数。**
  - 游戏目录用首次启动的对话框选，同今天。
  - 服务器在登录里选。
  - 窗口尺寸在关闭时存进 `settings.ini`（`ventana=AxB`）；今天不存。
  - `LINEAGE_DIR`、`LINEAGE_HOST` 与 `LINEAGE_PORT` 去掉；有菜单就不需要。
- **开发版（`LIN_CONTROL`）：**
  - `LIN_CONFIG`：另一个 `settings.ini`。socket 存在之前就需要，以免覆盖用户的，也为了同时跑多个客户端。
  - `LIN_CONTROL`：socket 路径。
  - `LIN_ATLAS_*`（图集内存测试）：留作开发变量。
- **测试（`lin_tests`）：** 仍用 `LINEAGE_DIR`。它是另一个可执行文件，不变。

---

## 5. 顺序

每步都可编译、测试通过，且客户端可用。

1. **`settings.ini` 里的服务器：** 新格式与迁移、连接时选 opcode 表、登录里的下拉。测试：读写格式（`tests/test_core.cpp`）。
2. **实时控制基础：**
   - `LIN_CONTROL` 选项、socket 与行协议；
   - `estado`、`login`、`personaje`、`decir`、`clic`、`tecla`、`texto`、`esperar`（画面与包）、`captura`、`salir`；
   - `lin_ctl.py`。

   测试：`release` 可执行文件里的 `strings` 命令。
3. **实时控制，游戏层：** 其余命令与查询，调界面的函数。
4. **改测试：** 用 `lin_ctl.py` 重写一些已做过的在线测试（布告栏、邮件、房屋、宫内大臣），验证够用。
5. **删旧的：**
   - 53 个参数、`Automatizacion` 结构与 `a.aut.*`；
   - `cargar_config` 的 `--键=值`；
   - `LINEAGE_HOST` 与 `LINEAGE_PORT`。

   并更新：
   - `AGENTS.md`：现在怎么测；
   - `ENTREGABLES.md`；
   - `DESCUBRIMIENTOS.md`。
6. **保存窗口尺寸** 到 `settings.ini`。

**规模：** 第 1 步与第 2 步各一次会话；第 3 步一到两次；第 4、5 步各一次。

---

## 6. 风险与未决

1. ~~"精简登录"~~ 与 ~~密码~~：已确认（§2）。
3. **并行 agent：** `AGENTS.md` 描述用参数的测试，其他会话在（例如 3D 分支）。
   - 迁移期间参数与控制并存（第 5 步最后）。
   - `agente/modelos-3d` 分支合并时要更新其脚本。
4. **Windows 与 `AF_UNIX`：** 需要 Windows 10 1803 或更新。若要更旧的系统，同一协议可走 named pipe；不在本计划。
5. **会等待的命令：** 无期限的 `esperar` 可能挂住测试。全部带期限（默认 10 s）并回 `error plazo`。
