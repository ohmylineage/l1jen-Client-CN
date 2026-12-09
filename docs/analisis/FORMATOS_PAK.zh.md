# `.idx`/`.pak` 与加密文件的格式

**状态：** 经典格式、Text 的 DES 与 `list.spz` 的 AES 已实现（`src/recursos/pak.cpp`、`des.cpp`、`aes.cpp`）。`_EXT`、`_RMS` 与 Remastered 地块在这里写清，等有带这些索引的客户端可测时再实现。

**来源：** [srwh1234/L1MapViewer](https://github.com/srwh1234/L1MapViewer)（`Reader/L1IdxReader.cs`、`Reader/L1PakReader.cs`、`Algorithm.cs`、`Helper/L1MapHelper.cs`），其更新的 fork [tony1223/L1MapViewer](https://github.com/tony1223/L1MapViewer)（`364fcff`，2026-07-16：`plans/til-block-spec.md`、`CLI/S32Parser.cs`、`Reader/L1IdxReader.cs`）与 [tony1223/PakViewer](https://github.com/tony1223/PakViewer)（`fbad692`：`PakReader.cs`、`src/Lin.Helper.Core/Pak/IdxHandler.cs`）。**两个 L1MapViewer 都没有许可证：** 我们只取格式与常量（即数据），不取代码；实现是我们自己的（AES 按 FIPS-197）。它们都没提 `IDXC`。

所有整数都是小端。

## 1. 怎么识别索引

| 开头字节 | 格式 | 条目 | 状态 |
|---|---|---|---|
| `u32` 数量（无标记） | 经典 | 28 字节 | 已实现 |
| `_EXTB$` | 分块扩展 | 长度可变 | 未实现 |
| `_EXT`（后面没有 `B$`） | 扩展 | 128 字节 | 未实现（§3） |
| `_RMS` | Remastered | 276 字节 | 未实现（§3） |
| `IDXC 02 01` | Lineage Justice 自有（分块加密） | ? | **不做**：见 §6 |

## 2. 经典（已实现）

- `.idx`：`u32 n`，随后 `n` 个 28 字节条目：`u32 offset`、`char nombre[20]`（以 0 结尾）、`u32 tamaño`。
- **Text.idx：** 条目的 `n × 28` 字节用 DES-ECB 加密，密钥 `~!@#%^$<`（`CLAVE_DES_LINEAGE`），只有完整的 8 字节块；余下不变。Text.pak 里的文件也走 DES（`Recursos::texto`）。
- **精灵：** `SpriteNN.pak`，`NN = (小写名字的字节和) & 15`，之后是 `Sprite.pak`。

### 2.1 Text/Data 里带 AES 的文件（已为 list.spz 实现）

有些文件从 pak 取出后（在 Text 里还要先去 DES）还有第二层：

| 文件 | 开头明文字节 | 怎么识别 |
|---|---|---|
| `list.spz` | 5（2009 安装里是 `S1354`） | 以 `S` 开头 |
| `.xml`、`.json`、`.ui` | 4 | 以 `X` 开头；解密后把开头的 `X` 换成 `<` |

其余部分用 **AES-128-CBC 无填充**：
- 密钥 `DC 84 01 21 2A 40 20 0A DD 25 B9 A7 0D B9 C9 4E`。
- 初始向量 `3E 09 78 AA C4 D5 30 63 30 0C 5F 9A 80 7F 22 46`。
- 只有完整的 16 字节块。末尾 `n % 16` 个字节不过 AES：每个与**最后一个仍加密的完整块**同位置字节做 XOR。

实现：`descifrar_aes_lineage`（`src/recursos/aes.cpp`），用 FIPS-197 C.1 与 NIST SP 800-38A F.2.2 测过（`tests/test_aes.cpp`）。客户端在没有明文列表时解密 Text.pak 的 `list.spz`（`cargar_lista_sprites`，`src/app/app.cpp`）。2009 安装那份给出 13540 个条目，id 0–13543；其中包含以前手工抄的 75/80 变形的真实行。

`.xml` 现在用不上（那是 Remastered 的 UI）。要读只需从第 4 字节起调 `descifrar_aes_lineage`，再把开头的 `X` 换成 `<`。

## 3. `_EXT` 与 `_RMS`（待实现）

两个来源的条目一致。PakViewer 的（`IdxHandler.cs`，`FromExtEntry`）最完整：

```
头（8 字节）：       char 标记[4]（"_EXT" 或 "_RMS"），i32 数量
条目：               u32 .pak 内偏移
                     i32 未压缩大小
                     i32 存储大小（压缩后；未压缩为 0）
                     i32 压缩：0 无、1 zlib、2 brotli
                     char 名字[112]（_EXT，条目 128）或 名字[260]（_RMS，条目 276），
                     以 0 结尾；_RMS 里可带子目录（"data/xxx.html"）
```

- **读一个文件：** 从偏移读 `存储大小` 字节（未压缩则读 `未压缩大小`）再解压。zlib 带自己的头（`78 9C`/`78 DA`）；brotli 是裸流。
- **`_EXT` 里的 Text：** 某些版本（按 PakViewer 是 V880）条目和文件还走 §2 的 DES。PakViewer 先不解密试，若名字无意义再用 DES；条目从第 8 字节（头之后）开始解密，不是第 4。
- **`_EXTB$`：** 有两种描述，需用真实文件确认哪个成立。
  - 定长条目（PakViewer 的 `PakReader.cs:470` 与 L1MapViewer fork 的 `LoadExtB`，后者用于 `Tile.idx`）：16 字节头，128 字节条目：`u32 ?`（排序键）、`i32 压缩`、`char 名字[112]`、`u32 offset`、`i32 未压缩大小`。不存压缩大小：按顺序取到下一个 offset 的距离。
  - 变长条目（PakViewer 的 `ExtBHandler`）：6 字节标记后，`i32 数量`，条目为 `u32 offset`、`i32 大小`、`i32 压缩大小`、以 0 结尾的名字。数据是 brotli，失败则 zlib 去掉 2 字节头。

### 计划

1. `Pak::abrir`：看前 4 字节选读取器。经典保持现状。
2. 每个条目存存储大小与压缩方式（现在 `Entrada` 只有 offset、名字、大小）。
3. `Pak::buscar` 返回映射文件的视图。有压缩时得解压到缓冲：改成 `bool leer(nombre, std::vector<u8>& salida)` 给压缩 pak，或缓存结果，注意那些今天保留视图的调用者（精灵与地块）。
4. 依赖：zlib 与 brotli 不在 `cmake/dependencias.cmake`。两者都能用 FetchContent 拉（brotli 只需解码器 `c/dec` 与 `c/common`，约 10 个 C 文件）。
5. 带子目录的名字（`data/…`）：`Recursos::texto` 按裸名查找；也要带前缀查，或归一化去掉目录。
6. Text 与 Data：新客户端里表、HTML 与 `list.spz` 都在 `Data` 里带 `data/` 前缀。没有 `Text.idx` 时把 `Data` 当文本打开，并在 `carpeta_juego_valida`（`src/plataforma/rutas.cpp`）里接受该目录 —— 它现在硬要求 `Text.idx`。
7. 测试：每种格式一个合成索引，两个条目（一个不压缩、一个 zlib 或 brotli），不含游戏数据。

## 4. 地图与 Remastered 地块（待实现）

按 `Helper/L1MapHelper.cs`：

- **识别：** L1MapViewer 用安装里的 `bin32/` 目录。更好的是按地块尺寸识别（见下），不依赖安装。
- **`.s32`：** 与经典同格式（第 1 层：64×128 格，每格 `u8 索引, u16 til, u8 ?`；第 2 层：`u16 n` × 6 字节；第 3 层：64×64 × 4 字节属性；第 4 层：对象）。Remastered 里忽略 `.seg`，只用 `.s32`。
- **地块加倍：** 每个半菱形 48×24 而非 24×12，所以一个地图块占 64·48·2 × 64·24·2 px（6144 × 3072），而非 3072 × 1536。`drawTilBlockR` 里每格的起点是 `x0 = −48·(x/2)`、`y0 = 63·24 − 24·(x/2)`。
- **每个块的大小由类型决定**（fork 的 `plans/til-block-spec.md`）。一个 `.til` 是 `i32 n`（几乎总是 256）、`n + 1` 个相对数据起点的 offset（最后一个标出结尾；多个块可共享数据）与各块，每块一个类型字节：

  | 类型 | 形态 | 尺寸 |
  |---|---|---|
  | 0、1、8、9 | 简单菱形（RGB555 逐行，2、4…24…4、2 px；1/9 带透明） | 24×24 |
  | 16、17 | 简单菱形 | **48×48，Remastered** |
  | 2、3、6、7、22、23、34、35 | 压缩：`u8 x, u8 y, u8 宽, u8 高` + RLE 行 | 24×24 |
  | 18、19 | 压缩 | **48×48，Remastered** |

  其他类型都是坏块。还有"混合"地块，坐标按 48、像素按 24（压缩块 `x`/`y` > 24 但宽高 ≤ 24）。要判断整个 `.til`，fork 看最大的块：≥ 1800 字节是 Remastered，10–1000 是经典，否则逐个查块。
- 不规则地块我们已按类型位 2 处理（`src/recursos/tiles.cpp`）；新东西是位 4（16），标出 48 的那些。

### 计划

1. `tiles.cpp`：按类型位 4（16 = 48×48）决定尺寸，而不是假定 24×24，并把缩放存进地块表。未知类型块丢弃。
2. 渲染：Remastered 块减半绘制（到 24×12 的逻辑网格，和现在一样），或在缩放 ≥ 2 的视野里当双分辨率纹理用。
3. 用每种类型的 Remastered `.til` 与一个 `.s32` 对照 L1MapViewer 截图测试。

## 5. `.s32` 第 8 层：地图的定点光与特效（已实现）

在传送点之后，`.s32` 还有第 8 层（格式按 fork 的 `CLI/S32Parser.cs`，并用 2009 exe 的加载器 `0x460580` 确认）：

```
u16 n          高位为 1：每个条目还带 4 个额外字节（只有 Justice 的新客户端）
n × { u16 gfx, u16 x, u16 y [, i32 ?] }      x、y：游戏内绝对格
```

2009 安装里 8375 个 `.s32` 中有 8158 个带这层，**2801 个有条目**，且文件正好在那里结束（所有文件剩余 0 字节）。Justice 新客户端里 1408 个用扩展形式。

原版在加载段时为每个条目建一个对象（`0x45f840` -> `FUN_004cc980`），光只看 gfx。3442–3446 这些 "dot range" 是无图的半径 5–13 的光；火盆、火、火星与岩浆带自己的光；水藻与蒸汽只绘制。实现：`SegmentoMapa::efectos`（`src/recursos/mapa.cpp`）、`luz_efecto_mapa`（`src/mundo/luz.cpp`，带 exe 的完整表）与 `dibujar_efectos_mapa`（`src/app/pantalla_juego.cpp`）。

还不知扩展条目里的 `i32` 存什么（跳过）。

## 6. 区域名（可选）

`zone3desc-c.tbl`（Text）与 `zone3-c.xml`（Tile 或 Data；老客户端是 `zone3.tbl`/`zone2-c.tbl`）给出每个地图区域的名字（`<zoneinfo><zone><zone3desc>…</zone3desc><map>…</map>`）。可用于在小地图上显示区域名。

## 7. Lineage Justice（`IDXC`）：不做

Justice 新客户端用 `IDXC 02 01` 索引，主体按 16 字节块加密，其启动器明确禁止分析。上面的来源里都没有它。要读它需要运营方公布格式或授权。它散装的地图（`map/`）是经典格式，可以用 `juego_extra=` 加载。
