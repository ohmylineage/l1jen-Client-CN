# l1j-en/classic（美服 2009，s3ep1）评估

`servidor_classic/` 是用户的新服务器。`servidor_local`（jp363、2000 端口、MariaDB 3307）与 Whale
（7001、PostgreSQL 5433）没有被改动。

## 结论与固定版本

- **分支：** `master`（s3ep1，即 fork 的原始 UI 所复刻的 2009 年最终美服客户端，协议档 `s3ep1`）。
  它可用；`servidor_classic363/`（分支 363、jp363 协议）没有必要用。
- **锁定：** `103e6f6` = 上游 `master` HEAD（2026 年 11 月用 `git ls-remote` 核对；`instalar.sh` 已经锁定了它）。
- **Linux：** `servidor_classic/instalar.sh` / `arrancar.sh` / `arrancar_db.sh` / `detener.sh` 使用
  `../servidor_local/comun.sh`（Linux 上用 apt，macOS 上用 Homebrew）。独立的 MariaDB 数据目录
  `servidor_classic/datos`，端口 **3309**（socket `datos/my.sock`），库 `l1jdb`，用户 l1j/l1j。
  游戏端口 **2002**（老服务器 2000、classic363 2001、Whale 7001）。依赖包 `ant` 与
  `default-jdk-headless` 本来就有，所以没有用 sudo 安装任何东西。`detener.sh` 只杀
  `-Dl1j.instancia=s3ep1` 的进程。
- **可复现的改动：** `servidor_classic/patches/*.patch`（`git format-patch` 产出，由 `instalar.sh` 应用，
  已应用则跳过，然后跑 `ant`）、`corregir_db.sql`（幂等，每次安装都执行）、`migrar_fx.py`（角色）。

## 功能矩阵（除注明外均已用测试实例现场验证）

| 领域 | L1J-JP（servidor_local） | Whale 3.80C | l1j-en classic + fork |
|---|---|---|---|
| 登录 / 自动建号、角色列表 | 是 | 是 | 正常（`traza on` / `paquetes` 未出现未知 opcode） |
| 世界、精灵（Giran、Hidden Dock、船） | 是 | 是 | 正常，`sprite=ok` |
| NPC 对话、传送员 | 是 | 是 | 正常。Giran 的巫师 Merlin -> "prison" = Giran Dungeon 地图 53，3 小时计时（`GiranPrisonController`）正常。Decavia 狩猎场原本坏了（问题 47，已修） |
| 商店 | 是 | 是 | 购买列表能打开（SHOWSHOPBUYLIST）；购买点击未驱动 |
| 仓库（个人 / 血盟） | 是 | 是 | 对话与取回正常；血盟仓库未驱动 |
| 战斗、掉落 | 是 | 是 | 正常（杀死青蛙，提示 "Frog gave you Meat"） |
| 法术、GM 增益 | 是 | 是 | 有 `.allbuff`（`L1AllBuff`，29 个增益）：效果/动画（SKILLSOUNDGFX、SKILLICONSHIELD、消息）能播。需要 access 200 |
| 变形 | 是 | 是 | `.poly` 正常（POLY 包） |
| 创建血盟 / 徽章 | 是 | 是 | 血盟管理员 `create` 会问名字（string 83），骑士角色服务器回 "Only a Prince or Princess..."（正确）。王子流程与徽章未驱动 |
| 联盟 | 部分 | 补丁 | 正常（补丁 `0100-clan-alliance`，用两个客户端现场验证）：美服客户端有该功能（`alliancelist` / `alliancejoin` / `allianceleave`，包 `0x4e` 子 2 / 3 / 4，格式 `cc`，不带名字：服务器取你面对的那个盟主）。最多 4 个血盟，盟主 25 级以上，表 `clan_alliance`；邀请 = 是/否 223，S_War 6 / 7 + 消息 1198-1204。列表答复是系统消息（2009 客户端的列表包未被识别） |
| 熊地精赛跑 | 无（原本缺） | 补丁 | 正常（补丁 `0101-bugbear-race`，从 L1J-JP `L1BugBearRace` 移植，现场验证）：Maeno 70041 / Polly 70035 / Secil 70042 在一轮开放期间（约 9 分钟）为每个选手卖一张票（物品 40309，500 adena，命名为 `<轮次>-<选手>`，选手名 `$1212 + n`），随后 20 个选手中 5 个（npc 91350-91369）开跑；中奖票按 500 * 配额买回。页面 `maeno1`（状态 / 买 / 卖）、`maeno3`、`maeno4`（记录）、`maeno5` 按赛况切换。表 `race_tickets`、选手 NPC 与商店行在 `corregir_db.sql` 里。客户端精灵 3497-3512 绘制正常 |
| 战争、城堡、宠物、交易、邮件 | 是 | 部分 | 代码都在（`C_War`、`C_Trade*`、`C_Mail`）；这一轮没有现场驱动 |
| 布告栏（Giran 留言板、Oren 排行板） | 是 | 不适用 | 窗口 `tablon` 能打开（问题 16 未复现）；排行内容未检查 |
| 乘船（船地图 5、6、83、84、446、447） | 是 | 不适用 | 正常：原版客户端从其船时钟发 `C_Ship`（33，`chhh` 地图、x、y）（0x4a6630..0x4a6bc8：地图 6 / 83 / 446 上 180 秒墙钟周期的第 90 秒、地图 5 / 84 / 447 上第 0 秒）；fork 做同样的事（`barco_llegada`）。现场：地图 6 -> Talking Island、地图 5 -> Aden 都在正确的码头到达 |

## 发现

- GM 角色登录时是隐身且无敌的（`commands.run_on_login`）。NPC 和怪物会忽略隐身的 GM，所以 NPC
  （奶牛、Daisy、母鸡）站着不动，也不会收到 MOVEOBJECT。这就是 GM 测试中"游荡的 NPC 不动"（问题 6）的原因。
  `corregir_db.sql` 在登录时关掉这两项；需要时用 `.invis` / `.invul`。
- `.tele x y map` 是移动命令（没有 `.move`）。`accion "teleport giranD"` 在 `lin_ctl` 里需要引号
  （空格会拆分参数）。
- 客户端里的 NPC 名字：Decavia 是 "Dekabia"，巫师 Merlin 是 "Teleporter^Wizard Merlin"
  （`^` 前是职业前缀）。
- 走过的路径里没发现解码器问题；血盟等级半字节与商店/NPC 格式都符合 `s3ep1` 协议档。

## l1j-en 未解决项（共 55 条；客户端下载/支持类 54、64、68、69 忽略）

| 问题 | 结论 | 提交 / 说明 |
|---|---|---|
| 47 Decavia 传送 | 已修 | 1e0d541，`0047`（含 Sharial 80146；Shelial 的次序/价格按与 Decavia 相同假设） |
| 43 Lasta / 抗性卷轴 | 部分修复 | 1e0d541 `corregir_db.sql`（40083、40853 落地）；按层的 Lasta 逃脱落点仍需处理 |
| 3 购买上限 1000 | 已修 | 1e0d541，`0003`（长整型运算，上限 2e9，不可堆叠的 1000） |
| 42 对尸体施法 | 已修 | 8a5d31a，`0042`（"Spell failed"，不消耗 MP） |
| 39 安全区放火墙 | 已修 | 8a5d31a，`0039`（未现场测试） |
| 18 好友列表断线 | 已修（未验证） | 8a5d31a，`0018` 把列表裁到 250 字符 |
| 35 技能冷却 | 部分修复 | 8a5d31a：Fire/Lightning Storm 2.5 秒；380 个技能仍为 0，需审计 |
| 6 游荡 NPC | 无法复现 | 原因是 GM 自动隐身（见"发现"）；`corregir_db.sql` 对 GM 已修正 |
| 16 留言 / 排行板 | 无法复现 | 板窗口能打开 |
| 15 血盟仓库 | 无法复现 | 上游也无法复现；"不带封号取回"是设计如此 |
| 4 怪物在屏幕边缘死亡 | 无法复现 | 上游同样无法复现 |
| 5 海盗岛船 | 已修（fork） | `barco_llegada` 像原版那样发 C_Ship；地图 446 / 447 用同一张表（现场只驱动了 5 和 6） |
| 20 船墓场 / 深海连接 | 需处理 | 问题里没有细节 |
| 37 隐身怪物 | 需处理 | 无法快速复现 |
| 19 G-haste 魔法书名字 | 不修 | 名字来自客户端字符串 `$1651` |
| 26 食物图标 / 描述 | 需处理 | 客户端字符串 / 图标 id |
| 46 骰子匕首命中动画 | 不修（服务器） | `L1Attack` 把 0 伤害转成未命中；不是 fork 的问题 |
| 53 死亡卡死（363 分支） | 不适用 | 不是 master/s3ep1 分支 |
| 11 fid 武器精灵 | 不修 | 客户端数据里缺这些精灵 |
| 9 GM 商店价格 | 已修 | `corregir_db.sql`：商店 81027 / 81028 / 81029 价格 1 adena |
| 31 多戒指 / 头盔同时装备 | 上游已缓解 | `L1EquipmentSlot.setArmor` 与 `L1PcInventory.loadItems` 已经拒绝多余物品；无需更多处理 |
| 14 HV/SI 在 15 踢人但客户端文字写 13 | 不修 | 服务器是对的（15），文字在客户端 |
| 7 spawnlist、10 狗舍、12 Gereng、13 野生 NPC（32549、33006）、36 房子里的书签 | 需要上游数据 | 维护者计划全面更新 spawnlist / NPC 表；36 无细节 |
| 50 NPC 80064 静默 | 需处理 | 不知道该消息的 html id |
| 1、34、49 | 需处理 | 服务器逻辑，未复现 |
| 2、8、17、21-25、27-30、32、33、38、40、41、44、45、48、51、52 | 需处理 | 平衡 / 技能 / 上游合并类条目，未分诊 |

## 角色迁移

`servidor_classic/migrar_fx.py` 把骑士 `fx`（objid 268479040）从 `servidor_local/datos/mysql.sock`
（只做 SELECT）拷进 `l1jdb`：账号 fx/fx（旧 SHA1 哈希；l1j-en 首次登录时重算）、access 等级 GameMaster（200）、
等级 92、属性、14 个技能、位置 Giran，以及 82 件物品中的 78 件（带强化、已装备、已鉴定、属性强化）。
物品 id 先按 id+名字匹配，否则按名字（Greater Haste Potion 41477 -> 40018、
Greater Mana Potion 41481 -> 90008）。跳过：Create Zombie（47041 是日服技能图标的伪物品；技能 41 与魔法书
40186 在 l1j-en 和美服客户端都存在）、Royal Valor Necklace（21248）与 Royal Earring（21249）
（名字 `$13779` / `$13776` 不在美服字符串表里，而且即便在 L1J-JP 里这些物品也只是无属性的假物）。
Greater Potion of Bravery（41480、`$7736`）美服客户端也没有：它被重映射为 Potion of Bravery 40014
（脚本里的 `MANUAL`；fx 的那 28 件是用 `fx_extra_items.sql` 加的）。
在数据库启动、服务器停止的状态下运行 `python3 -I servidor_classic/migrar_fx.py`。

## 给用户客户端的 settings.ini

```
servidor=Classic|127.0.0.1|2002|s3ep1|fx
servidor_elegido=Classic
ui_simple=0
fuente_original=1
texto_hd=1
juego=/path/to/Lineage Justice/
lista_sprites=/path/to/spritelist/list.spz
```

用 `(cd servidor_classic && nohup setsid ./arrancar.sh > server.log 2>&1 < /dev/null &)` 启动，
`servidor_classic/detener.sh` 停止。以 fx / fx 登录。

## 缺失的 html 页面（l1j-en 与主数据 + 额外数据的扫描结果）

页面 id 来自线上 `npcaction` 表，加上 Java 源码里 `S_NPCTalkReturn` / `S_ShowHTML` 的字符串字面量
（约 1900 个 id）。原版客户端（S3EP1U 0x437440）只加载 `<id>-<lang>.html`，
缺失时完全不打开窗口（0x43a9ca）；fork 现在也一样（以前会打印 "page X not found"）。
两套数据都缺的 id（原始扫描里大量 `horosa`、`vbk`、`nober`... 只是存在编号页面的前缀）：

| id | NPC | 状态 |
|----|-----|--------|
| perkin | Maeno 70041 | 已修：Maeno 是熊地精赛跑管理员，页面是 `maeno1`（corregir_db.sql） |
| biyan1 | Biyan 70752 | 已修：页面是 `biyan` |
| secil | Polly 70035 | 任何地方都没有该页面（静默，与原版一致） |
| polee | Secil 70042 | 任何地方都没有该页面 |
| sabin | Sabin 70758 | 任何地方都没有该页面 |
| lesta | Resta 70934 | 任何地方都没有该页面 |
| candle、c_belt、nobelt、gunterde1、shadowevent2 | 仅脚本里的字面量 | 任何地方都没有该页面 |

数据库修正需要重启服务器（npcaction 在启动时缓存）。
