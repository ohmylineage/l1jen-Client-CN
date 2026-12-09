# L1JGO-Whale（台服 3.80C/3.81C）评估

第 1 阶段：安装与探测。没有迁移任何东西；`servidor_local`（jp363、2000 端口、MariaDB 3307）未改动。

## 结论

- **目标：** README 写的是 3.80C，但 `internal/net/packet/opcodes.go` 的标题是 "Server Opcodes (V381)"，
  提交日志也提到向 yiwei（一个 3.81C 模拟器）对齐。它是一台 3.80C/3.81C 台服服务器。
  客户端 opcode 与 fork 的 `tw380` 表配合，无需修改。
- **锁定：** 较新的 fork `eddy7697/L1JGO-Whale` 的 `f95af7d`（master，2026-10-15，在 r0ptik 的
  `9a19405` 之上 59 个提交：掉落、增益、强化、旅店的 Java 对齐修复）。`instalar.sh` 会把旧克隆移到该锁定点；
  我们的补丁原样应用；迁移（goose，schema 40）在服务器启动时运行。
- **Linux：** `servidor_380/instalar.sh` 现在可用（apt `golang-go` + `postgresql-16`，用户级集群在 5433，
  Go 工具链 `go1.23.4` 自动下载，因为 go.mod 要 1.23 而 Ubuntu 自带 1.22；服务器绑定 127.0.0.1:7001）。
  这里 `sudo` 是免密的；在会弹提示的机器上，先手动跑
  `sudo apt-get install -y golang-go postgresql-16` 再重新运行脚本。
- **结果：** 在 fork 上可玩。登录、创建角色、世界、NPC 对话、战斗、变形、仓库和 GM 命令都正常。
  这台服务器的功能比 servidor_local 大得多也现代得多，但它是繁体中文（服务器文本是 Big5），
  而 fork 目前还无法解码。
- 测试配置：`LIN_CONFIG` ini，`servidor=W380|127.0.0.1|7001|tw380|fx`，`juego=` 用 L1Justice 或台服 3.81C
  客户端，通过 `herramientas/lin_ctl.py`（Xvfb）运行。账号首次登录自动创建。没有 access 等级检查：
  `.level`、`.item`、`.gold`、`.move`、`.spawn`、`.poly`、`.class`、`.allskill`... 对任何人都可用
  （`.help` 列出约 50 个）。

## 功能矩阵（除注明外均已现场测试）

| 领域 | servidor_local（363c） | Whale 3.80C | fork 连 Whale |
|---|---|---|---|
| 登录、自动建号、角色列表 | 是 | 是 | 正常 |
| 创建角色（骑士） | 是 | 是 | 正常（新角色从地图 2005 教学区开始） |
| 世界渲染（地图 2005、4） | 是 | 1039 个地图文件 | 用 L1Justice 数据正常，精灵 `ok` |
| NPC 名字 | desc-e `$N` | 服务器发 `$N` id | 用 Justice 的 desc-e 正常；3.81C 见下 |
| NPC 对话（客户端 html） | 是 | 是 | 正常：血盟管理员、传送员、炼金术士、铁匠、仓库、Dio 都显示英文页面 |
| 仓库 | 是 | 是 | 正常：取回列表能打开（SHOWRETRIEVELIST） |
| 商店 | 是 | 是 | 列表以英文打开（Arieh，三列烟花，adena 总数）；控制套接字没能驱动 OK 点击，所以实际的 C_Result 买卖未验证（线上格式读自 `shop.go`：与 fork 一致） |
| 与怪物战斗、死亡/掉落 | 是 | 是 | 正常（杀死青蛙，"xp/drop" 消息） |
| 背包、用 `.item` 给 +19 物品 | 是 | 是 | 正常 |
| 变形（`.poly`） | 是 | 是 | 正常（POLY 包） |
| 法术（`.allskill`、法术窗口） | 是 | 是 | 正常：法师施 Light（C_UseSkill，回 SKILLSOUNDGFX/SPMR）；`lanzar` 接受名字而非 id |
| 属性加点页（50 级以上的奖励点） | 不适用 | 51 级起 `RaiseAttr` 页 | **不是** Whale 的配置：`bonusStatMinLevel = 51` 是 `handler/statalloc.go` 里的常量（Java 3.80 的 C_Attr 479 / S_Bonusstats 行为）；登录时和升级时只要还有未花点数就显示，并阻塞其他对话直到花完 |
| 创建血盟 / 徽章 | 是 | 是 | 正常：`bpledge2` 上的 `create` 是客户端行为（Whale 没有处理函数）：fork 询问 string 83 并发 C_CreateClan（222）；徽章上传（`/emblem file.bmp`）以 S_Emblem 应答并缓存；`servidor_380/emblem_id.patch` 让角色包携带血盟徽章 id（Whale 原本发 0），CLAN（72）= 下载徽章 |
| 联盟（`handler/alliance.go`） | 部分 | `servidor_380/alliance.patch`（instalar.sh 会应用）实现邀请（C_Rank 3：25 级以上的盟主指定一个血盟，或面对另一个盟主；对另一位盟主出是/否 223；最多 4 个血盟；只有联盟王子能邀请；不能在攻城战中）、退出（C_Rank 4 + 是/否 1210；只剩一个血盟时联盟解散）以及 `character_alliance` 中的持久化（启动时加载）；S_War 6/7 + 消息 1200/1204 | 用两个实例现场测试（Alpha/Beta：邀请、接受、列表、退出、DB 行被删除）。需要客户端修复：tw380 以短格式 `[h type][c yes]` 应答是/否（Whale 只读一个字节），长格式会让所有应答都被读成"否" |
| 战争、城堡、宠物 | 部分 | Whale 已实现 | 未现场测试（需要攻城配置 / 驯服）；宠物面板通过 CHARSYNACK 子类型 0x0c 解码 |

## 协议（`TW380_SRV`）

目前已映射：`CHARSYNACK` 64 与 PETCTRL 共用解码器（首字节是子类型：0x0c 宠物菜单、1-3 角色重置
（带 4 字节 HP/MP）、0x2a 书签列表（127 槽）、0x3c 徽章同步 -> `CLAN_EMBLEMA_OBJETO`；其他忽略）、
`REDMESSAGE` 105（按服务器消息处理）、`CLANNAME` 72、`CLANATTENTION` 200、`CHANGENAME` 46
（解码后忽略，只为让 `paquetes` 不再显示 `?`）。`CLANMATCHING` 0 未映射。
王子的等级半字节在 3.80C 里是 10（3.63 里是 4）：`PerfilProtocolo::rango_principe`。
Whale 角色包里的血盟 id 字段其实是徽章 id（无徽章为 0），所以 fork 在上传徽章前还会检查自己的等级
（0xb = 无血盟）。

## 文本与语言

- 服务器文本是 **Big5**（`client_language_code = "MS950"`）。`tw380` 协议档在解码时把每个服务器字符串
  转成 UTF-8（`recursos/big5.cpp`，表由 `herramientas/generar_big5.py` 生成）。CJK 字形仍无法绘制
  （UI 字体是 Latin-1 TTF），所以剩下的中文会显示为空白；目标是英文。
- 聊天裁剪已支持 UTF-8（以前会切断多字节字符并把整行退回 CP949）。
- 物品与 NPC 名字：yaml 里的 `name` 字段是中文。`servidor_380/translate_names.py` +
  `servidor_380/names_en.tsv`（kind, id, chinese, english, source）重写它们，由 `instalar.sh` 在原始 yaml 上
  应用。`mapped` 行（2910 条）来自 l1j-jp 的台服 CSV（`servidor_local/l1j-jp/db/csv/tw`，
  `identified_name_id` = Justice desc-e 里的 `$N`，按 id + 中文名或 gfx 匹配，否则按不重名匹配），
  普通 id 用 `name_fixes.tsv` 的英文；`translated` 行（1274 条，含 73 个 `nameid` 为空的 NPC）是按美服命名
  手工/代理翻译的，可在 TSV 里复核（用 `translate_names.py generate` 重新生成，已翻译的行会保留）。
  Whale 不自带英文变体。未做：Go 处理函数里的中文字面量（`.help`/`.move` 之类的 GM 命令输出、
  少量系统行）：需要服务器补丁或客户端侧的表。`.item <名字>` 接受新的英文名，id 也仍然可用。
- NPC 名字与对话**不是**服务器文本：名字是 `$N` id，由 `desc-e.tbl` 解析，对话是客户端的 `Text.pak` html。
  配 L1Justice 时两者都是英文。

## 把台服 3.81C 客户端当数据源（本地 `休閒天堂381/` 安装）

- 加载器不改动就能打开它：`Sprite*.pak/idx`、`Tile`、加密的 `Text.idx/pak`、`map/` 都能读；登录、进世界、
  渲染同一场景都正常（截图与 Justice 对比：地形一致，玩家、Cuse、Karen、粉色新手引导员的精灵一致）。
- 文本：它**确实**同时有 `desc-e.tbl` / `string-e.tbl` / `spelldesc-e.tbl` 和 `-c` 版本（中文）。
  但它的 `desc-e.tbl` 是 114 KB，而 Justice 是 365 KB，所以很多 `$N` 名字保持原样
  （截图里的 `$8446`、`$5085`），一些朴素名字没有称号（`Cuse`、`Karen`）。
  因此英文覆盖比 Justice 差；中文的 `desc-c.tbl`（340 KB）全都有，但 fork 没有它的语言开关
  （settings 里有 `idioma=`；没用 `c` 试过），也没有 Big5 字体。
- 同一服务器内容在两套数据下都能渲染：用 3.81C 时起始区场景完全相同；这个场景不需要精灵列表格式
  （`List.spr.bin` 对 Justice 的 `spritelist/list.spz` + `sprite_table.txt`）。
  更新的 gfx id（3.63 之后）更可能在 3.81C 里；未做系统统计。
- 建议：`juego=` 继续用 Justice 以获得英文；3.81C 只作较新精灵/地图的回退来源，或加一个文本源覆盖
  （desc-e 取 Justice，精灵取 3.81C）。

## 数据缺口

- 服务器 `map/` 有 1039 张地图；地图 2005 和 4 用 Justice 能渲染。其他地图以及变形/gfx id 未扫；
  建议拿 `data/yaml/spawn_list.yaml`/`npc_list.yaml` 的 gfx id 与精灵表做一次全面比对。
- `data/yaml/maps_missing_sql.txt` 列出服务器自己缺的地图。

## 迁移前剩余工作

1. Go 处理函数里的中文字面量（GM 输出）-> 英文（补丁或表）。
2. 现场测试商店买卖确认、联盟（邀请在 Whale 里是桩）、战争/城堡、宠物。
3. 用 Justice 与 3.81C 比对服务器用到的 gfx id，做全面扫描。

## 角色 `fx`（已迁移）

`servidor_380/migrar_fx.py`（需要旧 MariaDB 在运行；它只从 `servidor_local` 的 `l1jdb_363`
SELECT 角色 268479040）在 Whale 的 PostgreSQL 里创建账号 `fx` / 密码 `fx`（access 200）和骑士 `fx`
（男，职业 61）：等级 92、经验 1570544826、STR 31 CON 20 DEX 31 CHA 12 INT 9 WIS 14、已花 42 点奖励点、
HP/MP 1967/109、阵营 938、封号 fx、地图 4（33437,32824）、GM access 200、14 个骑士技能（1-8、87-91、108）
以及全部 80 件背包物品（含强化、装备状态与鉴定标志：+19 的 Iron/Demon/Death Knight/Kurtz 套装、
Dragon Slayer、100004223 adena...）。物品 id 除下列外都是同一套官方 id：Greater Haste/Bravery/Mana
药水 41477/41480/41481 -> 49302/49305/49306，Create Zombie 魔法书 47041 -> 40186；
Royal Valor Necklace（21248）与 Royal Earring（21249）是日服专有，已跳过。重跑会替换该角色。它没有被登录过。

## 把客户端指向 3.80C 服务器

客户端运行时不要手改它的文件；在 `settings.ini`（`~/.local/share/Lineage/LineageCliente/`）里加一行服务器，
选中它（或在登录界面的服务器菜单里选）：

```
servidor=Whale 3.80C|127.0.0.1|7001|tw380|fx
servidor_elegido=Whale 3.80C
juego=/path/Lineage Justice/
juego_extra=/path/休閒天堂381/
juego_extra=/path/servidor_380/l1jgo/吃檔/
```

先用 `servidor_380/arrancar.sh` 启动服务器（Postgres 5433，服务器 127.0.0.1:7001；`instalar.sh` 跑一次）。
以 `fx` / `fx` 登录并进入 `fx`。这一行的格式是 `名称|主机|端口|协议|账号`；协议必须是 `tw380`
（在该协议档上 S_MessageYN 的应答用短格式）。`servidor_local`（jp363，2000 端口）保持原样；
切回去只需再选它那一条。可选：`lista_sprites=` 指向 `juego/spritelist/list.spz`，与主服务器相同。

## 运行

`servidor_380/arrancar.sh` / `detener.sh`，日志 `servidor_380/servidor.log`，Postgres 在 127.0.0.1:5433，
库 `l1jgo`。克隆（`servidor_380/l1jgo/`）与 `datos/` 都不提交。

## 裁剪数据（instalar.sh -> `prune_data.py apply servidor_380/prune_ids.tsv`）

应用在原始翻译后的 yaml 上，可复现、可复核（`prune_ids.tsv`：kind、id、原因；用
`prune_data.py generate` 重新生成，它需要游戏目录和解密后的 3.81C `desc-c.tbl`，见 `dump_text.cpp`）。
gfx 检测用 `gfx_sources.py` 扫 Justice + 3.81C 安装 + 吃檔 目录（`.spr`/`.tbt`/地图；见 DATA_COVERAGE_381.md）。

| 被移除 | 数量 | 规则 |
|---|---|---|
| NPC/怪物 id（spawn_list、light_spawn_list、drop_list 条目：共 1507 条 yaml 记录） | 366 | 会生成的 NPC，其 gfx 在任何来源里都不存在 |
| 变形条目 | 259 | poly gfx 在任何来源里都不存在 |
| 人偶（及其物品） | 4 | 人偶 gfx 在任何来源里都不存在 |
| 物品，`gfx` 原因 | 21 + 4 个人偶 | 背包图标 / 地面 gfx 在任何来源里都不存在 |
| 物品，`private` 原因 | 约 750 | Whale 的 `names_en.tsv` 里 `translated` 行（id 不在官方台服表里），且其中文名在 3.81C 的 `desc-c.tbl` 里也不存在：id 300000+、400000+、600000+（自定义武器/护甲/卷轴）、47054-47xxx 强化石、70000-79999 等 |

物品还会从所有按 `item_id` 引用它们的列表里删掉（掉落、商店、配方、`item_power.yaml`、人偶...）。
`item_vip.yaml` 在这个锁定点里已经是空的。`npc_list.yaml` 的条目保留（召唤与任务生成可能仍引用它们，
客户端会画占位图）；`item_power.yaml` 是官方机制（强化加成），对剩余物品保留。
在其他键（例如 `result_item`）下引用被删 id 的条目不会被重写；服务器启动时没有警告。
旧的"3.81C 官方"检测是基于名字的，所以某个官方物品若在 Whale 与 `desc-c.tbl` 里中文名不同，
可能被错误裁剪；请复核 `prune_ids.tsv` 里 `private` 原因的行。
