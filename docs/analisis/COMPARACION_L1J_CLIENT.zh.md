# 与 uglyoldbob/l1j-client 的对比

分析的仓库：https://github.com/uglyoldbob/l1j-client，提交 `83052f6`。相关部分：

- `src/packet.cpp`：分帧、加密与包处理函数。
- `src/globals.h`：内部 opcode 的 enum。
- `src/cot_opcodes.txt`：给另一个服务器的 opcode 译表。
- `analyzer/`：Java 写的流量分析器，自带 `Opcodes.java` 与 `LineageBlowfish.java`。

对应的二进制：`S3EP1U.bin`，解包后的 2009 客户端。原始结果在 `resultados/formatos_opcodes_juego.txt` 与 `resultados/opcodes_cliente_servidor.txt`。

## 1. 完全一致的部分（协议机制）

| 方面 | l1j-client | 2009 客户端（二进制） |
|---|---|---|
| 包头 | `uint16` 小端，含 2 字节包头的总长度（`get_packet`、`send_packet`） | 相同（`0x49384f`） |
| 第一个包 | 来自服务器，opcode `SERVER_KEY` + `d` 种子，明文 | 相同（`0x7D` + `d`） |
| 密钥派生 | `rotr(seed ^ 0x9C30D539, 13)` 与 `k1 = k0 ^ 0x930FD7E2 ^ 0x7C72E993` | 相同（rotl 19 等于 rotr 13）。仿真已确认 |
| 加密与解密 | `encrypt` / `decrypt` | 逐字节与 `0x4a7980` / `0x4a7900` 相同 |
| 换密钥 | `key[0..3] ^= 4 个明文字节`，`key[4..7] += 0x287EFFC3` | 相同 |
| 字段读取 | `packet_data`：字节、`uint16`/`uint32` 小端、`\0` 结尾字符串 | 相同，另有 `S`（UTF-16） |
| 代码页表（`server_version_packet`） | `countryCode` 3→0x3B6、4→0x3A4、0→…、5→0x3A8 | 处理函数 `0x483a00` 里同样的常量 |

**"Blowfish" 解释清楚了。** `analyzer/.../LineageBlowfish.getSeeds()` 调 `blowfish_init(keys)` 然后套用简单公式，所以 Blowfish 的结果从不使用。二进制里也一样。它是 NCSoft 原代码的遗迹或混淆。重实现时可以省略。

**结论：** 机制（分帧、加密、类型）在三个来源里都一样。**只有 opcode 编号会变**，而 l1j-client 已经考虑了这点：它按服务器加载一个 `opcodes.txt` 来翻译数字（`convert_client_packets` / `convert_server_packets`）。

## 2. 三套不同的 opcode 编号

| 集合 | 来源 | KEY opcode |
|---|---|---|
| **A**：l1j-client 内部 | `src/globals.h` | 65 |
| **B**："COT" | `src/cot_opcodes.txt` 与 `analyzer/Opcodes.java`。两个来源互相一致 | 50 |
| **C**：2009 客户端 | `S3EP1U.bin` | 125 |

`lin.bin`（2014）会有第四套编号 D。

### 服务器 → 客户端

C 列的格式是二进制真正读取的格式。确定度表示按格式或行为吻合，把这个 opcode 归到 C 有多可靠。

| 消息（l1j-client 名） | A | B | **C（2009）** | C 中的真实格式 | 确定度 |
|---|---|---|---|---|---|
| `SERVER_KEY`（启动与种子） | 65 | 50 | **125** | `d` | 已验证（代码） |
| `SERVER_VERSIONS` | 10 | 119 | **89** | `c` [`cdddddcc`] `c` | 高（格式与代码页完全相同） |
| `SERVER_NEWS` | 90 | 118 | **66** | `s` | 已验证（存进 `Capture\News%04d.txt`） |
| `SERVER_NUM_CHARS` | 113 | 70 | **80** | `cc`（旧 build 为 `c`） | 高 |
| `SERVER_LOGIN_CHAR`（角色列表） | 99 | 30 | **56** | `sscchhhccccccccc` | 高 |
| `SERVER_MESSAGE`（按 ID 的消息） | 87 | 127 | **74**（游戏前）/ **65**（游戏内） | `h` `c` `s`… | 高 |
| `SERVER_ENTERGAME` / 登录结果 | 63 | 19 | **41** | `c`；22 = 账号占用，与 L1J 相同 | 高 |
| `SERVER_MOVE_OBJECT` | 61 | 87 | **126** | `dhhc` | 高（格式唯一） |
| `SERVER_CHAR_STAT` | 69 | 104 | **59** | `dcdcccccchhhhcdcchcccc` | 高（格式唯一） |
| `SERVER_AC_ELEMENTAL_UPDATE` | 41 | 27 | **96** | `ccccc` | 高（格式唯一） |
| `SERVER_GROUNDITEM`（地图上的物件或角色） | 64 | 62 | **1**（15 是变体） | `hhdhccccdhsscdsscccc` | 高 |
| `SERVER_CHAT_SHOUT`（NPC） | 42 | 114 | **50** | `cdshh` | 中 |
| `SERVER_CHAT_NORM` | 8 | 61 | **71** | `cdshh`；类型 2 用坐标 | 中 |
| `SERVER_CHAT_GLOBAL` | 105 | 17 | **3** | `c` `s` | 中 |
| `SERVER_CHAT_WHISPER` | 91 | 49 | **47** | `ss`（"(%s) %s"） | 高 |
| `SERVER_MAP` | 76 | 31 | **73** | `hc`（把地图存进 0x816764） | 高 |
| `SERVER_TITLE` | 77 | 26 | 38 或 39 | `ds` | 模糊 |
| `SERVER_CHANGE_HEADING` | 127 | 5 | （未识别） | `dc` | 模糊 |
| `SERVER_REMOVE_OBJECT` | 9 | 4 | **0** | `d` | 中 |
| `SERVER_HPVALS` / `SERVER_MPVALS` | 101 / 96 | 53 / 23 | **34** / **92** | `hh` | 已验证（与 59 用同一批变量） |
| `SERVER_CHAR_ALIGNMENT` | 27 | 67 | **119** | `dh` | 已验证 |
| `SERVER_TIME` / `SERVER_WEATHER` / `SERVER_LIGHT` | 70 / 83 / 102 | 64 / — / 9 | **58** / **31** / **124** | `d` / `c` / `dc` | 高 |
| `SERVER_DEX_UPDATE` / `SERVER_STR_UPDATE` | 112 / 104 | 12 / 35 | **51** / **106** | `hc` | 高 |
| `SERVER_INV_ITEMS` / `SERVER_ITEM_BLESS_STATUS` | 47 / 107 | — / 20 | **8** / **107** | `[dcchcdcsc]` / `dc` | 高 / 中 |

### 客户端 → 服务器

| 消息（l1j-client 名） | A | B | **C（2009）** | C 中的格式 | 确定度 |
|---|---|---|---|---|---|
| `CLIENT_CREATE_CHAR` | 72 | 72 | **50** | `cscccccccc` | 高（格式唯一，字段逐一吻合） |
| `CLIENT_VERSION` | 71 | 85 | **34** | `chdch`（l1j-client 发 `chdcd`） | 已验证（收到种子后立刻发，`0x45c0b0`） |
| `CLIENT_CLICK` | 43 | 39 | **46** | `c`（l1j-client 发 `cdd`） | 已验证（关新闻时发，`0x46cf60`） |
| `CLIENT_USE_CHAR` | 83 | 18 | **89** | `cs`（角色名） | 高（`0x470a80`） |
| `CLIENT_INITGAME` | 92 | — | **49** | `ccdd` | 中（格式唯一） |
| `CLIENT_LOGIN`（用户名、密码） | 12 | 40 | — | — | 不存在：韩服客户端发启动器给的认证块（`0x45bf50`） |
| `CLIENT_CHAT_WHISPER` | 13 | 59 | **92** | `css` | 中 |
| `CLIENT_CHAT` / `CLIENT_CHAT_GLOBAL` | 104 / 40 | 35 / 71 | **18** / **115** | `ccs` | 已验证（聊天框：`&` 与 `$` 走 115，其余走 18） |
| `CLIENT_ALIVE` | 57 | 4 | 若干 `cdd` | `cdd` | 模糊 |
| `CLIENT_DELETE_CHAR` | 34 | 26 | 54（候选） | `csc` | 低 |

新行的 A、B 值出自 `globals.h` 与 `cot_opcodes.txt`。2009 客户端的完整目录（含 l1j-client 不用的 opcode）在 `opcodes/CATALOGO_2009.md`。剩下的模糊项靠一次流量抓包解决（`PROTOCOLO_RED.md` 第 6 节）。

## 3. 在 l1j-client 中发现的差异与错误

二进制是基准。若模拟器跟着 l1j-client 走，值得复核这几点：

1. **`char_status`：阵营是 16 位。** l1j-client 当 `int8_t` 读。真实客户端读 `... c(food) c(weight) h(alignment) cccc(抗性)`。跟着 l1j-client，四项抗性会整体错位一字节。
2. **`update_hp` 从不读 `max_hp`。** 代码 `data >> cur_hp, max_hp;` 用的是 C++ 的逗号运算符，所以 `max_hp` 未初始化。应是 `data >> cur_hp >> max_hp;`。
3. **`login_char_packet` 少读一个字节。** 真实包在 `hhh` 之后有 9 个 `c` 字段；l1j-client 读 8 个。因为它是最后一个字段所以不会崩，但丢数据。
4. **`num_char_packet`。** 2009 客户端看 build：新的读 `cc`（数量与上限），旧的只读 `c`。l1j-client 总是读 `cc`，并在上限为 0 时告警。
5. **没有补齐 4 的倍数。** 真实客户端在加密前把每个包的包体补到 4 字节的倍数。l1j-client 不补。L1J 服务器能容忍，但严格的服务器或分析器会看出差别。
6. **`CLIENT_VERSION`。** l1j-client 用固定值发 `h(0x33) d(-1) c(32) d(101101)`。2009 客户端的等价包看起来是 `chdch`，那么最后一个字段应是 `h` 而不是 `d`。需用抓包确认。
7. **字符串编码。** 真实客户端也有 UTF-16 串（`S`），例如 opcode 16 与 127。`packet_data` 只处理 8 位串。

## 4. 对模拟器的建议

- 机制保持现状：实现得已经对，且与二进制一致。
- 把 opcode 当数据：每个版本一个 `opcodes.txt`，就像 l1j-client 那样。`opcodes/` 里已经生成：2009 客户端一份，以及公开家族（KR 3.80、TW 3.80c、TW 3.50c/EN、JP 3.63c）。`lin.bin`（2014）见 `opcodes/README.md` 的对应章节。
- 修正上一节第 1、2 点。
