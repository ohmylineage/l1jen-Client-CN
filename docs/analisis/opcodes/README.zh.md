# 给 l1j-client 用的 `opcodes.txt`

这些是 uglyoldbob/l1j-client 所加载格式的 opcode 译表（`sdl_user.cpp`，各服务器专属数据目录里的 `opcodes.txt`，`FILE_REGULAR3`）。在提交 `83052f6` 里没找到客户端解析这条路径的地方：只出现了 enum 和调用。

格式：512 行，每行一个数字，无注释。`sscanf("%d")` 不接受别的东西。

- 第 1–256 行：`convert_client_packets[内部 opcode] = 线上 opcode`。
- 第 257–512 行：`convert_server_packets[线上 opcode] = 内部 opcode`。
- `255` 表示不翻译。

要用某一份，就复制成 `opcodes.txt`。这些文件由 `scripts/generar_opcodes.py` 生成。

| 文件 | 给哪个客户端或服务器 | 来源 | 覆盖（客户端 / 服务器） |
|---|---|---|---|
| `opcodes_2009_S3EP1.txt` | 2009 韩服客户端（`S3EP1.bin`） | 自行分析 `S3EP1U.bin`（见 `CATALOGO_2009.md`） | 8 / 28 |
| `opcodes_KR_3.80.txt` | KR 3.80 模拟器（hillpath/L1J-KR_3.80，`data/Opcode.xml`） | 公开表 | 11 / 33 |
| `opcodes_TW_3.80c.txt` | TW 3.80c 模拟器（客户端 `TW1308xxxx`） | 公开表 | 10 / 33（3.80c 没有 `COMMONCLICK`） |
| `opcodes_TW_3.50c_EN.txt` | TW 3.50c 与 l1j-en（两张表完全相同） | 公开表 | 11 / 33 |
| `opcodes_JP_3.63c.txt` | JP 3.63c 模拟器 | 公开表 | 11 / 33 |

## `opcodes_2009_S3EP1.txt` 的内容

2009 客户端 opcode 的完整目录在 **`CATALOGO_2009.md`**。它收录了所有有处理函数的服务器 → 客户端 opcode（游戏前 18 个、游戏内 110 个）与 120 个客户端 → 服务器 opcode，含格式、确定度和证据。本文件只翻译那些在 l1j-client 里有对应、且确定度为中或更高的：

| l1j-client 内部名 | 2009 线上值 | 确定度 |
|---|---|---|
| `CLIENT_VERSION` / `CLICK` / `USE_CHAR` / `CREATE_CHAR` | 34 / 46 / 89 / 50 | 已验证 / 已验证 / 高 / 高 |
| `CLIENT_INITGAME` | 49 | 中 |
| `CLIENT_CHAT` / `CHAT_GLOBAL` / `CHAT_WHISPER` | 18 / 115 / 92 | 已验证 / 已验证 / 中 |
| `SERVER_KEY` / `VERSIONS` / `NEWS` | 125 / 89 / 66 | 已验证 / 高 / 已验证 |
| `SERVER_NUM_CHARS` / `LOGIN_CHAR` / `ENTERGAME` | 80 / 56 / 41 | 高 |
| `SERVER_MESSAGE` | 74（游戏前）与 65（游戏内） | 高 |
| `SERVER_CHAR_STAT` / `AC_ELEMENTAL_UPDATE` / `HPVALS` / `MPVALS` / `CHAR_ALIGNMENT` | 59 / 96 / 34 / 92 / 119 | 已验证 |
| `SERVER_TIME` / `DEX_UPDATE` / `STR_UPDATE` / `MAP` / `WEATHER` / `LIGHT` | 58 / 51 / 106 / 73 / 31 / 124 | 高 |
| `SERVER_MOVE_OBJECT` / `GROUNDITEM` / `INV_ITEMS` / `CHAT_WHISPER` | 126 / 1 / 8 / 47 | 高 |
| `SERVER_CHAT_NORM` / `CHAT_SHOUT` / `CHAT_GLOBAL` / `ITEM_BLESS_STATUS` / `REMOVE_OBJECT` | 71 / 50 / 3 / 107 / 0 | 中 |

**2009 里没有对应，以及原因：**
- **`CLIENT_LOGIN`。** 韩服客户端没有带用户名密码的登录包。它明码发送一个认证块，由启动器或 ISP 门户（`0x45bf50`，支持 `kornet`、`dreamx`、`hitel`）准备。同一段代码还引用端口 2000（`0x7d0`）。用这个客户端时，登录取决于启动器。
- **`CLIENT_ALIVE` 与 `CLIENT_DELETE_CHAR`。** 没有可辨认的周期性 keepalive 发送。删角色有一个候选（54，`csc`），确定度低。
- **`SERVER_CHANGE_HEADING`、`SERVER_CHANGE_SPMR`、`SERVER_DISCONNECT`、`SERVER_CHAR_DELETE`、`SERVER_CREATE_STAT`。** 在二进制里没找到。`SERVER_TITLE` 有两个候选（38 与 39）。

## 公开表里的名字是怎么对上的

`generar_opcodes.py` 把 l1j-client 的每个内部名翻译成一个 L1J 名，例如 `SERVER_KEY` → `S_OPCODE_INITPACKET`。配对用 l1j-client 自己的两个来源校验，它们都指向同一版本：`cot_opcodes.txt`（内部 ↔ 线上）与 `analyzer/Opcodes.java`（L1J 名）。可比的 **39 个名字里有 38 个一致**（结果在 `resultados/generar_opcodes.txt`）。例外是 `SERVER_ITEM_BLESS_STATUS`：`cot_opcodes.txt` 说 20（`PACKETBOX`），但格式 `d`+`c` 与 `S_ItemColor` 相符，于是取了后者。

## 重要局限

这些文件只翻译**数字**。跨版本时有些包的内容也变：
- 3.80 的启动包在种子之后多 11 字节。l1j-client 只读种子，所以不受影响。
- 3.80 的版本包更长。
- `CLIENT_VERSION` 格式变了：2009 是 `chdch`，l1j-client 是 `chdcd`。

要真的用别的版本玩，还得一并调处理函数。

---

# 与 2014 客户端（`lin.bin`）的对应

## 能确定什么

1. **基础协议相同。** 分帧、加密与种子在 2009 客户端、l1j-client 与所有核对过的公开模拟器（TW 3.50c/3.80c、KR 3.80、JP 3.63c、EN）里一致，同一个 `LineageEncryption` 类与常量 `0x930FD7E2`、`0x287EFFC3`。`lin.bin` 几乎肯定也用它。
2. **`lin.bin` 的 opcode 表无法静态提取。** 该二进制有保护（节名随机、熵约 7.8–8）。`Login.dll`（私服启动器）用 `WriteProcessMemory` 给客户端内存打补丁（公开启动器如 r0ptik/L1J-3.8-launcher 也这么干："等游戏解密完再打补丁"），但它自己的有用内容也是加壳的。
3. **没有任何公开表与 2009 客户端相符。** 把 2009 客户端已识别、且有 L1J 名的 35 个 opcode 与 9 张模拟器表以及 l1j-client 分析器的表对比，全部不一致（`resultados/comparacion_tablas_publicas.txt`，由 `scripts/comparar_tablas.py` 生成）。所以官方韩服客户端用的是自己的编号，模拟器按版本各自重做。
4. **年代的线索：**
   - 2009 客户端只有一张 128 项（0–127）的分发表。
   - 3.63/3.80 的表用到 255。
   - 启动器 `Lineage.exe` 里出现 `lito.bin` 作为 `lin.bin` 的替代。
   - 游戏目录里还有 `TW13032701.bin`（2013-03-27 的台服客户端），属 TW 3.80c 时期（其用的是 `TW13081901`）。另外启动器 `Login.exe`（Loginer363）是 2013 年 4 月的。

   有可能 "Justice" 服务器实际跑的是 3.80 家族的客户端。需要确认。

## 各家族的指纹：服务器的第一个包

启动包是明文的，所以看前几个字节就够：

| 启动 opcode | 包体 | 家族 | 服务器版本 opcode（可确认） |
|---|---|---|---|
| 125（`7D`） | 5 字节 | 2009 韩服客户端（`S3EP1`） | 89 |
| 150（`96`） | 16 字节 | **KR 3.80** 或 **TW 3.80c** | 77（KR）/ 139（TW） |
| 161（`A1`） | — | JP 3.63c | 151 |
| 27（`1B`） | — | TW 3.50c / EN | 17 |
| 65（`41`） | 5 字节 | l1j-client 内部 | 10 |
| 50（`32`） | — | COT（l1j-client） | 119 |
| 其他 | — | **新家族**：很可能是 `lin.bin` 2014 的 | — |

## 流程（只要一次抓包）

1. 在 Windows 或虚拟机上，用 Wireshark 抓一次真实客户端连服务器的会话：连接、进游戏、移动、说话。存成 `.pcap` 或 `.pcapng`。
2. 跑 `python3 analisis/scripts/identificar_version.py captura.pcapng --puerto <端口>`。这个工具：
   - 重组 TCP 流；
   - 从第一个包取种子；
   - 用 `lineage_proto.py` 解密两个方向；
   - 识别家族并用版本包确认；
   - 若家族已知，逐个列出解密后的包及其名字。
3. **已知家族**，就用它的 `opcodes_*.txt`。
4. **新家族**，用解密后的列表给 opcode 派名：启动顺序是固定的（启动 → 版本 → 新闻 → 角色数 → 角色列表），游戏内每个动作都产生可辨认的包。之后把表加进 `generar_opcodes.py`。

`scripts/test_identificar.py` 用 2009 与 KR 3.80 的合成抓包（含重传与跨段拆分的包）验证该工具（`resultados/test_identificar.txt`）。

**不需要 Windows 客户端的捷径：** 只要开一条到服务器的 TCP 连接读第一个包就行，因为服务器先说话且明文。这样不玩游戏也能识别家族。不过这需要连私服，所以留给你决定。IP 在 `Login.ini` 里是加密的（`ServerData`）。
