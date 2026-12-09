# 2009 客户端（`S3EP1U.bin`）opcode 目录

全部来自 2009 年韩服客户端解包后的二进制（`S3EP1.bin`，编译于 2009-01-19）。名字用 L1J 服务器的那套（`S_OPCODE_*`、`C_OPCODE_*`），以便与模拟器和 l1j-client 交叉对照。

## 每个 opcode 是怎么认出来的

合并四类证据：

1. **格式。** 各处理函数读的（`resultados/formatos_opcodes_juego.txt`）或各 `sendPacket` 调用发的（`resultados/opcodes_cliente_servidor.txt`）。与两个公开 L1J 服务器的格式对比（`resultados/emparejamiento_formatos.txt`）：
   - l1j-wk（EN/TW 3.50c，commit `63f37b7`）；
   - L1J-JP 3.63c（commit `403e35a`）。

   只有格式够长或唯一时才是决定性的。
2. **角色变量。** 角色状态处理函数（59，`S_OwnCharStatus`）把各字段写到固定地址。例如当前 HP 写到 `0x8ed488` 的保护变量，最大 HP 写到 `0x8f07e4`。任何写同一地址的处理函数都在更新同一数据。这样确认了 HP、MP、经验、阵营、STR/DEX、时间、AC 与抗性。
3. **字符串。** 各处理函数或其环境用的字符串（`resultados/pistas_manejadores.txt` 与 `resultados/contexto_envios.txt`）。例如背包的 `LinInv1`、仓库的 `deposit`/`withdraw`、音乐的 `music.def`。
4. **反编译。** 小处理函数的反编译，看它们怎么用各字段。

**确定度：**
- **已验证：** 代码能证明（同一变量、同一窗口或同一流程）。
- **高：** 行为与格式吻合，没有更合理的替代解释。
- **中：** 说得通，但也有别的可能。
- **—：** 未识别。只描述已知的部分。

## 服务器 → 客户端

客户端有两张分发表：
- **进入游戏前：** 18 个 opcode（索引在 `0x493720`）；
- **游戏内：** `0x4934f0` 的 128 项，其中 110 项有自有处理函数。

格式不含 opcode 字节。方括号 `[...]` 表示重复块。

### 进入游戏前

| Op | L1J 名 | 格式 | 确定度 | 证据 |
|---|---|---|---|---|
| 125 | `INITPACKET` | `d` | 已验证 | 首个包，不加密；初始化密钥（`0x48bee0`） |
| 89 | `SERVERVERSION` | `c[cdddddcc]c` | 高 | 与 l1j-client 同一张代码页表 |
| 66 | `COMMONNEWS` | `s` | 已验证 | 把文本存到 `Capture\News%04d.txt` |
| 74 | `SERVERMSG`（进入前） | `h c s…` | 高 | 按编号在消息表里找文本；单独处理 0x111–0x113、307、317 与 437 |
| 80 | `CHARAMOUNT` | `cc` | 高 | 角色数与上限；重置 8 个槽 |
| 56 | `CHARLIST` | `sscchhhccccccccc` | 高 | 选人界面的一个槽 |
| 102 | `NEWCHARPACK` | 同 56 | 中 | 用与 56 相同的处理函数 |
| 41 | `LOGINRESULT` | `c` | 高 | 结果码；22 = 账号使用中（L1J 的 `REASON_ACCOUNT_IN_USE`）。游戏内也有 |
| 88 | `LOGINTOGAME` | `cccccc` | 高 | 把 6 字节存进保护变量、覆盖缓冲并进入游戏（`0x475150`）。相当于 `S_LoginGame`（L1J 里 8 字节） |
| 4 | — | `c` | — | 为 0 时打开一个窗口（`0x46d460`），它用客户端 opcode 12 回复。游戏内也有 |
| 62 | 多用途 | `c` + 子类型 | — | 机器人列表、竞技场、`TotalUsers=%d`… 类似 `S_PacketBox` |
| 5, 23, 29, 63, 79, 84, 116 | — | 多种 | — | 共用一个很大的处理函数（`0x46e0c0`），按 opcode 区分；63 读 `cdsch` |

### 游戏内：已识别

| Op | L1J 名 | 格式 | 确定度 | 证据 |
|---|---|---|---|---|
| 1 | `CHARPACK` | `hhdhccccdhsscdsscccc` | 高 | 与 `S_OwnCharPack`/`S_NPCPack` 逐字段吻合 |
| 126 | `MOVEOBJECT` | `dhhc` | 高 | 格式唯一 |
| 59 | `OWNCHARSTATUS` | `dcdcccccchhhhcdcchcccc` | 已验证 | 同 `S_OwnCharStatus`；角色变量的参照 |
| 19 | `OWNCHARSTATUS2` | 7 字节 | 已验证 | 写 STR、INT、WIS、DEX、CON、CHA 与重量：与 59 同一批变量 |
| 96 | `OWNCHARATTRDEF` | `ccccc` | 已验证 | AC 与 4 个抗性，与 59 同一批变量 |
| 34 | `HPUPDATE` | `hh` | 已验证 | 保护 HP（`0x8ed488`）与最大 HP（`0x8f07e4`） |
| 92 | `MPUPDATE` | `hh` | 已验证 | 保护 MP（`0x8ed478`）与最大 MP（`0x8f07e2`） |
| 95 | `EXP` | `cd` | 已验证 | 等级与经验（`0x8f07ec`） |
| 119 | `LAWFUL` | `dh` | 已验证 | 把阵营存进对象；是玩家则另存 `0x8f07e0` |
| 58 | `GAMETIME` | `d` | 高 | 游戏时间（`0x8f07d4`） |
| 51 | `DEXUP` | `hc` | 高 | 时长 + DEX（`0x8f07db`） |
| 106 | `STRUP` | `hc` | 高 | 时长 + STR（`0x8f07d8`）+ 重量 |
| 73 | `MAPID` | `hc` | 高 | 地图号（`0x816764`）+ 水下模式 |
| 31 | `WEATHER` | `c` | 高 | 高半字节 0 = 雪，16 = 雨；低半字节 = 强度 0–3 |
| 124 | `LIGHT` | `dc` | 高 | 对象的光照半径（玩家最小 5） |
| 104 | `HPMETER` | `dc` | 高 | 对象的 HP 百分比（上限 100） |
| 13 | `DOACTIONGFX` | `dc`（自 build 50309 起 `dcc`） | 高 | 播放对象的动作动画 |
| 101 | `SKILLSOUNDGFX` | `dh` | 高 | 在对象上创建图形效果（图形编号） |
| 20 | `SKILLBRAVE` | `dch` | 高 | 类型 0–6，带时长与图标，同 `S_SkillBrave` |
| 49 | `SKILLHASTE` | `dch` | 高 | 类型 1/2，带时长与图标，同 `S_SkillHaste` |
| 28 | `ADDSKILL` | `c` + 掩码 | 高 | 每个位往列表加一个法术（不在表里则 `unknown spell`） |
| 57 | `DELSKILL` | `c` + 掩码 | 高 | 同上，但移除法术 |
| 48 | `SKILLBUY` | `dh` + `[d]` | 高 | 带价格的法术列表（等级² × 因子）；为空则 NPC 语音 |
| 109 | `SKILLBUY`（变体） | `h` + `[d]` | 中 | 同上但无价格；语音 `HorunEv3` |
| 8 | `INVLIST` | `[dcchcdcsc]` | 高 | 初始化背包窗口（`LinInv1`、`.inv`） |
| 33 | `ADDITEM` | `dcchcdcsc` | 高 | 单个对象，格式同 `S_AddItem` |
| 75 | `DELETEINVENTORYITEM` | `d` | 中 | 按 id 从背包移除物品 |
| 9 | `ITEMNAME` | `ds` | 中 | 按 id 改背包里物品的名字 |
| 25 | `ITEMSTATUS` / `ITEMAMOUNT` | `dsdc` | 中 | 两个 L1J 类格式相同 |
| 107 | `ITEMCOLOR` | `dc` | 中 | 物品状态；位 0x80 会显示消息 |
| 12 | `SHOWSHOPSELLLIST` | `dh` + `[dd]` | 高 | NPC 的购买列表与价格，同 `S_ShopBuyList` |
| 60 | `DEPOSIT` | `d` | 高 | 仓库窗口（`deposit`） |
| 67 | `DRAWAL` | `dd` | 高 | 取回窗口（`withdraw`） |
| 37 | `SHOWHTML` | `dssh` | 高 | NPC 的 HTML 对话（`colos`、`pledge`、`buddy`、`agdeny`…） |
| 21 | `TRADEADDITEM` | `chscc` | 中 | 格式唯一，同 `S_TradeAddItem` |
| 10 | `POISON` | `dcc` | 中 | 开关对象的两个指示（绿/灰） |
| 22 | `INVIS` | `dc` | 中 | 把对象标为隐身并从选中的目标里移除 |
| 0 | `REMOVE_OBJECT` | `d` | 中 | 按 id 找对象并删除 |
| 65 | `SERVERMSG` | `hc` + `s`… | 高 | 按游戏内消息表的编号，带最多 N 个参数 |
| 3 | `GLOBALCHAT` | `cs` | 中 | 聊天类型（1–12）与文本 |
| 47 | `WHISPERCHAT` | `ss` | 高 | 显示为 `(%s) %s`（发送者与文本） |
| 71 | `NORMALCHAT` | `cdshh` | 中 | 类型 2（喊话）用坐标算方向，同 `S_ChatPacket` 的喊话 |
| 50 | `NPCSHOUT` | `cdshh` | 中 | 同格式，按 NPC 图形有特例 |
| 120 | `TAXRATE` | `dccc` | 中 | 打开 `tax` 窗口 |
| 26 | `WARTIME` | `hs` / `cd` | 中 | 为 `timetable` 格式化日期 |
| 127 | `MAIL` | `sS…` | 中 | 邮件（`NewMail : Mail Read Error`）；用 UTF-16 字符串 |
| 100 | ping | `c` | 高 | 显示 `Ping time[Server/NPC Server/Auth Server/Cache Server]`。L1J 没有 |
| 55 | 登录提示 | `ss` | 高 | `Account %s has just logged in from %s`。L1J 没有 |
| 43 | 食物 | `dc` | 高 | 写 59 的食物变量 |

### 游戏内：未识别

有处理函数，但格式与线索不足以命名。每项列出观察到的。

| Op | 格式 | 观察 |
|---|---|---|
| 2 | `dhc` | 按对象图形（0x17ce/0x17c0）加效果 |
| 4 | `c` | 见进入游戏前的表 |
| 6 | `dc` + `hh` | 第二字段为 0x47 时读坐标并建辅助对象（可能是钓鱼） |
| 7 | `d` | 把 id 加到最多 0x200 项的列表 |
| 11, 53, 85, 97 | — | 发送回复（客户端 opcode 41/79、41、55 与 114） |
| 14 | `dc` | 按 id 找东西并把 `c - 1` 存进全局结构 |
| 15 | `dc` + charpack | `CHARPACK` 的变体 |
| 16 | `dhhssSScs` | 含 UTF-16 字符串 |
| 17, 114 | `dh`、`hc` | 只放一个带时长的效果图标 |
| 18 | `dh` + `[dc]` | 类似 12 的 NPC 列表；为空时语音 `touma3`/`gayle5` |
| 24, 46, 115 | 多种 | 个人商店（`usershop`） |
| 27 | `hhcc` / `cchhhcccccc` | 用角色等级 |
| 32, 36, 40, 54, 69, 81, 82, 83, 86, 90, 99, 103, 110, 111, 112, 113, 117, 118, 122, 123 | 多种 | 线索不足 |
| 35 | `cddccd` / `hchhhhcs` | 创建多个图形效果 |
| 38 | `ds` | 字符串写进对象的 0x17 字段：`CHARTITLE` 候选 |
| 39 | `ds` | 字符串写进 0x1a，另加文本表在 0x18 的后缀：血盟名候选 |
| 42 | `dd` | 改背包里某对象的一个值 |
| 44 | `dcdh` | 调音乐播放（`music.def`） |
| 45, 77 | `dh` / `ddh` | `npcselect` 对话 |
| 52, 61 | `ch`、`dc` | 读了就丢 |
| 64 | `dc` | 调背包对象的一个方法 |
| 68, 121 | `dhhh` | `npcdeloy` 与 `tax`（城堡） |
| 70 | `dhhs` | 格式类似 `S_Letter` |
| 72 | `dh` / `dshccd` | — |
| 87 | `dc` | 给对象 0x14 字段设指示，改变名字颜色（可能是 `PINKNAME`） |
| 94 | `css` | 同 `S_War`；一个子程序用 MIDI 音乐 |
| 98 | `hc` | 字符串 `pearl` 与 `kaimo` |
| 105 | `h` / `s` / `ss` | 字符串 `RaiseAttr` 与 `monlist` |

**没找到。** `CHANGEHEADING`（`dc`，候选很多）、`SPMR`、`DISCONNECT`、`DETELECHAROK` 与 `NEWCHARWRONG` 都不出现。要分配它们得靠抓包。

## 客户端 → 服务器

有 368 个 `sendPacket` 调用，发出 120 个不同 opcode（`resultados/opcodes_cliente_servidor.txt`）。`resultados/contexto_envios.txt` 里记录了每个的发送函数与字符串。

| Op | L1J 名 | 格式 | 确定度 | 证据 |
|---|---|---|---|---|
| 34 | `CLIENTVERSION` | `chdch` | 已验证 | 收到种子时发（`0x45c0b0`） |
| 46 | `COMMONCLICK` | `c` | 已验证 | 关闭公告时发（`0x46cf60`） |
| 67, 95, 108 | — | `c` | 中 | 公告窗口也发（`0x46ce90`）；95 还从另外两个进入游戏前的界面发 |
| 89 | `LOGINTOSERVER` | `cs` | 高 | 选中角色的名字（`0x470a80`） |
| 50 | `NEWCHAR` | `cscccccccc` | 高 | 格式唯一，同 `C_CreateChar` |
| 54 | `DELETECHAR` | `csc` | 中 | 从选人界面发（`*BANNED*`），带名字 |
| 49 | `LOGINTOSERVEROK` | `ccdd` | 中 | 格式唯一，同 l1j-client 发的 |
| 18 | `CHAT` | `ccs` | 已验证 | 聊天框（`0x420020`）。类型来自前缀：0 普通、2 喊、4 `@`、11 `#`、13 `%`、14 `*`、15 `~` |
| 115 | `CHATGLOBAL` | `ccs` | 已验证 | 同一聊天框，只用于 `&`（类型 3）与 `$`（类型 12），同 `C_ChatGlobal` |
| 92 | `CHATWHISPER` | `css` | 中 | 收信人与文本，由聊天函数相邻的函数发（`0x41ffa0`） |
| 13 | GM 命令 | `cc…` | 已验证 | `/` 命令发 32 次（`/wishmon`、`/suspend`、`setstat`、`notice`…），带子码 |
| 3, 8, 10, 11, 22, 30 | GM 命令 | 多种 | 高 | 由命令解释器发（`teleport`、`banuser`、`kick`、`listuser`…） |
| 15 | `MOVECHAR` | `chhc` | 高 | 同 `C_MoveChar`；另一变体是 `cdc` |
| 119 | `USESKILL` | `cd…` | 高 | 法术函数发 36 次（`%s is out of the range`、`No monsters nearby`） |
| 129 | — | `ccc…` | — | 由与 119 相同的法术函数发 |
| 65 | `NPCACTION` | `cdss` | 中 | NPC 对话发 17 次（`select`） |
| 63 | — | `chcs` | — | NPC 对话（`exitghost`、`deposit`、`RaiseAttr`…） |
| 52 | `PICKUPITEM` / `DROPITEM` | `chhdd` | 中 | 从背包发；两个 L1J 类读 `hhdd` |
| 85 | `GIVEITEM` | `cdhhdd` | 中 | 格式唯一，同 `C_GiveItem` |
| 124 | `AMOUNT` | `cddcs` | 中 | 格式唯一，同 `C_Amount` |
| 43, 44 | GameGuard 报告 | `ccb`、`cdcccc` | 已验证 | 由 GameGuard 控件发（`Speedhack detected`…） |
| 127 | 邮件 | `cchsSS` / `ccd` / `cc` | 中 | 用 UTF-16 字符串发与读邮件 |
| 12 | — | `cc` | — | 回复服务器 opcode 4 打开的窗口 |

没识别出 `KEEPALIVE`：没有任何周期性发送有清晰的独有格式。也没有 `LOGINPACKET`，因为本客户端用启动器准备好的块做认证（见 `README.md`）。

## 在 l1j-client 里的用法

`opcodes_2009_S3EP1.txt` 含本目录中在 l1j-client 里有对应、且确定度为中或以上的条目：
- **客户端（8）：** 版本、点击、选角色、创建角色、进入游戏、聊天、全局聊天与私聊；
- **服务器（28）：** 上表中 l1j-client 能处理的消息。

服务器消息从两个 opcode（74 与 65）翻出。

一些中确定度的条目可能错：聊天 50/71/3、对象 0、对象状态 107 与私聊 92。若 l1j-client 用其中某个出现怪现象，从 `scripts/generar_opcodes.py` 的 `TABLA_2009_*` 里删掉并重新生成即可。
