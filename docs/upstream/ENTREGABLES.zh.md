# 交付项 1–10：状态与验证

全部在 macOS 26.5（Apple Silicon，120 Hz 屏）上针对本地 L1J-JP 3.63c 服务器（`servidor_local/`）测过，用的是 Lineage Justice 安装。截图在 `docs/capturas/`，用 README 里的自动化选项生成。

## 交付项 1：登录界面 ✅

![登录](docs/capturas/1_login.png)

**能用：**
- `814.png` 背景：在 `Sprite00.pak` 里是混淆的（`\x89PNX` + 链式 XOR），按名字哈希选包。
- `59.img` 框与 Login/Change/New/Exit 按钮（`53/65/55/57.img`，带 N+1 高亮图）。
- `Text.pak` 里 `intro-e.tbl` 的欢迎文本，用 DES 解出。
- 原版字体 `eng.fnt`。
- 账号与密码框，带光标与星号，Tab 与 Enter。
- 连接：不加密的初始包、密钥派生与双向加密。
- 版本、登录。服务器错误（账号/密码、账号使用中）与公告窗口。

**已验证：**
- 对服务器真登录，用 `LIN_TRAZA=1` 跟踪。
- 用与客户端原版一致的 Python 实现向量测加密。
- 用标准向量测 DES。
- `.pak` 与 `814.png` 对真实文件测过。

**待办：**
- "Change" 与 "New" 什么都不做：L1J 自己建账号。
- 登录音乐（`lin_audio`，交付项 10）。
- 选项（交付项 10）。

**登录的简单 UI**（`ui_simple=1`，一贯的那个；F2 回到原版）：
- 深色背景、上方 logo，中间带 Account、Password、Login 与 Quit 的框；下方是服务器。
- **自有 logo：** `settings.ini`（或 `--logo=`）里的 `logo=`：带 alpha 的 PNG，最大 2048×2048，绝对路径或相对 `settings.ini` 目录，缩到 560×190 内。没有 logo 或读不了时，文本显示 "LINEAGE"（并在日志里提示）。
- 截图：`docs/capturas/1_login_simple.png` 与 `1_login_logo.png`。

## 交付项 2：选角与创建角色 ✅

![选角](docs/capturas/2_seleccion.png) ![创建](docs/capturas/2_creacion.png)

**能用：**
- **选角：**
  - `815.png` 背景与 4 个槽，带按职业与性别的 PNG 动画（位置见 `sdl_animate_button.cpp`）；
  - 选中的槽会动；空的写 "New Character"，悬停时动；
  - 面板显示名字、血盟、职业、阵营、HP、MP、AC、等级与 6 项属性；
  - 进入、返回与删除按钮，以及分页。
- **创建：**
  - `824.img` 背景、7 个职业与 2 个性别（带图的单选）、动画预览；
  - 属性带 +/− 按钮与剩余点数；
  - `C_CreateChar.java` 的规则：每职业的最小与最大，总和 75；
  - 名字与服务器的错误消息。

**已验证：**
- 在真实服务器创建了 "Exploradora"（NEWCHARWRONG 2 + NEWCHARPACK），并出现在列表里。
- 列表与服务器发的吻合。
- `S_CharPacks` 的解码测试。

**动画的光晕**（以前：选中角色后面一个暗圆盘）：
- PNG 动画在黑底上带一个 0x01 到约 0x40 的渐变光晕，原版把它加到背景上。以前只去掉黑与近黑，渐变其余部分是不透明的。
- **现在**（`quitar_fondo_negro`）：从纯黑出发，遍历与它相连的暗像素，每个转成与其亮度成正比的 alpha，颜色补偿过；绘制时等于加到背景上。图形内部的暗部（暗色版本）保持不透明。用截图与测试验证。

**简单 UI**（`ui_simple=1`；F2 回到原版）：
- **选角：** 列出所有角色（名字、等级、职业、血盟）与空槽里的 "+ New character"；右侧是选中者的动画与数据；Enter、Delete（要再点一次："Sure?"）与 Back。
- **创建：** 左边职业与性别；属性带 −/+、剩余点、名字，右边动画；Create 与 Back。
- 截图：`docs/capturas/2_seleccion_simple.png` 与 `2_crear_simple.png`。

**待办：**
- 翻页箭头（`1765/1767.img`）在本安装里看不到：缺找它们的新名字。
- 原版界面删除不确认（简单界面确认）。
- 简单界面的创建与删除只用自动化测过，没手动测。

## 交付项 3：进入游戏，移动 ✅

![游戏](docs/capturas/3_juego.png) ![走路](docs/capturas/3_juego_caminando_depuracion.png)

**能用：**
- **地图：**
  - `.s32` 的等距地面（64×64 段按需加载）；
  - `Tile.pak` 的半 tile；
  - 地图物体（树、篱笆、石头）按深度排序。
- **角色与 NPC**（S_CharPack）：
  - 从 `.spr` 合成的精灵；
  - 按武器的走或静止动作，8 个方向，带动作表与阴影；
  - `$N` 名字从 `desc-e.tbl` 解出（如 "Red Key Quest'Tio"）；
  - 韩文名字用 `kor.fnt`（"도도로도"）。
- **世界物体：** 出现、插值移动与消失（S_MoveCharPacket、S_RemoveObject、S_ChangeHeading）。
- **自身移动：**
  - 按住点击或方向键；
  - 本地预测与 `C_MoveChar` 到服务器；
  - 用 `.s32` 属性的第 0 位做碰撞；
  - 格子被阻就转向。
- **退出：** 离开时发 `C_QuitGame`，让服务器存位置。
- **最小 HUD：** HP、MP、等级、AC 与最后几条聊天。

**已验证：**
- **对服务器移动：** 用 `--pasos=4`，客户端从 (32691, 32864) 朝方向 3 发了 4 个 `C_MoveChar`，库里变成 (32695, 32868)。服务器每次登录把角色放回 (32691, 32864)，因为地图 2005 有点重启位置（`RestartLocationTable`）。
- **步的节奏：** 自身一步 672 ms（640 × 1,05，同原版）。正好 640 ms 时，L1J 的反加速器（`AcceleratorChecker`、`CheckStrictness=102`）把每步都算太快：连续 10 步就显示 "Overspeed detected" 并断开。已验证：非 GM 角色连续 40 步，最小间隔 674 ms，没有提示。
- **平滑相机与连续步：**
  - **以前：** 一切按 640×480 绘制，相机取整像素。世界以 1 px 的不规则节奏跳进，角色相对地面 ±1 px 抖动，每步晚一帧开始并带停顿。
  - **现在：**
    - 画在"640×480 × 窗口整数倍"的纹理里，分数位置取最近整像素：画面清晰，相机以 1/倍数 px 前进；
    - 投影与插值用 `double`，因为坐标（约 32 000）在 `float` 里丢约 0,2 px；
    - 步与步相接，每个从上一个结束处开始；
    - 走路动画拉伸到一步时长。
  - 用倍数 ×3 连续 12 步**实测**：相机在 1050 帧里移动 996 帧，每次 1/3 px，步间无断点，发包间隔 666–676 ms，服务器无提示。
- **怪物与 NPC 的移动：**
  - **`sprite_table.txt` 解析器的错误（影响所有动画）：**
    - 一个散落的后缀（`4>`、`6!`）吃掉下一帧的第一个数字并让动作错位（哥布林走路变成 15 s）；
    - `110 N` 被当作整个精灵的速度用 1000/N 公式，但它只是后面那些动作的速度，且每 tick 是 960/N ms（同服务器的 `spr_actions`）；
    - 时长为 0 的帧算成 1 tick。
  - **结果：** 服务器 `spr_actions` 的 9837 个动作里，客户端 5882 个时长相同，44 个只差 1 ms 取整，28 个真的不同（版本间精灵不同），3883 个不在 l1j-client 的表里。
  - **一步时长：** 每个对象用它精灵及其武器的走路动画，haste 时 ×3/4、减速 ×4/3。以前固定 640 ms，怪走过格子后要停到下一步。精灵不在表里就用 640 ms。
  - **不跳：** 早于一步结束到达的移动从插值位置继续（`O_XANT/O_YANT` 列为 `double`）。
  - **步间不闪：** 走路动画多走四分之一步，因为下一个包常晚几毫秒。
  - 用 GM 召唤（`.spawn`）的 10 个怪**实测**：步长与服务器一致（哥布林 760 ms、兽人 800、兔 960、kobold 1280、蛙 1440）。帧间最大位移 0,57 px，没有超过 4 px 的跳，约 25 000 个有移动的帧里 1 次短停顿。
- **走路帧本身就带前进：**
  - **`.spr` 做什么：** 身体相对起始格前进 0、¼、½、¾ 格。
    - 人物（`3225-*.spr`，gfx 0 的别名）脚水平前进 0、12、24、36 px。
    - 怪同理（蛙、哥布林、兽人、兔），按各自帧数。
  - **错误：** 客户端还插值了位置，于是身体每步走将近 2 格，结束时又回到真实位置。就是"走远了又退回来"那步。
  - **现在：**
    - 精灵在步内画在起始格（`origen_paso`），动画完成其余，如原版，脚固定在地面；
    - 连续位置留给相机、绘制顺序、名字与气泡。
  - **相机：**
    - 默认平滑：自己的角色用 `fraccion_frame` 补偿以居中；
    - F4 时"跳格"：跟帧，每次 ¼ 格。
  - **已验证：** 对服务器 4 步无提示，以及一张步中间的截图，角色居中。
- **可放大视图：**
  - **逻辑尺寸：** 游戏内是 窗口 ÷ 倍数（最小 640×480），倍数用 Ctrl/⌘ +/−/0 调（`settings.ini` 的 `zoom`）。
  - **布局：**
    - 原版面板在底部居中，状态窗口靠右边缘；
    - 地面、地图物体（周围加载更多段）与角色裁剪按视图尺寸计算。
  - **游戏外：** 登录与选角仍是 640×480 居中。
  - **实测**（Release，Retina 1600×900）：
    - 自动倍数（×3）：1008×551 逻辑、3830 个实例、0,78 ms CPU；
    - 倍数 ×2：1512×827 逻辑、6681 个实例、每帧 1,57 ms CPU；
    - 两种情况都是 1 次绘制调用、120 fps。
  - **服务器限制：** `PcRecognizeRange=-1`（当前配置）时，L1J 只发原版屏幕内的角色与 NPC。视图很大时地图完整，但远处角色要靠近才出现。本地服务器可在 `config/server.properties.xml` 里调大。
- **`.s32` 的方向与阻塞位：** 在地图 2005 的 35 段上对服务器地图（`maps/2005.txt`）比较过。
  - 按"y 在外、x 在内"读，组合干净：可走 tile 31 ↔ 属性 4/4 在 63 341 格，阻塞 tile 0/16 ↔ 属性第 0 位有效的格。
  - 相反方向会把可走与阻塞混在一起。
  - 测试 `Mapa 2005` 要求首段至少 95% 吻合。
- **精灵锚点：** 用浏览器标定；脚在菱形中心（`docs/capturas/explorador_gfx0.png`）。
- **性能（Release，F3 overlay）：**
  - 2088 个实例时**每帧 0,50 ms CPU**，预算 2 ms；
  - **每帧 1 次绘制调用**；
  - 1 页图集；
  - 120 fps（vsync）。

**待办或已知：**
- **地图物体与角色的顺序**（以前：每个部件按自己那一行，于是树后的角色会画在树冠上）：
  - **现在：** 一个物体的每个部件按该物体在其屏幕列及相邻列（±3 格，`COLUMNAS_BASE`）里的脚排序。树冠用树干那行，长墙用它自己那段。同一行里高的部件在前，角色最后。
  - **已验证** 用 `--ruta` 在起点那棵树：在后面树冠挡住角色；在前面角色压住树干。有对真实 `.s32` 的测试。
  - **待办：** 在有房子与大墙的区域与原版对比。
- **贴地的部件**（以前：树的阴影和一些沙地画在角色之上）：
  - **现在：** 层 ≤ 15 的部件（`CAPA_MAX_SUELO`：阴影、沙、花）与地面一起画，在所有竖起来的东西之下，也不计入物体的脚。地图 2005 里 1–9 层约 36 000 个，10–15 层几乎没有；竖起来的物体从第 16 层开始。
- **半透明阴影**（以前：不透明的黑斑）：
  - **数据：** 每个 tile 的类型字节有位 0x04（类型 0x06/0x07），所有树的阴影都有（地图 2005 第 8 层的 15 996 个部件），竖起来的几乎没有（35 395 个里 1 个）。其像素都是深灰或黑。
  - **现在：** 这些 tile 以 50% alpha 解码（`ALFA_TRANSLUCIDO`）并与地面混合。
  - **阴影里的角色：** 把阴影画在角色上会把身体高出阴影的部分也压暗。改为：所在格子有阴影的角色被画暗（×150/255）。F5 关闭（`settings.ini` 的 `sombra_personajes`）。无法从数据与原版对比。
  - **已验证：** 起点那棵树旁 F5 开关的截图：阴影里变暗，外面不变。有对真实 `.s32` 的测试。
- 光与夜：后来做的，见 [PLAN_LUZ_AGUA.md](docs/analisis/PLAN_LUZ_AGUA.md)（夜晚、地牢、光、水、精灵视觉与醉酒）。
  与 `efecto_luz=0` 比黑暗的成本，倍数 1 的 2560×1654 视图，每帧 CPU：夜里有人烟处（37 240 个实例），优化版 2,08 对 1,69 ms，`debug` 里 9,13 对 6,18 ms；地牢里 2,98 对 2,80 与 5,44 对 4,30。每帧无分配。一秒五个样本：基值在跑与跑之间会变，所以要看差值。屏上 fps 计数：Shift+F3（`luz_contador_fps.png`）。
- 一次性动作（攻击、受伤）会保存并播放，但战斗是交付项 5。
- 性能：见[性能](#性能)一节（一个线程预取、图集 LRU 替换与零分配测试）。

## 交付项 4：聊天与状态 ✅

![聊天](docs/capturas/4_chat.png) ![状态](docs/capturas/4_estado.png)

**能用：**
- **原版底部面板：** `1028.img`（条）、`1042.img`（聊天）、`1019.img`（F5–F12 键）与 `1039.img`（输入），位置同 l1j-client。
  - EXP（`1029`）、HP（`1030`）与 MP（`1031`）条：按数值裁剪，标签始终可见。
  - AC、阵营、重量与食物的格子。
- **聊天：**
  - 记录是 256 行固定大小的环，加消息不分配内存；
  - 行按面板宽度换行，不切开韩文字符；
  - 面板上滚轮或 Page Up / Page Down 滚动；
  - 输入框始终有焦点，如原版：输入，Enter 发送，Esc 清空；
  - 原版前缀选频道：`!` 喊、`&` 全局、`$` 交易、`@` 血盟、`#` 队伍、`%` 联盟、`*` 聊天组、`"名字 文本` 私聊；
  - 每个频道有自己的颜色；
  - 普通聊天与喊话在说话者头上出现 5 s。
- **服务器消息：**
  - `S_ServerMessage` 与 `S_BlueMessage` 用 `string-e.tbl`（id = 行号）组装：`%0`/`%1` 换成参数，`$N` 换 `desc-e.tbl`；
  - `\fX` 颜色码去掉，第一个给整行上色；
  - 显示系统消息（`S_SystemMessage`）、服务器公告与 NPC 说的话（`S_NpcChatPacket`，`$N` 已解）。
- **实时状态：**
  - `S_OwnCharStatus`、`S_HPUpdate`、`S_MPUpdate`、`S_Exp`、`S_Lawful`、`S_SpMr`、`S_OwnCharAttrDef`、`S_OwnCharStatus2` 与 `S_PacketBox`（重量与食物）更新玩家状态（`EstadoJugador`，计划里的 "Player" 模块）；
  - EXP 百分比用 `ExpTable.java` 的表。
- **状态窗口（Alt+C）：** 显示名字、职业、等级、EXP、HP、MP、6 项属性、AC、MR、SP、阵营、4 项元素抗性、重量与食物。用边框的 X 关闭。

**已验证：**
- **两个客户端对话**（`4_chat.png` 是 A 看到的，`4_estado.png` 是 B 的），两个账号同时连本地服务器：
  - B 说 "Hola A, subo de nivel"，A 回 "Te leo, B"：各自在记录里与对方头上看到。
  - 喊话：以橙色 `<Charla> ...` 到达。
  - B（GM）的全局：A 收到黄色 `[******] ...`。
  - A（1 级）的全局：服务器回消息 195，显示为 "You do not have the ability to use global chat."。
  - 私聊：B 看到回显 `-> (Prueba) ...`，A 收到粉色 `<- (Charla) ...`。5 级之前服务器回消息 404（"A character below level %0 cannot whisper..."）。
- **状态实时更新：** B 输入 `.level 12`（服务器的 GM 命令）。不出游戏，条与状态窗口变成 12 级、HP 20/142、MP 2/33 与 AC 9，回复随后由 `S_HPUpdate` 到达。
- 进入时服务器发的 3247 与其 `string-e.tbl` 行吻合（"Inform the creation of the clan!" ↔ 血盟を創設して…お知らせ）。
- 两个完整客户端在对话期间以 ASan + UBSan 运行，无报告。
- **性能（Release，F3 overlay）：** 面板、聊天与状态窗口都开着时，每帧 0,52 ms CPU、1 次绘制调用、120 fps。

**简单 UI（默认；F2 切到原版面板）：**
- **显示什么：** 底部一条全宽深色条，只有文本：5 行聊天、`> ` 输入行与一行状态带 ASCII 条（`Lv 1 [--------] 0.00%  HP [########] 14/14  MP [...]  AC  Lawful  Weight  Food`）。状态窗口（Alt+C）是带 `[x]` 的文本框。
- **共享的：** 聊天（记录、滚动、输入、前缀）与状态窗口内容在两种模式下相同；只是画在哪、怎么画不同（`AreaChat`、`Vista::panel_y`）。条带比原版面板矮，游戏区更大。
- **已验证** 对服务器在 853×551 与 640×480：状态行在高数值（12 级、HP 34/142）下也放得下，`--ui_simple=0` 时原版面板不变。截图：`docs/capturas/4_ui_simple.png`。

**重做测试：**
- 本地服务器里 `Charla`（账号 `prueba2`）仍是 GM：`characters.access_level = 200`。所以能用 `.level`。
- 命令：
  ```sh
  build/release/lineage --juego="$LINEAGE_DIR" --usuario=prueba2 --clave=prueba2 --auto --personaje=Charla --crear \
      --estado --decir="Hola A" --decir=".level 12" --decir="&Global" --decir='"Prueba psst' \
      --captura=b.bmp --captura-espera=1500 --salir &
  build/release/lineage --juego="$LINEAGE_DIR" --usuario=prueba --clave=prueba --auto --personaje=Prueba \
      --decir="Te leo, B" --captura=a.bmp --captura-espera=600 --salir
  ```

**待办或已知：**
- **状态窗口：** 本安装里没找到原版的确切图。用通用边框 `4131.img`，内容写在上面。
- **颜色：** 各频道的颜色是近似的。`\fX` 用原版真实调色板（`mundo/chat.cpp`，见 DESCUBRIMIENTOS.md）；称号按段绘制，聊天取第一个给整行。
- **文本输入：** 只收 ASCII。要打韩文还缺输入法 UTF-8 → CP949 的转换。
- **面板还没做的：**
  - 滚动箭头与放大聊天的按钮（`1045`–`1056`）是无功能的图；
  - F5–F12 什么都不做（那随快捷项在交付项 6 来）；
  - 没有按频道的过滤，原版在选项里配。
- **血盟与队伍聊天：** 能发也解（类型 4、11、13、14），但没能测，因为还不能建血盟或队伍。

## 交付项 5：战斗 ✅

![战斗](docs/capturas/5_combate.png) ![死亡](docs/capturas/5_muerte.png)

**能用：**
- **攻击：**
  - 按住点到角色上即锁定目标（名字变黄）；
  - 远则走过去；近边就发 `C_Attack`（op 68：id、目标的 x、y），自身攻击动画立即开始；
  - 服务器的回显不重启它；
  - 节奏是精灵攻击动画时长 × 1,05，因为服务器的反加速器也管攻击（`CheckAttackInterval`）。
- **攻击包：** `S_AttackPacket`、`S_AttackMissPacket`、`S_AttackPacketForNpc` 与 `S_UseAttackSkill`/`S_UseArrowSkill`（op 142：动作、攻击者、目标、命中与方向）驱动攻击者的动画。
- **伤害：**
  - 命中时，目标在攻击的命中帧播放受伤动画（精灵表的 `!` 后缀，现在会保存）；
  - 服务器不给攻击者发目标受伤的 `S_DoActionGFX`，所以客户端由命中推出。
- **死亡：**
  - `S_DoActionGFX` 8 或 `S_CharPack` 的状态 8 让对象变尸体，死亡动画停在最后一帧，直到服务器移除；
  - 尸体不再对动作有反应。
- **自身死亡：** 出现 "You have died." 与 **Restart**，发 `C_Restart`（op 71），丢弃已知对象，等服务器重发场景。
- **血条：** 画在 HP 已知的对象上（`S_HpMeter`，op 128）。

**对服务器已验证：**
- **杀一只怪**（兔，gfx 998）：
  - 10 个 `C_Attack`，间隔至少 841 ms（动画 800 ms × 1,05），反加速器无提示；
  - 动作 8 的 `S_DoActionGFX` 与 `S_Exp`：角色从 0 到 5 经验，再到 10（在刚重启的服务器上重复过）。
- **死与重开：**
  - 两只主动的蜥蜴人（`.spawn 45144`）杀了 Prueba；提示出现，HP 0/14（`5_muerte.png`）；
  - 用 `--reiniciar`，5 s 后发出 `C_Restart`，服务器回 `S_HPUpdate`、`S_MapID`、自身的 `S_CharPack` 与可见对象（循环重复了 3 次）。
- **看别人打：** 怪对其他角色的攻击被处理，其 HP 实时下降。
- **Sanitizers：** 测试在 ASan + UBSan 下通过。

**待办或已知：**
- **怪的血条：** L1J-JP 3.63c 不发（`S_NPCPack` 带 0xFF，`S_HpMeter` 只发队伍与宠物）。
- **伤害：** 服务器只说中没中，不给数字，所以没有伤害数字。
- **距离：** 后来解决；见下文"弓箭攻击"。
- **战斗音效：** 随音频在交付项 10。
- **死亡提示：** 不是原版对话框。
- **非怪 NPC：** 点它们也算"攻击"（服务器不对其造成伤害）；与 NPC 对话在后续交付项用 `C_NPCTalk`。
- **本地服务器里：**
  - Charla 因测试停在 70 级；
  - 重启了服务器以清掉召唤的蜥蜴人。

## 交付项 6：背包与物品 ✅

![背包](docs/capturas/6_inventario.png) ![战利品](docs/capturas/6_botin.png)

**能用：**
- **背包（`mundo/inventario.h` 的 `Inventario`，按 id 的列式表）：**
  - 由 `S_InvList`（op 180，一个包多个事件）填充，`S_AddItem`（63）、`S_DeleteInventoryItem`（148）、`S_ItemName`（195）、`S_ItemAmount`/`S_ItemStatus`（127）与 `S_ItemColor`（144）更新；
  - 服务器在名字后加 " ($9)"（武器）或 " ($117)"（防具）就是已装备。
- **窗口（Alt+I，`app/inventario_ui.cpp`）：**
  - 6×7 格，原版图标，滚轮滚动；
  - 数量、已装备的 "E" 标记与悬停时解出的 `$N` 名字（受祝福黄色，诅咒红色）；
  - 下方重量；
  - 双击发 `C_UseItem`（op 44：id + 0）：装备或卸下、喝；
  - 把物品拖出窗口在自己格子上发 `C_DropItem`（op 54）。
  - 简单 UI 里用与状态窗口同样的文本框（`ui::ventana`）。
- **图标：** 各 SpriteNN.pak 里的 `N.tbt`（2180 个文件）。格式同带透明的 tile，但没有类型字节（`decodificar_tbt`）。
- **地上物品：**
  - 以 `S_DropItem` 到达，opcode 与格式同 `S_CharPack`（经验字段是数量）；
  - 按 gfx 类型认（精灵表属性 102：9 物品、10 怪、5 人物；NPC 是 6 与 12）；
  - 没有动作，所以画 `N-0.spr` 的第 0 帧；
  - 点击：远则走过去并发 `C_PickUpItem`（op 188）；
  - 名字只在指针在上时显示。
- **按类型处理世界点击：** 物品捡起、怪攻击、其他角色与 NPC 只在按 Ctrl 时。以前任何点击都攻击，连商人也打。

**对服务器已验证：**
- **装备：** 双击（或 `--usar`）单手剑。收到 `S_ItemName` "$3279 ($9)" 与武器 4 的 `S_CharVisualUpdate`，精灵变成带剑的变体（截图里看得到）。
- **药水：** `.item 40010 5` 后使用。HP 从 20 到 69，`S_ItemAmount` "$26 (4)"，消息 "Obtained Lesser Healing Potion (5)" 与 "You feel better."。
- **战利品：** Charla 杀了两只哥布林。
  - `AutoLoot=1`（本地服务器配置）时战利品进背包：adena 52 → 75 → 85，多一瓶药水。
  - 聊天里出现 "고블린 gave you Adena (23)"（服务器发韩文的怪名）。
- **丢与捡：** 丢时收到 `S_DeleteInventoryItem` 与地上的物品。`--recoger` 时角色走过去、发 `C_PickUpItem`、带回 `S_AddItem`。丢下的 adena 以精灵显示在地上。
- **重量：** 实时更新（`S_PacketBox` 10）。
- **Sanitizers：** 测试在 ASan + UBSan 下通过。

**待办或已知：**
- **窗口：** 本安装里没认出原版背包与状态窗口；两者都用 4131 边框（或简单框）。
- **特殊用途：** 需要目标的物品（传送或鉴定卷轴、魔杖、法术）要在 `C_UseItem` 里加额外字段；随各自交付项来。
- **数量：** 没有数量对话框：丢就丢整堆。
- **不可转移的物品：** 新手 "Ivory Tower" 武器不能丢；服务器静默忽略请求。
- **耐久与附魔：** 在名字里收到，但不单独显示。

## 交付项 6.5：法术与技能 ✅

![法术窗口](docs/capturas/6.5_ventana_hechizos.png) ![Energy Bolt](docs/capturas/6.5_energy_bolt.png) ![Haste](docs/capturas/6.5_haste.png) ![快捷栏](docs/capturas/6.5_barra_atajos.png)

提前做了计划里交付项 8 的"使用"部分：施法、视觉效果、生效状态，以及 haste 与 brave 的移动速度。留给交付项 8 的是窗口与图标的原版美术。

**数据**（来自原版客户端，在 `Text.pak`；`recursos/hechizos.*`）：
- **每个文件带什么：**
  - `spelldesc-e.tbl`：名称与消耗（"Lesser Heal (4/0)"）；
  - `spellexdesc-e.tbl`：鼠标移上去时显示的说明；
  - `spells`：射程、图形、两次使用之间的间隔（`useDelay`）与类别。
- **目标：** 法术是否要选角色或怪物，由说明里的 "Targets:" 与射程决定。与服务器的 `skills` 表在 183 个法术里对上 175 个；其余 8 个是服务器自己处理的情况。
- **施法动作：** 由类别得出。攻击类（`SpellAttack`、`SpellMassAttack` 等）用 18，其余用 19，与服务器的 `action_id` 一致（只有 1 个法术不同）。服务器为每种动作计时长各不相同。

**协议：**
- **已知的：** `S_AddSkill` / `S_DelSkill` 以位行到达（法术 = 行 × 8 + 位 + 1）。
- **施法：** `C_UseSkill`（行、列，以及有目标时的 id 与格子）。
- **视觉效果：**
  - 攻击法术与打击同一个包到达（`S_UseAttackSkill`），带弹道图形与起点、终点格子；靠长度区分；
  - `S_SkillSound` 把图形放到一个对象上，`S_EffectLocation` 放在一个格子上，`S_RangeSkill` 让施法者做动作并给每个目标放图形。
- **速度与生效状态：**
  - `S_SkillHaste` / `S_SkillBrave` 给出速度；
  - `S_SkillIconShield` 与 `S_PacketBox` 的光环和图标（子类型 0x16、34、40）给出生效状态。

**界面：**
- **法术窗口（Alt+S）：**
  - 按等级列出已学法术，带 MP（不够时灰色）与绑定的按键；
  - 鼠标移上去看说明；点击施放；
  - 指针停在某个法术上时，F5–F12 把它绑到那个键。
- **F5–F12：** 施放绑定的法术。按角色保存在 `settings.ini`（`atajos=`）。
- **需要目标的法术：**
  - 等点击一个角色或怪物（也可以是自身）；右键或 Escape 取消；
  - 比射程远就先走过去再施放；
  - 在路上点一下新地面就取消这个法术。
- **自身动画：** 请求时就开始（服务器的回显不重启它）。在服务器计时的间隔过去之前不做别的动作，在 `useDelay` 之前也不放别的法术。
- **快捷栏（Alt+1..Alt+0，`app/barra_ui.cpp`）：**
  - 底部居中十个格子，在面板之上；
  - 从法术窗口拖一个法术或从背包拖一个物品来填（拖到栏上不会掉到地上）；
  - 格子之间可以拖着挪位；右键或拖到外面清空；
  - 点击或 Alt+数字使用：法术（要目标的就等点击）或物品（同背包双击）；
  - 显示原版图标（`Sprite.pak` 的 `spellicon.idx` 给出每个法术的 `N.tbt`）、物品数量，并压暗不能用的（MP 不够、未学、物品已不在）；
  - 物品按 id 与 gfx 保存：堆用完了又拿到新的，就用新的；
  - 按角色保存在 `settings.ini`（`barra=`）；
  - 中键点格子把它选为当前（金框；在 `barra=` 里用 `*` 保存），中键点世界就对指针下的东西使用当前项，同原版。需要目标的法术若指针下没有东西则不放。用户实测过；
  - **按住可重复：** 法术在等待结束后（且没有别的在路上）对当时指针下的东西重复；物品每 500 ms 一次。用 `--medio=322,205,600` 对 Charla 放 Lesser Heal 验证：5 秒内 4 个 `C_UseSkill`（按下一次，之后每约 1,3 秒一次），服务器都接受（"You feel better"），松手后不再有；
  - **不按 Alt 的 1–0 与用 Enter 聊天：** 聊天关着时（常态），按键是动作，1–0 用快捷栏；Enter 打开聊天行，Enter 发送并关闭，Esc 清空并关闭（且不关窗口）。选项里的 "Chat: Always typing" 回到旧模式（`chat_con_enter=0`）。用注入按键（`--pulsar`）验证："1" 放了 Shield；"1#hola1#" 打开聊天并发送 "hola1"，且 "1" 没有用快捷栏；"#abc~" 什么都不发；`chat_con_enter=0` 时 "hey1#" 发出 "hey1"。截图：`docs/capturas/4_chat_con_enter.png`；
  - **法术之间的等待：** 服务器（L1J）对所有法术只有一个重用等待（`reuse_delay`：几乎全是 10 ms 或 0，少数如火球 1 秒），且不通知客户端：等待期间的法术被静默忽略。更主要的是施法动画，服务器也管。客户端取两者中较大的一个，并显示在法术格子上（快捷栏与 F5–F12）：一条从上往下空的阴影加带百分秒的秒数。截图：`docs/capturas/8_espera_hechizos.png`；
  - 有些键盘上 Alt+数字会打出字符（Mac 西语键盘 Option+2 = "@"）：如果出来的是 ASCII 字符就按文本处理，不当快捷键。
- **F5–F12** 仍只作法术快捷键。
- **生效状态：** 左上角，带剩余时间（"Shield 29:57"、"Haste 4:49"）。
- **挪动的按键：** 阴影压暗改到 Shift+F4，截图改到 Shift+F12。

**图形：**
- **每个效果怎么画：**
  - 图形的第 0 个动作，播一次，在它所属对象上或格子上；
  - 弹道在施法者的命中帧发出，每格飞 40 ms（估计值；数据里没有）；
  - 弹道到达时目标才显示受伤。
- **加色混合：** `sprite_table` 的属性 104 带第 8 位（1921 个图形，全是效果）表示绘制时把光加到背景上。没有它，Energy Bolt 会带一个暗椭圆。管线改成预乘 alpha：普通混合与加色混合在同一次绘制调用里。
- **链式效果：** 属性 109 说播完接哪个图形，例如 Energy Bolt 到达时的爆炸（219）。

**自身速度：**
- **以前：** 自己的步长是固定的（672 ms）。
- **现在：** 走路、攻击、施法都用精灵时长乘服务器反加速器的系数（`AcceleratorChecker`）：haste × 0,75，减速 ÷ 0,75，brave 药水 × 0,75，waffle × 0,87，Holy Walk 走路 × 0,75，Bloodlust 攻击 × 0,65。
- **余量：** 保留 5 %，走路时够接上步（有 haste 和 Holy Walk 时单靠 5 % 不够）。

**对本地服务器验证过**（Charla，GM，用 `.addskill`）：
- **对召唤的哥布林放 Energy Bolt：**
  - 服务器回了动作 18 与图形 167；
  - 截图里看得到弹道与链式爆炸，没有暗底；
  - 哥布林死了。
- **Shield：** 收到图形 221、动作 19 与 1800 秒的图标，AC 降了 2。
- **对自己放 Lesser Heal：** "You feel better"，HP 增加，图形 744 的闪光。
- **Haste 与 Holy Walk**（`.buff me 43 300` 与 `.buff me 52 300`）：27 步，382–384 ms，没有超速提示。状态列表显示两个。
- **快捷栏**（`--barra=` 与 `--alt=N`）：Shield 放 1，治疗与速度药水放 2 与 3，Alt+1 放了 Shield，Alt+2 喝了治疗（5 → 4），Alt+3 喝了速度（3 → 2，haste 到了）。药水按 gfx 找到，没存 id。
- **测试：** `tests/test_hechizos.cpp` 里 7 个用例：
  - 带服务器真实字节的包与 `C_UseSkill`；
  - 弹道与受伤时刻；
  - 生效状态与 `S_RangeSkill`；
  - haste 与 brave 的间隔；
  - 目标分类；
  - 客户端的真实数据；
  - `settings.ini` 里按角色的值。

**待办或已知：**
- **手动交互：** 用鼠标选目标、绑键、拖到快捷栏没法自动化；逻辑有覆盖，但缺手动测试。
- **有专属字段的法术：**
  - Teleport 需要书签（`C_UseSkill` 带地图与书签 id）与 `S_Teleport` 的往返；
  - 还有 Fire Wall（格子）与 Call Clan/Run Clan（名字）。
  - 现在都不带这些字段发出。
- **图标：** 生效状态以文本列出。缺找原版图标（l1j-client 说的 `SpellIcon.idx`）与原版魔法窗口（图片 934–968）。
- **未处理的包：** `S_Paralysis`、`S_Poison`、`S_CurseBlind` 与音效。
- **他人的速度：** 别人的 brave 不改变其动画；他们的步提前到达并接上。

## 交付项 6.6：Polymorph（变身）✅

![对话框](docs/capturas/6.6_polymorph_dialogo.png) ![卷轴：death knight](docs/capturas/6.6_polymorph_pergamino.png) ![.allbuff](docs/capturas/6.6_polymorph_allbuff.png)

**以前：**
- **`S_ChangeShape` 被忽略：** 变身的人还用原来的精灵。
- **掉线风险：** 服务器用当前形态的精灵（`getTempCharGfx`）来量走路、攻击与施法，客户端却还用原形。形态较慢时，客户端发步太快，服务器把它踢掉（"Overspeed detected"）。
- **卷轴没用：** 当初当成药水发，没带怪物名。

**现在：**
- **`S_ChangeShape`（opcode 164）：**
  - 改对象的 gfx，若收了武器也改其状态；
  - 由此动画、步长与各自的间隔（走路、攻击、施法）都跟着变，因为它们本来就按当前精灵算。
- **变身对话框（`app/forma_ui.cpp`）：**
  - **何时打开：** 使用卷轴（用途 16；双击、从快捷栏或 `--usar`）；
  - **怎么用：** 同原版，输入怪物名，用英文，同服务器的 `PolyTable`（"death knight"）；
  - **建议：** `polymorph.tbl` 里包含所输内容的形态；点一个就选中；
  - **按钮：** Undo 回到普通形态（"none"），Cancel 或 Escape 关闭。开着时输入不进聊天。
- **给服务器的应答：**
  - 卷轴用 `C_UseItem` 回（id + 名字）；
  - Shape Change（法术 67，客户端数据里叫 "Polymorph"）以 HTML 页 "monlist" 到达（`S_ShowHTML`，opcode 119），用 `C_NPCAction` 回（自己的 id + 名字）。

**对本地服务器验证过**（Charla，GM）：
- **卷轴**（`.item 40088 3`，`--usar=Polymorph --forma="death knight"`）：变身到 gfx 3784，Charla 成了 death knight。走了 20 步，666–683 ms，没有速度提示。
- **时长：** 精灵表里 3784 的几个与服务器的 `spr_actions` 一致（走 640，攻击 600，法术 880/960 ms）。
- **`.allbuff`**（变身 5641、haste 与 brave）：步长 191–201 ms，无提示（服务器要求 180 × 0,97）。以前客户端带着这个形态还是走 672 ms。状态列表显示六个 buff。
- **Shape Change**（在本地库里加到 Charla）：服务器发 "monlist"，对话框回 "death knight"，变身到达。
- **测试：** 带真实字节的 `S_ChangeShape`、精灵与步长变化、武器、"monlist" 与两个应答命令。

**待办或已知：**
- **装备限制：** 服务器按形态收走或禁止武器与盔甲（`weapon_equip` / `armor_equip`），客户端只反映被收走的武器。
- **形态表：**
  - `polymorph.tbl` 有 97 个形态（"re ..."、"death 52" 之类）；服务器接受 298 个，其余要手输；
  - 不按等级过滤；不能变时服务器回一条消息。
- **时长：** 不显示变身剩余时间；服务器不发带时长的图标。
- **HTML 窗口：** "monlist" 用同一个对话框；原版 HTML 窗口随交付项 7 来，也带来服务器进游戏时发的 "RaiseAttr" 页。

## 交付项 7：NPC 与交易 ✅

![对话](docs/capturas/7_dialogo_npc.png) ![购买](docs/capturas/7_comprar.png) ![出售](docs/capturas/7_vender.png) ![仓库](docs/capturas/7_almacen.png) ![传送](docs/capturas/7_teletransporte.png)

**与 NPC 对话：**
- **点一个 NPC**（不是怪物、物品或角色）：走到 2 格内并说话（`C_NPCTalk`），即使松开按键也算。Ctrl+点击仍是攻击。
- **页面：** 服务器用它的 id 回复（`S_NPCTalkReturn`，带 `<var>` 的数据），在对话框里显示 `Text.pak` 的 `<id>-e.html` 页，位于左上，可滚动。
- **关闭：** Escape、[x] 或离开 6 格以上。服务器用空页关闭它。

**HTML**（`recursos/html.*`）：
- **解释哪些：** 一个子集，取自 6499 个英文页：
  - `<font fg>`、`<p align>`、`<center>`、`<br>` 与实体；
  - `<a link>`（另一页，不经过服务器）与 `<a action>`（`C_NPCAction`）；
  - `<img src="#N">`（`N.img` 按钮，带 `N+1` 高亮与提示）；
  - `<var src="#N">`（服务器数据）与 `<username>`。
- **其余：** 忽略。
- **排版：** 不走 GPU，按宽度断行、居中与链接。一个测试排版所有页面。
- **真实例子：** 进游戏时服务器发 "RaiseAttr"（Charla 的属性点分配），已能带链接显示。

**商店与仓库**（在同一个窗口里）：
- **列表：**
  - 买：`S_ShopSellList`，带索引、图标、价格与名称；
  - 卖：`S_ShopBuyList`，只带 id 与价格；其余从背包取；
  - 取出：`S_RetrieveList`；
  - 存入：客户端用自己的背包算，不含已装备的，因为 "deposit" 动作服务器没有回应。
- **选择：** 点一下加 1，Shift+点击加 10（或全部），右键减（按住 Shift 就不减）。底部显示总额、手上的 adena 或仓库手续费（每件 30）。
- **OK：** 发 `C_Result`（类型 0 买、1 卖、2 存、3 取；id 与数量列表）。

**传送：** 本地服务器有 `SendPacketBeforeTeleport=true`。它发 `S_Teleport`，收到 `C_Teleport` 后才移动角色。以前客户端不回，任何传送都卡住（包括法术与卷轴的）。

**对本地服务器验证过**（Charla；`--hablar`、`--npc-accion` 与 `--tienda`）：
- **与 Fraoun**（商人）说话：走到他跟前并看到他的页面；"Weapons" 等链接在本地换页。
- **买：** 2 瓶 Lesser Healing Potion，第 0 行，单价 42。Adena 20 083 → 19 999，药水 5 → 7。之前只有 83 adena 时，服务器回了消息 189（钱不够）。
- **卖：** 3 瓶药水。药水 7 → 4，adena +54（3 × 18）。
- **仓库**（Karim，用 `.spawn 60007 1 2` 召唤）：
  - 存 1 瓶 Haste Potion：3 → 2；
  - 取：列表显示它，取出（2 → 3）并收 30 adena。
- **用 Illdrath 传送**（"teleport talking silverknight-in"）：特效、`S_Teleport` → `C_Teleport` → 地图 4。Charla 出现在 Silver Knight Town。用 `.move` 回去了。
- **ASan：** 对话、翻页与购买的流程没有报错。
- **测试**（`tests/test_npc.cpp`）：带数据的 `S_NPCTalkReturn`、`S_Teleport`、三个列表、`C_NPCTalk`、`C_Result` 与 `C_Teleport`、一个 fraoun 型页面的排版，以及 6499 个真实页面。

**后续修正**（手动测试时）：
- **新手村的传送员：**
  - **Illdrath：** 它的页面（`illdrath1`，英文与韩文一样）提供 "llevame a Silver Knight Town"，动作 `teleport hidden-velley-for-newbie`。测试服务器（L1J-JP 3.63c，比本安装的数据旧）只把这个动作给另一个 NPC（50004），所以点了没反应。
    - **修正：** 在本地服务器里，`data/xml/NpcActions/Teleporter.xml` 也接受 Illdrath 的这个动作（`NpcId="50003,50004"`）。
    - **验证：** 对话 → 动作 → `S_Teleport` → `C_Teleport` → 地图 4。
  - **Barnia、Karen、Asha 与 Feaena：** 只带各自的职业（精灵、黑暗精灵、幻术师与龙骑士）。其他职业服务器发拒绝页；这是预期的。
  - **Beginner helper：** 它按职业与等级的页面（`tutorp1`… 带 H 到 K 的传送）在本安装里不存在。它的首页只有 "Thank you."（动作 "l"），服务器不用。这是版本间的数据差异，无解。
- **客户端没有的地图**（Asdf 卡在"奇怪状态"）：
  - **发生了什么：** Asdf 用了去 Singing Island 的传送（NPC 71035，`teleport si-in`）。服务器把他送到地图 8011，本安装没有（`map/8011/` 不存在）。把服务器的阻塞与客户端所有地图比对，没有一个超过 76 %（2005 与它自己的超过 95 %）。
  - **看起来怎样：** 一片黑，NPC 浮着，走不动，因为没地图时所有格子都不可通行。重启也没用：那个岛的返回点就是岛本身。
  - **客户端的修正：**
    - 服务器送到本安装没有的地图时，在聊天里提示；
    - **Exit** 窗口（原版面板的门按钮，简单 UI 里的 "Exit"）有 "Restart"（`C_Restart`：回到该区域的返回点，活着或死了都行；服务器把 HP 恢复）与 "Quit"。
  - **本地服务器的修正：**
    - `Teleporter.xml` 里到 Singing Island 的传送被禁用；
    - 那个岛及其地牢（8011、85、87）的返回点改为 Silver Knight Town（`corregir_db.sql`）；
    - Asdf 在库里移回起点，HP 与 MP 补满（原本剩下 128/63 与 71/56）。
  - **验证：** `.move` 到地图 8011 → 聊天提示 → Exit → Restart → 地图 4。
- **装备弓箭时对话：** 弓的 18 格射程让点 NPC 变成攻击，而不是走过去。现在要对话的 NPC 永远不会被打。
- **RaiseAttr**（51 级起加属性）：页面的链接是 `raise-str`、`raise-dex`… 服务器不用 `C_NPCAction` 处理它们：原版客户端以 `C_Attr`（opcode 61）发，带代码 479、一个 1 与属性名（"str"）。
  - **现在：** 客户端翻译它们并关闭页面。
  - **验证：** 用 `--subir=str`，库里 Charla 的力量从 21 到 22，并收到 `S_OwnCharStatus2`。
  - **服务器限制：** 只在进游戏或升级时重发页面，选完之后不发。所以待分配点数每次会话只能分一项。

**待办或已知：**
- **商店里的名字：** 服务器按它数据库里的原文发所售物品名。本地库是韩文，于是显示韩文。原版客户端也一样；英文服务器就会发英文。背包里服务器发引用（"$26"），显示英文。
- **数量：** 没有输入数量的对话框；用点击选。
- **其他仓库与商店：** 血盟仓库、精灵仓库与附加仓库、私人商店、制作（`S_HowManyMake`）与 `S_InputAmount`。
- **HTML：** 忽略 `<b>`、字号与字体。没有其他语言的页面：始终用 `-e`。
- **Silver Knight Town：** 篱笆旁有白与粉色斑块（地图半透明部件）。还需查是否该以别的方式绘制。

## 交付项 8：魔法与技能 ✅

![状态图标](docs/capturas/8_iconos_efectos.png) ![原版魔法窗口](docs/capturas/8_ventana_magia_original.png) ![带 haste 的骑士](docs/capturas/8_caballero_haste.png)

补完交付项 6.5 提前做的部分（施法、视觉与加色效果、haste 与 brave 的速度）。

**生效状态的图标**（以前是文本）：
- **在哪：** 顶部居中一行，在窗口之上，下面带剩余时间（"5m"、"45s"；分钟向上取整）。
- **细节：** 最后 10 秒闪烁；指针在上面显示名称与准确时间。
- **图标从哪来：**
  - 给这个状态的法术（`spellicon.idx`），按包区分：haste 或减速、护盾、光环、Holy Walk、Immune to Harm；
  - 或物品：brave 药水（79）、精灵 waffle（130）、蓝药水（75）。
  - 没有图标就用名字的头几个字母。

**原版魔法窗口**（原版 UI 下 Alt+S）：
- **组成：**
  - 934 边框与 4 × 6 的图标格（格 34 px，从 (37, 43) 起，在图上量的）；
  - 936 + n 的标签条：1 到 10 级与各职业技能；
  - 下面小框里的 SP 与 MR。
- **用法：** 同简单 UI 的列表。点击施放、拖到快捷栏或某个 F 键、F5–F12 绑定、指针在上看说明、MP 不够时图标压暗。
- **原版面板的 F5–F12 格**（1019，2 × 4，34 px）：显示绑定的法术。点击施放，右键清空，也能把拖着的法术放上去。

**已验证**（计划要求的，用新角色且不用 GM）：
- **测试角色：** 用 `--crear --clase=3`（法师）与 `--clase=1`（骑士）创建。为准备测试在本地库里临时给了 GM（`.addskill` 与 `.item`）；之后撤掉。
- **法师（1 级）对哥布林放 Energy Bolt：** `C_UseSkill`，服务器回动作 18 与命中，MP 从 6 到 3。窗口图标在 MP 不够时压暗。
- **骑士喝速度药水：** `S_SkillHaste` 300 秒；haste 图标显示 "5m"，药水从 3 到 2。走 24 步，500–509 ms（以前 672），服务器无提示。
- **用 Charla 的 `.allbuff`：** 六个图标（haste、brave 药水、两个光环、Burning Weapon、Iron Skin）带各自时间。

**待办或已知：**
- **Teleport：** 没书签的法术测不了，法师 MP 不够（要 10）。书签（`C_UseSkill` 带地图与 id）还没做。
- **原版窗口的标签：** 有三套标签条（936–946、947–957、958–968）；所有职业都用第一套。
- **下面小框：** 显示 SP 与 MR 是推测（图 935 上有 "S.power" 与 "M.resist" 字样）。
- **未处理的状态：** `S_Paralysis`（不阻止移动）、`S_Poison`（没有绿色染色）与 `S_CurseBlind`（不压暗屏幕）。
- **Karim：** 交付项 7 召唤的矮人留在起点，挡着在那里出现的人，直到服务器重启。

## 交付项 9：社交 ✅

![队伍与交换](docs/capturas/9_grupo_intercambio.png) ![创建血盟与称号](docs/capturas/9_clan_titulo.png) ![血盟页与徽章](docs/capturas/9_clan_emblema.png)

**服务器的询问**（`S_MessageYN`）：文本从 string-e.tbl 带参数取出，带 Yes/No 按钮（Enter/Escape）。回复在 `C_Attr`（h 0、d 数字、h 类型、h 1/0）。

**队伍：** `/invite`（或选中一个角色后的按钮）发 `C_CreateParty`；`/party` 请求 "party" 页（队长与成员）；`/leave` 与 `/kick`。

**交换：**
- **怎么开始：** `C_Trade` 不带对象；服务器选旁边并面朝的那个（所以有 `--girar`）。
- **窗口：** 两个 6 × 3 的格子（自己的与对方的，带图标与名字）、OK 与 Cancel。OK 之后显示 "Waiting..." 直到 `S_TradeStatus`。
- **提供：** 从背包把物品拖到窗口上，或开着时双击。提供整堆。

**血盟：**
- **命令：** `/clan` 创建（`C_CreateClan`），`/join` 请求加入面前的那个王子，`/pledge` 打开信息，`/leaveclan` 与 `/banclan`。
- **血盟页：** `S_Pledge` 发 3 个数据（血盟、在线、全部），但 "pledge" 与 "pledgeM" 页读 5 个（`#1` 与 `#3` 是数量）。客户端自己数并重排。
- **徽章：** 每个血盟用 `C_Clan` 请求一次，以 `S_Emblem` 到达（16 × 12 像素 RGB555）；画在名字左边。`/emblem` 上传一个示例（原版从文件加载）。

**称号与阵营：** 称号（`S_CharTitle`）在名字上方。玩家名字随阵营渐变：0 是白色，朝蓝（16000 以上）走天蓝，朝红（−16000 以下）走粉色；目标仍是黄色。宠物与召唤物名字上方显示 "Dueño's"。

**已验证**（两个客户端同时连本地服务器）：
- **队伍：** Charla（`--decir="/invite Prueba"`）邀请 Prueba（`--aceptar`），后者收到问题 953 并接受。"/party" 显示 "Leader: Charla" 与两个成员。
- **交换：**
  - Charla 提供她的 2 瓶 Lesser Healing Potion（`--ofrecer`），两人都按 OK。收到 `S_TradeStatus` 0（"The trade is complete"）。
  - 库里 Prueba 从 2 到 4 瓶，Charla 一瓶不剩。
- **血盟：**
  - Charla 创建 "Prueberos"（用 `.item` 给 adena），并带上称号 "Leader"，显示在名字上方。
  - Prueba 在她面前 `/join`；Charla 接受问题 97，Prueba 入盟。
  - Prueba 的 "/pledge" 显示血盟与在线成员 "Charla Prueba"。
  - Charla 上传徽章，Prueba 通过 `S_Emblem` 收到并看到在名字旁。
- **测试：** 询问、交换、称号、徽章与血盟页的解码，以及命令的字节。

**待办或已知：**
- **服务器：** 原先没有 `emblem/` 目录，`C_Emblem` 失败。`arrancar.sh` 现在会创建它。
- **自己的徽章：** 没有文件选择器；`/emblem` 上传一个固定的。
- **创建或加入血盟时：** 服务器不重发 `S_CharPack`，所以自己角色的徽章要等重新出现后才显示（重进或传送）。
- **未测：** 联盟、血盟战与队伍的自动分配。
- **测试数据：** Charla 与 Prueba 在本地库里留在了 Prueberos 血盟。

## 交付项 10：完整世界 ✅

![雨](docs/capturas/10_lluvia.png) ![Giran 的雪](docs/capturas/10_giran_nieve.png) ![地牢入口](docs/capturas/10_portal_mazmorra.png) ![带音量的选项](docs/capturas/10_opciones_volumen.png)

**音频**（新模块 `src/audio`，基于 SDL3）：
- **架构：** 一个设备与若干流由 SDL 混合：音乐、环境音与 16 个效果流。效果流全忙时，掐掉最旧的。
- **音乐**（`sound/music<n>.mp3`）：用 dr_mp3 边读边解，是唯一的新依赖。
  - 游戏外用登录的那首。
  - 游戏内用 Text.pak 的 `music.def` 按区域定的那首。取第一个包含该位置的区域，所以城镇压过包围它的野外。重复之间遵守 `INTERVAL` 的停顿。
  - 死亡时放 "Death"。
  - 本版本的隐藏山谷（地图 2005）用 69 的区域，它是它的副本。
- **效果：** 精灵表里带音效的帧（`[n`、`<n`）在开始绘制时响：挥击、受伤、死亡与法术效果。音量随与人物的距离降低，20 格外为零。同一个音效 60 ms 内不重复。
- **环境音**（`envsound.def`）：区域的循环声，以及每组里每隔一段随机一个。随游戏时间在昼夜间切换（6:00–17:59 之外算夜，同服务器）。
- **音量：** 音乐与效果在选项窗口里（每 20 % 一档，"Off"），存在 `settings.ini`。
- **`--mudo`：** 一切照常但不发声。自动测试用它，`--perf` 显示已触发效果与当前音乐。

**天气**（`S_Weather`：1–3 雪，17–19 雨；GM 用 ".weather N"）：
- **绘制：** 斜向雨滴或摇摆的雪花，下雨时加一层暗纱。
- **无状态：** 每个粒子只是时间与它编号的函数。
- **哪里：** 只在露天（地图 0、4、68、69、70 与 2005）；地牢里没有。

**传送门：**
- **问题：** 服务器的表里一步的落点是传送门就传送，但客户端地图把几乎所有这些格子标成阻塞（1305 个里 393 个），也没有属性能把它们区分开：地图 4 的 74 个传送门里 39 个有 0x08，同时 3857 个不是传送门的格子也有。
- **办法：** 要用键盘或正好点它来进一个阻塞的相邻格子时，发这一步但不在这里移动（每格每秒一次）。是传送门就传来传送；不是就什么也看不见：服务器取下一步的起点就用包里的。

**F1：** 所有按键的帮助。F2–F4 与 F5–F12 原来就有（界面、调试、相机与绑定的法术）。

**已验证：**
- **按区域的音乐：** Charla 用 `.move` 走过 Gludio、Kent、Giran、Oren、Silver Knight Town、Woodbeck、Heine、精灵村、Aden、龙谷与 Talking Island 和 Gludio 的地牢。每处音乐都换成该区域的（83、14、20、54、57、52、23、13、41、19、63 与 65），无提示。
- **预算**（`--perf`）：
  - 每帧 CPU 0,4 到 1,2 ms，峰值 4,7 ms；
  - 120 fps，除每张地图的第一秒（92 fps，解码 18–27 ms）；
  - 加载之后的帧里没有内存分配。
- **带音效的战斗：** 一场战斗 8 个效果。隐藏山谷选音乐 53，Talking Island 选 30。
- **传送门：** 从 (32477, 32852) 向北一步进入 Talking Island 的地牢（`S_MapID` 1，音乐 63）。
- **天气：** `.weather 19` 与 `.weather 3`：Talking Island 与 Giran 的雨与雪，Gludio 地牢里没有。
- **测试：** `tests/test_sonidos.cpp` 覆盖 `music.def` 与 `envsound.def`，示例与真实的都有。

**试听：** 用户现场确认音乐、环境音与效果听起来正常。

**没有精灵的怪物**（`app/npc_ui.cpp` 里的 `tipo_objeto`）：
- **是什么：** 本版本库里 30 个怪物用了精灵表和 `.pak` 里都没有的 gfx（Depraved Soul，gfx 8457，以及新岛上的那些）。它们画成洋红色方块。
- **以前：** 方块是 8×8 且选不中。而且因为它的 gfx 没类型（属性 102），被当成 NPC：点击会走过去跟它说话。
- **现在：** 方块是身体大小（24×36），进入可点击列表，表中没有动作的 gfx 算怪物：点击攻击，光标是剑。玩家（有名字且 0 级）仍是角色。
- **验证：** 在 Charla 旁 `.spawn 46186` 并模拟点击（`--arrastrar`）：走过去攻击（3 个攻击效果）。截图：`docs/capturas/10_monstruo_sin_sprite.png`。

**半透明的屋顶与树**（`app/pantalla_juego.cpp` 的 `dibujar_objetos_mapa`）：
- **做什么：** 地图物体（房子、树、墙）的某个部件在角色前面并挡住身体中心时，该物体在角色前面的部分都画成半透明（alpha 110）。内部与后墙仍不透明：进屋能看到里面。
- **轮廓：** 被挡住时，角色再以 alpha 120 画在所有东西之上。多层半透明叠起来几乎把它藏了。
- **物体：** `.s32` 把部件按物体分组。加载段时按物体保存其部件范围与格子矩形（`ObjetoMapa`）。
- **验证：** Talking Island 客栈里（32600, 32928）与一棵棕榈树后（32589, 32940）。截图：`docs/capturas/10_techo_posada.png` 与 `10_arbol_translucido.png`。

**待办或已知：**
- **平移：** 效果不随左右平移。
- **未接的音效：** 装备的（`equipsound.def`）与角色语音的（`charsound.def`）还缺。
- **"露天"地图：** 列表是固定的；其他开放地图（新 Aden、新岛）没有天气。
- **没精灵的怪物：** 能打，但仍是洋红方块：本安装里没处拿它的图。
- **透明：** 是立即的（不渐变）且对整个物体生效：一条长墙整条都会变半透明。
- **测试怪物：** Talking Island 村里留下了用 `.spawn` 召唤的 Cotrot 与 Depraved Soul；服务器重启后消失。
- **收尾时的角色：** Charla 回到了山谷（2005），服务器天气转晴（`.weather 0`）。

## 门、异常状态、数量与宠物

opcode 复查的第一批（`docs/analisis/OPCODES_PENDIENTES.md`）。

- **门**（`S_Door`、`C_Door`）：
  - 门像任何对象一样到达（`S_CharPack`，gfx 类型 8）并带状态：28 开、29 关。它静止画在那个动作的最后一帧，`S_DoActionGFX` 28/29 切换；
  - `S_Door` 说门格（以及它宽度上的格子）能否通过：关着的记在 `Mundo::puertas_cerradas`，`celda_pasable` 挡住它们；
  - 点门：走到 2 格内发 `C_Door`（上锁的在服务器那边消耗钥匙）；
  - **验证：** Talking Island 客栈的门（32597, 32934）：`C_Door`，服务器回动作 28 与可通行的 `S_Door`，门看起来开了（`docs/capturas/11_puerta_abierta.png`）。
- **异常状态：**
  - `S_Paralysis`：麻痹、睡眠、冰冻、眩晕与束缚。持续期间角色不能动也不能行动，上方显示状态。结束只解除开始的那个状态；
  - `S_Poison`（以及 `S_CharPack` 的标记）：中毒绿色，冰冻灰色，对任何角色或怪物；
  - `S_CurseBlind`：世界上一层黑纱（带 Floating Eye 时较浅），看不到名字，自己画在上面；
  - **验证：** 用 Blinding Potion 现场看失明（`docs/capturas/11_ceguera.png`）；麻痹与中毒用字节测（`tests/test_proto.cpp`）。
- **数量对话框**（`S_InputAmount`、`C_Amount`；`app/cantidad_ui.cpp`）：键盘输数字，−/+、滚轮与 "Max"；有价格就显示总额。用服务器发来的那个动作回复。**验证：** 在客栈里，"room" 要数量（每把钥匙 300 adena，1 到 8）；选 2，服务器收 600 并给 2 把钥匙。
- **给物品**（`C_GiveItem`）：从背包把物品拖到 NPC、怪物或宠物身上就是给它；从一堆里给时，对话框问给几个。**验证：** 给一个召唤物 5 adena（39.295 → 39.290），出现在它包里。
- **宠物**（`app/mascotas_ui.cpp`）：
  - `S_PetCtrlMenu`（opcode 33，与 `S_CharReset` 共用：靠第一个字节区分）把一个宠物或召唤物加入或移出列表，位于快捷栏左侧，带其血量；
  - 点名字跟它说话（服务器的菜单：攻击、防御、留守、散开…）；"Bag" 请求它的背包（`C_PetMenu` → `S_PetInventory`，以类型 0x0b 的仓库列表到达），点一个物品就使用或装备（`C_UsePetItem`）；
  - "Attack" 让服务器发 `S_SelectTarget`：下一次点击选目标（`C_SelectTarget`）；右键或 Esc 取消；
  - `S_TrueTarget`：目标上一个红标记与消息，16 秒；
  - **验证** 用 `.summon 45034`（Shepherd）：列表、它的菜单、`S_SelectTarget` → `C_SelectTarget`，以及装着给它的东西的包（`docs/capturas/11_mascota_menu.png`、`11_mascota_bolsa.png`），ASan 下也过了。
- **驯服**（用户要求的）：把 Floating Eye Meat（40057）给一个血量低于三分之一的可驯服动物。**验证** 用 Aprendiz（1 级法师，GM 账号）在 Talking Island 广场对一头召唤的熊（45040）：每 3 秒 Energy Bolt，每 2 秒给肉（`--dar="Eye Meat@Bear" --cantidad=1`）。几次 "You failed to tame it" 之后，服务器给了护身符（"Pet Amulet [Lv.5 Bear]"），`S_PetCtrlMenu` 把它加进列表（`docs/capturas/11_mascota_domesticada.png`）。两个教训：在 Gereng 房子旁法术放不出来（服务器要求视线：`glanceCheck`），以及之前那些测试的狼让 `--dar` 选了最近的，不是受伤的那个。
- **Summon Monster 与控制戒指**（Ring of Summon Control，20284）：没戒指时服务器按等级召唤一只；有戒指时发 "summonlist" 页，带自己角色的 id（28–72 级各一张图，指向带生物的二级页）。选一个发 `C_NPCAction` 带其编号，等级与魅力够（每只 8 点）服务器就召唤。不需要新代码：HTML 查看器本来就能处理带 `link`、`action` 与 `tooltip` 的图片。**验证** 用 Aprendiz（`.level` 升到 30，用 `.ress` 补血，因为法术耗 HP）："Level 28" → Hobgoblin，动作 "7"，Hobgoblin 出现在旁边并进了宠物列表（`docs/capturas/11_summon_lista.png`、`11_summon_hobgoblin.png`）。`--npc-accion` 在这页不管用（它会故意忽略带自己角色 id 到达的动作，如 RaiseAttr）；用模拟点击走完。
- **顺手修的：** 新列表类型会触发的两处越界访问（商店类型数组与窗口标题数组），现在带 `static_assert`。

**待办或已知：**
- 宠物不在视野里时，列表显示 `S_PetCtrlMenu` 发的名字，本服务器上是韩文。
- `C_SelectTarget` 发类型 0（服务器不用）。
- `C_UsePetItem` 的行索引是列表顺序；如果服务器跳过空项就对不上。
- 没有像原版那样的独立宠物窗口：列表、服务器菜单与背包。
- **测试服务器状态：** Charla 留在 Talking Island 客栈，少 2 把钥匙与 605 adena；还有两个 Shepherd 召唤物，会随时间或服务器重启自行消失。

## 修武器、书签与切换角色

- **修武器**（`S_SelectList`、`C_FixWeaponList`、`C_SelectList`）：铁匠页面上的 `action="fix"` 链接（游戏页面里有：kuen1、randith1、cuse1、batr1…）请求列表（`C_FixWeaponList`）；`S_FixWeaponList` 以商店列表到达（`LISTA_REPARAR`），NPC 窗口显示每件损坏武器的损伤与费用（每点 200 adena）。点一下修（`C_SelectList`：武器与铁匠，3 格内）。**验证：** Charla 的匕首损伤 3（在库里设的），Gludio 的铁匠 Kuehn（32633, 32801）：窗口 "Repair"（"Damage 3: 600 adena"），点击，少 600 adena，库里损伤 0（`docs/capturas/11_reparar.png`）。
- **回到选角**（`C_ChangeChar`）：Exit 窗口的 "Character select" 按钮。服务器把角色下线（`S_PacketBox` 42）并发角色列表；客户端收到就清空世界。**验证：** 用 Charla 退出再进入（`docs/capturas/11_cambiar_personaje.png`）。
- **书签**（`S_Bookmarks`、`C_AddBookmark`、`C_DeleteBookmark`；`app/marcadores_ui.cpp`）：聊天里 "/bookmark 名字" 保存地点，"/delbookmark 名字" 删除。有书签时，传送卷轴（用途 6 与 29：`C_UseItem` 带地图与书签）与 Teleport、Mass Teleport 法术（`C_UseSkill` 带地图与书签）打开目的地列表（"Random" 或某个书签；右键删一个）。没书签时卷轴照旧随机（以前不带地图与书签发）。
  - **测试服务器不允许：** 库里没有地图 `markable` = 1（"You cannot bookmark this location"，GM 也一样），而 `C_LoginToServer.bookmarks()`（进游戏发已存的）存在但从不被调用。现场验证了 "/bookmark" 会发 `C_AddBookmark`，以及没书签的卷轴随机传送；解码器与命令用测试验。

## 按住点击攻击与 A 键

- **以前：** 按住时，每一步都用指针下的东西重算目标。走向远处怪物时相机移动，指针落到地上，角色就开始往别处走。而且角色在步中间时，按下的那一帧会丢。
- **现在**（`mover_jugador`、`app/pantalla_juego.cpp`）：
  - 按下时指针下的东西（怪物、物品、NPC）在按住期间固定为目标；按在地上就往指针走，指针碰到的第一个东西固定住；
  - 选择在等步结束之前做；
  - **A 键**（聊天关着时）：持续攻击目标，或指针下的怪物，不用按住。目标死亡或消失、用方向键走、或在世界里点新的就结束。
- **验证** 用 Talking Island 广场的一只 Jack-O-Lantern（45166）与 `--mantener-sobre`（指针固定在按下时怪物所在的位置）：
  - 不带武器（射程 1），5 格：朝怪物 4 步，相机移动，2 次攻击；
  - 带弓（射程 18）：原地攻击；
  - 30 帧的点击 + A：松手后 10 秒里 5 步与 9 次攻击；同样的点击不加 A：1 步，别的没有。

## 仓库、强制攻击与 PK 模式

- **仓库（回归）：** Talking Island 仓库 NPC（Storage^Dorin，gfx 10669）不在精灵表里，后来从"没精灵的怪物"的改动算成怪物：点击就是攻击。现在未知 gfx 算怪物，除非名字是 "Oficio^Nombre"（像村里 NPC 那样；本库没有一个无精灵怪物是这种名字）。**验证：** 点击跟它说话并打开它的页面。
- **强制攻击（Ctrl+点击，⌘ 也行）：** 本来就有；用 `--ctrl` 对仓库验证：服务器接受 `C_Attack`（耗了一支箭并回了攻击）。
- **PK 模式**（"/pk"，客户端侧的：服务器没这个命令）：点击另一个玩家就攻击，不用 Ctrl（A 键也一样），光标是剑，带 "PK" 指示。**验证** 用两个客户端在地图 2005：Prueba 在后台，Charla 用 "/pk" 点击它：2 次攻击（没有伤害：安全区）（`docs/capturas/9_modo_pk.png`）。

## 学魔法：导师与书

![魔法导师列表](docs/capturas/8_aprender_magia.png)

**魔法导师**（Talking Island 的 Gereng、Siriss、Sedia…）：
- **为什么不行：** 他们的页面有 `action="buyspell"` 链接，原版客户端不用 `C_NPCAction` 发（服务器忽略），而是 `C_SkillBuy`（d NPC）。
- **列表：** 服务器用 `S_SkillBuy` 回还没学、且职业与等级允许的索引。在 NPC 窗口里显示成商店：图标、名称与价格（按法术等级 100、400 或 900 adena）。
- **购买：** 点击选中，OK 发 `C_SkillBuyOK`（h n，n × d 索引）。服务器收钱，发效果 224 与 `S_AddSkill`。
- **空列表：** 显示 "Nothing to learn now"。

**魔法书：** 像任何物品一样用（双击），本来就能用。条件是服务器的：
- 必须在神殿里读：按阵营是 Gludio、Oren 或 Aden；
- 等级要够法术等级；
- 对立阵营的书会丢失并造成伤害；
- GM 随处都能学。

**已验证：**
- **Aprendiz**（GM 账号 `prueba2` 上的新法师）跟 Gereng 说话（`--hablar=Gereng --npc-accion=buyspell`）：列表 22 个法术。
- **购买：** 选 Shield 与 Light（`--tienda=`）。库里他学到 2、3 与 4，魔法窗口显示它们。
- **书：** 用 Slow 那本（`.item 40174`，`--usar=Spellbook`），学到 29，书消失。
- **Charla**（81 级王子）收到空列表，因为她已经会本职业所有的。
- **测试：** `S_SkillBuy` 与两个命令在 `tests/test_proto.cpp`。

**待办或已知：** `action="xchgspell"`（Horun，象牙塔的魔法）没测。

## 弓箭攻击

![飞行中的箭](docs/capturas/5_flecha.png)

- **按武器的射程**（`mundo.h` 的 `alcance_ataque`）：武器出自 `S_CharPack` / `S_CharVisualUpdate` 的视觉状态，也就是 L1J 的武器类型。
  - **弓（20）与手甲（62）：** 对服务器眼里"在屏上"的东西开火（`L1Attack.calcHit` → `Point.isInScreen`：18 格），不靠近。
  - **长矛（24）：** 够到 2 格。
  - **其余：** 近身。
  - **视线：** 服务器也要求，客户端不查；中间有障碍时，服务器算作未命中。
- **箭：**
  - 服务器用 `S_UseArrowSkill` 回（与打击同一个包，带箭的图形 66，以及起点与终点格子）；
  - 弹道在弓箭攻击的命中帧（动作 21 = 1 + 20）发出，用 8 方向的精灵飞到目标；
  - 到达时目标才显示受伤。
  - 怪物弓箭手（服务器用同一个包）与手甲的尖刺（2989）也一样。
- **对本地服务器验证过：**
  - Charla 用 Ivory Tower Bow 不移动就射中几格外的哥布林；
  - 箭 1000 → 999 → 998，命中确认，一只哥布林死了；
  - 有箭在飞行中的截图（`--captura-proyectil`）。
  - **测试：** 真实的 `S_UseArrowSkill` 与它生成的弹道。
- **为测试：** Charla 的封印盾牌在游戏里取不下来，而弓是双手的。在本地库里把它卸了。
- **待办：**
  - 没箭时服务器算作未命中且不通知；客户端也不通知；
  - 双手弓带着封印盾牌会 "You cannot take that off"。

## 垃圾桶、物品详情与鉴定

![已鉴定物品](docs/capturas/item_identificado.png) ![垃圾桶](docs/capturas/basurero.png)

- **垃圾桶**（`C_DeleteInventoryItem`；`app/inventario_ui.cpp`、`app/cantidad_ui.cpp`）：背包右下角的图标。把物品拖上去就删除，连不能丢也不能卖的也行。总是先问，用数量对话框：一堆的问几个，单件的确认。服务器拒绝已装备的、不能删的与封印的（带消息）。**验证：** Charla 一堆 5 瓶 Potion of Bravery 变成 3（`S_ItemAmount` 与库里）；拖到垃圾桶会打开确认。
- **物品详情：** 鼠标移上去显示名字，若已鉴定则显示属性，每行一项：伤害或 AC、材质、重量、附魔、双手、可用职业、命中与伤害（弓也算）、STR…CHA、HP、MP、SP、MR、元素与状态抗性、回复、经验加成、HP 或 MP 吸取。没鉴定就显示 "Unidentified"。属性（服务器的 `getStatusBytes`）在 `S_AddItem`、`S_InvList` 与 `S_ItemStatus` 里到达；以前解码器跳过它们。按物品保存（`I_ATRIBUTOS`），`describir_atributos`（`mundo/inventario.cpp`）转成文本。
- **用在别的物品上的卷轴**（鉴定、附魔武器与盔甲：用途 7、14、26 与 27）：服务器在 `C_UseItem` 里读目标物品，客户端没发，所以不能用。现在用它时，背包底部提示 "Click the target item"，点一个物品就发带目标的 `C_UseItem`；Esc 取消。`S_IdentifyDesc` 以服务器消息出现在聊天里。
- **已验证：** 一件未鉴定的 +2 "Helmet of Magic Resistance"（"Unidentified"）；`--usar="Scroll of Identify"` 并点击头盔：带属性的 `S_ItemStatus` 与 `S_IdentifyDesc`；详情显示 AC 2、铁、重量 35、Enchant +2、所有职业与 MR +6。格式测试（一件武器与一件盔甲）、包与命令测试。
- **待办或已知：** 附魔卷轴没测（与鉴定同一条路径）；饰品的等级会到达但不显示；详情文本与界面其余部分一样是英文。

## 整理背包与多选物品

![整理后的背包](docs/capturas/6_inventario_orden.png) ![Shift 选择](docs/capturas/6_inventario_seleccion.png)

- **整理**（`app/inventario_ui.cpp`）：底部的 "Sort" 按钮让已装备的在前，再按用途类型与名称（`$N` 已解）。把一个物品拖到另一个格子就移到那里（`mundo/inventario.cpp` 的 `mover_items`）。行在表里重排（`TablaSoa::reordenar`），所以所有遍历背包的地方都看到新顺序。
- **Shift+点击选择：** 标记或取消（天蓝框）；不按 Shift 的点击清空。拖一个已标记物品会带走所有：到地上、到交换、到另一个格子、给 NPC 或宠物（整堆，不问：`dar_items`）或到垃圾桶（只确认一次，整堆：`borrar_items`）。快捷键与 Auto 格只收被拖的那一个。
- **验证：** `herramientas/pruebas/inventario_orden.py`（Charla，50 件）：Sort 得到预期顺序，Shift+点击标记两个，拖到第一格就放到最前。`reordenar` 与 `mover_items` 有测试。
- **顺序保存：** 服务器不存位置，所以顺序按角色存在 settings.ini（`inventario_orden`：物品 id），在 Sort 或移动物品时写，`S_InvList` 之后恢复（`ordenar_por_ids`）。**验证：** 现场测试重启客户端后顺序保持。
- **待办或已知：** 新物品排在最后；保存的顺序在 设置 > 角色（"Quitar orden"）里清除。多个一起丢到地上或垃圾桶没现场测（与单个同一条路径，只是循环）。

## 隐身、复活、旁观模式与回到登录

![已复活](docs/capturas/resucitar.png)

- **隐身**（`S_Invis`：d id，c 1/0）：服务器发给角色自己（隐身层、法术、GM 的 `.invisible`）；别人收到 `S_RemoveObject`。角色画成半透明（`FLAG_INVISIBLE`，与 `S_CharPack` 同一个标记，所以 GM 看隐身的也一样）。**验证：** Charla 用 `.invisible`：`S_Invis` 1，角色半透明。
- **复活**（`S_Resurrection`：d 谁，c 类型，d 谁复活的，d 职业）：发给被复活者与看到的人。尸体重新活着（不播死亡动作），若是玩家，"You have died" 框消失。**验证** 用两个客户端：Prueba（非 GM）用 `--aceptar`，Charla 用 `.recall Prueba`、`.death Prueba`，几秒后 `.ress`：问题 322、是（`C_Attr`）、`S_Resurrection`，Prueba 站着 89/89。
  - 若 `.ress` 与 `.death` 同一瞬间到，服务器在 `S_Resurrection` 之后发死亡动作（死亡延迟播放），客户端就一直显示一个活人的尸体。只会在连着用 GM 命令时发生。
- **旁观模式**（幽灵：花 100 adena 看 Ultimate Battle，或在里面输了之后）：自身角色带 128 标记时上方出现 "Leave spectator mode" 按钮，发 `C_ExitGhost`，服务器把它送回原处。**没现场测**（需要 Ultimate Battle）；命令有测试。
- **回到登录**（选角里的 "Back"）：断开前用 `C_ReturnToLogin` 通知，同原版。**验证：** 包发出，下一次登录能进，没有"已在线"。`--pulsar` 现在在选角里也能用。

## 传送门

- **格式**（`recursos/mapa.*`）：`.s32` 末尾在物体之后有三个块：`u32 n` × 5 字节（l1j-client 的 "HideSwitches"）、`u32 n` × u32（tile 组）与 `u16 n` 个传送门 × {u8 长度, 名字, u8 x 半格, u8 y, u16 目标地图, i16, i16}。l1j-client 用另一种格式读（固定 9 字节记录），出来是乱的。
- **对服务器**（地图 4）：客户端有 120 个传送门（67 个是同图内的跨界）；`dungeons` 表的 74 个里，42 个在同一格（38 个目标地图相同），6 个在邻格，26 个只有服务器有。
- **使用**（`mover_jugador`）：要进一个阻塞格且它是地图的传送门时，用 `C_EnterPortal` 带其格子，同原版。只有服务器有的那些仍用朝阻塞格的一步（`C_MoveChar`，它也查表）。在可通行格上普通一步就够：所以服务器没有的传送门不妨碍踩上去。
- **验证：** Charla 在 (32686, 33377) 向北一步：`C_EnterPortal`（32686, 33376）并传送到 Windawood 城堡（地图 29）。格式用真实段测（`tests/test_recursos.cpp`）。

## Buff：图标与附魔武器或盔甲

![buff 图标](docs/capturas/buffs_iconos.png)

- **缺的图标：** Enchant Strength（Mighty）与 Enchant Dexterity，以及精灵的（Dress Mighty/Dexterity），在 `S_Strup`（120）与 `S_Dexup`（28）到达，此前没解码。现在是生效状态，用该法术的图标（类型 5 法师、2 精灵；药水用 "STR"/"DEX"）。
- **Bless Weapon、Holy Weapon、Enchant Weapon、Blessed Armor、Shadow Fang：** 服务器不发图标，只发消息 161（"... brilla"）。客户端在施放后收到它时登记效果，时长取 `spells`（`duration=`）。
- **Enchant Weapon 与 Blessed Armor 不能用：** 服务器在 `C_UseSkill` 里目标的位置读要附魔的物品（`_itemobjid`），客户端没发（回 79，"什么都没发生"）。现在发已装备的武器或盔甲（身体）；`spells` 的类别说是哪个（`SpellEnchantWeapon`、`SpellBlessedArmor`；`SpellEnchantCurrentWeapon` 用已装备的不指明）。
- **验证** 用 Aprendiz（法师）与装备的匕首：Enchant Strength（`S_Strup` 1200 秒）、Bless Weapon（161）、Enchant Dexterity（`S_Dexup`）与 Enchant Weapon（带匕首的 id：161）显示四个图标（20m、20m、20m、30m）。没装备盔甲时 Blessed Armor：79，符合预期。
- **没有图标包的 buff**（Advance Spirit、Light、Counter Magic，很多精灵、骑士与黑暗精灵的）：原版客户端在 `spells` 里带每个的时长，所以它自己计时。现在对自己施 buff 时，若角色的图标在其图形（`S_SkillSound` 带 `spells` 的 `graphic=`）3 秒内到达就放上；没有 `graphic=`（Light）就用 1,5 秒内到的第一个。服务器也发自己的（Holy Walk、Shield…）时只画一个。**验证** 用 Aprendiz：Advance Spirit（20m）、Light（60m）与 Holy Walk（59s，只一次）（`docs/capturas/buffs_propios.png`）；用 Cloud（骑士，仅为测试升等级与血量，之后恢复）：Reduction Armor 与 Solid Carriage 都登记。
- **数据里没图标的魔法：** `spellicon.idx` 有 168 项，其中 0 项是骑士的（Shock Stun、Reduction Armor、Bounce Attack、Solid Carriage、Counter Barrier）、Armor Break、Avatar、Triple Arrow、Elemental Falldown、Counter Mirror、Aqua Protect、精灵的 169–176 与 Bloodlust；龙骑士（181–195）与幻术师（201–220）在文件之外。它们显示为带名字头几个字母的框。有一系列状态图标（1576–1600，风格同 Holy Walk 的 1578）很可能就是这些，但没有可读的数据文件说哪个是哪个：那张表应该在 `lin.bin`（加密）。待办：与原件对比后手工分配。

## 施法者周围的区域法术

![Tornado](docs/capturas/area_tornado.png) ![Blizzard](docs/capturas/area_blizzard.png)

- **不需要目标：** Tornado、Fire Storm、Blizzard 与 Freezing Blizzard 影响施法者周围的区域（服务器里目标 "none"、范围 4、3、10 与 10）。说明写 "Area of Effect Within N cells"，同 Lightning Storm 与 Meteor Strike，那两个是对目标放；区别在 `spells`：前几个没有 `range=`。现在立即施放，不问目标。
- **图形：** 在 `S_RangeSkill` 类型 0 到达，带受影响列表；客户端把它放在每只怪物上（没怪物就什么都看不见）。现在放在施法者的格子上，按 `spells` 的类别分配：`SpellTornado`，4 份（屏上上下左右，在范围一半处）；`SpellBlizzard`，在范围整个圆里每 3 格一个（10 格：整个原版屏）。精灵（758、1819、757、3933）都是单帧效果：原版在可执行文件里组装，所以布局是近似。
- **验证** 用 Aprendiz：Tornado 与 Blizzard 不带目标（4 字节的 `C_UseSkill`；服务器回 `S_RangeSkill` 类型 0）与截图。分类与包有测试。
- **待办：** 与原件对比 4 个龙卷风的距离与暴风雪的密度。

## 名字颜色：PK 与怪物等级

![等级](docs/capturas/nombres_nivel.png) ![粉色](docs/capturas/nombre_rosa.png)

- **粉色名**（`S_PinkName`：d id，d 秒）：在普通区攻击另一个守法玩家的人变粉色 180 秒（对他自己与看到的人）；0 秒就结束。按对象保存（`O_ROSA`）。**验证** 用两个客户端在地图 4 的一块野外：Charla 用 Ctrl 攻击 Prueba；两人都收到 `S_PinkName` 180，Charla 看起来是粉色。（之后两人都回到 Talking Island。）
- **按等级着色的怪物：** `S_NPCPack` 带怪物等级（HP 之后的第二个字节；角色是 0）。比玩家低很多（≤ −10）名字白色，差不多绿色，稍高（≥ +5）黄色，高很多（≥ +10）红色（`nivel_relativo`，`mundo/mundo.h` 里的 `DIF_*`）。NPC 仍是天蓝。**验证** 用 Aprendiz（30 级）：Rock Golem（5）白，Scorpion（26）绿，Elekkadom（35）黄，Jack-O-Lantern（45）红。
- **待办：** 阈值是近似（同用户记忆；数据里没有）；Boss 不区分：包里不说怪物是不是 Boss。

## STR 与 DEX 药水、其他效果与重置属性

![重置属性](docs/capturas/reiniciar_atributos.png) ![STR 药水](docs/capturas/pocion_fue.png)

- **STR 与 DEX 药水**（Flora、兴奋剂、天赋）：以 `S_Strup`/`S_Dexup` 到达，增量在类型的位置（6），所以靠包分不出与魔法的区别；图标用刚用的那个物品的。**验证** 用 Aprendiz 与药水 40922：`S_Strup` 300 秒与药水图标（5m）。
- **`S_Liquor`：** 1 是醉酒（画面摇到 0），8 是第三加速器：所有动作 × 0,87（同服务器的 `AcceleratorChecker`）与栏上的效果（600 秒；包不带时间）。**`S_SkillIconBlessOfEva`：** 水下呼吸，带时间。**`S_Ability`：** 传送与召唤的控制戒指；会保存（客户端已经会问传送目的地，召唤以服务器页面到达）。
- **重置属性**（`app/reinicio_ui.cpp`；`S_CharReset` 与宠物菜单共用 33：子类型 1–3）：用 Candle of Reminiscence 与 Lolo 说话（Gludio，动作 "ent"）；服务器把角色送到地图 997 并打开窗口：
  1. 建角色时的 75 点（服务器不校验：每项在基础与基础 + 职业加成之间，总和 75；`pantalla_crear.cpp` 的表）；
  2. 升级：一次 1 或 10 直到 50 级；之后每级在一个所选属性上加一点；最后一级结束（`C_CharReset` 2，8 + 属性）；
  3. 若有灵药，分那些点（`S_CharReset` 3、`C_CharReset` 3）。
  **验证** 用 Aprendiz（法师，30 级）与 `--reiniciar-atributos`：`S_CharReset` 1（12/6/10/30）、初始属性、2 × 10 级与 9 × 1 带其 `S_CharReset` 2、结束、蜡烛消耗、回到 Gludio 仍 30 级。之后恢复了它库里的行。
- **待办：** 灵药分配没测（Aprendiz 没有）；原版用自家图片显示这个窗口，这里是文本窗口。

## 队伍、屏蔽、好友与服务器音效

![队伍面板](docs/capturas/grupo_panel.png)

- **队伍面板**（`dibujar_grupo`、`app/social_ui.cpp`）：`S_PacketBox` 104 带队长与每人血量的列表（给加入者），105 是加入者（给别人），106 是新队长；血量由 `S_HpMeter` 更新，服务器发给全队，即使很远。用消息 418（解散）、419（被踢）或 420 带自己名字清空。左侧中部，其他成员带血条，队长带 "*"。**验证** 用两个客户端在地图 2005：Charla `/invite Prueba`，Prueba `--aceptar`：Prueba 收到 104，看到 "* Charla" 与其血量；Charla 收到 105 与 "Prueba entered the party"。
  - 服务器在 104 列表里发的血量是 0 或 100（算 `(int)(hp/max) * 100`）；真实的随后由 `S_HpMeter` 到。
- **屏蔽：** `/exclude 名字`（`C_Exclude`）屏蔽或解除；服务器用 `S_PacketBox` 18 或 19 确认，并用 17 发列表。**验证：** `/exclude Hooper` → 18。
- **好友：** `/buddy`（`C_Buddy`："buddy" 页带列表与谁在线）、`/addbuddy` 与 `/delbuddy`。**验证：** `/buddy` → `S_ShowHTML` "buddy"。
- **聊天组：** `/chatparty`（列表）、`/chatoutparty`、`/chatbanish 名字`（`C_ChatParty`）。**验证：** 不在聊天组时 `/chatparty` → 消息 425。
- **`S_Sound`：** 服务器要求的音效（`sound/<n>.wav`）。有测试；没现场查是哪个物品触发。

## 玩家商店

![商店](docs/capturas/tienda_jugador.png)

- **在哪：** 只在市场房间（地图 340、350、360 与 370；外面服务器回消息 876）。
- **卖家**（`app/tienda_ui.cpp`）：动作 70 的 `S_DoActionGFX` 带商店标题（后来到的人也收到）。他们被画成坐着（动作 70 的最后一帧），标题无底、带自己的颜色在名字上方。点击走到 2 格内请求列表（`C_ShopList`）；`S_PrivateShop` 类型 0 带他卖的（顺序、祝福、图标、数量、价格与名称），类型 1 带他收的，只含他有用的自己的物品。
- **买与卖给他：** 窗口有 "Sells" 与 "Buys"；点一行用数量对话框问几个，发 `C_Result` 类型 0（顺序与数量）或类型 1（自己的物品、3 字节数量与顺序）；之后重新请求列表。
- **自己的店：** `/shop 标题` 打开搭建窗口：点背包里一个物品问单价，并把整堆加进去；"Open" 开店（`C_Shop` 0 带列表与标题），"Close shop"（或再 `/shop`）关店（`C_Shop` 1）。
- **验证** 用两个客户端在地图 340 与 `--tienda-propia` / `--cantidad`：Charla 用 3 瓶 Potion of Bravery 单价 50 开 "Vendo pociones"；Prueba 看到她坐着带标题，点击（5 格：3 步与列表），买 1：`S_AddItem`，她的 adena 106 → 56，列表剩 2。库里：Prueba 56 adena 与 1 瓶；Charla +50 adena 与 2 瓶。（之后两人回到 Talking Island。）
- **待办：** 自己的店只卖（`C_Shop` 的购买列表是空的）；"Buys"（卖给别人）没现场测；价格与标题不能在窗口里编辑（标题用 `/shop 标题` 给）。

## 村庄布告栏与邮件

![布告栏](docs/capturas/tablon.png) ![邮件](docs/capturas/correo.png) ![新邮件](docs/capturas/correo_sobre.png)

- **布告栏**（`app/tablon_ui.cpp`；gfx 1544、1546、1557、1559、2205、2207）：点击走到它跟前发 `C_Board`（以前发 `C_NPCTalk`，服务器对布告栏不回）。`S_Board` 带一页最多 8 个主题（id、作者、日期、标题；第一页还有费用 300）；"Next" 用最后一个主题请求下一页（`C_BoardBack`）；点击读主题（`C_BoardRead` / `S_BoardRead`）；"Write"（标题与文本）发布（`C_BoardWrite`），作者能删自己的（`C_BoardDelete`）。服务器收 300 adena 而不检查够不够：客户端没钱不让发。
- **邮件**（`app/correo_ui.cpp`）：`/mail` 打开收件箱（Inbox、Clan、Saved：`C_Mail` 0–2）；点击读信（0x10+），"Delete"（0x30+）与 "Keep"（0x40，到已保存）。"Write" 写给一个角色（50 adena）或整个血盟（每人 1000）：收件人、主题与正文。主题与正文用 UTF-16LE（主题、0 0、正文、0 0）；客户端只写与显示 ASCII（其余 "?"）。新信（`S_Mail` 0x50）在聊天里提示。服务器在进游戏时发收件箱。
- **验证** 在 Talking Island 布告栏（地图 0）与两个角色，用 `--pulsar` 与模拟点击写：Charla 发布 "Hola tablon"（`C_BoardWrite`，页面 1 个主题，库里少 300 adena），读它（"Charla 26/10/31 Hola tablon"）并删除（空页；库里 0 个主题）。Charla 给 Prueba 写 "Hola correo"（副本的 `S_Mail` 0x50 与投递的 0x20）；Prueba 打开 `/mail` 读到 "From Charla: Hola correo"。
- **原版图形：** 邮件窗口用 `Sprite.pak` 的（在 1444 个 `N.img` 的缩略图页里找的）：纸 656、已读标记 657、关闭 658、Write 662、Delete 664、Cancel 578 与 Send 582（每个按钮带 N + 1 的高亮）；纸上深色墨。没有一张是"新邮件"的信封：通知是自绘的，左上角一个带印章的信封，带未读数量（来自服务器进游戏时发的收件箱与每个 `S_Mail` 0x50），闪动，点击打开邮件。**验证：** Charla 从新窗口写 "Sobre nuevo"；Prueba 进入，看到信封带 1，点它打开收件箱（一封已读带标记，一封新的未读）。
- **顺手：** 背包的垃圾桶用原版的（1003；有物品在上面时 1004 高亮）。
- **待办：** 正文一行（显示时被切成几行）；没有重音与非 ASCII 字符；原版的翻页箭头（666/667、672–675）不用（显示 10 封）。

## 角色装备

![装备](docs/capturas/equipo.png) ![装备，简单 UI](docs/capturas/equipo_simple.png) ![邮件，简单 UI](docs/capturas/correo_simple.png)

- **状态窗口的标签页**（Alt+C）："Status"（属性，同以前）与 "Equipment"（`app/equipo_ui.cpp`），同原版在同一个窗口里显示。
- **原版的图：** `Sprite.pak` 的 981（179×275），在缩略图页里与状态页（982）和边框（983/984）一起找到：人形剪影，每个身体部位一个框，加 "Armor Class"。每个框里是已装备的图标：部位从物品的用途类型来（1 武器、2 盔甲、18 内衣、19 斗篷、20 手套、21 靴子、22 头盔、24 项链、25 盾牌、37 腰带、40 耳环），"已装备"从名字后缀来。戒指（23）没有框：小一些画在右下空处。指针在上显示名字与物品属性。AC 在自己的字段里。没有那张图时，同位置的深色框。
- **简单 UI 下**（F2）不用原版背景：装备是从头到脚的部位列表（标签、图标与已装备的名字；戒指在最后一行；"Armor Class" 在下面），邮件用深色框配浅色文字与文本按钮，而不是纸 656 与其按钮。长名字截断时不切开 CP949 字符（`bytes_que_caben`）。
- **验证** 用 Charla：头盔、斗篷、内衣、盔甲、手套、弓、靴子与 AC −13 在各自框里。
- **待办：** 哪个部位放哪个框是从它落在剪影上的位置推的（头盔在头、耳环在侧、靴子在脚）：宜与原件对比；护符与图案（用途 43–48）不显示；"Status" 页仍是自己的边框（原版的 982 留待以后）。

## 房屋与城堡

![拍卖](docs/capturas/casas_subasta.png) ![房屋地图](docs/capturas/casas_mapa.png) ![房屋名](docs/capturas/casas_nombre.png) ![门](docs/capturas/casas_puerta.png)
![塔](docs/capturas/asedio_torre.png) ![王冠](docs/capturas/asedio_corona.png) ![已占领城堡](docs/capturas/asedio_tomado.png) ![税](docs/capturas/castillo_impuesto.png) ![攻城日期](docs/capturas/castillo_fecha.png)
![已宣战](docs/capturas/guerra_declarada.png) ![进入时](docs/capturas/guerra_al_entrar.png) ![投降](docs/capturas/guerra_rendicion.png)

计划：[docs/analisis/PLAN_CASTILLOS_CASAS.md](docs/analisis/PLAN_CASTILLOS_CASAS.md)。

**协议**（字节测试在 `tests/test_proto.cpp`）：
- `S_HouseList`、`S_HouseMap`、`S_War`、`S_CastleMaster`、`S_TaxRate`、`S_Deposit`、`S_Drawal`；
- `S_WarTime` 与 `S_MapID` 共用 opcode 150，靠长度区分；
- `S_PacketBox` 0–4（攻城）；
- `C_War`、`C_TaxRate`、`C_Deposit`、`C_Drawal`、`C_ChangeWarTime` 与带文本的 `C_Attr`；
- "agsel" 页在数据前带房屋。

**房屋**（`app/casas_ui.cpp`）：
- **拍卖布告栏：** 与村庄布告栏同一个 gfx（1544）：点击本来已经发 `C_Board`，服务器回 `S_HouseList`，被丢掉了。
  - 现在是一个窗口，每套房： "Giran house N"（库里的名字是韩文）、面积、结束与出价；滚轮滚动。
  - 点击发 "select" + 房屋。"agsel" 页进 NPC 对话框，列表挪到右边。它的 "map" 与 "apply" 动作带房屋。
- **房屋地图：** 原版的图没在 `Sprite.pak` 里找到。地图是自绘的：村里的房屋地块，取自服务器的 `L1HouseLocation.java`（62 套：Giran、Heine 与 Gludin；Aden 的在服务器里没有坐标）。等距绘制，房屋高亮，带角色。
- **出价：** "apply" 打开数量对话框（"agapply"）。
- **管家：** 全部是 HTML。
  - "name" 问名字（`S_MessageYN` 512）。询问对话框现在为这个问题带一个文本框，用 `C_Attr` 带文本回复。
  - 页面的 "$N" 数据（"agpay" 里管家的名字）用 `desc-e.tbl` 翻译。

**城堡**（`app/castillos_ui.cpp`）：
- **城主**（`S_CastleMaster`）：名字（和徽章）左边画一个王冠。没找到原版的。
- **攻城：**
  - 聊天里的提示与持续期间的顶部横幅；
  - 城门（gfx 类型 11 带 28/29）是门；
  - 城门与塔的损伤（`S_DoActionGFX` 32–37）停在其最后一帧，同开与关；
  - 健康的塔（没有静止动作）用它的第一个动作画；
  - 塔与王冠（gfx 1482）点击攻击：取王冠就是"攻击"它（`C_Attack` → `onAction`）。
- **内务官：**
  - "tax"（`S_TaxRate`）、"cdeposit"（`S_Deposit`）与 "withdrawal"（`S_Drawal`）打开数量对话框，回 `C_TaxRate`、`C_Deposit` 或 `C_Drawal`；
  - "Declare next siege time"（动作 "asktime"，服务器不处理）发 `C_ChangeWarTime`，`S_WarTime` 的 6 个时段进聊天。服务器不让选一个。
- **血盟战：** `/war`、`/surrender` 与 `/ceasefire` + 血盟（`C_War` 0、2、3）。`S_War` 进聊天并带敌方血盟列表。

**服务器：**
- `HouseTable.updateHouse` 用语言设置的 `DateFormat` 存日期。英文 MariaDB 会拒绝，房主与房屋名都存不下。`arrancar.sh` 现在用日文格式（`user.language.format=ja`）。
- 只在 `servidor_local/pruebas/` 里的测试脚本：
  - `subasta_cerrar.sql` 立即结束 Giran 1 的拍卖；
  - `asedio_kent.sql` 开始 Kent 攻城并降低塔与城门的血（启动时读）；
  - `restaurar.sql` 恢复原样。

**对本地服务器验证过**（Charla：81 级王子、GM、Prueberos 队长）：
- **房屋：**
  1. Giran 的列表、Giran 1 的 "agsel" 与其地图。
  2. 出价 100.000；拍卖结束后 Prueberos 赢得房屋。
  3. 管家 Emma："Casa Prueba" 存进库里；门打开（"open"：动作 28 与可通行的 `S_Door`）；"pay" 显示税。
- **Kent 攻城：**
  1. 横幅与提示。
  2. 裂缝 32、33、34 与塔被摧毁（35）。
  3. 王冠出现；Charla 取它：`S_CastleMaster` 1，Prueberos 得到 `castle_id` 1。王冠出现在她名字旁。
- **内务官 Ishmael：** 税 20 %（在库里）、存入 1000（资金 1000）、取出资金与下次攻城日期。第一个日期与真实相差不到 182 分钟：服务器就按这个单位取整。
- **战争：** Prueba（临时 GM 权限升到 30 级）创建 "Rivales" 并对 Prueberos 宣战。Charla 进游戏看到 "Your pledge is at war with the Rivales pledge"；之后 Prueba 投降。
- **恢复：** 全部恢复：房屋、城堡、血盟、Prueba，以及 Charla 的 adena 与箭。

**待办：**
- 城门的损伤没现场看到：用弓时，服务器要求视线到城门格，那是阻塞的；需要近战武器；
- 攻城结束（`S_PacketBox` 1）没等到；
- 雇佣兵：服务器不实现；
- 房屋家具。

## 无参数：登录里的服务器与实时控制

![带服务器的登录](docs/capturas/login_servidores_simple.png) ![打开的菜单](docs/capturas/login_menu_servidores.png) ![原版界面](docs/capturas/login_servidores_original.png)

计划：[docs/analisis/PLAN_CONTROL_VIVO.md](docs/analisis/PLAN_CONTROL_VIVO.md)。

- **客户端没有参数了：**
  - 去掉了 53 个 `--algo`、`Automatizacion` 结构及其在 16 个文件里的约 114 处使用；
  - 也去掉了 `LINEAGE_DIR` 与"把 `settings.ini` 的任意键当 `--clave=valor` 传"的规则。
- **服务器**（`plataforma/rutas.*`）：
  - `settings.ini` 里每台服务器一行：`servidor=名字|host|端口|协议|账号`，以及 `servidor_elegido=`；
  - 旧格式会自动转换；
  - 键不再读取也不再保存；账号按服务器记住，进得顺利就记住；
  - 连接时按所选服务器的协议选 opcode 表（未知协议是登录时的一个提示，不是关闭）；
  - `leer_config` 与 `escribir_config` 处理文本，带测试（`tests/test_core.cpp`）。
- **登录：** `ui::desplegable` 带服务器列表（打开的表在自己的窗口层，在所有东西之上），简单 UI 里（账号上方一行 "Server"）与原版里（框的上方），下面写 `host:端口 协议`。
- **窗口尺寸：** 关闭时保存（`ventana=AxB`）。
- **实时控制**（`app/control.cpp`，只在 CMake 选项 `LIN_CONTROL` 下，`debug` 与 `debug-asan` 里开着）：
  - **socket：** 文件式，`0600`；主线程每帧检查一次，不用线程。
  - **命令：** 用与界面相同的函数。公开了 `iniciar_login`、`entrar_juego`、`enviar_chat`、`buscar_item`、`buscar_hechizo`、`activar`、`responder_pregunta`、`aceptar_cantidad` 与 `crear_personaje_rapido`。
  - **等待** 在条件满足时返回。
  - **最终版：** `release` 不带它，若可执行文件里出现 socket 的文本，`cmake/sin_control.cmake` 会失败。`LIN_CONFIG` 也只在 `LIN_CONTROL` 下存在。
- **工具：**
  - `herramientas/lin_ctl.py`（终端与模块；可同时多个客户端）；
  - `herramientas/pruebas/subastas.py`，第一个以脚本形式做的现场测试。
- **已验证：**
  - 坏的登录（原因以错误返回）、登录、角色、`estado`，以及用点击与 Esc 打开菜单的截图；
  - 完整的拍卖测试（列表、一套房、它的地图，以及从 Charla 回到原处的往返），不数帧；
  - 同时两个客户端（Charla 与 Prueba）；
  - 不带控制的 `release`。
- **现场测试作为脚本**（`herramientas/pruebas/`、`todas.py`）：
  - 13 个一起对本地服务器通过：login、moverse、chat_estado、combate_hechizos、inventario、equipo、npc、tablon_correo、subastas、social；以及带 `--servidor` 的 casas、castillos 与 guerra；
  - 最后三个会重启服务器并自己恢复数据库（`servidor.py`：备份角色行、其背包与血盟）。
  - 转成脚本时发现了：
    - **一个客户端错误：** `C_Attr` 第一个字段发 0，所以接受战争或投降什么都不做（见 DESCUBRIMIENTOS）；
    - **控制里的一处竞态：** 命令的回复可能比紧随其后的 `esperar` 先到。现在 `esperar paquete=`/`chat=` 也算上一条命令之后到达的；
    - **`esperar ms=`：** 对服务器需要的，它会忽略紧接在另一次之后的换队。
- **待办：**
  - Windows 上的 socket（`afunix.h`，MULTIPLATAFORMA）；
  - 从登录里编辑服务器列表。

## 3.80C 服务器（L1JGO-Whale）

![进入](docs/capturas/380_entrar.png) ![NPC](docs/capturas/380_npc.png) ![战斗](docs/capturas/380_combate.png)

- **服务器：** [L1JGO-Whale](https://github.com/r0ptik/L1JGO-Whale)，一个 Go 写、用 PostgreSQL 的台湾 3.80C 服务器。`servidor_380/instalar.sh` 把它装到本地：
  - 固定 commit，Go 与 PostgreSQL 来自 Homebrew；
  - 自己的库在 `servidor_380/datos`，端口 5433；
  - 生成的配置在 `l1jgo/local.toml`，名字里没有调试用的 `#npc:gfx`；
  - `arrancar.sh` 在端口 7001 启动，`detener.sh` 停止。
- **`tw380` 协议**（`proto/opcodes.cpp`）：
  - 表按名字取自服务器的 `internal/net/packet/opcodes.go`；
  - 初始包是 opcode 150（种子与 11 个固定字节）；加密同 3.63；
  - **格式差异：**
    - `S_OwnCharStatus`、`S_HPUpdate` 与 `S_MPUpdate` 里生命与魔力是 4 字节（`Lector::vida`，带 `PerfilProtocolo::bytes_vida`）；
    - `S_Door` 是 opcode 209，格式相同；
    - `S_WarTime` 有自己的 opcode（231）：进 `S_MapID` 的解码器，靠长度区分。
  - **其余**（登录、角色列表与创建、进入、`S_CharPack`、移动、聊天、背包、NPC 页面、攻击）不用改就能用。
  - **在 `settings.ini` 里：** `servidor=Whale 3.80|127.0.0.1|7001|tw380|`。
- **用控制现场验证**（账号 `prueba`，角色 Ensayo，从客户端创建；为测试在库里给了 GM）：
  - 登录、创建一个王子并进入（地图 2005，新手岛）；
  - 状态带正确的生命，走路，聊天（带回显）；
  - 背包、`.item`（药水）、`.level 20`；
  - 跟 NPC 说话（`cuse1`、`tutor`，带游戏页面的链接）；
  - `.spawn` 一只 Jack-O-Lantern 并打（每击 9–11；怪物打他 21–25 并杀死他：出现死亡提示）。
- **限制（服务器的或安装的）：**
  - **中文文本：** 物品名与系统消息是中文（Big5；服务器只接受 Big5 或 GBK），安装只带韩文字体：看起来是乱码。NPC 名字用 `$N`，显示正常。
  - **`tw380` 里没有对应**（不发或不认）：公告、`S_Teleport`、蓝色消息、删除法术、宠物菜单、回到登录、布告栏下一页与攻城日期。
  - **opcode 64**（`S_CharSynAck`：装备格、徽章、重置）：没解码。
  - **未测：** 3.80 里的商店、仓库、队伍、交换、血盟、房屋与城堡；`herramientas/pruebas` 的测试用 3.63 服务器的角色。

## 界面：可移动窗口、透明与按钮

![简单 UI](docs/capturas/ui_ventanas_simple.png) ![原版 UI](docs/capturas/ui_ventanas_original.png)

- **移动窗口**（`app/ventanas.cpp`）：
  - 状态、背包、法术、NPC 对话与选项可以拖标题栏移动；
  - 位置存在 `settings.ini`（`ventanas=`），且始终让标题留在屏内；
  - 没动过的仍在原位，只与也在原位的那些互相避让。
- **半透明：** 窗口背景能透出游戏；边框与文字更不透明。不透明度在选项里选（40–100 %；`settings.ini` 的 `opacidad_ventanas=`，默认 255 中的 170）。盖住另一个窗口的窗口用不透明背景画：否则会读到下面那个窗口的文字。
- **窗口间的顺序**（`actualizar_ventanas` 与 `dibujar_ventanas`）：
  - 打开的那个与被点击的那个到前面（`App::orden_ventanas`，从后到前）；
  - 每个在自己的层里画：画时 `Gpu::nivel_ventana` 把它的 `CAPA_UI` 与 `CAPA_UI_TEXTO` 键提到 `CAPA_VENTANAS`、层在深度之上，于是一个窗口整体盖住下面的，文字也包括。拖着的在 `CAPA_ARRASTRE`，在最上面；对话框（询问、polymorph、F1、死亡）在窗口之上；
  - 只有指针下最上面的那个收鼠标：其他的画时把指针藏起来（拖拽时除外，由拖出来的那个窗口处理）。`sobre_ventana` 也只有最上面的那个；
  - 从背包拖出的物品只有落在世界上而不是另一个窗口上才丢到地上。
- **打开时不重叠：** 要打开的窗口的原位盖住另一个已开的窗口时，找第一个空位，从右上到左下，在快捷栏之上（不保存；关掉回原位）。没空位就留在原位并在前面。用户挪过的窗口不动。
- **打开窗口的按钮**，除按键外：
  - **原版 UI：** 游戏自己的按钮（`1005`、`1007`、`1011` 与 `1009.img`，带高亮版），在右面板上方的条上：魔法、状态、背包与选项。指针在上面就看得到是哪个及其键。
  - **简单 UI：** 聊天行右侧的文本按钮：Magic、Status、Items 与 Options。
- **选项窗口：** 界面（简单或原版）、相机、阴影压暗、窗口不透明度、缩放与把窗口归位的 "Reset"。
- **已验证：**
  - 用 `--arrastrar=1100,45,700,300` 拖背包会移动，保存 `ventanas=inventario:626,291`，状态窗口占了它让出的位置；
  - 两种界面的截图；
  - 逻辑 1600×900 下同时五个窗口：没有重叠（`docs/capturas/ui_ventanas_sin_solapar.png`）；1008×552 下放不下就带不透明背景堆叠，模拟点击选项的可见部分把它带到前面（`ui_ventanas_al_frente.png`）。
- **待办或已知：**
  - **打开的窗口：** 在去空位之前会在原位闪一帧（下一帧才检测到）。
  - **原版面板的按钮：** 位置是近似的（面板的空条）。系列中另外三个按钮（退出 1013、队伍/交换 1015、帮助 1017）随各自功能来。
  - **手动拖动：** 拖拽只做了模拟测试；缺用鼠标测。

## 界面：光标

![光标](docs/capturas/cursores.png)

- **何时变**（`app/cursores.cpp`）：
  - **手：** 移动与界面上；
  - **剑：** 怪物上，或 Ctrl 时另一个角色、NPC 或别人的宠物上（攻击它）；
  - **钱币：** 商人上（不按 Ctrl）；
  - **目标圈：** 法术在等目标时。
- **怎么画：** 系统光标（`SDL_CreateColorCursor`，Retina 屏用 64 px 版本）。移动没有用游戏画光标会有的那一帧延迟。
- **原版不在本安装里：**
  - 游戏目录里没有光标文件；
  - `Lineage.exe` 的光标是 Windows 标准（帮助与滚动箭头）；
  - `.pak` 里所有图片与小精灵里也没出现。
  - 大概在加密代码里（`lin.bin`）。这些是同风格的自绘；原版出现了就换掉那三个 16×16 的画。
- **嘴唇** 在 NPC 上（点击跟它说话）；按 Ctrl 是剑（强制攻击）。与其他一样自绘 16×16，在单独的图上检查过。
- **待办：** 光标变化不出现在截图里（它们是游戏的，不是桌面的），也缺手动测试。

## 性能

用 `--perf` 量（日志里每秒一行；F3 overlay 里同样数据），Release，Retina 1600×900 窗口，从起点走 20 步：

| | 之前 | 现在 |
|---|---|---|
| 每帧 CPU，平均 | ~2,2 ms | ~1,5 ms |
| 走路时每秒最差帧 | 5–9 ms | 1,6–3,2 ms |
| 主线程解码，每秒 | 4–14 ms | 0,2–1 ms |
| 稳定期客户端每帧分配 | ~15–30 | 0（只在加载新东西时） |

**测量：**
- 帧的 CPU 含绘制列表排序，只排除 `presentar`（等 vsync 与驱动调用）。以前排序不算在内。
- 分配：插桩的 `operator new`（`core/asignaciones.cpp`，按线程计数）。`SDL_GPU` 里 Metal 驱动的（上传与呈现，每帧约 40 个）不算：它们不取决于客户端。`--perf` 时每秒剩 4 个，是日志行自己的。

**线程预取**（`recursos/precarga.*`）：
- **问题在 I/O，不在 CPU：**
  - 解一个半 tile 只要 0,3 µs，客户端里却要 ~50 µs；
  - `.pak` 是内存映射的（`Tile.pak` 450 MB，`Sprite*.pak` ~5 GB），第一次读某个 `.til` 或 `.spr` 要等磁盘；
  - 一个区域的第一帧要 20–40 ms。
- **现在：**
  - 主线程请求文件并继续画，不等它；
  - 一个线程把它的页读进内存（`madvise(WILLNEED)` 与逐页读）；
  - 一两个帧后，主线程在内存里解码；
  - 队列是无锁 SPSC（`AnilloBytes`）。
- **感觉不到：** 地图的地面与物体在屏幕外的边距里请求。新角色晚一帧出现。
- **仍是即时** 的：界面图、PNG、图标与字形：数量少且在固定屏上。

**图集的 LRU 替换**（`render/atlas.*`）：
- **以前：** 8 页（128 MB）满了，新的就不画了。
- **现在：**
  - 记住每页在哪个帧被画过，满时清掉最久没用的；
  - 当前帧画过的页与第 0 页（白、字形与界面）永不清；
  - `Graficos` 忘掉被清页的区域，再请求就重新解码。
- **已验证：**
  - 用玩具图集测试；
  - 客户端里用 `LIN_ATLAS_PAGINAS=4 LIN_ATLAS_TAM=1024`：走一圈 9 次替换，场景完整，ASan 与 UBSan 下无错。
- **实测：** 正常使用城镇占 2 页。

**磁盘缓存：没做。**
- 解码便宜（每 tile 0,3 µs）；贵的是读磁盘，而 RGBA8 缓存会比原 RGB555 大一倍，还得读它。
- CPU 上唯一贵的是选角的 PNG（总共 ~9 ms），一次，换屏时。

**地图段在单独线程**（`mundo/cargador_segmentos.*`）：
- **以前：** `.s32` 在主线程读（每个 0,5–1 ms）；跨到新区域时同一帧进好几个（最多 ~5 ms）。从不释放：每个访问过的段 ~100 KB。
- **现在：**
  - 渲染请求不等（`segmento_cargado`），一两个帧后收到；游戏逻辑（可通行格）仍即时加载（`segmento`）；
  - `actualizar_segmentos` 每帧一次，保存完成的，释放距绘制边缘超过 2 段的那些。
- **按矩形过滤地图物体：** 渲染直接丢弃屏幕外的整物体，不看它的部件。绘制它们的成本从 ~0,8 ms 降到不到一半，还抵得上透明检查。
- **实测**（Release，1600×900，`.move` 到 Gludio 走 180 步）：平均 CPU 1,13–1,20 ms，与加透明之前一样（1,14 ms；跑与跑之间的变化 ±0,07）。第 3 秒之后的最差帧：2,3–5 ms（以前 4,25）。
- **内存：** 在大陆传送 12 次，RSS 平稳在 ~160 MB。

**文本 arena：** 物品与背包的名字存在只增不减的 arena 里（每来一个新箭数就加一个名字）。现在超过 256 KB 就用活着的压缩（`compactar_textos`）。

**泄漏：** 一次游戏会话用 `leaks --atExit`：415 块（26 KB），全是 macOS 的（开窗口时 AppIntents 的 XPC 连接）；没有客户端自己的。

**试过并放弃：** 一次遍历 5 个直方图、键与索引相邻的基数排序没有改善绘制列表排序（在变化范围内）。

**待办或已知：**
- **第一帧游戏：** 第一秒仍有一个 ~20 ms 的帧：界面图与初始装配。
- **屏幕节奏：** 120 Hz vsync 下最差帧还剩 ~6 ms 余量。

## 测试

```
LINEAGE_DIR=... ./build/debug/lin_tests
[doctest] test cases: 62 | 62 passed | 0 failed
```

最后一个，在 `tests/test_mundo.cpp`：以文本鉴定物品的属性（一件武器与一件盔甲）。复活与隐身在本文件死亡与重启那个用例里；它们的包与命令在 `tests/test_proto.cpp`。

最后 2 个，在 `tests/test_mundo.cpp`：文本 arena 压缩而不改名字，以及加载线程的段（与即时加载的相同、物体带范围与矩形、远处的释放）。

交付项 9 的在 `tests/test_proto.cpp`：询问、交换、称号、徽章、血盟页（3 个数据变 5 个）与社交命令的字节。

最后 6 个：
- `tests/test_recursos.cpp` 里：地图 2005 的阴影是半透明 tile，PNG 的光晕转成 alpha；
- `tests/test_atlas.cpp` 里：架子、替换最久没用的页与受保护的页；
- `tests/test_asignaciones.cpp` 里：10 轮解码 50 个对象的移动与聊天、应用、插值、预取与图集，一次分配都没有（带一个计数器真在计数的对照）。

交付项 4 的 7 个用例在 `tests/test_chat.cpp`：
- `C_Chat` / `C_ChatWhisper` 的频道前缀与格式；
- 普通聊天、喊话、系统、私聊、NPC、消息与状态包的解码；
- 聊天环、CP949 截断与气泡；
- 真实的 `string-e.tbl` 与 `desc-e.tbl`；
- EXP 百分比与断行。

没有 `LINEAGE_DIR` 时，需要游戏资源的测试会跳过，同 CI。
