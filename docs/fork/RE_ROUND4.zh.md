# 第 4 轮逆向（S3EP1U.bin）—— 标记：[C] 代码中确认，[I] 推断

新增临时工具（通过 scratch/r.sh 运行，它为 capstone 设置 PYTHONPATH）：d.py（反汇编：addr n）、
xr.py（查指向某 dword 的代码交叉引用）、ctorargs.py / ctx.py（恢复调用点参数与守卫），以及更早的 callers.py。

## 1. 角色列表项（处理函数 0x489690，格式 "sscchhhccccccccc"，项步长 0x30，基址 0x6de6e0）
服务器包 = S_CharPacks（opcode 0x2f？列表处理；0x38 变体：单条"新角色"路径）。[C]
| 项偏移 | 线上字段 | l1j-en S_CharPacks 参数 |
|---|---|---|
| +0x00（最多 13 B，0xd） | s name | name |
| +0x0d（最多 17 B，0x11） | s clan | clanName |
| +0x1e | c type/class | type |
| +0x1f | c sex | sex |
| +0x20 | h alignment | lawful |
| +0x22 | h HP | hp |
| +0x24 | h MP | mp |
| +0x26 | c AC | ac |
| +0x27 | c level | lv |
| +0x28..0x2d | c x6：str dex con wis int cha，按客户端的叫法 | l1j-en 写 str,dex,con,wis,**cha,intel**（与客户端第 4..6 位顺序相反？[I]——需核对选人界面数值） |
| +0x2e | c 最后一个字节 | `writeC(0)`：l1j-en 忽略自己的 `accessLevel` 参数，永远发 0 |
| +0x2f | 不在线上：若 +0x1e 的位 0x20 被置位则 =1（该位随后被清除） | （l1j-en 从不发送） |
- 进入世界（0x470b73）：`mov al,[ebx+0x2e]; test; je` -> `0x4a5620(0x8ed548, 1)`：任何非零字节都会把
  GM 标志 [0x8ed548] 置为 1。在此之前该标志被清零（0x470b5b）。所以 l1j-en 下 GM 标志永远不会被置位
  （恒为 0）。[C]
- 项数量：S_CharAmount 处理 0x489600：若 [0x6f1da8] >= 0x13cd2（81106）则格式 "cc" =（数量、
  最大槽位 -> [0x81b5dc]），否则 "c" 只有数量。l1j-en 发 `c value, c maxAmount`
  （value = 账号上的角色数，maxAmount = 默认槽位 + 已购槽位）。count==0 -> 0x474c30（去创建角色）。
  随后列表以 `count` 个 S_CharPacks 包到达（计数器 [0x81c63c]，总数在 [0x81c640]）；最后一个之后
  0x474c30 显示列表。[C]
- 各项的 class/sex 字节预先置为 0xff（0x48965f）= "空槽" 标记。[C]

## 2. S_Ability（opcode 0x56 -> 0x488da0，格式 "cc" idx,value；idx<6；槽 = 0x8ed558 + idx*12，受保护 int）
l1j-en：S_Ability(type, equipped) 写出 C opcode、C type、C 0/1、C 2、H 0。唯一调用点：L1EquipmentSlot 142/205
对物品 20288（传送控制戒指，"ROTC"）调 `S_Ability(1, true/false)`；类注释说 5 = ROSC（召唤控制戒指），
但**没有**代码发送 5。（RE_ROUND3 说"l1j-en 发送 1 和 5"是错的：只有 idx 1。）类型 2、3、4 从不发送。[C]
- idx 2（0x8ed570）：仅在 0x408fc5 读取，处于物品使用路径。若物品的使用类型 [item+0x68]==0x27
  （变形卷轴类）且其 id == [0x816748]，且 slot2 恰好 == 1 -> [0x6f1f80]=1 并直接走 0x409cf0
  （打开 HTML 页 `monlist`，0x4ffce4），不再走 0x77 往返（已在 U-D9）。否则用 [0x7011b4] 指定的页
  或输入名提示。含义："已授予变形列表 / 可自由选择变形"能力。[C 代码，I 命名]
- idx 3（0x8ed57c）：1..3 = 看见隐身（0x46689f，跳过整段暗色叠加；0x465f60、0x46526a）—— 见 RE_ROUND3。
- idx 4（0x8ed588）：在世界绘制 0x465c30 的 0x466935 处。该块（画完对象之后、HUD 之前）在致盲状态
  [0x8ed528]==0（见第 4 项）、本地玩家存在、且光照级别（ebp-0x58）< 15（或 0x70311d 开关关闭）时运行。
  然后：若精灵红外视觉开关 [0x6f1e4b]（`/infracon`）置位且职业 [0x81b534] 为 2（精灵）或 4（暗精灵）->
  绘制；否则若开关关闭且 slot4 恰好 == 1 -> 绘制（职业 4 用函数指针 [0x8246fc]，其他用 0x49af00）。
  0x49af00 就地对帧缓冲做后处理（RGB565 成对：`(px>>4)&0x08030803 | (px>>1)&0x03e003e0`，
  0x198 行 x 0x140 个 dword，即基本保留绿色）：这就是夜视 / 红外视觉的绿色着色。所以 idx4 =
  **红外视觉**（暗视）能力；职业 2/4 靠自己的开关，其他职业只有通过 S_Ability 4 = 1 才有。
  两者都没有 -> 落到 0x466993（用 [0x824700] 的其他叠加，地图 0x12f / 0x25e 时置标志）。
  [C 绘制，I "红外视觉"命名]
- idx 5（0x8ed594）：在 0x4adce6 读取 = 快捷/物品使用 switch 的 case 23（跳转表 0x4ae2e4；
  选择值 50 = 0x32，字节映射 0x4ae3d4）。值 1..3 -> 0x409eb0：关闭怪物页并在窗口 [0x7012bc] 上打开
  HTML 页 **`summonlist`**（0x4ffcf4），置 [0x6f1e64]=1。所以 idx5 = 召唤控制戒指（召唤选择列表）；
  值不在 1..3 时走常规路径（用 [0x8f07f2] 绘制快捷项）。[C]
- idx 1：传送控制戒指（RE_ROUND3）。
- l1j-en 物品：只有 20288 -> idx 1。2..5 都没有。

## 3. 1480 窗口（构造函数 0x4d43f0，全局 [0x8f2fd4]，vtable 0x4f5cfc）= **烹饪**窗口
- 喂入者：opcode 0x3e（62，S_PacketBox）子类型 **52 = COOK_WINDOW**（处理函数 0x49135f；PacketBox 表
  0x4920f8 按子类型索引，case 52）。l1j-en：C_ItemUSe，物品 id 41255..41259（烹饪锅）且 cookStatus==0 时发
  `S_PacketBox(COOK_WINDOW, itemId-41255)` = 类型 52、d 0x02df31db（固定的垃圾值）、c 1、c value（0..4）。[C]
- 客户端：+0 处的 dword（保留）、+4 处子字节 c、+5 处模式字节，mode := 字节 + 1。sub 0 -> 回 `cdd` 0x77
  （C_ITEMUSE）带该 dword 和 1（l1j-en 从不发送）；sub 1 -> 若窗口已开且模式相同则切换关闭；
  否则以 [0x8f2fa8]=mode 打开窗口。[C]
- 内容：框图 1480（+1481 叠加）、图片 1482+mode（所以五个锅对应 1483..1487）在窗口 +(0x109,0x70)、
  一个滚动配方列表（滚动回调 0x4d4ca0 上 / 0x4d4d00..、0x4d5110 设置 offset*4、关闭 969），
  以及烹饪进度条：[0x8f2fac] = 剩余半秒（定时器 0x4d38d0 每 500 毫秒，在 0x485400 由法术效果对象
  +0x104 * 2 设置，总数在 [0x8f2fb0]）；条由 0x4d4c40 绘制（宽度 = 10*fac/total...）。
  点击配方（0x4d3900）：没选锅（[0x8f2fb8]==-1）-> 消息 0x48f/..；正在烹饪 -> 消息；否则发
  `cdcc` = 0x77、锅物品对象 id [0x8f2fb8]、1（cookStatus）、配方索引 -> l1j-en 的 C_ItemUSe 对
  41255..41259 读 `cookStatus c, cookNo c` -> makeCooking(pc, cookNo)。[C]
- 所以它列出该锅类型的配方（菜），没有别的 opcode 喂它。不是宠物窗口。（U-D5 已解）

## 4. 光照闪烁
两套"保持满亮度"机制；都会把光照级别槽 [0x8ed538] 置为 15，并通过计数器 [0x7026d0] 维持
（昼夜更新器 0x4b2f00 在 counter > 0 时跳过）；保存值在 [0x7026cc]，counter 归零时恢复。[C]
- A：0x450650（类 vtable 0x4f15f0，slot1 0x450790 / 定时器 0x450770），帧索引 [obj+0x13] == 2，**无**标志检查。
  只由 opcode **0x23（S_UseAttackSkill，处理 0x487780，格式 "cddccd"+"hchhhhcs"）**创建，
  条件是精灵列表类型 `[0x70130c][gfx]`（list.spr 里的 `109.effect(T x)`）为 **2**
  （跳转表 0x487ed4，case 0x48787e，构造函数 0x450540）。juego/spritelist/list.spz 中 T=2 的精灵：
  gfx **10 闪电**、1115 魅魔 v 魔法、1119 魅魔 g 魔法、1161 小恶魔魔法效果、1214 兽人法师效果、
  4539 helvine deadfall、11736/11737 renewal 召雷、13209 新精英吸血鬼 att、13850 inter thebe 阿努比斯闪电。[C]
  （list.spr 的每帧标记：`[n` 音效、`<n` 音效/效果、`!` = 帧记录字节 +0x12 位 0 = 命中/触发：**不是**闪光。）
- B：0x450970（vtable 0x4f15f8 第 2 项，对象由构造函数 0x4507d0 建立），帧 [obj+0x13] == 1 且
  [obj+0x12] != 0。[obj+0x12] = 构造函数栈参数 4（ebp+0x14）；0x4cb355 处存的 0x4cb355 是另一条记录
  （来自 NPC 包的 0x44 字节生成记录：它的 +0x12 是"光照尺寸"字节，格式 hhdhccccdhsscdsscccc 的第 7 个参数）
  —— 不是这个标志。arg4 != 0 的调用点 [C]：
  - 0x4ca0bc/106/150/19d/1ec：父 gfx 0x7d1（2001 valakas）动作 0x13 -> 5 个子 gfx 0x2fa
    （762 "meteor strike eff sc"），标志 5。
  - 0x4c8ab0：子 gfx 0xd6（214 "give fire"），标志 0xf（在对象 tick 0x4c8970 里）。
  - 0x48be7f：opcode 0x45（S_EffectLocation，0x48bdf0），gfx 0x7ec..0x808（2029..2055 "cracker type .." /
    "fire stick type .."，烟花），标志 1。
  - 0x491121：S_PacketBox 子类型 48（0x30），从 0x7ed 起的 3 个 gfx 中随机选一个（鞭炮），
    画在每个被跟踪对象的格子上，标志 1。
  - 0x4cd786：父 gfx 0x1a38 / 0x1a3e / 0x1a44（6712/6718/6724 CubeQuake/CubeShock/CubeBalance eff），标志 1。
  - 0x450e81/ee0/f3c 与 0x4510xx 块：gfx 0x71b（1819 firestorm）的子对象复制父对象的标志。
  其他所有生成点（约 80 处）都传 0 -> B 不闪光。
- 结论：闪电类法术效果在其第 3 帧闪光；meteor strike（Valakas）、give fire、烟花/鞭炮、Cube* 效果
  在其第 2 帧闪光；闪光持续到该效果对象结束（结束时递减计数器），会覆盖夜晚的黑暗。

## 5. 审计项
- U-A12 Ctrl+T（0x421330，状态 [0x7030dc] 0..3，每次按下循环一次；两次按键间隔 > 2 秒会快进经 0x41fad0）：
  聊天区顶边 y [0x500480] = 402 / 366 / 330 / 294，可见行数 [0x500484] = 5 / 8 / 11 / 14，
  行距 12 px（绘制 0x41f215..0x41f540，环形缓冲 150 行）。框图 0x417+mode（1047..1050）；
  滚动箭头（972/974/976）每步上移 36 px（y 0x189/0x191 - 36*mode，x 0x1d6/0x1c1）；
  调整大小按钮图 0x415 -> 2 秒后（定时器 0x421300）0x420；模式 3 时立即 0x420 / 0x502。没有额外背景。[C]
- U-C10 / 死亡对话框。Esc 菜单 = 窗口 [0x8ed3f0]（构造函数 0x4a1180，由 0x457352 处的 Esc 切换），
  3 个按钮在 x 31：y 34（图 0x427 / 悬停 0x4fe，回调 0x4a0ba0）、y 52（0x429 / 0x4ff，回调 0x4a0fc0）、
  y 70（0x42b / 0x500，回调 0x4d1210 = 关闭）。[C]
  * 按钮 1（0x4a0ba0）按**死亡**标志 [0x702dcc] 分支：死亡 -> 发 `c` 0x52 = C_RESTART（82；l1j-en 的
    C_Restart = 在城镇/回程点复活，HP := 等级，饱食度 40）并清标志；存活 -> 若玩家存活且 15 秒内战斗过，
    用 string 索引 130（0x82）拒绝，否则发 `c` 0x10 = C_CHANGECHAR（16）= 回到选人界面
    （先关闭窗口，0x459ed0）。[C]
  * 按钮 2（0x4a0fc0）= 退出游戏：若 0x456860(0x14) 为真则立即返回；存活、且不在地块标志 4 的格子上、
    且 [0x8f0df8]+15000 毫秒 > now（战斗中）时用 string 索引 131（0x83）拒绝；否则发 `c` 0x72 =
    C_QUITGAME（114）。死亡玩家和标志 4 的格子可以退出。[C]
  * 按钮 3 = 关闭窗口。
  * 死亡：自己角色的死亡处理（0x457620）置 [0x702dcc]=1，若未打开则自动打开这个同一个 Esc 菜单
    （0x4d1200），播一个资源音效（0x29a 经 [0x4f05bc]），并清除待传送 / 控制状态。
    S_Resurrection（opcode 0x2c，0x488e10）在 id 等于自己 id（[0x816748]）时清该标志。
    所以"死亡/重开对话框"就是弹开的 Esc 菜单；按钮 1 = 重开。[C 代码，I 认为没有别的对话框]
- U-A13 致盲：S_CurseBlind（opcode 0x6e -> 0x488de0，只读第一个字节；l1j-en 写 H）-> 0x409f00 把状态存进
  [0x8ed528]（0 无、1、2）并打印 string 索引 147 / 148（颜色 [0x50051c]，状态 2 用 [0x50054c]）。
  **没有**叠加图：世界绘制 0x4626c0 在状态 != 0 期间强制光照级别为 0
  （`ecx = state ? 0 : light`，然后 0x49c110），且红外视觉块（idx 4）被跳过。[C]
- GM 的 Ctrl+P 消息：第 5 轮已完成（RE_ROUND5 第 2 节）。
- 游戏提示窗口（[0x7026f0]，构造函数 0x4badd0，图 808/811，234x180 区域 0xe7 x 0x5e 在 (0xb0,0x63)，
  滚动 0x199..0x19b 按钮，关闭 0x329）：启动时创建（0x45914f），由 HTML 页动作 **`sendsmp`** 经 0x4d1200
  打开/切换（0x40c514 -> 0x40c53b；兄弟动作 `sendsm` 发 `cd`，`checkpet` 在其前）。滚动回调 0x455e30。
  不由热键或登录打开。[C]
- 第 5 轮已完成（RE_ROUND5）：U-A8 区域标签、U-A9 游戏时间宝珠、Ctrl+P、邮件撰写、增益槽标志、
  喊话图标、灰色气泡。仍待办：光标状态 8 / 14 / 16、烹饪窗口布局（数据来源 = recipe.tbl，见 RE_ROUND5 第 6 节）。

## 6. 实现状态（第 4 轮的后续，原始 UI）
- 已完成：Esc 菜单（没有窗口打开时按 Esc 弹出；自己死亡时自动弹开；"You have died" 框只留在简易 UI；
  按钮 1 死亡时 = C_RESTART / 存活时 = C_CHANGECHAR，战斗后 15 秒内输出 string 130；按钮 2 = 经
  cerrar_app 的 C_QUITGAME 退出，除非死亡或站在安全格子上，否则战斗后 15 秒内输出 string 131）。
  战斗时钟用的是 fork 的音乐时钟（`t_combate`），可能与 exe 的 [0x8f0df8] 略有差异。exe 的提前返回
  `0x456860(0x14)` 未建模。
- 已完成：Ctrl+T 尺寸（顶边 y 402 - 36*mode，12 px 行距，5/8/11/14 行，滚动轨道图 1047+mode，无背景）。
  打开的 HTML 窗口后面的文字与其他窗口一样被遮住。
- 已完成：原始 UI 的致盲 = 光照级别 0（无遮挡层）；状态变化时由客户端打印 string 147（状态 1）/
  148（状态 2）（l1j-en 不发文本；id 到状态的映射是推断的）。简易 UI 仍保留遮挡层。
- 已完成：`/infracon` 开关（客户端侧，默认开）与 `modo_vision` 中的 S_Ability idx 4；fork 已有的
  精灵/暗精灵滤镜（`efecto_infravision`）就是那次绘制。l1j-en 从不发送 idx 2/4/5，所以 `monlist` 快捷
  （idx 2）与 `summonlist` 页（idx 5）**未**实现（没有任何东西能触发它们）。
- 已完成（未在游戏内测试，未安排触发）：光照闪烁。`TablaSprites::flash_de_luz`（109.effect 类型 2）
  标记来自攻击技能路径的效果（第 2 帧）；`gfx_con_flash` 标记来自 S_EffectLocation / S_SkillSound 的
  携带标志的 gfx（第 1 帧）。当某个效果越过其帧时，世界光照级别被强制为 15（致盲仍优先）。
- 已跳过：烹饪窗口。l1j-en：COOK_WINDOW 发 `type 52, c 0xdb, 0x31, 0xdf, 0x02 (dword 0x02df31db), c 1,
  c pan-1`，且对 41255..41259 的 C_ItemUSe 读 `c cookStatus, c cookNo`（cookStatus 0 重新打开窗口，
  否则 `makeCooking(cookNo)`；需要 3 格内有篝火 gfx 5943，服务器消息 1160/1103/1102/1101）。
  第 5 轮：配方名来自 Text.pak 的 `recipe.tbl`，行来自表 0x6e52e8（RE_ROUND5 第 6 节）；
  仍缺：列表/行的布局坐标。
- 选人界面属性：无改动。fork 已按包里的顺序把第 4-6 个槽画成 wis、cha、int，而背景标签写的是
  Strength、Dexterity、Constitution、Wisdom、Charisma、Intelligence，所以每个值都落在自己的标签下。
