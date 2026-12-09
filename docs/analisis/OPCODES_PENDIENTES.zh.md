# 服务器有、客户端未实现的 opcode

两套测试服务器，两套 `src/proto/opcodes.cpp` 的表：
- **`jp363`**（L1J-JP 3.63c，`servidor_local/l1j-jp`）：本文主体。
- **`tw380`**（台湾 3.80C，L1JGO-Whale，`servidor_380/l1jgo`）：末尾单独一节。

把 `servidor_local/l1j-jp`（L1J-JP 3.63c：`codes/Opcodes.java`、`packets/PacketHandler.java`）与 `src/proto/opcodes.cpp` 的 `jp363` 表对照。只算服务器真正使用的：出现在某个发送它的类里的 `S_OPCODE_*`，或在 `PacketHandler` 里有 `case` 的 `C_OPCODE_*`。括号里是线上值。

要复现这项检查：脚本在文末描述。实现一个就在同一个提交里把它在这里划掉（或移到"已完成"）。

## 概要

最近一次复查：2026-10-31。

- **服务器 → 客户端：** 服务器发 107 个 opcode，缺 3 个，另有 `S_PacketBox`（40）与 `S_SkillIconGFX` 的子类型。
- **客户端 → 服务器：** 服务器处理 91 个，客户端发 76 个。剩下 15 个里，`C_ArrowAttack`（247）与 `C_ChatGlobal`（62）不算缺：它们走 `C_Attack` 与 `C_Chat` 同一个处理函数，客户端已在用。实际缺 13 个。

## 已完成

- 门：`S_Door`（35）、`C_Door`（199）。
- 状态变化：`S_Paralysis`（165）、`S_Poison`（93）、`S_CurseBlind`（238）。
- 给物品：`C_GiveItem`（244）。数量：`S_InputAmount`（253）、`C_Amount`（109）。
- 宠物：`S_PetCtrlMenu`（33）、`C_PetMenu`（217）、`C_UsePetItem`（213）、`S_SelectTarget`（177）、`C_SelectTarget`（155）、`S_TrueTarget`（110）。
- 修理武器：`S_SelectList`（208）、`C_FixWeaponList`（106）、`C_SelectList`（238）。
- 书签：`S_Bookmarks`（11）、`C_Bookmark`（134）、`C_BookmarkDelete`（223）。
- 回到选人：`C_ChangeChar`（237）。
- 背包垃圾桶：`C_DeleteInventoryItem`（209）。
- 鉴定：`S_IdentifyDesc`（43)，以及带目标物品的 `C_UseItem`（附魔也是）。被鉴定物品的属性不是单独的包：它们在 `S_AddItem`、`S_InvList`、`S_ItemStatus` 里，以前被丢弃。
- 隐身、复活与观察者模式：`S_Invis`（57）、`S_Resurrection`（227）、`C_ExitGhost`（210）。回登录：`C_ReturnToLogin`（218）。
- 客户端地图传送点：`C_EnterPortal`（249），带 `.s32` 末尾的列表。
- Enchant Mighty/Dexterity 与 Dress Mighty/Dexterity 图标：`S_Strup`（120）、`S_Dexup`（28）。
- PK 粉色名字：`S_PinkName`（252）。
- 醉酒与第三档加速：`S_Liquor`（31）。Bless of Eva：`S_SkillIconBlessOfEva`（12）。控制戒指：`S_Ability`（116）。
- 重置属性（回忆蜡烛）：`S_CharReset`（33，与 `S_PetCtrlMenu` 同号：子类型 1–3）、`C_CharReset`（236）。
- 队伍：`S_PacketBox` 104、105、106、110（队伍面板）。屏蔽：`C_Exclude`（101）与 `S_PacketBox` 17–19。好友：`C_Buddy`（60）、`C_AddBuddy`（99）、`C_DeleteBuddy`（211）。队伍聊天：`C_ChatParty`（113）。服务器音效：`S_Sound`（84）。
- 玩家商店：`S_PrivateShop`（190）、`C_Shop`（16）、`C_ShopList`（193；opcode 列表里叫 `C_PrivateShopList`）；买卖走 `C_Result`。
- 村庄布告栏：`S_Board`（64）、`S_BoardRead`（56）、`C_Board`（73）、`C_BoardRead`（59）、`C_BoardNext`（221，即 `C_BoardBack`）、`C_BoardWrite`（14）、`C_BoardDelete`（12）。邮件：`S_Mail`（1）、`C_Mail`（22）。
- 房屋与城堡：`S_HouseList`（24）、`S_HouseMap`（44）、`S_War`（123）、`S_CastleMaster`（66）、`S_TaxRate`（72）、`S_Deposit`（203）、`S_Drawal`（224）、`S_WarTime`（150，即 `S_MapID` 的号）、`S_PacketBox` 0–4（攻城）；`C_War`（235）、`C_TaxRate`（200）、`C_Deposit`（35）、`C_Drawal`（192）、`C_ChangeWarTime`（4），以及带文本的 `C_Attr`（512，房屋名）。

细节与验证见 ENTREGABLES.md："门、状态变化、数量与宠物"、"修理武器、书签与切换角色"、"垃圾桶、物品细节与鉴定"与"隐身、复活、观察者模式与回登录"、"传送点"、"增益：图标与附魔武器或护甲"、"房屋与城堡"。

## 1. 对玩法影响最大的

| 功能 | 包 |
|---|---|

## 2. 提示与视觉特效

- `S_ChangeName`（81）、`S_UseMap`（100）：改名、藏宝图。
- `S_SkillIconGFX`：客户端画了 34（蓝药）与 40（Immune to Harm）；缺 15、35、36、56 与 75。
- `S_PacketBox`（40）：客户端用了负重（10）、饱食（11）与光环（0x16）。服务器会发而缺的：决斗（5）、等级上限（12）、闪避（88、101）、限时地图剩余时间（159）、Bless of Ain（82）、退出登录（42）、GM 召唤（45）、等级变更（27）、村长（23）、血盟徽章（`PLEDGE_EMBLEM_STATUS`）、血盟仓库记录（117）。

## 3. 完整系统

- **决斗、结婚、PK：** `C_Fight`（47）、`C_Propose`（185）、`C_CheckPK`（137）。
- **城堡雇佣兵：** `S_HireSoldier`（126）、`C_HireSoldier`（97）。服务器未实现（管家的 "employ" 与 "arrange" 什么都不做）。
- **推荐血盟：** `S_PledgeRecommendation`（192）、`C_PledgeRecommendation`（228）。
- **杂项：** `C_FishClick`（26，钓鱼）、`C_Ship`（117）、`C_Rank`（88）、`C_CallPlayer`（144，GM）。
- **原版发往服务器的选项：** `C_LoginToServerOK`（75：全服聊天与私聊的开关）、`C_CharacterConfig`（129：界面布局）、`C_SendLocation`（41）、`C_ExtraCommand`（157）。

## 台湾 3.80C 服务器（tw380）

把 `servidor_380/l1jgo`（L1JGO-Whale，提交 9a19405：`internal/net/packet/opcodes.go` 与 `internal/handler` 的处理函数）与 `src/proto/opcodes.cpp` 的 `tw380` 表对照。多数包与 3.63 相同只是线上号不同；这里只列不同的。

最近一次复查：2026-11-02。

**可用**（已在线验证；ENTREGABLES.md "服务器 3.80C"）：登录、角色列表与创建、进入、`S_CharPack`、移动、聊天、背包、NPC 页面与攻击。生命与法力用 4 字节（不是 2）；`S_Door` 是 209（`S_ChangeAttr`），`S_WarTime` 是 231。

**服务器发而客户端不解码**（在跟踪里显示为 "?"）：

- `S_CharSynAck`（64）：多用途 —— 装备栏位、徽章、角色重置与角色信息同步。7 个处理函数会发它：影响最大。
- `S_RedMessage`（105）：屏幕中央的红字。
- `S_ChangeName`（46）、`S_ClanName`（72）、`S_ClanAttention`（200）：改名与血盟状态通告。
- `S_ClanMatching`（0）：血盟撮合。0 号与"空包"冲突，需要单独处理。

**3.80 里没有 opcode**（客户端有此功能但没法对这个服务器用；表里保持 0）：新闻（`S_CommonNews`）、`S_Teleport`、蓝字消息、删法术（`S_DelSkill`）、宠物菜单（`S_PetCtrlMenu`）；客户端侧：请求徽章（`C_Clan`）、宠物菜单与物品、选目标（`C_SelectTarget`）、修理列表（`C_SelectList`）、回登录（`C_ReturnToLogin`）、布告栏下一页（`C_BoardBack`）、选择攻城时间（`C_ChangeWarTime`）。服务器用别的机制（宠物走 `S_HpMeter` 的一个子类型）。

**3.80 上未测：** 商店、仓库、队伍、交易、血盟、房屋与城堡。在线测试（`herramientas/pruebas`）用的是 3.63 服务器。

**安装的局限：** 3.80 发中文（Big5）文本，而 Lineage Justice 只带韩文字体，所以物品名和系统消息看起来是乱码。怎么发现的：表按名字取自服务器的 `opcodes.go`，未解码的 opcode 在实时控制的 `traza on` 命令下显示为 "?"（`paquetes` 会列出来）。

## 怎么做的

1. 号码：`Opcodes.java` 里的 `public static final int (S|C)_OPCODE_X = n`（有些名字共用号码：`CHARRESET` 与 `PETCTRL` 都是 33）。
2. 服务器发送的：出现在 `Opcodes.java` 之外某个 `.java` 里的 `S_OPCODE_X`。
3. 服务器处理的：`PacketHandler.java` 里的 `case C_OPCODE_X:`。
4. 客户端：`src/proto/opcodes.cpp` 里的 `{n, Srv::X}` 与 `{Cli::X, n}` 的号码。
5. 子类型：服务器里的 `new S_PacketBox(S_PacketBox.X` 与 `new S_SkillIconGFX(n`，对照 `src/proto/decodificar.cpp` 的 `caja` 函数。
