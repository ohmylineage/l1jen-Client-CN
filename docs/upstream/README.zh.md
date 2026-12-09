> **上游历史。** 这是 [javiercorrea/lineage-cliente](https://github.com/javiercorrea/lineage-cliente) 在本 fork 与其保持同步时的 README，留作参考。它描述的是上游状态（默认简单界面、JP 3.63c、先做 macOS、缺 Windows），**不再维护**。本 fork 的首页是[根目录 README](../../README.md)；最新的设置、操作与实时控制参考见 [../fork/REFERENCE.md](../fork/REFERENCE.md)。

# Lineage 客户端（C++23 + SDL3）

> **关于本 fork。** 这是 [javiercorrea/lineage-cliente](https://github.com/javiercorrea/lineage-cliente) 的 fork，为了能在 **Linux** 上再玩 Lineage 1。反正 token 也没更好的地方花，就做了——为了旧时光。*Por los viejos tiempos.*
>
> fork 加了什么：原生 Linux 移植（Vulkan/SPIR-V 着色器、忽略大小写的资源路径、Linux 服务器脚本）、更接近 2000–2008 原版的外观与手感（原版光标、增益图标、头顶血条、受祝福物品描边、固定 640×480 视图按 FSR/Anime4K/xBR/CRT 滤镜缩放到任意窗口），以及大量渲染与玩法修复。fork 的说明在 [docs/fork/](../fork/README.md)。原客户端的一切功劳归 Javier；本 fork 保持同一 GPL-3.0 许可。不含任何游戏资源——你需要自己的 Lineage 安装。

Lineage 1 的新客户端。它读原版游戏安装（abandonware）的资源，说 L1J 协议。实现了计划的**交付项 1 到 10**（`docs/analisis/PLAN_CLIENTE.md`）：登录、选角与创建角色、在世界中移动、聊天与状态、战斗、背包与物品、法术与 polymorph、NPC 与交易、魔法、社交（队伍、交易、血盟）与完整世界（区域音乐、音效、天气与传送点）。房屋、城堡与攻城、布告栏与邮件、玩家商店也在。

在 **macOS**（Apple Silicon，上游）与 **Linux**（Ubuntu 24.04 / Vulkan，本 fork）上测过。Windows 缺的东西在代码里用 `MULTIPLATAFORMA` 标记，并列在[下文](#windows-缺什么)。

![游戏，简单界面](../capturas/readme_game.png)

| 简单界面（默认） | 原版界面（F2） |
|---|---|
| ![状态与背包窗口](../capturas/readme_windows.png) | ![原版面板](../capturas/readme_game_original.png) |
| ![登录，简单界面](../capturas/readme_login.png) | ![登录，原版界面](../capturas/readme_login_original.png) |

| 选角 | 创建角色 |
|---|---|
| ![选角](../capturas/readme_character_select.png) | ![创建角色](../capturas/readme_character_create.png) |

更多文档，多为西班牙语（项目的工作语言）：

- **[ENTREGABLES.md](ENTREGABLES.md)：** 每个交付项的详细状态与证据。
- **[docs/DESCUBRIMIENTOS.md](../DESCUBRIMIENTOS.md)：** 关于格式、时间、绘制与服务器的发现，以及随之做的设计决定。
- **[AGENTS.md](../../AGENTS.md)：** 怎么在这个项目上干活，给人也给 agent，并行也行。

## 需求

### 需求（macOS）

- Xcode Command Line Tools（带 C++23 的 Apple Clang）
- CMake 3.25 以上与 Ninja：`brew install cmake ninja`
- 游戏安装（含 `Sprite*.pak`、`Tile.pak`、`Text.pak`、`map/`、`font/` 的目录）

### 需求（Linux）

测过 Ubuntu 24.04（Vulkan 显卡路径）。需要 `cmake`、`ninja-build`、C++23 编译器（测过 GCC 13）、Vulkan 驱动，以及 SDL3 的编译依赖（SDL3 由 CMake 下载）：`libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxi-dev libxfixes-dev libxss-dev libwayland-dev libxkbcommon-dev libasound2-dev libpulse-dev libdecor-0-dev libdrm-dev libgbm-dev libudev-dev`。`glslangValidator` 只在重新生成着色器时需要。本地服务器脚本用 apt 装 JRE 与 MariaDB。

SDL3 3.4.18、stb（`stb_image`、`stb_truetype`）、dr_mp3 与 doctest 在首次配置时下载（FetchContent，版本锁定）。其余不用装。

## 编译与测试

```sh
cmake --preset debug          # 或 release / debug-asan
cmake --build --preset debug
LINEAGE_DIR="/path/to/game" ctest --preset debug   # 没有 LINEAGE_DIR 时，需要资源的测试被跳过
```

| 程序 | 是什么 |
|---|---|
| `build/<preset>/lineage` | 游戏 |
| `build/<preset>/settings` | [设置编辑器](#设置编辑器) |
| `build/<preset>/explorador` | [资源浏览器](#资源浏览器) |
| `build/<preset>/lin_tests` | 测试 |

### 打包与发布（macOS）

- **本地：** `herramientas/empaquetar_macos.sh [版本]` 打 `Lineage.app` 与 `Lineage Settings.app`（通用二进制：arm64 与 x86_64，ad hoc 签名，内含 `datos/`），留下 `dist/Lineage-VERSION-macos.dmg`。
- **GitHub 上：** 推 `v*` tag（`git tag v0.1.0 && git push origin v0.1.0`）会跑 `.github/workflows/release.yml`：测试、`.dmg`，以及带它和自动生成说明的 GitHub release。手动跑（Actions > Release）只把 `.dmg` 作为 artifact 给出。
- **尚未公证：** macOS 会警告无法验证开发者；第一次要右键应用并选"打开"。不含游戏资源：在设置里选游戏目录。

## 本地测试服务器

全部开发与测试都针对本地服务器；真实的私有服务器从不碰。每个服务器在自己的目录里有 `instalar.sh`（一次）、`arrancar.sh` 与 `detener.sh`。

| 目录 | 服务器 | 端口 | 协议 |
|---|---|---|---|
| `servidor_local/` | L1J-JP 3.63c（测试的参照） | 2000 | `jp363` |
| `servidor_classic363/` | l1j-en/classic，3.63 分支（[说明](../../servidor_classic363/README.md)） | 2001 | `jp363` |
| `servidor_classic/` | l1j-en/classic（3.0 英文 / US 2009） | 2002 | `s3ep1` |
| `servidor_380/` | L1JGO-Whale（3.80C） | 7001 | `tw380` |

```sh
servidor_local/instalar.sh    # 一次：下载服务器并在 MariaDB 里建库（端口 3307）
servidor_local/arrancar.sh    # 启动 MariaDB 与服务器（Ctrl+C 停止）
servidor_local/detener.sh     # 停止 MariaDB
```

`servidor_local/instalar.sh` 修好了那个 2013 服务器在新 Java 与 MariaDB 上要的东西：

- 把 MySQL 5.1.25 驱动换成 5.1.49；
- 加上 Java 不再自带的 JAXB；
- 对 `0000-00-00` 日期用 `zeroDateTimeBehavior=round`；
- 以英文语言与 `Asia/Tokyo` 时区启动；
- 修好库里的非法行（`corregir_db.sql`）。

账号在首次登录时自动创建（用户 = 密码）。

`herramientas/prueba_login.py` 是一个最小的 Python 客户端：走登录、角色列表、创建与进入游戏，打印每个包。便于调试服务器或协议。

## 运行

```sh
build/debug/lineage
```

客户端**没有命令行参数**：一切来自 `settings.ini`（`~/Library/Application Support/Lineage/LineageCliente/settings.ini`）与界面。

- **游戏目录：** 首次启动用原生对话框选，之后保存（`juego=`）。
- **服务器：** 在登录菜单里选。`settings.ini` 里每行一个：

  ```ini
  servidor=Local test|127.0.0.1|2000|jp363|account
  servidor=Other|play.example.com|2000|s3ep1|
  servidor_elegido=Local test
  ```

  字段是名字、host、端口、协议版本（`jp363`、`s3ep1` 或 `tw380`）与在该服务器上最后用的账号。密码不保存。旧的 `settings.ini`（`host=`、`puerto=`…）会自动转换。

### 设置编辑器

`build/<preset>/settings` 用带页签（游戏、界面、音频、服务器、角色）的表单改 `settings.ini`，不碰文本文件。它用与游戏相同的简单界面，写同一个文件，并在保存前校验数字字段。角色页里可以删某角色保存的快捷键与快捷栏，并重置窗口位置。`--config=路径` 编辑另一个文件。

在游戏关闭时运行：游戏也会保存 `settings.ini`，可能覆盖你的修改。

| 界面页 | 服务器页 |
|---|---|
| ![设置编辑器，界面页](../capturas/readme_settings_editor.png) | ![设置编辑器，服务器页](../capturas/readme_settings_servers.png) |

### 语言

界面有**西班牙语、英语、葡萄牙语、德语与法语**。在设置编辑器（界面页）或用 `settings.ini` 的 `idioma=es|en|pt|de|fr` 选。没有值时跟随系统语言，不是这五种就退回英语。游戏在启动时应用；编辑器选了就立即切换。

| Español | Português |
|---|---|
| ![西语登录](../capturas/readme_login_es.png) | ![葡语登录](../capturas/readme_login_pt.png) |

| Deutsch | Français |
|---|---|
| ![德语登录](../capturas/readme_login_de.png) | ![法语登录](../capturas/readme_login_fr.png) |

- **到目前为止译了什么：** 登录、选角与创建角色、设置编辑器。游戏内窗口还没迁移，保持现有文本。服务器发的文本按到达的显示。
- **翻译**在 `src/i18n/catalogo.def`，每个文本一行带五种语言。测试检查每个文本都有五种且各自 `%d` / `%s` 一致。
- **字体：** 界面文本用 [Departure Mono](https://departuremono.com/)（SIL OFL 1.1，见 `licencias/DepartureMono-OFL.txt`），因为游戏的位图字体只有 ASCII 与韩文。它嵌在二进制里以 11 px 绘制，其像素网格正好落在屏幕上，没有平滑。CP949 文本（服务器来的韩文）仍用原版字体。`tools/generar_fuente_ui.py` 重新生成嵌入数据（需要 `fonttools`）。

### 设置参考

这些都能在编辑器里改；多数也能在游戏里改。

| 键 | 含义 |
|---|---|
| `juego` | 游戏目录 |
| `servidor`, `servidor_elegido` | 服务器列表与选中的 |
| `idioma` | 界面语言；空 = 系统的 |
| `ventana` | 窗口尺寸（`宽x高`），关闭时保存 |
| `zoom` | 游戏倍数；0 = 自动 |
| `ui_simple` | `1` 简单界面，`0` 原版面板（F2） |
| `vista` | `fija`（默认）：固定 640×480 视图，如原版，缩放到窗口；`amplia`：视图随窗口与倍数增长 |
| `escalado` | 缩放固定视图用的滤镜：`entero`（最近邻）、`xbr`、`fsr`（默认）、`crt`、`anime4k`（Shift+F5） |
| `texto_hd` | `1`（默认）：界面文本在缩放滤镜之后按输出分辨率绘制（任何倍数都清晰，字形与布局相同；docs/fork/hd_text.md）；`0` 像素文本画进 640×480 帧。实时：`texto-hd on|off` |
| `fuente_original` | `1`（默认）用游戏 `font/eng.fnt` 的 ASCII 文本；`0` Departure Mono |
| `lista_sprites` | 明文 `list.spz` 的路径（你自己的副本；从不随包分发）。它补上 `datos/sprite_table.txt` 缺的 gfx。空 = 游戏目录里的 `list.spz` 或 `spritelist/list.spz`（若有） |
| `hd` | 放大版界面包目录（`img_<id>.png`、`tbt_<id>.png`，原尺寸 4 倍）；空 = 关 |
| `camara_a_saltos` | `1` 相机跟走路帧，如原版（F4） |
| `sombra_personajes` | 压暗站在树影里的角色（Shift+F4） |
| `pantalla_completa` | 游戏全屏（1）或无边框窗口（0，默认）。Alt+Enter 切换 |
| `mostrar_fps` | 右上角显示每秒帧数与每帧毫秒（Shift+F3） |
| `efecto_luz` | 黑暗的夜晚与地牢，带角色、NPC 与物品的光 |
| `efecto_agua_tinte`, `efecto_agua_ola` | 水下蓝染与波浪 |
| `efecto_infravision` | 精灵的绿视觉与黑暗精灵的暗视觉 |
| `opacidad_ventanas` | 窗口背景不透明度（0–255） |
| `volumen_musica`, `volumen_efectos` | 音量（0–100） |
| `chat_con_enter` | `1` 回车开聊天行，`0` 一直可打字 |
| `barra_personaje` | 自己角色头上的 HP/MP 条 |
| `texto_dano` | 自己角色头上飘的伤害与 "Miss" |
| `globos_comic` | `1` 说话与喊话用头上的圆角轮廓（选项里也叫 "Speech balloons"），`0` 纯文本 |
| `compensar_ataque` | 立刻显示自己的挥击，不等服务器回显 |
| `logo` | 简单登录界面的 PNG，见下 |
| `atajos`, `barra` | F5–F12 的法术与快捷栏，按角色（栏内页用 `/` 分隔） |
| `ventanas` | 保存的窗口位置 |
| `paginas_barra` | 快捷栏页数，1–9（默认 3） |
| `autobuffs` | 按角色的自动增益：开关与六个法术（`名称:1\|43,42,0,0,0,0`） |
| `ms_mantener_tecla` | 1–0 按住多久后对自己施治疗或增益，150–1000 ms（默认 300） |
| `usar_autobuffs`, `usar_autopocion` | `0` 完全隐藏并关闭自动增益或自动药水（默认都是 `1`） |
| `autopocion` | 自动药水按角色：开关与 HP 阈值百分比（`名称:1,60`；默认关且 60%） |

**自定义登录 logo（简单界面）：** `logo=my_logo.png`，带透明的 PNG，最大 2048×2048，可用绝对路径或相对 `settings.ini` 目录。它被缩到 560×190 内（最好就按这个尺寸提供，因为缩放不平滑）。没有 logo 或读不了时，标题以文本显示。

## 操作

**F1** 在游戏里显示所有按键。窗口快捷键跟原版客户端：Ctrl+I 背包、Ctrl+A 状态、Ctrl+S 魔法、Ctrl+C 社交、Ctrl+V 选项、Ctrl+Q 重启/退出、Ctrl+H 帮助（简单界面也有 Alt+I/C/S）、Ctrl+P 截图、Ctrl+1..8 = F5..F12（快捷格）、Alt+F10 = F10。
原版界面还有：Ctrl+T 聊天尺寸（4 档）、Ctrl+O 聊天调色板、Ctrl+X 攻击模式（同 /pk）、仅 GM 的 Ctrl+Y / Ctrl+Z（选目标，发 opcode 83；Z 重复）。

### 界面与视图

- **F2：** 在简单界面（默认：一条文本条带，带聊天、输入与 ASCII 条，以及文本状态窗口）与带图像的原版面板之间切换。登录、选角与创建也一样：简单界面下它们是文本框（列出所有角色及其数据；删除要确认）。
- **F3：** fps、每帧 CPU（平均、最差帧与解码）、最差帧的分配、实例数、绘制调用、对象与位置。
- **F4：** 原版界面里，捡起旁边地上的一件物品（如原版客户端）。简单界面里：相机，"smooth"（默认：跟连续位置，角色居中）或 "stepped"（如原版：跟走路帧，每次 ¼ 格）。
- **Shift+F3：** 右上角的每秒帧数与每帧毫秒，开关。
- **Alt+Enter：** 全屏或窗口。窗口无系统边框：顶部条拖动窗口，其按钮最小化与关闭（macOS 上在左边，如系统）。全屏没有条。
- **Shift+F5：** 循环固定视图的缩放滤镜（整数、xBR、FSR、CRT、Anime4K）；聊天行会报新的。
- **Shift+F4：** 压暗或是不压暗站在树影里的角色（默认压暗）。
- **Shift+F12：** 保存 `captura.bmp`。
- **Shift+点世界：** 转身不走路（为了面对某人，例如交易）。
- **窗口尺寸：** `vista=fija` 时 640×480 视图缩放到任意窗口尺寸（拖窗口边框调整），倍数键不生效。
- **Ctrl/⌘ + 与 Ctrl/⌘ −：** 放大与缩小（整数倍；缩小看更多地图）。
- **Ctrl/⌘ 0：** 自动倍数，能放下 640×480 的最大。
- **游戏视图（`vista=amplia`）：** 随窗口适应。放大看更多地图，面板在底部居中。登录与选角界面保持 640×480。
- **窗口：** 拖标题栏移动（位置会保存）。打开时找空位；重叠时点击把其一到前面，只有它收鼠标。也可以用按钮打开：原版面板的，或聊天右边的文本按钮（简单界面）。
- **选项** 里有界面、相机、阴影、FPS 计数、全屏、光与水效果、精灵视觉、窗口不透明度、倍数、音乐与效果音量，以及窗口位置的 "Reset"。
- **登录的欢迎文本与服务器公告：** 换行适配；滚轮或 Page Up / Page Down 滚动。
- **Esc：** 登录时退出。

### 移动

- **走：** 按住左键朝指针走，或用方向键（组合走斜向）。
- **门：** 点门开关（角色走过去）。关着的门挡路。
- **传送点：** 进地牢或上楼梯，用方向键朝入口走，或正好点它。
- **屋顶与树：** 进屋或在树后经过时，盖住角色的东西变半透明并显示其轮廓。
- **换角色：** Exit > "Character select"。

### 战斗

- **攻击：** 点怪并按住。角色走过去并按攻击动画的节奏打，即使相机移动、指针已不在它上面（按下时锁定目标）。松手停止。目标名字变黄。
- **A**（聊天关闭）：持续攻击目标，或指针下的怪，直到它死、你用方向键走，或点别处。
- **强制攻击：** Ctrl+点击（或 ⌘+点击）攻击 NPC、其他玩家或别人的宠物与召唤。普通点击只打怪；变身的玩家仍算玩家。
- **PK 模式：** 聊天里 `/pk` 切换（右上角红色 "PK" 标记）：点其他玩家即攻击，不用 Ctrl。这是客户端的；服务器决定攻击算不算（安全区不造成伤害）。
- **没有精灵的怪：** 本安装缺的显示为品红块，可像别的怪一样攻击。gfx 未知的玩家也显示同样的块，但普通点击不攻击。
- **死亡时：** 出现带 **Restart** 按钮的提示，发 `C_Restart`。
- **状态效果：** 中毒（绿）、冰冻（灰）、失明（黑屏但自己除外）、麻痹/睡眠/眩晕/束缚时顶部提示（不能动也不能做）。

### 物品

- **Ctrl+I（或 Alt+I）：** 开关背包（原版客户端的快捷键是 Ctrl+字母）。
  - 显示原版图标（`N.tbt`）、悬停时的名字、带 "E" 的已装备物品与重量。
  - 双击使用物品：装备或卸下武器防具、喝药水。
  - 把物品拖出窗口丢在地上。
  - **物品详情：** 悬停显示名字，若已鉴定还有属性（伤害或防御、材质、重量、附魔、可用职业、属性加成、MR、抗性…）。否则显示 "Unidentified"。
  - **对另一物品用的卷轴**（鉴定、附魔武器或防具）：双击卷轴，再点物品；Esc 取消。
  - **垃圾桶**（背包右下）：把物品拖上去销毁，用于不能丢也不能卖的。总是先问：成堆时问几个，单个时确认。服务器拒绝已装备与不可删除的。
- **地上物品：** 点一个捡起；远的话角色走过去。悬停显示名字。
- **给物品：** 把背包物品拖到 NPC 或宠物上；成堆时问几个。
- **1..0（或 Alt+1..Alt+0），仅简单界面：** 快捷栏（底部中央）。把法术（从 Alt+S）或物品（从 Alt+I）拖到格上。点格、或按它的数字、或 Alt+数字就使用；右键清空；格间拖动是移动。中键点格选中（金框），中键点角色或怪就用选中的法术；按住则每次等待结束重复（物品每半秒）。指针下没有东西时等同该格的键（带目标的法术等点击）。页码旁的一个点表示选中的格在别的页。法术格
  （快捷栏与 F5–F12）显示到下次法术的等待：缩小的阴影与剩余秒数。按角色保存。
  快捷栏有页（默认 3；选项里的 "Hotbar pages"）：右边的翻页器（上箭头、数字、下箭头），或栏上的滚轮，换可见页，按键、点击与拖动都作用于它。选中的格从任何页都有效。按住 1–0 对一个非攻击的带目标法术（治疗、增益）过一会儿会对自己施放（300 ms；选项里的 "Hold 1-0 to self-cast"）并按住时重复；轻点仍等目标点击。
- **自动增益：** 栏右侧六个绿格。把增益拖进去（从 Alt+S 或从栏里的格；攻击与无时长的法术会被拒），拖动排序，右键清空。打开上面的 "Auto" 后，每个在其效果结束（或剩不到 2 s）时再放一次，从左到右一次一个，只在你没走、没打、没在放别的时。默认关；按角色保存。发的包与手动施放相同。
- **自动药水：** 按角色，在选项里（"Auto potion"、"Auto potion when"）或设置工具里。HP 低于阈值（默认 60%）时，上一瓶的延迟一过就喝治疗药水：先浓缩、再古代、再普通，每个家族里按缺口选颜色（大缺口透明、中等橙、小缺口红）。HP 旁的 "Pot<60%" 显示开着（红色：没有药水）。自动增益右边的药水按钮快速切换：Off -> 30 -> 60 -> 80 -> 90 % -> Off。

### 魔法

- **Ctrl+S（或 Alt+S）：** 法术窗口（点击施放；指针在某法术上时 F5–F12 把它分配给该键）。
- **F5–F12：** 放分配的法术（按角色保存）。带目标的法术等点击目标；右键取消。
- **学魔法：** 在魔法导师（Talking Island 的 Gereng…），"Learn magic" 打开列表：点选并 OK 购买。法术书在神殿里双击使用。

### NPC 与交易

- **点 NPC：** 走过去并对话（其页在左上出现；Esc 关闭）。在商店或仓库：点击加 1，Shift+点击加 10，右键减；OK 确认。
- **修武器：** 在铁匠处，修理链接显示损坏的武器与费用；点击修理。
- **宠物与召唤：** 列表在快捷栏左边，带其生命。点名字打开其命令菜单（攻击、防守、原地…）；"Bag" 显示其背包，点击使用或装备其中的物品。选了 "Attack" 后，下一次点击选它的目标。
- **玩家商店**（在市场房间）：点卖家（坐着、头上有标题）显示其卖与买；点一行问几个。`/shop 标题` 开自己的：点背包物品设价；"Open" 打开，再 `/shop` 关闭。
- **村庄布告栏：** 点布告栏：主题、阅读、"Write" 发帖（300 adena），作者可删自己的。
- **邮件：** `/mail`（Inbox、Clan 与 Saved；"Write" 给某角色 50 adena，或给整个血盟）。

### 聊天与社交

- **聊天：**
  - **回车打开聊天行**（底部显示 "Enter: chat"）。输入，回车发送并关闭；Esc 清空并关闭。关闭时键是动作（1–0 用快捷栏）。选项里 "Chat: Always typing" 回到一直可打字，快捷栏在 Alt+数字；
  - 面板上的滚轮，或 Page Up / Page Down，看更早的消息；
  - 前缀：`!` 喊、`&` 全局、`$` 交易、`@` 血盟、`#` 队伍、`%` 联盟、`*` 聊天组、`"名字 文本` 私聊。
- **Ctrl+A（或 Alt+C）：** 开关状态窗口（若都开着，在背包左边）。
- **社交**（按钮，或原版面板上的那个）：队伍、交易与血盟，带按钮与说明。服务器的问题（邀请、交易或血盟请求）以 **Yes/No** 出现（回车/Esc）。
- **交易：** 站在对方旁边并面对。把背包物品拖到窗口（或交易开着时双击），双方同意后 OK。
- **队伍：** 左侧中部，其他成员的列表带其生命；队长有 "*"。
- **名字：** 玩家的颜色随阵营渐变：0 为白，经浅蓝到蓝（16000 以上），经粉到红（−16000 以下）。称号在上方，带其 `\fX` 颜色，血盟徽章在左。宠物与召唤在名字上方显示主人（"Andromeda's"）。
- **玩家商店：** 标题在卖家头上、无背景，光标是钱币。商店价格每三位一个点（10.000）。
- **标记：** `/bookmark 名字` 保存此处（若地图允许），`/delbookmark 名字` 删除。有标记时，传送卷轴与 Teleport 会问目的地。
- **聊天命令：** 不是命令的都进聊天。

| 区域 | 命令 |
|---|---|
| 队伍 | `/invite 名字`、`/party`、`/leave`、`/kick 名字` |
| 交易 | `/trade` |
| 血盟 | `/clan 名字`（创建；王子带 30000 adena）、`/join`（面对王子）、`/pledge`、`/leaveclan`、`/banclan 名字`、`/emblem`（上传示例徽章） |
| 玩家 | `/title [名字] 称号`、`/who [名字]`、`/exclude 名字`（屏蔽或解除；不带名字：列表） |
| 好友 | `/buddy`、`/addbuddy 名字`、`/delbuddy 名字` |
| 聊天组 | `/chatparty`、`/chatoutparty`、`/chatbanish 名字` |

### 声音

区域音乐、动画音效与环境音。音乐与效果音量在**选项**里。

## 实时控制（测试与截图；仅开发版）

`debug` 与 `debug-asan` 版本（CMake 选项 `LIN_CONTROL`）开一个 Unix domain socket 并接受单行命令。`release` 版本不含：它若混进来，CMake 步骤（`cmake/sin_control.cmake`）会失败。

- **socket：** `$LIN_CONTROL`，或 `$TMPDIR/lineage-control-<pid>.sock`。启动时打印路径。
- **回复：** 每个以 `ok` 或 `error <原因>` 结尾。
- **等待：** 需要等东西的命令（`login`、`personaje`、`esperar`、`captura`）在发生或超时时回复，不阻塞游戏。
- **编码：** 文本以 CP949 收发，同游戏。
- **`LIN_CONFIG=/tmp/x.ini`**（仅开发）：用另一个 `settings.ini`，以免覆盖用户的，也为了同时跑多个客户端。

| 命令 | 做什么 |
|---|---|
| `ayuda` | 列出命令 |
| `estado`、`objetos [半径]`、`inventario`、`html`、`ventanas`、`grupo`、`chat [n]`、`paquetes [n]` | 查询：画面、视图与角色（以及攻城）、附近对象（id、名、gfx、格、精灵状态、文件别名、表行与屏幕位置）、物品、带链接的 NPC 页、打开的窗口（以及可移动窗口在哪）、队伍、聊天、最近的包 |
| `login <账号> <密码> [服务器]`、`personaje <名>`、`crear <名> <职业>` | 进入（等角色列表或进入游戏） |
| `decir "文本"` | 如同在聊天里输入（含 `/` 命令与 GM 的 `.`） |
| `hablar <对象>`、`atacar <对象>`、`parar`、`clic-objeto <对象> [右]` | `<对象>`：id、`#gfx` 或名字的一部分（最近的） |
| `accion <链接>`、`responder si\|no\|"文本"`、`cantidad <n>` | NPC 页、服务器问题、数量对话框 |
| `usar <物品> [sobre <物品>]`、`soltar`、`dar <物品> <对象>`、`borrar`、`lanzar <法术> [对象]` | 物品与法术 |
| `girar <0-7>`、`ofrecer <物品>`、`aceptar-intercambio`、`cancelar-intercambio` | 两个客户端之间的交易 |
| `abrir\|cerrar inventario\|estado\|hechizos\|opciones\|social\|salida\|teclas` | 窗口 |
| `clic <x> <y> [右\|中]`、`arrastrar x1 y1 x2 y2`、`mantener x y frames`、`tecla <名>`（`ctrl+`、`alt+`、`shift+`）、`texto "..."`、`ctrl on\|off`、`shift on\|off` | 原始输入（逻辑坐标） |
| `esperar pantalla=\|paquete=\|html=\|ventana=\|dialogo=\|chat=\|frames=\|ms= [plazo=ms]` | 等某事而不是数帧（`paquete=` 与 `chat=` 也算上次命令之后到的） |
| `captura <路径.bmp>`、`mudo on\|off`、`traza on\|off`、`traza-html on\|off`、`perf on\|off`、`depuracion on\|off`、`salir` | 截图与调试 |
| `forzar-hora <秒 0-86399>\|off` | 为测试固定一天的时间，供光照与环境音 |
| `rueda <x> <y> <步>`、`barra-pagina [n]` | 滚轮；可见快捷栏页（不带 `n` 则报告） |
| `tecla-mantener <1-0> <ms>` | 按住某数字键（也可 `alt+1`…）那么久，用于按住自施放 |

`herramientas/lin_ctl.py` 可在终端里用（`lin_ctl.py <socket> estado`，或交互式），或作为模块写测试。

**在线测试**（`herramientas/pruebas/`）：

- 每个主题一个：登录、移动、聊天与状态、战斗与法术、背包、装备、NPC、布告栏与邮件、拍卖、社交（两个客户端）；
- **会改并重启本地服务器的：** 房屋、城堡与战争。它们用 `herramientas/pruebas/servidor.py` 自行恢复。

```sh
herramientas/pruebas/todas.py /tmp/test.ini /tmp/screenshots              # 不留改动的
herramientas/pruebas/todas.py /tmp/test.ini /tmp/screenshots --servidor   # 全部
herramientas/pruebas/npc.py /tmp/test.ini /tmp/screenshots                # 只跑一个
```

测试用的 `settings.ini` 需要 `juego=`。每个测试把角色放回原处，并即使失败也关闭自己的客户端。例如 `subastas.py` 的开头：

```python
c = Control.arrancar(config="/tmp/test.ini")
c("mudo on"); c("login prueba2 prueba2"); c("personaje Charla")
c("hablar Auction"); c("esperar ventana=subastas")
c("captura /tmp/auctions.bmp"); c.cerrar()
```

## 资源浏览器

```sh
build/debug/explorador --juego="$LINEAGE_DIR" --gfx=0 --accion=3   # ←/→ gfx，↑/↓ 动作
build/debug/explorador --juego="$LINEAGE_DIR" --png=814            # 单张图（--img=N）
```

在参考菱形上显示某 gfx 的 8 个方向。它曾被用来标定精灵锚点。

## 结构（面向数据设计）

代码里的标识符与注释是西班牙语。

| 模块 | 内容 |
|---|---|
| `src/core` | 类型、`Arena`（按帧线性分配）、`MapaHash`（开放寻址）、`TablaSoa`（列式表，带末项交换删除）、`AnilloBytes`（无锁 SPSC 队列）、限界二进制读取器 |
| `src/plataforma` | 内存映射文件、TCP socket 与配置。只有这个模块、`render` 与 `audio` 依赖系统或 SDL |
| `src/i18n` | 界面语言：文本目录与 `tr()` |
| `src/proto` | 加密、各协议版本的 opcode 表、用函数指针表的解码器（包 → POD `Evento`）、命令与网络线程（读与写） |
| `src/recursos` | `.idx/.pak`（在 `SpriteNN.pak` 里按名字哈希查找）、`Text.pak` 的 DES、`.img`/`.png`（含混淆的 PNG）、`.til`、`.spr`（合成帧）、精灵表、`.s32`、`eng.fnt`/`kor.fnt` 字体与界面字体、文本表 |
| `src/mundo` | SoA 对象表、玩家状态、地图段与批量事件应用。插值位置与动画帧是时间的纯函数。`chat.h`：固定大小的环形日志、气泡、带 `string-e.tbl` 的服务器消息与频道前缀 |
| `src/render` | SDL_GPU：*texture array* 里的图集、带 radix sort 的绘制列表与**每帧一次实例化绘制**；整数缩放 |
| `src/audio` | SDL3 设备与流：MP3 音乐（dr_mp3）、WAV 效果、环境音 |
| `src/ui` | 即时模式 UI：图像按钮（N/N+1）、文本框、简单界面控件 |
| `src/app` | 主循环、各界面（登录、角色、创建、游戏）与每个游戏功能一个 `*_ui.cpp` |
| `tools/` | `settings.cpp`（设置编辑器）、`explorador.cpp`（资源浏览器）、`generar_fuente_ui.py`（嵌入字体）、`generar_iconos.py`（`datos/iconos/` 里的图标与 `.icns`） |
| `tests/` | doctest：core、加密（向量来自 `docs/analisis/scripts/lineage_proto.py`）、DES、协议、真实资源、对服务器的地图、世界、聊天、字体与文本 |
| `datos/` | `sprite_table.txt`（来自 l1j-client 的精灵动作表，GPLv3；本安装只有加密的 `list.enx`）与界面字体 |

## 已知问题

- **换字体后文本溢出，部分已修。** Departure Mono 每个字母 7 px，原版是 6。F1 帮助窗口、选项窗口、编辑器的按钮与标签、登录标签已调整为放得下（编辑器的标签在 `tests/test_textos.cpp` 里校验）。其余游戏内窗口还没有逐个检查。
- **翻译不全：** 游戏内窗口还没译（[语言](#语言)），译文也没有母语者复核。

| F1 帮助 | 法语编辑器 |
|---|---|
| ![F1 帮助窗口，已适配](../capturas/readme_fixed_help.png) | ![法语设置编辑器，已适配](../capturas/readme_fixed_editor_fr.png) |

## Windows 缺什么

`grep -rn MULTIPLATAFORMA` 会列出代码里的位置。

| 位置 | 缺什么 |
|---|---|
| `src/render/gpu.cpp`、`src/render/shaders/` | Linux：已做。GLSL 着色器由 `herramientas/compilar_shaders.sh` 编成 SPIR-V（Vulkan）；Metal 保留 MSL。Windows：还需要 DXIL/HLSL（D3D12），或用同一份 SPIR-V 的 Vulkan |
| `src/plataforma/archivo_mapeado.cpp` | Windows：`CreateFileMappingW` / `MapViewOfFile`，以及 UTF-8 → UTF-16 路径（`_wfopen`）。当前是 `#error` |
| `src/plataforma/socket.cpp` / `socket.h` | Windows：Winsock2（`WSAStartup`、`closesocket`、`SOCKET` 类型）。当前是 `#error`。Linux 已覆盖（POSIX 与 `MSG_NOSIGNAL`） |
| `src/plataforma/archivo_mapeado.cpp`（`ruta_real`） | Linux：已做。路径忽略大小写解析（`Sprite.pak`、`map/`、`Music1012.mp3`…） |
| `CMakeLists.txt` | MSVC：等价选项已就位，未测。`.app` / `.exe` / AppImage 打包（交付项 11） |
| `servidor_local/*.sh` | Linux：已做（apt：`default-jre-headless`、`mariadb-server`；`comun.sh` 按系统选二进制）。Windows：服务器自带的 `.bat` |

## 许可

格式代码是读 l1j-client（GPLv3）写的，`datos/sprite_table.txt` 也来自那个项目，所以本客户端必须按 **GPLv3** 分发（[LICENSE](../../LICENSE)）。界面字体 Departure Mono 是 SIL Open Font License 1.1（`licencias/DepartureMono-OFL.txt`）。不含游戏资源：从用户的安装里读。
