# Lineage 客户端分析

- `PROTOCOLO_RED.md`：网络协议描述（分帧、加密、opcode）。
- `opcodes/CATALOGO_2009.md`：**2009 客户端（`S3EP1U.bin`）全部 opcode 的目录**，含格式、L1J 名、确定度与证据。
- `opcodes/`：给 l1j-client 用的 `opcodes.txt`（2009 客户端与公开家族）、其来源，以及**与 2014 客户端的对应**（`opcodes/README.md`）。
- `FORMATOS_PAK.md`：`.idx`/`.pak` 格式（classic、`_EXT`、`_RMS`、`IDXC`）、`list.spz` 的 AES 与 `.xml`，以及 Remastered 地块；已实现的部分与其余部分的计划。
- `COMPARACION_L1J_CLIENT.md`：与 https://github.com/uglyoldbob/l1j-client（提交 `83052f6`）的对照。含三种编号下的 opcode 表，以及在 l1j-client 中发现的错误。
- 注：`ENTREGABLES.md` 与上游 README 现已放在 `../upstream/`。
- `PLAN_CLIENTE.md`：把 l1j-client 补成跨平台客户端的计划：C++20、基于 SDL3 的数据驱动、模块、性能预算与 11 个可玩交付项。交付项 1–3 已实现在 `../cliente/`（见 `cliente/ENTREGABLES.md`）。

## scripts/

| 脚本 | 作用 | 依赖 |
|---|---|---|
| `lineage_proto.py` | 参考实现：加密、分帧与字段读取 | Python 3 |
| `secciones_pe.py` | PE 节与熵，用于检测加壳二进制 | Python 3 |
| `tablas_opcodes.py` | 从 `S3EP1U.bin` 提取 opcode 分发表 | Python 3 |
| `emu_key.py` | 模拟客户端密钥派生并与简单公式对比 | unicorn |
| `test_cipher.py` | 模拟客户端真实加解密并与 `lineage_proto.py` 对比 | unicorn |
| `formatos_opcodes.py` | 对每个游戏 opcode，提取其处理函数使用的格式串 | capstone |
| `opcodes_cliente.py` | 从 `sendPacket` 调用中提取客户端 → 服务器包（opcode 与格式） | capstone |
| `pistas_manejadores.py` | 对每个服务器 → 客户端处理函数，列出它用的串和它发出的包 | capstone |
| `contexto_envios.py` | 对每个客户端 → 服务器 opcode，列出发送它的函数、其字符串与它比较的聊天前缀 | capstone |
| `formatos_l1j.py` | 从 Java 写的 L1J 服务器提取每个包的格式（未包含；需传路径） | Python 3 |
| `emparejar_formatos.py` | 对比二进制与 L1J 的格式并提议名字 | Python 3 |
| `generar_opcodes.py` | 生成 `opcodes/*.txt` 并校验内部名与 L1J 名的配对 | Python 3 |
| `comparar_tablas.py` | 对比 2009 客户端 opcode 与公开表 | Python 3 |
| `identificar_version.py` | 读 pcap/pcapng 抓包（或首包字节），识别 opcode 家族并解密会话 | Python 3 |
| `test_identificar.py` | 用合成抓包测试 `identificar_version.py` | Python 3 |
| `desensamblar.py` | 反汇编某个地址，或在 `S3EP1U.bin` 中搜索对某函数的调用 | capstone |

安装依赖：`python3 -m venv venv && venv/bin/pip install -r scripts/requirements.txt`

示例，在游戏目录下：

```
python3 analisis/scripts/tablas_opcodes.py S3EP1U.bin
venv/bin/python analisis/scripts/test_cipher.py S3EP1U.bin analisis/scripts
venv/bin/python analisis/scripts/desensamblar.py S3EP1U.bin dis 0x4a7980 200
venv/bin/python analisis/scripts/desensamblar.py S3EP1U.bin calls 0x4a7a30
```

## resultados/

| 文件 | 内容 |
|---|---|
| `secciones_pe.txt` | 各可执行文件的节。显示 `lin.bin` 已加壳 |
| `tablas_opcodes.txt` | 服务器 → 客户端 opcode，游戏内与游戏外（2009 客户端） |
| `derivacion_clave_emulada.txt` | 客户端派生的密钥与简单公式的对比 |
| `verificacion_cifrado.txt` | 与真实例程对比的结果（1500 个包） |
| `formatos_opcodes_juego.txt` | 游戏内 110 个服务器 → 客户端 opcode 各自的格式 |
| `opcodes_cliente_servidor.txt` | 客户端 → 服务器 opcode 与格式（368 次发送调用） |
| `generar_opcodes.txt` | 名字配对校验（38/39）与每个 `opcodes.txt` 的覆盖 |
| `comparacion_tablas_publicas.txt` | 2009 客户端已识别的 35 个 opcode 对 10 张公开表（0 匹配） |
| `pistas_manejadores.txt` | 每个服务器 → 客户端处理函数的字符串与发送 |
| `contexto_envios.txt` | 每次客户端 → 服务器发送的函数、字符串与聊天前缀 |
| `formatos_l1j_wk.txt`、`formatos_l1j_jp363.txt` | l1j-wk（提交 `63f37b7`）与 L1J-JP 3.63c（提交 `403e35a`）的包格式 |
| `emparejamiento_formatos.txt` | 按格式为每个 2009 opcode 给出的 L1J 候选 |
| `test_identificar.txt` | 识别工具测试的结果 |
| `desensamblado_rutinas_clave.txt` | 加密、解密、发送、接收与密钥初始化的反汇编 |
