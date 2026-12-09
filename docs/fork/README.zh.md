# Fork 文档

本 fork 基于 [javiercorrea/lineage-cliente](https://github.com/javiercorrea/lineage-cliente)（GPL-3.0），
目标是让 Lineage 1 在 Linux（以及 macOS）上原生运行，并且画面与操作手感忠实于 2009 年的美服客户端。
首页是[根目录 README](../../README.md)。

> 说明：本文件是 `README.md` 的中文译本。文中链接仍指向英文原文；对应的中文版为同名的 `*.zh.md`。

## 索引

| 文件 | 内容 |
|---|---|
| [REFERENCE.md](REFERENCE.md) | 设置项、操作键、实时控制命令、语言 |
| [hd_text.md](hd_text.md) | HD 文字处理（`texto_hd`）：管线、图层、MSL/SPIR-V |
| [AUDIT_ORIGINAL_UI.md](AUDIT_ORIGINAL_UI.md) | 对照 2009 客户端审计原始 UI（`ui_simple=0`），含二进制地址 |
| [UI_IMAGES.tsv](UI_IMAGES.tsv) | UI 图像 id 目录（尺寸、描述、使用位置、二进制引用） |
| [SERVER_L1JEN_EVALUATION.md](SERVER_L1JEN_EVALUATION.md) | l1j-en classic（美服 2009，`s3ep1`，端口 2002）评估与功能矩阵 |
| [SERVER_380_EVALUATION.md](SERVER_380_EVALUATION.md) | L1JGO-Whale（台服 3.80C/3.81C，`tw380`，端口 7001）评估 |
| [DATA_COVERAGE_381.md](DATA_COVERAGE_381.md) | Whale 的 3.81C 数据相对现有客户端安装的覆盖情况 |
| [RE_SPRITES_RENDER.md](RE_SPRITES_RENDER.md) | 逆向：精灵属性、混合标志、绘制顺序、书签选择器 |
| [RE_PROTOCOL.md](RE_PROTOCOL.md) | 逆向：S_PacketBox 子类型与服务器 opcode |
| [RE_WINDOWS.md](RE_WINDOWS.md) | 逆向：窗口管理与各窗口布局 |
| [RE_HUD.md](RE_HUD.md) | 逆向：聊天配色、名字、气泡、增益行、光标 |
| [RE_ROUND3.md](RE_ROUND3.md) | 叠加 blit、包到增益槽映射、.s32 中的屋顶组、表情、S_Ability |
| [RE_ROUND4.md](RE_ROUND4.md) | 角色列表字段、S_Ability 索引、烹饪窗口、光照闪烁、Esc/死亡菜单、Ctrl+T、致盲 |
| [RE_ROUND5.md](RE_ROUND5.md) | 游戏时间宝珠、区域标签、Ctrl+P、写信、增益槽标志 / Cancellation、喊话图标、灰色气泡、光标状态、烹饪数据来源 |
| [RE_ROUND7.md](RE_ROUND7.md) | 聊天气泡的精确矩形 / 灰色判定、信件 From 编辑、区域类型图标、增益起始聊天行 |
| [RE_ROUND8.md](RE_ROUND8.md) | 游戏时间宝珠精确版（过渡、滤色混合星光）、面板按钮、条带提示、聊天气泡 |
| [RE_ROUND6.md](RE_ROUND6.md) | 烹饪窗口、信件阅读 / 回复窗口、光标状态 8 与光标加载器修复 |
| [../upstream/](../upstream/README.md) | 上游 README 与 ENTREGABLES 跟踪表（历史资料，不再维护） |

## 约定

- **语言：** 代码注释、标识符与提交信息使用**西班牙语**，与上游一致（见 [AGENTS.md](../../AGENTS.md)）。
  README 保持英文。
- **标准：** C++23（`CMAKE_CXX_STANDARD 23`）。项目关闭异常与 RTTI 进行构建，因此 `std::expected`
  只能用 `has_value()` / `*` 访问，绝不能用 `.value()`。
- **上游文档**（`docs/upstream/`、`docs/DESCUBRIMIENTOS.md`、`docs/analisis/`，西班牙语）保留作参考，
  不为 fork 的改动而编辑。fork 的改动记录在这里。
- 上游仍在生效的规则：只对本地服务器做测试，绝不提交游戏资源，帧循环内不做内存分配，
  每次提交前零警告且全部测试通过。

- **UI 图像目录：** [UI_IMAGES.tsv](UI_IMAGES.tsv) 列出 UI 图像 id 及其尺寸、描述、使用位置和二进制引用；
  查看某张图前先 grep 它，查看后补全或追加该行。

## 目前已完成的变化

### Linux 移植

- **渲染器：** `src/render/shaders/*.vert|frag` 中的 GLSL 着色器由 `herramientas/compilar_shaders.sh`
  编译成 SPIR-V，写入 `src/render/shaders_spirv.h`（需要 `glslangValidator`；改动着色器后要重跑）。
  `Gpu::iniciar` 请求 `MSL | SPIRV`，在 Vulkan 上选 SPIR-V。已在 Intel Iris Xe（Mesa ANV）验证：
  `GPU: vulkan (SPIR-V)`。macOS/Metal 使用 `src/render/gpu.cpp` 与 `shaders_msl_anime4k.h` 里手写的
  MSL 孪生版本（每个着色器都有，包括 HD 文字）；新增或修改 GLSL 着色器时也必须同步改 MSL。
  已在 Apple M5 Pro 验证：全部 `escalado` 模式与 `texto_hd` 均正常（`GPU: metal (MSL)`）。
- **Windows（D3D12）着色器：** 每个着色器在 `src/render/shaders/*.hlsl` 也有 HLSL 孪生版本
  （`sprite`、`texto`、`texto_comp`、`brillo`、`mundo`、`escalado`（含 xbr/fsr/crt）、
  `anime4k_c1..c4|d2s|resample`）。仅在 Windows 上，`cmake/shaders.cmake` 用 `dxc` 编译它们
  （`-T vs_6_0/ps_6_0`，每个入口点一份 DXIL）并嵌入 `generado/shaders.h`；设备报告 DXIL 时
  `Gpu::crear_pipeline` 会选用它们（`GPU: direct3d12 (DXIL)`）。Anime4K 的 HLSL 由
  `herramientas/generar_anime4k.py` 与 GLSL、MSL 一起生成。所以改一个着色器现在要动四处：
  GLSL、MSL、HLSL（再重跑 `compilar_shaders.sh`）。资源布局遵循 SDL_GPU 的 D3D12 规则
  （片元纹理/采样器 `t/s` 在 space2，uniform `b` 在 space3；顶点存储 `t` 在 space0，uniform 在 space1）。
  目前只在 Linux 上用 `glslangValidator -D` 逐入口点编译校验；尚未用 `dxc`/D3D12 实跑。
- **大小写不敏感路径：** `src/plataforma/archivo_mapeado.*` 的 `ruta_real()` 在 Linux 上忽略大小写
  解析游戏文件（缓存目录列表，互斥锁保护）。macOS/Windows 上是空操作。
- **本地服务器脚本：** `servidor_local/*.sh` 通过 `servidor_local/comun.sh` 在 Linux 上可用
  （用 apt 而非 brew）。MariaDB 以当前用户身份跑在 3307 端口；游戏服务器在 2000 端口。
- **构建修复：** 补上缺失的 `<string>` 引用；修掉四个既有警告。
- **SDL3 的 Linux 依赖包：** 见主 README 的 "Requirements (Linux)" 一节。

### 还原原版客户端外观（`ui_simple=0`）

- **HD 文字**（`texto_hd=1`，默认开启）：见 [hd_text.md](hd_text.md)。

- **字体：** `fuente_original=1`（默认）用游戏的 `font/eng.fnt` 绘制可打印 ASCII，而不是 Departure Mono；
  其他字符回退到 TTF。
- **NPC 的 HTML 页面**（S3EP1U，所有地址均为虚拟地址）：2009 客户端在这些页面上不用 eng.fnt。
  页面文字用 GDI 字体（0x4359f0 处 `CreateFontIndirect`：字符集 0、字族 0x22、字面 "Arial" 来自 0x5037a0、
  高度 13 来自 0x435370、`<b>` 用字重 400/700），比例宽度（GetCharABCWidths，0x435900），
  行高 = tmHeight（0x43d90c），用 `ExtTextOut` 绘制（0x43d4a7），无描边、无阴影。
  颜色是原始 COLORREF：正文 0xEEEDEE（0x435cc6）、链接 0xB0FFFF（0x437830）、`fg=` 的十六进制
  不按字节交换（0x43ad50）、悬停链接 (10,240,50)（0x43d2ac）、链接不画下划线
  （下划线标志在 style +0x16，任何标签都不设置它）。文本矩形是窗口矩形内缩 (3,3,7,3)（0x43b4ea）。
  fork 用预先渲染的、带 hinting 的 1 位 Liberation Sans 字形在 11 ppem 下绘制
  （lfHeight 13 = 上伸 10 + 下伸 3；XP 在该字号下画 Arial 是不抗锯齿的；见 tools/generar_fuente_html.py）。
  页面控件的矩形是 (10,48)-(207,299)（0x4589b0，构造函数 0x43e170），绘制时相对帧原点 x 方向 +11 px。
  未知：Arial 的精确 hinting（现用替代方案）、`<b>` 的字宽推进（替代方案：带 hinting 的 Liberation Sans Bold；
  `<b>` 在像素模式与 HD 模式都按粗体渲染）、控件矩形的 x 偏移（由面板边框推断）。
  eng.fnt 本身（聊天和其他走 `0x4334f0` 的文字）：95 个字形 x 12 字节，固定 6 px 推进，12 px 行高，
  绘制时使用在 0x431a20 构建的 1 px 黑色描边掩膜（8x14 单元，先在 x-1,y-1 处 blit，0x4333b3-0x433407）。
- **缩放：** 窗口标题栏不再计入缩放，所以 1080p 屏幕可达 ×2（640×480 的视图，与原版一致）。
- **名字与血条跟随可见身体**：开启阶梯式相机（F4）时，名字与血条随可见的身体移动，
  行走时不再来回抖动。
- **HUD：** 只为悬停对象和攻击目标显示名字；角色头上 HP 在 MP 之上；没有快捷栏、"Auto" 槽和小地图；
  增益图标在右上角且不带计时；地图/区域名在左下角（来自 `zone3-e.tbl`）。
- **头顶血条：** 金色 1 px 边框、深色背景、三行渐变填充。
- **加载占位：** 仍在加载的精灵不绘制（上游会画一个绿块）。
- **粘性攻击：** 按着按钮对怪物会持续攻击；按住时把指针拖出窗口会锁定攻击，直到下一次点击、移动、
  目标死亡或切换地图。在面板上松开仍继续攻击。
- **从 2009 美服客户端二进制**（`S3EP1U.bin`，用 Ghidra/objdump 分析）恢复的内容：原始光标（PE 资源）、
  增益图标 5240+ 及其表和滤色混合、头顶血条 930–932、升级特效 2127、游戏时间宝珠 1213–1246
  （12 个两小时分组，见 RE_ROUND5）、骑士技能图标（表在 0x503c00）、祝福物品向白色提亮
  （LUT 0x8f173c）与诅咒物品染红。
- **区域类型图标**（战斗中 1224 / 普通 1225 / 安全 1226，位置 (530,345)，来自 `.s32` 的属性位）
  以及 (16,350) 处带职业色描边的白色区域名（0x4d2410，第 5 轮；简易 UI 仍显示文字）。
- **第 5 轮（RE_ROUND5.md）：** 宝珠分组与 Ctrl+T 背景位移；Ctrl+P 写出 `Capture/LinC%04d.bmp`
  并打印原版那行文字；写信重建在纸 1545 上；增益槽 0x38/0x42，静默的 Cancellation 清除；
  喊话方向图标（图 605-612）与灰色重叠气泡。光标状态 8 / 14 / 16 与烹饪窗口仍未完成（已记录）。
- **第 6 轮（RE_ROUND6.md）：** 原版烹饪窗口（框 1480，24 配方网格，悬停框，双击烹饪）；
  信件阅读窗口在纸 1545 上，带 Reply / Delete / Keep / Back；范围内有待选目标时用光标状态 8，
  且 16 个原始状态光标现在真的能加载了（此前加载器把它们丢掉了）。
  宝珠星光、状态 14 / 16 以及状态 8 的"已选法术"变体仍未完成。
- **第 7 轮（RE_ROUND7.md）：** 聊天气泡使用精确矩形（6 px 单元，每行 20 或 16 个，
  锚点 x + 24 / 帧顶 - 2，带夹取，严格的"重叠即永久变灰"测试）；写信的 From 编辑框显示自己角色名；
  区域类型标签就是图标表中 (530,345) 的 1224 / 1225 / 1226 图（已验证：图里自带文字）；
  增益起始聊天行按 S_SkillSound 槽位（槽 0x42 上的 gfx 0x16c1 打印 string 1066，0x1130 静默），
  所有配对都在反汇编里核对过。
- **第 8 轮（RE_ROUND8.md）：** 游戏时间宝珠含 12 个小时分组、奇数小时过渡与两处滤色混合星光
  （已对照原版视频验证），Ctrl+T 时背景 / 宝珠上移；底部条带按钮静止时使用基础归档素材
  （不做 sepia 适配），悬停 / 按下 = id + 1；条带提示遵循 exe 的提示框（700 毫秒延迟、
  string-e 文本、50% 变暗的斜角框）；聊天气泡按左对齐绘制带描边的行，并使用 exe 的语音指针与翻转规则。
- **原版带框窗口**（`src/app/original_window.cpp`），图层与偏移读自 2009 二进制：
  背包（背景 996、框 997、装饰 998、分类标签 999–1002、垃圾桶 1003、图像滚动条 971/1206–1211）
  采用 4 × 6 网格，已穿戴物品排在最前；状态窗口含装备（1440/1441）与属性（982/983）两个标签
  （985/986），数值画在图中的方框里；魔法书（背景 933、框 934、装饰 935、SP/MR 画在方框内、
  标签条 936–939）为 4 × 6 图标网格，含四个等级段标签（1–3、4–6、7–9、其余；
  标签条的位置与分组为推断，非读自二进制）。
- **面板：** F5–F12 的格子既能放物品也能放法术；已装备物品在背包中列在最前。

### 视图与缩放

- **固定视图**（`vista=fija`，默认）：按原版 640×480 视图离屏渲染，再缩放到窗口；
  `vista=amplia` 保留上游的可变视图。
- **滤镜**（`escalado=`，Shift+F5 循环切换）：`entero`（最近邻）、`xbr`、`fsr`、`crt`、`anime4k`。
- **可调大小的无边框窗口**（SDL 的边缘命中测试）。
- **帧节奏：** MAILBOX 呈现模式，配 60 fps 限帧。
- **HD UI 素材包**（`hd=<dir>`）：可选的 4× 放大 UI 图（`img_<id>.png`、`tbt_<id>.png`），
  按相同逻辑尺寸替代原图绘制。该素材包不随仓库分发（它由游戏数据派生）；用 Real-ESRGAN
  x4plus-anime 生成。

### 地图与精灵

- `.s32` 地图的第二地面层、可半透地块（位 0x20）、虚空地块（位 0x08）。
- 没有地块的帧、`]N` 帧特效、以及 `sprite_table` 中没有对应行时按朝向绘制的精灵。
- 变形魔杖会要求选择目标。
- **明文精灵列表**（`lista_sprites=<path>`，否则用游戏目录里的 `list.spz` / `spritelist/list.spz`）：
  `src/recursos/lista_sprites.cpp` 解析游戏的明文 `list.spz`（`#gfx frames=alias
  name`，随后是 `id.name(dir n,sub.frame:ticks[suffix] ...)` 动作和 `101/102/104/109/110` 属性），
  并把 `sprite_table.txt` 缺失的 gfx 加入（表里已有的 gfx 保留原行：list.spz 来自更新的客户端，
  其行可能与我们的 3.63c Sprite.pak 不匹配；启动日志会同时统计两者）。它能补上旧表缺失的新 gfx
  （例如 8913 young gilian）。该文件是第三方数据：不要放进仓库。与表一样，它把每个动作的最后一帧写在最前，
  所以死亡行也按同样规则旋转。
- **来自 2009 exe（2026-11-20）：** 迈步行走（attr 111）与衣服层（attr 105）；attr 104 的混合标志
  （滤色、正片叠底、50% 平均、隐藏），混合按画家顺序保留；attr 100 的透视房屋；attr 113 的形变特效；
  帧音效后缀；中毒脉冲与隐身规则；`.s32` 的屋顶组在玩家所在格处淡出。详见 RE_*.md 文档。

### 本地服务器

- 三个带 Linux/macOS 安装脚本的服务器：`servidor_classic/`（l1j-en 美服 2009，`s3ep1`，2002，主用）、
  `servidor_380/`（L1JGO-Whale 台服 3.80C，`tw380`，7001，裁剪为 3.81C 中已有的数据、英文物品名、
  血盟、GM 增益修正、`migrar_fx.py`），以及 `servidor_classic363/`（l1j-en 3.63，2001）。
  详见上面的评估文档。
- `servidor_classic` 补丁：商店购买上限、Decavia 传送、血盟联盟、Giran 熊地精赛跑、
  l1j-en 问题修复（18、39、42、Fire Wall 安全区）、徽章 id、`migrar_fx.py`。
- 客户端：协议档 `jp363` / `tw380` / `s3ep1`，`tw380` 用 Big5 解码，`juego_extra=` 作为备用游戏目录，
  血盟徽章、战斗音乐、联盟（`C_Rank`）与到港（`C_Ship`）。

#### servidor_local

- L1J-JP 数据库中的韩文物品、NPC 与技能名被译为英文
  （`servidor_local/translate_names.py`、`name_fixes.tsv`、`name_translations.tsv`，由 `corregir_db.sql` 应用）。

### 测试

- `herramientas/lanzar_prueba.sh <settings.ini> [log]` 在不可见的 Xvfb 显示（lavapipe Vulkan）上启动测试客户端，
  并打印其 pid，这样自动化测试永远不会遮挡或抢走用户正在玩的客户端的焦点。
  `LIN_NO_FOCUS=1` 可让窗口显示时不抢焦点。
- 客户端关闭自己那一端后，实时控制套接字不再停止应答。

### 上游合并

- **最后合并：** `origin/main` 436670c（2026-11-20，v0.1.5），以真正的合并提交并入；
  下次同步从 `git log HEAD..origin/main` 开始。在此之前：cabd99e（2026-11-19）。
  并入内容：Windows 支持（Winsock2 与通过 `LIN_CONTROL=tcp:<port>` 的 TCP 实时控制、`MapViewOfFile`、
  MSVC /W4 修复、打包 zip、`.ico`/版本资源、五平台 CI）、设置窗口（`ajustes_ui.cpp`，替代简易 UI 的
  选项窗口和 `settings` 工具；原始 UI 保留它的 option1 页面，登录界面的 Options 按钮仍然无效）、
  物品祝福解码（与我们 `bless_kind` 相同）、大小写不敏感的游戏文件（与我们 `ruta_real` 相同）、
  GPU/驱动日志行、`LIN_VSYNC=0`、真正的精灵表读取器（一个 `lista_sprites.cpp`，用上游那份，
  加上我们 `app.cpp` 里的 `juego_extra=` 列表查找）、仅对地图的缩放（简易 UI 的动态视图）。
  fork 的处理：我们的 HD 文字（字形字段、`fs_texto_comp`）胜出；上游的 `texto_hd`
  （`ampliar_glifo_suave`、`glifo_hd(g, k)`）被丢弃。我们的 GLSL -> SPIR-V 着色器与手写 MSL 保留；
  上游的 HLSL 源与 `cmake/shaders.cmake`（DXIL）现在只用于 Windows，并移植了我们的额外着色器
  （见上文 "Windows（D3D12）着色器"）。上游的 `ENTREGABLES.md` 放在 `docs/upstream/`；
  版本变更日志是根目录的 `CHANGES.md`。
- 上游 `main` 会时不时合并（最近一次：自动增益药水与 NPC 商店堆叠数量，2026-11-15）。
  上游的实验分支（`agente/modelos-3d`、`agente/plan-portado`）不合并。

### 已知差距

- 商店与选项窗口仍是上游版本。
- `list.spz`（加密）中的新怪物动画未解码。
- Windows 移植：DXIL 着色器已写好但未在 Windows 上测试（此处无 dxc/D3D12）；其余来自上游。
- 还没有 CI。
- 原始 UI 剩余的差异：[AUDIT_ORIGINAL_UI.md](AUDIT_ORIGINAL_UI.md)。

## 本地游玩

```sh
servidor_classic/instalar.sh   # 只需一次
(cd servidor_classic && nohup setsid ./arrancar.sh > servidor.log 2>&1 < /dev/null &)
./build/debug/lineage
```

账号在首次登录时创建。设置位于 `~/.local/share/Lineage/LineageCliente/settings.ini`
（`juego=` 必须指向完整的游戏安装，例如美服 2009 客户端数据；再加上
`servidor=Classic|127.0.0.1|2002|s3ep1|` 与 `servidor_elegido=Classic`）。
