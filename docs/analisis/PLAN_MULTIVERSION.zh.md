# 计划：多协议版本，而解码器里没有 `if (版本)`

**状态：** 第 1、2 阶段已完成；第 3 阶段已推进（分支 `agente/multiversion`）。`s3ep1` 可对本地的 l1j-en/classic 玩（`servidor_classic/`）：登录、**创建角色**、进入、移动、聊天、物品、渲染、**攻击、施法与 NPC 对话**，**背包、使用/装备、删除、商店（购买）与仓库（存入/取出）**，**组队（邀请/接受/离开、窗口与聊天），血盟（创建与查看），称号与徽章**，**交易（两个客户端之间提出/接受）与宠物（召唤、控制菜单与选目标）**，**仓库取出（S_RetrieveList + C_Result）、战斗（攻击、命中/未命中与击杀，带参数化的命中字段）与技能（用 S_AddSkill 学习、用 C_UseSkill 施放）**，**好友（S_Buddy HTML）与宠物进化（Fruit of Evolution → POLY/CHARPACK）**。

目标：让客户端与不同版本的服务器通信（今天 `jp363` 与 `tw380`；将来 `s3ep1`，即 l1j-en/classic 的 US 2009，或其他），**而组包与读包的函数里没有按版本的 `if`**。那些函数应保持与版本无关；所有差异都活在按版本的数据里。

## 1. 现状

- **opcode 号码已经是按版本的数据：** `TablaOpcodes` 每版本一个 `cargar(...)`（`src/proto/opcodes.cpp`）。这是要效仿的模式，不是要改的。
- **要替换的反模式：** `TablaOpcodes` 里的 bool `v380`，以及 `Lector::vida()` 的 `v380 ? d() : h()`。它就是一个版本 `if`；今天放在 helper 里（不在解码器里，解码器已调 `l.vida()`），但它不可扩展：加 `s3ep1` 就要加 `v2009`、`vXXX`，if 会成倍增长。

## 2. 核心想法

版本之间的每一处差异都表达为**按版本配置里的一个数据**，而不是一个分支。数据有两个位置，规则只有一条：

1. **线上号码** → opcode 表（已有）。
2. **包体格式** → 一个 `PerfilProtocolo`：由**数值参数**（字段宽度、可选字节数量、变体）组成的 struct，随表一起每版本加载一次。

规则：解码器（`decodificar.cpp`）与组包器（`comandos.h`）只调用**按配置参数化的类型化 helper**。从不看版本。

### 各类差异如何转换

| 差异 | 今天 / 例子 | 无 `if` 的解法 |
|---|---|---|
| **opcode 号码** | `S_CharPack` = 3 (jp) / 1 (us) | opcode 表（已有） |
| **字段宽度** | 生命 2 字节 (jp) / 4 (tw) | `Lector::leer(perfil.bytes_vida)`：读 N 字节；`vida()` 变成 `leer(p.bytes_vida)`，没有 `?:` |
| **额外/可选字段** | US 的 `S_OwnCharPack` 多一个 `currentWeapon` 字节 | `l.saltar(perfil.bytes_arma_charpack)`（没有时为 0）：解码器永远发同一个调用 |
| **种子与启动 opcode** | init 161 (jp) / 150 (tw) / 125 (us) | 表里的 `cable_init`（已有）；US 的固定种子无所谓（客户端从包里读） |
| **无法调和的结构** | 字段重排、任何参数都救不了 | **例外：** 该版本表里按 opcode 的函数指针。版本选整个函数；函数内部没有 `if`。逐案记录 |

`PerfilProtocolo` 是 `TablaOpcodes` 的一部分（它已是"这个版本的东西，加载一次"），`Lector` 存对它的引用（像今天存 `v380`）。组包器（`Escritor`）对发送时不同的包体用同一份配置。

**不做的事**（会过度设计）：用反射按 schema/DSL 组字段。包体仍用显式调用读；只是会变的数字来自配置。

## 3. 阶段

每个阶段都可编译、测试通过，且不改变 `jp363` 与 `tw380` 的行为。

1. **用配置替换 `v380`**（重构，无新功能）：
   - `struct PerfilProtocolo { u8 bytes_vida = 2; ... };` 放 `opcodes.h`，在 `TablaOpcodes` 内。
   - `vida()` 改成 `leer(perfil.bytes_vida)`（读 N 字节 LE 到 `i32`），没有 `?:`。
   - `jp363` 保持 `bytes_vida = 2`，`tw380` 设为 4。删掉 bool `v380`。
   - 测试：`tw380`（4 字节生命）与 `jp363`（2 字节）的测试已存在；必须仍绿。
2. **`s3ep1` 表与连接**（US 2009，l1j-en/classic）：
   - opcode 表取自 classic 的 `Opcodes.java`（203 个 opcode），按名字，做法同 `tw380`；
   - `cable_init = 125`（0x7D）；
   - 该版本的配置用已知的内容。
   - 加密不动，是同一个 XOR（已验证：同样的掩码与密钥派生）。
   - **已完成。** 对本地的 classic 登录与角色列表 OK。classic 的 `docker-compose` 不可用（Rancher 的 VM 到不了 Docker Hub），于是在 `servidor_classic/` 用 ant + Homebrew 的 MariaDB 原生起（同 `servidor_local`），端口 2000。
3. **用跟踪走一遍包体**（实时控制的 `traza on`）：
   - 每个不同的包体，**往配置加一个参数**，把解码器的调用改成参数化版本（例如 `S_OwnCharPack` 的多字节）；
   - 只有参数救不了的包，才用该版本的按 opcode 函数指针（§2 的例外），并记录。
   - 用实时控制在线验证（登录、进入、移动、聊天、NPC）并截图。
   - **对 classic 在线验证**（库里有种子角色）：进入世界（地图 4）、自身状态（位置、HP/MP/等级）、移动、聊天（带回显）、附近带正确 NPC 名的对象与渲染。没有 "?" opcode：世界的包体足够吻合（解码器是宽容的：`poner` 读它需要的并忽略其余）。截图：`docs/capturas/classic_mundo.png`、`classic_login.png`。
   - **玩法已验证**（种子角色，带 `.` 前缀的 GM）：**攻击**（近战：一只青蛙一击而死；`C_Attack` 与 `S_AttackPacket` 解码），**法术**（法师放 Energy Bolt：`C_UseSkill`、`S_AddSkill`、`S_SkillSound` 与伤害），**NPC 对话**（带链接的 HTML 页渲染）。截图 `classic_skill.png`、`classic_npc.png`。
   - **测试笔记**（与协议无关）：客户端寻路很笨，会被建筑卡住，所以对话/攻击最好先传送到相邻格（`.tele x y mapid`，要 3 个参数）；classic 库里 `Class` 列存的是 classId 的 gfx（0 王子，734 法师），不是 0–6。
   - **创建角色：已修。** 不是协议问题：`C_CreateChar` 的包体与基础/浮点表都与 US 2009 一致。是客户端 bug（从没测过创建）：自动分配把所有点倒进力量（Str 21），超过每属性的绝对上限（Str 20）。在 `pantalla_crear.cpp` 加了 `MAX` 表（服务器的 `maxFixedStats`，游戏标准值），自动分配与 +/- 都遵守它。已验证：从客户端创建的法师（属性总和 75，在上限内）进入了世界。
   - **物品、商店与仓库：一处包体差异，参数化。** `S_AddItem`/`S_InvList` 每物品的包体不同：3.63/3.80 在 id 之后有一个魔法催化剂的 `h` 字段（2 字节），并用 11 字节固定尾巴收尾（`c 10, d 0, d 0, h 0`）；US 2009 两者都没有。配置里加了 `bytes_catalizador_item` 与 `bytes_cola_item`（默认 2 与 11，`s3ep1` 为 0 与 0），`leer_item` 从 `l.h()` / `l.saltar(1+4+4+2)` 改成 `l.saltar(perfil.bytes_catalizador_item)` / `l.saltar(perfil.bytes_cola_item)`。没有这个，背包会逐物品错位。在线验证：背包的名字、gfx、附魔与数量都正确；**使用/装备**（药水 20→19，匕首 "(Armed)"）、**删除**（移除物品）、**商店**（商人的购买列表带名字与价格，以及自己的 adena）与**仓库**（存入列表）。截图 `classic_tienda.png`、`classic_almacen.png`。
   - **笔记（与协议无关）：** `s3ep1` 的 `C_DeleteInventoryItem` 只带 id（读 `readD()` 并用 `removeItem(item, item.getCount())` 删整堆）；客户端多加的数量被服务器忽略（多出的 4 字节因补齐到 4 无害）。所以在 classic 里"删除"清空整堆，不是所请求的数量。
   - **是/否问题（S_MessageYN）与其回答（C_Attr）：另一处参数化差异。** 3.63/3.80 前置一个 `h 0` 与一个带问题号的 `d`，回答是 号+类型+答复（答复 2 字节）；US 2009 只发类型（类型已选择问题），回答 1 字节。配置里加了 `bytes_pre_pregunta` 与 `bytes_numero_pregunta`（默认 2 与 4，`s3ep1` 为 0 与 0）：`pregunta` 无 `if` 地做 `l.saltar(pre)` + `l.leer(numero)` + `h 类型`，`responder` 按配置是否带号选长/短形式。这正是**接受组队邀请**所缺的（且对所有是否窗口有用：加入血盟、确认交易、接受/投降战争、传送…）。两种形式的字节测试在 `tests/test_proto.cpp`。
   - **社交在线验证**（对 classic）：**称号**（`/title`、`S_CharTitle`，画在名字上方），**血盟**（`/clan` 创建；`/pledge` 显示 `pledgeM` 列表），**徽章**（`/emblem` 上传 384 字节，`S_Emblem` 解码并画在名字旁），**组队**（`/invite` 邀请、接受是否提示、`/party` 打开带队长与成员的 HTML 页、用 `#` 双向队伍聊天、`/leaveparty` 离开）。截图 `classic_titulo.png`、`classic_clan.png`、`classic_emblema2.png`、`classic_grupo_B.png`。
   - **笔记（与协议无关）：** `s3ep1` 里队伍成员用 `S_HpMeter`（血条）通信，`S_Party` 窗口是按需的 HTML 页（`/party`）；没有填客户端原生成员面板的组队 `S_PacketBox`（子 104/105/106），所以那个侧面板为空，即使队伍存在且工作。用 HTML 页填充它是客户端改进，不是协议。
   - **交易：无需改动，被是否提示的修复覆盖了。** 两个客户端间的完整流程不动代码即可：A 面对面 `/trade`（FaceToFace 要求相邻且互相看着）触发 `S_Message_YN(252)`；B 用已参数化的短形式接受，双方打开窗口（`S_Trade`）；A 提供物品（`C_TradeAddItem` = `d 物品, d 数量` ↔ 带侧/gfx/名/祝福的 `S_TradeAddItem`），两个 `C_TradeOK` 之后物品真的转移（A 收 `DELETEINVENTORYITEM`，B `ADDITEM`，双方 `TRADESTATUS`）。截图 `classic_trade_B.png`、`classic_trade_B_recibido.png`。**classic 服务器细节：** GM 登录时是隐身的（命令 `invis` 带 `run_on_login=1`）；交易要求互相可见，所以 GM 角色交易前要 `.invis` 让自己可见。
   - **宠物：宠物按角色绘制，菜单是 HTML（同组队）。** `S_PetPack` 就是 `S_CharPack`（opcode CHARPACK），所以召唤的宠物在地图上直接渲染，无需特殊处理。**控制菜单**（`S_PetMenuPacket`）实际是带 `anicom`/`moncom` 页的 `SHOWHTML`（攻击、aggressive/defensive、静止、展开、alert、拾取、遣散、取名），不是 3.63/3.80 的二进制 `S_PetCtrlMenu`；对它说话时打开（`C_NPCTalk` → `onTalkAction`）。"攻击"动作（`attackchr`）回 `S_SelectTarget`（opcode 61，`d id`），客户端解码并进入"选目标"模式。因此与组队一样，**原生宠物侧面板**（`App::mascotas`，由 `S_PetCtrlMenu`/PETCTRL 填充）在 `s3ep1` 为空：classic 用 HTML 控制宠物。对 classic 测：`.createpet Wolf 10` + `.create 41160`（Calling Flute）并使用项圈。截图 `classic_pet_menu.png`。
   - **仓库——取出：无协议改动。** 存入与取出用 `C_Result`（类型 2 存、3 取）；存的东西的列表由 `S_RetrieveList`（SHOWRETRIEVELIST）到达。与 Storage^Karim 的完整循环已验证：`accion deposit` → `C_Result` 类型 2；`accion retrieve` → `S_RetrieveList` 打开带物品的窗口；选择并 OK → `C_Result` 类型 3（带列表里来的 id），物品回到背包（每件收 30 adena）。截图 `classic_almacen_retiro.png`。
   - **战斗：一处包体差异，参数化（`bytes_golpe_ataque`）。** 在 `S_AttackPacket` 及其所有变体（`S_AttackMissPacket`、`S_AttackPacketForNpc`、`S_UseAttackSkill`、`S_UseArrowSkill`）里，命中字段在 US 2009 是 **1 字节**（`writeC`），自 3.3c 起是 **2**（`writeH`）；jp363 的 `S_AttackPacket.java` 自己保留了两种注释形式（`writeC(0x01) // 3.0c` 对 `writeH(0x01) // 3.3c`）。对 classic 按 2 字节读会让方向错位，更糟的是把**带方向的未命中**（`00 04`）读成命中（`0x0400`）。配置里加了 `bytes_golpe_ataque`（默认 2，`s3ep1` 为 1）；`ataque` 用 `leer(perfil.bytes_golpe_ataque)`。在线验证：Ensayo 命中（`golpe 01`），怪未命中（`golpe 00, dir 04`），以及 `.spawn 45005`（Frog，1 HP）被杀死（死亡的 `DOACTIONGFX` + `EXP`）。法术分支（`S_UseAttackSkill`，例如对狼放 "Lighting"）也用 1 字节命中解析：`12 | 攻击者 | 目标 | 06(命中) | 02(方向) | seq d | gfx h | ...`；用 2 字节时弹道尾巴会错位。截图 `classic_combate.png`。
   - **技能：无协议改动。** `.addskill` 发 `S_AddSkill`，客户端解码（头 32/50/100 与位行；`l.error = false` 放过会变的补齐）并用法术、等级与消耗填充魔法窗口。施放（`C_UseSkill`）可用：`lanzar Shield` 串了 `SKILLSOUNDGFX`（施法音效/gfx）、`SKILLICONSHIELD`（增益图标）、`OWNCHARATTRDEF`（改 AC）、`DOACTIONGFX` 与 `MPUPDATE`（耗法力）。截图 `classic_skills.png`、`classic_skills_cast.png`。
   - **笔记——classic 里法术怎么获得（不是 `SKILLBUY`）。** US 2009 里法术靠**使用法术书**（物品 `Spellbook(...)`）学习，其 `C_ItemUSe` 使用会发 `S_AddSkill`（同一个已验证的包）。jp/kr 的 `buyspell` 流程（`C_SkillBuy` → `S_SkillBuy`，`SKILLBUY` opcode）**没有接到 classic 的内容上**：NPC 页里没有 `buyspell` 链接，`S_SkillBuy` 只作为 `C_SkillBuy` 的响应构造。`SKILLBUY`/`SKILLBUYOK` 保持映射但在 `s3ep1` 无使用。"Wizard Merlin" 是传送员，不是法术导师。
   - **好友（buddy）：无改动，是 HTML。** `C_AddBuddy`/`C_DelBuddy` 发 `s 名字`；`C_Buddy` 回 `S_Buddy`，是 `buddy` 页的 `SHOWHTML` 列表。`/addbuddy Companero` + `/buddy` 打开 "Friends List (Companero)" 窗口。截图 `classic_buddy.png`。
   - **宠物进化：无协议改动。** 给 30 级以上的宠物一颗 "Fruit of Evolution"（物品 40070，`C_GiveItem`），它变成高级形态（Wolf 45043 → High Wolf 45686）：收到 `POLY` + `CHARPACK`（新精灵 gfx 96 → 3199）以及背包里的 "High Pet Collar"。测：`.createpet Wolf 30` + `.create 40070`。截图 `classic_evolucion.png`。
4. **发送侧**（`comandos.h`）：发送时会变的包体用同一标准（比较少；客户端发的包很简单）。若一个都不同，这一阶段就是复查。
5. **文档：** `OPCODES_PENDIENTES.md` 加 `s3ep1` 一节（像 `tw380` 那样）；`ENTREGABLES.md` 加说明；配置在 `opcodes.h` 里记录。

### 尚待对 classic（s3ep1）测试

还没在线验证的区域清单。按"包体可能不同、需要新配置参数"的概率排序（生命、物品、是否提示与攻击命中就是这种情况）。**状态**里列出的其余区域已验证。

- **疑似包体差异（最值得测）：**
  - **商店真实买卖**（`C_Result` 类型 0/1）：只验证了窗口能开与仓库（类型 2/3）；对商人买与卖没有跑过。
  - **修武器**（`FIXWEAPONLIST` / `C_SelectList`）：REPARAR 窗口没有与铁匠跑完整循环。
  - **状态效果：** `PARALYSIS`、`POISON`、`CURSEBLIND`、`INVIS`、`LIQUOR`、`BLESSOFEVA`、`POLY`（玩家的）。包很短，但每个可能带自己的宽度。
  - **复活**（`RESURRECTION`）：死一次并复活。
- **大概是 HTML 或很简单（低风险，未验证）：** 邮件（`MAIL`）、布告栏（`BOARD`/`BOARDREAD`/`BOARDWRITE`/`BOARDDELETE`）、门（`DOOR`）、传送书签（`BOOKMARKS`/`BOOKMARK`/`BOOKMARKDELETE`）、私人商店（`PRIVATESHOPLIST`）、`PINKNAME`、`TRUETARGET`。
- **未碰的大系统：** 血盟战争与城堡（`WAR`、`CASTLEMASTER`、`TAXRATE`、`CHANGEWARTIME`，城堡基金 `DEPOSIT`/`DRAWAL` —— 尽管同名叫法，流程与个人仓库不同）；房屋与拍卖（`HOUSELIST`、`HOUSEMAP`）；其余血盟：并入第二个成员（`JOINCLAN`）、驱逐（`BANCLAN`）、血盟之间战争。
- **tw380：** 没有可用的 3.80C 本地服务器源码；`bytes_golpe_ataque` 按默认 2（writeH）假定，未在线验证。
- **客户端缺口，不是协议（上面已记录）：** classic 里原生的组队与宠物侧面板为空（服务器用 HTML 发）；`SKILLBUY` 已映射但休眠（classic 靠书学 → `S_AddSkill`，已验）。填充它们是 UI 改进。

接下来最划算的：商店真实买卖（闭合 `C_Result` 循环）与状态效果，它们最可能需要新配置参数。

## 4. 本计划之外

- **游戏资源：** 客户端用安装里的 3.6x 素材绘制（精灵、NPC id、地图、文本表）。US 2009 的是另一套；即使协议能连，gfx、物品名、地图与 HTML 页也可能不符。这是另一个问题（数据，不是网络），真的玩起来才看得到。
- **每个版本能玩多少：** 由第 3 阶段的在线测试衡量，不由本计划决定。

## 5. 风险

- **US 2009 的包体差异比 3.80C 大。** 某些包可能需要按版本的函数指针（那个例外），而不只是参数。若这变成常态而非例外，值得重新考虑（也许真该上 schema），但要在测过之后。
- **配置可能膨胀。** 到了几十个参数，就说明两个版本对同一族解码器来说差太多了；到那时再评估，不是一开始。
- **某个参数默认值错** 会静默弄坏一个版本。每个新参数以 3.63（基准情形）的值起步，并在改动时加字节测试。
