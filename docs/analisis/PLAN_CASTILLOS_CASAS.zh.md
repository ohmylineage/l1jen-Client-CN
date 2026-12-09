# 计划：城堡与房屋（agit）

**状态：** 已实现（2026-10-31）。做了什么、验证了什么、还欠什么，见 `ENTREGABLES.md` 的"房屋与城堡"一节。

目标：用客户端玩到 L1J-JP 3.63c 服务器已有的血盟房屋与城堡功能：
- 拍卖与购买房屋，进入并使用管家；
- 宣战血盟战争；
- 攻城：城门、塔与王冠；
- 作为城主管理：税率、基金与下次攻城日期。

所有行为由服务器决定。客户端要显示今天被忽略的包、送出缺的包，并在线验证走 HTML 的流程。

来源：
- 服务器：`servidor_local/l1j-jp/src/jp/l1j/server` 里的 `packets/server/S_*.java`、`packets/client/C_*.java`、`C_NpcAction.java`、`model/instance/L1{Crown,Tower,Door,Housekeeper,AuctionBoard}Instance.java` 与 `controller/timer/WarTimeController.java`；
- 数据库 `l1jdb_363`：`castles`、`houses`、`auction_houses` 与 `clans` 四张表。

---

## 1. 有什么、缺什么

**客户端已能用**（不重做）：
- **门：** `S_Door`、`C_Door`、状态 28 开与 29 关，以及格子阻挡。房屋的门与城堡的闸门都是同一个 `L1DoorInstance`。
- **血盟：** 创建、加入、血盟页与徽章。今天有一个血盟 `Prueberos`：Charla（王子，81 级）是盟主，Prueba（王子，1 级）是成员。
- **NPC 的 HTML 查看器：** 动作、`<var>` 与带图标的按钮。管家、宫内大臣与卫兵做的大部分事都是带动作的 HTML 页。
- **数量对话框**（`S_InputAmount` / `C_Amount`）：解码器已认得 "agapply" 与 "agsell"，但没在拍卖上测过。
- **`S_MessageYN`**（是/否问题）。

**缺：今天被忽略的服务器包**

| Opcode | 包 | 格式 | 谁发 |
|---|---|---|---|
| 24 | `S_HouseList` | d 布告栏, h 数量, n × (d 房屋, s 名, h 区域, c 月, c 日, d 价) | 点拍卖布告栏 |
| 44 | `S_HouseMap` | d NPC, d 房屋 | 拍卖布告栏的 "map" 动作 |
| 123 | `S_War` | c 类型, s 盟1, s 盟2（1 宣战、2 投降、3 结束、4 获胜、6/7 结盟、8 "与…交战中"） | 血盟战争；进入游戏时 |
| 66 | `S_CastleMaster` | c 城堡（1–8；0 移除）, d 角色 | 城主：名字上的王冠 |
| 72 | `S_TaxRate` | d 角色, c 最低 10, c 最高 50 | 宫内大臣的 "tax" 动作 |
| 203 | `S_Deposit` | d 角色 | "cdeposit" 动作：放入基金 |
| 224 | `S_Drawal` | d 角色, d 基金 | "withdrawal" 动作：取出基金 |
| 150 | `S_WarTime` | h 6, s 时区, 3 × c, 6 × (d 时间, c) | 选择攻城日期 |
| 126 | `S_HireSoldier` | — | 雇佣兵：服务器没实现（"employ" 与 "arrange" 是空的）。**不在本计划内。** |

**缺：`S_PacketBox`（40）的子类型**
- 0 战争开始、1 结束、2 仍在进行：c 城堡, h 0。
- 3 城堡主动与 4 城堡被占。

**缺：客户端包**

| Opcode | 包 | 格式 | 用途 |
|---|---|---|---|
| 235 | `C_War` | c 类型（0 宣战、2 投降、3 结束）, s 盟 | `/war`、`/surrender` 与战争结束 |
| 200 | `C_TaxRate` | d 角色, c 税率 | 税率窗口 |
| 35 | `C_Deposit` | d 角色, d 数量 | 放入基金 |
| 192 | `C_Drawal` | d 角色, d 数量 | 取出基金 |
| 4 | `C_ChangeWarTime` | 无数据 | 请求 `S_WarTime`（服务器没实现选日期：只显示） |

**一个改变现有布告栏处理的发现。** 拍卖布告栏是一个 **gfx 1544** 的 `L1AuctionBoard` NPC，与村庄布告栏的 gfx 相同。`es_tablon` 已给它发 `C_Board`，`C_Board` 调 `onAction`，而拍卖里的 `onAction` 回 `S_HouseList` 而不是 `S_Board`。所以：
- 点击时不必区分布告栏；
- 客户端对收到的包做反应，而今天 `S_HouseList` 被丢掉了；
- 共有四块拍卖布告栏：Giran（33421, 32823）、Heine（33585, 33235）、Aden（33959, 33253）与 Gludin（32611, 32775）。

---

## 2. 测试环境

先准备环境，因为没有数据什么都验证不了。

1. **两个敌对血盟。**
   - Charla 继续领导 `Prueberos`。
   - Prueba（王子，账号 `prueba`）用 `/leaveclan` 退出，并用 `/clan` 创建 "Rivales"。
   - Prueba 用 GM Aprendiz 的 `.level` 升到 30 级。`C_War` 要求王子 15 级以上，攻城要 25 级以上。
   - 结束时 Prueba 回到 `Prueberos` 与原来的等级，或记录是否值得就这样留着。
2. **强行发起一次攻城。** 没有 GM 命令：`WarTimeController` 读 `castles.war_time`，今天 8 个城堡都是 `0000-00-00`。
   - 一个可重复的脚本 `servidor_local/pruebas/asedio_kent.sql` 把 Kent 的战争（`id = 1`）设为 `NOW()`。
   - 时长：`config/altsettings.properties.xml` 的 `WarTime=2h`。
   - 另一个脚本恢复原样。
   - `corregir_db.sql` 与 `instalar.sh` 都不改：强行攻城只用于测试。
3. **房屋。** 129 套房子都在售（`is_on_sale = 1`，价 100.000，截止 2026-11-02）。
   - 要测管家得赢一场拍卖：脚本把某房的 `deadline` 提前，`AuctionTimeController` 判给它。
   - 另一个办法是直接写 `clans.house_id`。两者都放在同一个测试脚本里，也一并撤销。
4. **自动化。**
   - 复用 `--hablar`、`--npc-accion`、`--cantidad`、`--pulsar` 与 `--decir`。
   - 只补缺的，例如 `--atacar=<名>` 用于塔、闸门与王冠，如果 Ctrl+`--arrastrar` 不够。

---

## 3. 阶段

每阶段以这些收尾：
- `tests/test_proto.cpp` 的字节测试；
- 对本地服务器的在线测试；
- `docs/capturas/` 的一张截图；
- `ENTREGABLES.md` 的一节；
- commit 与 push。

### 阶段 1：协议（无界面）

- **opcode 与事件：** 表里那些进 `Srv`、`Cli` 与 `opcodes.cpp`。每个主题一个 `Ev`，前缀在 `v[]` 里，与其余一致：
  - `Ev::CASAS`，像 `S_Board` 那样的多事件；
  - `Ev::CASA_MAPA`、`Ev::GUERRA`、`Ev::SENOR_CASTILLO`、`Ev::CASTILLO_FONDOS`（税、存入与取出）与 `Ev::FECHA_ASEDIO`。
- **`caja`：** 战争的 0–4 子类型。
- **`comandos.h`：** `guerra`、`tasa`、`depositar_castillo`、`retirar_castillo` 与 `fecha_asedio`。
- **`S_WarTime`：** 日期以自 1997-01-01 17:00 起的 182 分钟为单位编码，再减 1200 分钟。要换成真实日期，并用服务器公式拼出的字节做测试。

### 阶段 2：房屋

- **拍卖布告栏**（`casas_ui.cpp`）：布告栏风格的窗口，按 `ui_simple` 用简单或原版。
  - `S_HouseList` 的列表：名字、区域、截止（月与日）与当前价。
  - 点一套房：`C_NPCAction "select <id>"`。服务器发带 9 个数据的 `agsel` 页（名字、位置、区域、前业主、当前出价、价与截止），显示在已有的 HTML 查看器里。
  - 从那里做 "map" 与 "apply"。
- **房屋地图**（`S_HouseMap`）：原版显示一张带位置的图。
  - 先在 `Sprite.pak` 的缩略图页里找那张图。
  - 找不到就用 `houses.location` 在地图上做标记（若已有小地图），或以文字显示。
- **出价：** "apply" 回 `S_InputAmount` "agapply"。验证数量对话框回 `agapply <房屋>`，且服务器扣 adena 并保存出价。服务器要求盟主、王子、15 级以上且血盟还没有房。
- **管家**（`L1HousekeeperInstance`）：全是 HTML。逐个动作验证：
  - "pay"/"payfee"：房屋税，`agpay` 页；
  - "name"：`S_MessageYN` 512 要一个名字。**要查**原版怎么回文本（`C_Attr` 带字符串？）；
  - "rem"：移除家具；
  - "tel0…"：传送；
  - "upgrade"：地下室；
  - "open"/"close"：门；
  - "expel"：赶走外面的人。
- **房屋的门：** 只有房主血盟能开（`C_Door`）。用一个成员与一个外人验证。
- **卖房：** "agsell" 与数量对话框。

### 阶段 3：和平时期的城堡

- **城主王冠**（`S_CastleMaster`）：记下每个角色的城堡，并在名字旁画王冠。
  - 在 `Sprite.pak` 里找原版图标。
  - `ui_simple` 下自绘简单图案，不用原版图形（用户为简单界面要求的）。
- **卫兵：** "askwartime" 回一页带下次攻城日期（`htmldata`）。应该已可见：验证。
- **门卫：** "openigate" 与 "closeigate" 开关闸门（门已支持）。
- **宫内大臣**（`castillo_ui.cpp`）：
  - "inex"：服务器回聊天消息，无需新代码；
  - "tax" → `S_TaxRate`：10–50 % 的选择器与 `C_TaxRate`；
  - "cdeposit" → `S_Deposit` 与 "withdrawal" → `S_Drawal`：已有的数量对话框，换目标（用 `C_Deposit` 与 `C_Drawal` 而非 `C_Amount`）；`S_Drawal` 里上限 = 基金；
  - 攻城日期：`C_ChangeWarTime` → `S_WarTime`，显示为 6 个时段列表。选一个到不了服务器：没有包接收它。
- **武器与防具专家：** "encw" 与 "enca" 是 HTML。验证。

### 阶段 4：战争与攻城

- **血盟战争：**
  - 命令 `/war <盟>`、`/surrender <盟>` 与 `/ceasefire <盟>` → `C_War` 0、2、3；核对原版命令名；
  - `S_War` 进聊天，用服务器文案（有的话用 `string-e.tbl` 的 `$`）；
  - 血盟页显示"与 X 交战中"（进入时 `S_War` 8）。
- **攻城提示**（`S_PacketBox` 0–4）：聊天消息，以及持续期间顶部固定提示（"Siege of Kent Castle in progress"）。
- **有生命的闸门：** `S_DoActionGFX` 32–36 是受损、37 是摧毁。
  - 核对客户端对门 gfx 的这些动作也绘制，不只 28 与 29。
  - 摧毁后闸门可通过：会来 `S_Door`，验证。
  - 用 Ctrl+点击攻击，它已能攻击任何对象：用闸门验证。
- **守卫塔**（`L1TowerInstance`）：裂纹 32–34、摧毁 35，同闸门。
- **王冠**（`L1CrownInstance`）：塔倒后出现。盟主王子不变身、相邻一格，"攻击"它（`C_Attack` → `onAction`），其血盟占城。随后来 `S_CastleMaster` 与 `S_PacketBox` 4。
  - 核对点王冠发的是 `C_Attack` 而非 `C_NPCTalk`，像布告栏的 `es_tablon` 那样。
- **端到端测试：**
  1. Kent 强行开战。
  2. 没有城堡有主，所以不宣战也能取王冠。
  3. Charla 打破闸门与塔、取王冠：`Prueberos` 成为 Kent 城主。
  4. 名字上出现王冠，试宫内大臣。
  5. 第二次攻城：Prueba 带 "Rivales" 对 `Prueberos` 宣战（`C_War` 0 带**血盟**主名，在时段内且从城堡外）并夺城。
  6. 数据恢复原样。

### 阶段 5：文档

- `ENTREGABLES.md`，每阶段一节。
- `OPCODES_PENDIENTES.md`：移除已完成的 opcode。
- `DESCUBRIMIENTOS.md`：布告栏共用 gfx、`S_WarTime` 的日期与如何取王冠。

---

## 4. 本计划之外

- **雇佣兵**（`C_HireSoldier` / `S_HireSoldier`）：服务器对它们什么都不做。
- **投石车、Diad 要塞（8 号城堡）与战区规则：** 规则（无惩罚 PK 等）由服务器施加。客户端只显示收到的。
- **房屋家具：** 是可放置的物品。若现有机制可用就验证；不行就留着。

## 5. 风险与待查

1. **原版图形：** 名字上的王冠、房屋地图与税率窗口。可能不在 `Sprite.pak` 里。那就自绘；简单界面下永远自绘。
2. **房屋名：** 原版如何回文本（`S_MessageYN` 512 加文本框）。
3. **`S_WarTime`：** 服务器的"−1200 分钟误差"可能给出偏移的日期。与卫兵（`askwartime`）显示的对比。
4. **门与塔的受伤动作：** 精灵应有 32–37 动作。缺哪个就停在有的最后一个。
5. **用 SQL 强行攻城：** 确认 `WarTimeController` 不重启服务器也能读到。不行就重启，别碰 Hermione 与 Mago。

## 6. 顺序与规模

| 阶段 | 内容 | 规模 |
|---|---|---|
| 1 | 协议 | 1 次会话 |
| 2 | 房屋 | 1–2 次会话，视地图与命名 |
| 3 | 和平时期的城堡 | 1 次会话 |
| 4 | 战争与攻城 | 2 次会话：在线测试最长 |
| 5 | 文档 | 随每阶段 |

可以先做阶段 1 加拍卖布告栏：这是今天唯一看着坏掉的地方（点拍卖布告栏什么都不显示）。
