# 计划：把 l1j-client 做成跨平台客户端

**目标：** 一个能在 Windows、macOS（Intel 与 Apple Silicon）与 Linux 上运行、外观与手感都像原版的 Lineage 1 客户端。

**资源：** 图形、地图、文本、字体与音效仍用原游戏的（abandonware）。客户端直接从安装目录读（`Sprite*.pak`、`Tile.pak`、`Text.pak`、`map/`、`font/`、`sound/`…）。为了加快启动，在本机缓存已解码的版本，且始终派生自这些原始文件。

**设计：** 面向数据（*data oriented programming*），C++20，风格接近 C。性能从第一个交付项起就是可测的要求。

**组织：** 工作分成**可玩的交付项**。每项都是能对本地服务器测的可执行程序，基础设施只按该项需要的生长。

---

## 1. 起点

| [uglyoldbob/l1j-client](https://github.com/uglyoldbob/l1j-client) 的部分 | 状态 |
|---|---|
| C++（`src/`，约 18 000 行，**GPLv3**） | SDL 1.2.14 与 autotools。面向对象：带继承的控件、指针式资源、每对象一个 mutex。实现登录、选角、地图、精灵与聊天，约 34 个包。其格式解析器**改写移植**：保留解码逻辑，改结果存放处。 |
| Rust（`rust/`） | 骨架；不用 |
| 自有分析（`analisis/`） | 分帧与加密用 1500 个真实包验证、2009 opcode 目录与 5 个版本的 opcode 表 |

**许可：** 若移植原 C++ 代码，新客户端是衍生作品，必须按 **GPLv3** 发布。想要别的许可，就只按格式文档（1.1 节）重写解析器，不抄代码。

### 1.1 资源格式（据 C++）

| 文件 | 内容 | C++ 参考 |
|---|---|---|
| `*.idx` / `*.pak` | 容器：索引（名、偏移、大小）加数据。`Text` 的索引用 DES 加密（密钥 `~!@#%^$<`） | `resources/pack.cpp`、`lindes.cpp` |
| `N.til`（在 `Tile.pak` 里） | tile 集：`u16` 数量、`u32` 偏移表与数据。每个 tile 是 24×24 像素 RGB555 的半菱形。首字节的位 1 表示带透明的 tile（按段编码，RLE） | `resources/tile.cpp`、`sdl_graphic.cpp` |
| `A-B.spr`（在 `Sprite*.pak` 里） | 精灵：RGB555 调色板、按段的 tile 与帧。每帧有框（x1, y1, x2, y2）与定位的 tile 列表 | `widgets/sprite_motion.cpp` |
| `sprite_table.txt` | 每个精灵的文本定义：动作、每方向帧数、阴影、衣服与别名（`N=M`） | `widgets/sprite.cpp` |
| `map/<id>/*.s32`、`*.seg` | 64×64 格的地图块。每格有 2 个地面半 tile（`u32`：tile 集与 tile）与每半 tile 的属性（`u16`：可通行、安全区…）。之后是地图对象（按层的 tile 列表）与传送点 | `widgets/sdl_lin_map.cpp` |
| `N.img` / `N.png`（在 `.pak` 里） | 界面图：背景、按钮、窗口。例如登录背景是 `814.png`，动画提灯是 `.img` 273–300。各界面的坐标在 C++ 里。安装的 `skin/` 只属启动器 | `resources/sdl_graphic.cpp`、`drawmode/draw_*.cpp` |
| `font/`、`Text.pak` | 原版位图字体与 CP949 文本表 | `resources/small_font.cpp`、`reg_font.cpp`、`table.cpp` |
| `sound/` | 音效与音乐 | `resources/music.cpp` |

---

## 2. 技术（C/C++）

### 2.1 从 Rust 换到 C/C++ 会改变计划吗？

**架构不变。** 面向数据的设计（按列的表、用索引而非指针、批处理、arena）在 C 与 C++ 里很自然；事实上这一思路正出自那里。改变的是这些：

| 方面 | 之前（Rust） | 现在（C++） |
|---|---|---|
| 平台层 | winit + wgpu | **SDL3 + SDL_GPU**：C++ 里是原生选项，bindings 的问题消失 |
| 构建 | Cargo | **CMake ≥ 3.25** 加预设与 vendor 化的依赖（git submodule 或 `FetchContent`）。除编译器外无需安装 |
| 解析二进制的安全 | 由语言保证 | CI 里 **ASan + UBSan**、解析器 **fuzzing**（libFuzzer），读取始终用 `std::span` 限界 |
| 性能分析 | `tracy-client` | **Tracy**，C++ 原生 |
| 复用 | 无直接复用 | l1j-client 的解析器可移植（以 GPLv3 为条件） |

### 2.2 C 还是 C++？

**建议：C++20，走"带模板的 C"风格**（有时叫 *orthodox C++*）。

**用：**
- POD `struct` 与自由函数；
- `std::span`、`std::array`、`constexpr`；
- 模板只用于容器（`SoaTable<...>`、`Pool<T>`）；
- `enum class`。

**不用：**
- 继承与 `virtual`；
- 异常（`-fno-exceptions`）与 RTTI；
- 热路径里的 `shared_ptr`、`iostream` 与 `std::function`。

**为什么用 C++ 而非纯 C：** 模板能生成有类型的列表，无需宏；`span` 限界访问；还能移植原 C++。纯 C11 里设计完全相同，只是表用 X 宏生成。若你更喜欢 C，那也是可行的，只改语法。

编译器：Windows 上 MSVC 或 clang-cl，macOS 上 Apple Clang，Linux 上 GCC 或 Clang。

### 2.3 平台层与图形

| 选项 | 窗口与输入 | 图形 | 音频 | 评估 |
|---|---|---|---|---|
| **SDL3 + SDL_GPU**（选定） | 是，还有手柄 | Metal / Vulkan / D3D12 | 内置 | 一个 C 依赖（zlib 许可）覆盖全部。SDL_GPU 提供 instancing、texture array 与静态缓冲。着色器：用 HLSL 写，离线用 `SDL_shadercross` 编译到 SPIR-V、MSL 与 DXIL |
| sokol（`sokol_app` + `sokol_gfx`） | 是 | Metal / D3D11 / GL | 基础 | **最佳替代：** 几个 C 头文件，非常面向数据，几秒就编译完。音频与窗口处理比 SDL3 有限 |
| bgfx | 否（要 GLFW 或 SDL） | 全部 | 否 | 强大但编译重；对 2D 游戏太过了 |
| raylib | 是 | OpenGL | 内置 | 很简单，但基于 OpenGL（见下），也不易控制批处理 |
| GLFW + OpenGL | 是 | GL 3.3/4.1 | 否 | 可行，但 OpenGL 在 macOS 已过时（停在 4.1，Apple Silicon 上无工具） |
| GLFW + Vulkan | 是 | Vulkan | 否 | macOS 上要 MoltenVK。2D 游戏写这么多底层代码不值得 |
| SFML | 是 | 基于旧式 OpenGL 的 2D | 内置 | 不行：对象式 API、每精灵一次绘制调用，macOS 支持也不齐 |
| SDL2（原 C++ 用 SDL 1.2） | 是 | 无 instancing 的 2D renderer | 内置 | 达不到目标性能；SDL3 取代它 |

**隔离：** 所有 SDL3 依赖留在 `platform` 与 `render` 模块。其余（表、系统、协议与资源）不 include SDL 头，可以不改就换到 sokol。

### 2.4 依赖（全部 vendor 化且跨平台）

| 需求 | 库 |
|---|---|
| 窗口、输入、音频、GPU、线程 | SDL3 |
| 打包图集 | `stb_rect_pack` |
| 解码 WAV 与 MP3 | `dr_wav`、`dr_mp3` |
| 带韩文的备用字体 | `stb_truetype` |
| CP949 → Unicode | 从 WHATWG 的 EUC-KR 索引生成到头文件的表（不用 iconv，Windows 没有） |
| `Text.pak` 的 DES | 移植 `lindes.cpp` 或自写约 200 行 |
| 内存映射文件 | 自写约 50 行的包装（`mmap` / `CreateFileMapping`） |
| 测试 | doctest |
| 基准 | nanobench |
| 性能分析 | Tracy（可选，`-DLIN_TRACY=ON`） |

---

## 3. 面向数据的设计原则

1. **表，不是对象。** 每类数据活在列式表（*struct of arrays*）：每字段一个连续数组。系统只扫它用的列。
2. **索引，不是指针。** 引用是 `uint32_t` 或 `{索引, 代}` 的 handle。没有每实体 `new`，也没有对象图。
3. **热数据与冷数据分开。** 位置与动画和名字、称号、血盟分开。
4. **批处理。** 网络产出事件，在帧开始一起应用。绘制是一个命令列表，排序后用 instancing 发送。
5. **稳态零分配。** 每帧一个会重置的 arena、复用缓冲、字符串 intern（`StringArena`、`uint32_t` handle）。用插桩的 `operator new` 在测试里验证。
6. **只解码一次。** RGB555 与 RLE 转成 GPU 图集里的 RGBA8 并存盘缓存。每个地图块的地面是 GPU 上的静态缓冲。
7. **共享不可变数据。** 加载的资源只读，线程无锁读。线程间唯一通信是无锁 SPSC 队列（单生产者、单消费者）。

---

## 4. 模块

一个 CMake 仓库。每个模块是带测试的静态库。依赖：`core ← proto, assets ← world ← render, ui, audio ← app`。只有 `platform` 与 `render` 看到 SDL3。

### 4.1 `core`

- 领域类型：
  - `ObjId`（服务器 id）与 `Slot`（表里的本地索引）；
  - `Handle { uint32_t idx, gen; }`；
  - `TilePos { uint16_t x, y; }`、`Heading : uint8_t`、`GfxId : uint16_t`、`MapId : uint16_t`。
- `SoaTable<Cols...>`：列式表，带 `ObjId → Slot` 映射（自写开放哈希）、插入、与末项交换删除（*swap-remove*，让表保持紧凑）与按列迭代。
- `StringArena`（持久与按帧）、`Arena`（bump allocator）、固定容量的 `Ring<T, N>`、`BitSet` 与 `SpscQueue<T>`。
- 带 debug 检查的限界 `Span`，用于读二进制。

### 4.2 `proto`：网络协议

- `framing`：`u16` LE 长度加包体。在固定 64 KiB 的环形缓冲上重组。
- `cipher`：种子、密钥派生、加密、解密与密钥更新，按 `PROTOCOLO_RED.md` §4。
- `reader` / `writer`：`c h d s S` 类型，从缓冲里不复制地读。
- `opcodes`：
  - 一张 `uint8_t → Internal` 表把线上号码翻成内部 id，另一张反向；
  - 从已生成的 `opcodes.txt`（`jp363`、`s3ep1`、`kr380`…）加载。
- `decode`：按内部 id 索引的函数指针表。每个函数把包体变成 ≤ 32 字节的 POD `Event` 并加进复用的数组。
- `encode`：客户端命令（`Cmd`：移动、聊天、攻击、用物品…）用反向表序列化。
- `net_thread`：自有线程里的阻塞 TCP socket（SDL3 或 BSD/Winsock 包装），与主线程用两个 `SpscQueue` 通信。

### 4.3 `assets`：原始资源

- `pak`：内存映射的 `.idx` 与 `.pak`。索引按名字哈希排序保存，二分查找；结果为 `span`。
- `text`：`Text.pak` 的表（DES 与 CP949 → UTF-8）进 `StringArena`。
- `tiles`：把 `.til` 解码成 RGBA8（24×24 半菱形，实心或按段）。
- `sprites`：
  - 解码 `.spr`；
  - **铺平：** 所有动画成一个 `FrameDef` 数组，加一张 `(gfx, 动作, 方向) → 范围` 表。
- `sprite_table`：`sprite_table.txt` 进列：动作、时长、阴影、衣服与别名。
- `maps`：
  - 把 `.s32/.seg` 解码成按块的表：`floor[64*128]`、`attr[64*128]`、对象与传送点；
  - 查某格是否可通行是直接访问 `attr`。
- `fonts`：原版位图字体转成字形图集，韩文用 `stb_truetype` 作后备。
- `bake`：2048×2048 图集，用 `stb_rect_pack`，在线程池里解码并写盘缓存（键 = 各 `.pak` 的大小与时间）。
- `streaming`：按地图块与 `GfxId` 按需加载，按到相机的距离排优先级。图集页按 LRU 替换。

### 4.4 `world`：游戏状态与系统

| 表 | 热列 | 冷列 |
|---|---|---|
| `Objects`（玩家、NPC、怪） | `pos`、`prev_pos`、`move_t`、`heading`、`gfx`、`action`、`anim_start`、`hp_pct`、`light`、`flags` | `name`、`title`、`clan`、`lawful`、`poly_gfx` |
| `GroundItems` | `pos`、`gfx` | `name`、`count` |
| `Effects` | `pos`/`obj`、`gfx`、`start`、`dur` | — |
| `Inventory` | `obj_id`、`gfx`、`count`、`flags` | `name`、`desc` |
| `Buffs` | `skill`、`ends_at`、`icon` | — |
| `Player`（唯一） | 属性、HP/MP、经验、重量、食物、AC、抗性（目录里 op 59 的字段） | — |
| `MapState` | 玩家周围的 9 个块 | — |
| `Chat` | （频道、发送者、文本）的 `Ring` | — |

系统是自由函数 `void sistema(World&, const FrameCtx&)`，按此顺序执行：

1. `apply_events`
2. `movement`：按普通、haste 或 brave 的速度插值。
3. `animation`
4. `lifetimes`
5. `visibility`
6. `input_to_cmds`：含自身移动的预测。

### 4.5 `render`

- **图集：** 每类一个 *texture array*（tile、精灵、UI 与字形）。
- **绘制列表：**
  - 每个 `DrawCmd` 24 字节：`key`（`u64`）、`page`、`src`、`dst` 与 `tint`；
  - `key` = 层 | 等距深度 | 页；
  - 用 radix sort 排序。
- **遍，** 每遍用 instancing（每页每层一次调用）：
  1. 地面（按块的静态缓冲）；
  2. 世界（按深度交错）；
  3. 效果（加性混合、光照与夜晚）；
  4. UI 与文本。
- **缩放：** 按原版的逻辑分辨率渲染，用整数倍放大。
- **等距投影：** 移植 `screen_coord.cpp`、`map_coord.cpp` 与 `pixel_coord.cpp`。

### 4.6 `ui`

- 即时模式（*immediate mode*）：往同一列表发 `DrawCmd`。每个窗口是平的 struct，布局数据驱动，用原版 UI 的编号图（`.pak` 里的 `.img`/`.png`）。
- 输入通过可配置的表翻成动作。

### 4.7 `audio`

`SoundId → 解码缓冲` 的表，LRU 缓存，跑在 SDL3 流上。音效成批请求，音乐按地图流式。

### 4.8 `platform` 与 `app`

- `platform`：窗口、输入、时间、配置与缓存的按系统路径。
- `app`：每帧执行：

```
操作系统事件 → 排空网络队列 → decode → apply_events
→ movement → animation → lifetimes → visibility
→ ui + input_to_cmds → 入队 Cmd → 组装 draw_list → radix sort → GPU
→ 重置本帧 arena
```

### 4.9 `tools`

- `explorer`：精灵、tile、地图与字体查看器。
- `pcapdump`：解码抓包，兼协议回归。
- `bench`：合成场景。
- `fuzz_*`：每个解析器一个 libFuzzer 目标。

---

## 5. 性能预算

| 指标 | 目标 | 自哪个交付项起 |
|---|---|---|
| 500 个可见对象时每帧 CPU | < 2 ms | 3 |
| 每帧绘制调用 | < 50 | 1 |
| 稳态每帧分配 | 0 | 1 |
| 解码并应用 1000 个包 | < 1 ms | 3 |
| 有缓存时启动 | < 2 s | 1 |
| 无缓存时启动 | < 15 s，带进度条 | 3 |
| FPS | 与显示器同步；模拟不依赖 FPS | 1 |

---

## 6. 测试环境

1. **L1J JP 3.63c 本地服务器：** 已克隆，其双向 opcode 都已知。用本地 MariaDB；全部开发不碰私有服务器。
2. **抓包：** `2009.pcap` 与 `KR380.pcap` 拷到 `analisis/` 作 fixture。
3. **用真实资源的测试：** 仅当 `LINEAGE_DIR` 指向安装时才跑。
4. **CI：** GitHub Actions 在 Windows、macOS 与 Linux。Debug 带 ASan/UBSan、Release 各编译一次，跑测试，每个 fuzzer 跑 60 s，并把基准与基线对比。

---

## 7. 可玩交付项

每项是对本地服务器测的可执行程序。"构建什么"列说明哪些基础设施在该项诞生或生长。

### 交付项 1：登录界面

- **玩家能：**
  - 打开客户端看到原版登录界面（背景、动画按钮、音乐）；
  - 输入账号密码并连接；
  - 看到服务器错误（密码错、账号使用中）与公告。
- **构建：**
  - `core`；
  - `platform`，含首次启动选游戏目录；
  - `assets`（`pak`、`text` 与 UI 图 `.img`/`.png`）；
  - 最小 `render`：UI 图集与绘制列表；
  - `ui`（输入框与按钮）、最小 `audio`（音乐）；
  - 进入游戏前的完整 `proto`：分帧、加密、key、版本、登录与公告；
  - `net_thread`、CI、CMake 与依赖 vendor 化。
- **完成标准：**
  - 对本地服务器完成登录，错误消息与原版一致；
  - 没有一帧分配，每帧绘制调用少于 50；
  - 三个系统都能跑。

### 交付项 2：选角与创建角色

- **玩家能：**
  - 看到自己的角色，带动画精灵、等级与职业；
  - 创建一个（职业、性别、按原版规则分配属性）并删除；
  - 点"进入"。
- **构建：**
  - `assets`（`sprites`、`sprite_table`、位图字体）；
  - 精灵图集；
  - `animation` 系统；
  - 角色数量、列表、创建、删除与进入游戏的包。
- **完成标准：** 在本地服务器创建、删除与选角，动画与原版一致。

### 交付项 3：进入游戏，移动

- **玩家能：**
  - 出现在世界，用点击或键盘走，带碰撞；
  - 看到 NPC、怪与其他玩家出现、移动与消失；
  - 看到昼夜循环与光照。
- **构建：**
  - `assets`（`tiles`、`maps`、`bake`、`streaming`）；
  - `render` 的地面与世界遍；
  - `world`（`Objects`、`MapState` 与系统 1–6）；
  - 自身移动预测；
  - 地图、放置、移动与移除对象、改方向、光照与时间的包；
  - `bench`。
- **完成标准：**
  - 在 Talking Island 走不跳；
  - 500 个合成对象下满足第 5 节全部预算；
  - 深度顺序与原版客户端截图一致。

### 交付项 4：聊天与状态

- **玩家能：**
  - 用普通、喊话、全局、交易、血盟、队伍与私聊频道聊天，前缀同原版；
  - 读系统消息；
  - 看 HP、MP 与 EXP 条并打开状态窗口。
- **构建：** `Chat`、`Player`、聊天与状态窗口，以及聊天、消息、HP/MP/EXP 与状态（op 59 及相关）的包。
- **完成标准：** 两个客户端互相对话，状态实时更新。

### 交付项 5：战斗

- **玩家能：**
  - 攻击怪物，看到攻击动画、伤害与目标血条；
  - 死亡并重开；
  - 看到别人打。
- **构建：** `Effects`、`lifetimes` 与动作系统、战斗音效，以及攻击、动作、目标 HP、死亡与重开的包。
- **完成标准：** 能杀掉 Talking Island 的一只怪，并在死后复活。

### 交付项 6：背包与物品

- **玩家能：**
  - 打开背包、装备武器防具（精灵变化）与喝药水；
  - 捡起与丢下地上物品，看到重量。
- **构建：** `Inventory` 与 `GroundItems`、带拖放的背包窗口，以及物品包：列表、添加、移除、状态、祝福、地上与使用。
- **完成标准：** 捡起怪的战利品、装备并使用一瓶药水。

### 交付项 7：NPC 与交易

- **玩家能：** 与 NPC 对话、在商店买卖、用仓库、用 NPC 传送。
- **构建：** NPC 对话（服务器 HTML 的子集）、商店与仓库窗口，以及 NPC 动作、HTML、买、卖与仓库的包。
- **完成标准：** 卖掉战利品、买装备并存进仓库。

### 交付项 8：魔法与技能

- **玩家能：** 打开法术书、放带视觉效果的魔法、看到带时长的增益图标、用 haste 或 brave 走得更快。
- **构建：** `Buffs`、技能窗口、加性效果，以及学习、使用与技能效果、增益与速度的包。
- **完成标准：** 法师放 Energy Bolt、骑士用加速药水，图标与时长正确。

### 交付项 9：社交

- **玩家能：** 组队、加入血盟、与另一玩家交换物品、看到称号、徽章与阵营。
- **构建：** 队伍、血盟与交易窗口，及相应包。
- **完成标准：** 两个客户端组队并交换一件物品。

### 交付项 10：完整世界

- **玩家能：**
  - 通过传送点与传送走遍所有地图；
  - 看到天气、听到按区域的音乐与环境音；
  - 配置选项与 F1–F12 快捷键；
  - 调整窗口大小。
- **构建：** 天气遍、完整 `audio` 与带持久化的选项窗口。
- **完成标准：** 走遍主要地图不出错，热闹区域也守住预算。

### 交付项 11：分发与其他版本

- **玩家能：** 无需技术知识安装客户端（`.exe` 安装器、`.app` 与 AppImage），并选服务器的协议版本。
- **构建：** 打包、完整的 `s3ep1` 表，若可行还有 2014 客户端的表。
- **完成标准：** 在每个系统的干净机器上安装，并连上另一版本的服务器（需其运营者授权）。

#### 打包

分发两个程序：`lineage`（游戏）与 `settings`（`settings.ini` 编辑器），加 `datos/`（精灵表、形状、字体、图标）。游戏资源**不**包含：玩家在 `settings` 里选自己的安装目录。

- **图标：** `tools/generar_iconos.py` 画 `datos/iconos/lineage.png`（红色斜体 L，透明底）与 `settings.png`（同一个 L，右下齿轮）。`--icns 目录` 打 `.app` 的 `.icns`（macOS：`sips` + `iconutil`）；Windows 的 `.ico` 与 Linux 的 PNG 都由同一张 1024 PNG 生成。两个程序启动时已设自己的窗口图标。
- **macOS（已完成，公证除外）：** `herramientas/empaquetar_macos.sh` 打 `Lineage.app` 与 `Lineage Settings.app`（通用二进制，ad hoc 签名）进 `.dmg`。`.github/workflows/release.yml` 每个 `v*` tag 跑一次，在 GitHub 发 release。待办：用 Developer ID 签名并公证（仓库 secret：证书与 Apple 账号），免得 macOS 打开时告警。
- **Windows：** `.exe` 安装器。**Linux：** AppImage。
- **Homebrew（macOS 与 Linux），自有 tap 里两种形式**（`brew tap javiercorrea/lineage`）：
  - **二进制：** `brew install --cask lineage` 下 GitHub release 的 `.dmg` 并拷两个 `.app`。对玩家最简单。
  - **从源码：** 一个用 CMake 编译的 `lineage` formula（`depends_on "cmake" => :build`、`"ninja" => :build`）。`brew install lineage` 有预编译 *bottle* 就用它；`brew install --build-from-source lineage` 编译 release，`brew install --HEAD lineage` 编译 `main`。安装 `bin/lineage`、`bin/settings` 与 `share/lineage/datos/`。
  - **formula 的待办：**
    - Homebrew 编译时无网。今天由 `cmake/dependencias.cmake` 下的依赖（SDL3、stb_image、dr_mp3、doctest）要作为 formula 的 `resource`，或用 `depends_on "sdl3"` 配一个 CMake 选项改用系统 SDL3。
    - 程序在可执行旁边找 `datos/`。brew 安装里它在 `../share/lineage/datos`：得把该路径加进查找。
    - 仓库是私有的：tap 与取源码需要 token（`HOMEBREW_GITHUB_API_TOKEN`），或把 release 放到公开仓库。

**可选，在 1 之前：** 一个交付项 0，带 `explorer`（精灵、tile 与地图查看器）。不可玩，但在有网络前就验证解码器与外观。

---

## 8. 风险

| 风险 | 缓解 |
|---|---|
| C++ 解析二进制时的内存错误 | 限界 `span`、CI 里 ASan/UBSan 与每个解析器的 fuzzing |
| 私有服务器用 2014 协议，只知一部分 | 对 JP 3.63c 开发；新版本只是多一张表（交付项 11） |
| 各版本间的格式变体（`.spr`、`.til`、`.s32`） | 在 `explorer` 里验证；按文件头检测变体 |
| 等距深度顺序与原版不符 | 移植 l1j-client 的逻辑并与原版客户端截图对比 |
| 位图字体没有韩文 | 用 `stb_truetype` 在同一字形图集里作后备 |
| 三个后端的着色器 | 一次写成 HLSL，离线用 `SDL_shadercross` 编；二进制入仓库 |
| 许可 | 若移植 l1j-client 代码，客户端是 GPLv3 |

---

## 9. 最初几步（交付项 1 的开始）

1. 带 CMake 与预设（`debug-asan`、`release`）的仓库、vendor 化的 SDL3 与三系统的 CI。
2. `core`：`SoaTable`、`Arena`、`StringArena` 与 `SpscQueue` 及测试。
3. `assets::pak`：内存映射加 DES，对真实 `Text.pak` 的测试。
4. `proto::cipher` 与 `framing`，以抓包为 fixture，以及 reader 的 fuzzer。
5. SDL3 + SDL_GPU 窗口显示登录背景（`814.png`），缩放不失清晰。
