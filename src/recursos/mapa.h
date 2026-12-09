// 地图段 `map/<id>/<XXXXYYYY>.s32`：从 (X-0x7E00)*64、(Y-0x7E00)*64 起的 64×64 格。格式（l1j-client 的 `handle_s32`）： 64×64 × {u3
// 2 左地板, u32 右地板}（值：地块编组 << 8 | tile） u16 n，n × {u8 x 以半格, u8 y, u32 tile}（第二层地板：见下） 64×64 × {u16 左属性, u16 右属性} u32
//  对象数，对象数 × {u16 索引, u16 块数, 块数 × {u8 x, u8 y, u8 层, u32 tile}}（x=0xCD、y=0xCD 的一对是 7 字节填充，不算） u32 n，n × 5 字节（l1j-c
// lient 的 "HideSwitches"；没用） u32 n，n × u32（本段的地块编组；没用） u16 n，n 个传送点 × {u8 长, 名字, u8 x 以半格, u8 y, u16 目标地图, i16, i16
// }（两个 i16 不知是什么；l1j-client 用另一个格式读传送点，读错了） u16 n（高位：10 字节的条目），n × {u16 gfx, u16 x, u16 y [, i32]}（固定效果：见 `EfectoMa
// pa`） 文件里格的顺序是逐行：y 外、x 内。已对着服务器的地图核过，见 `tests/test_recursos.cpp`。
#pragma once
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include "core/tipos.h"

namespace lin {

constexpr int CELDAS_SEGMENTO = 64;

// 第二层地板（地板之后每行 6 字节的 n 表）：透明地块（89.til 的草边 134、156、178、182、187、190…）放在半格地板之上。只有地板层时，森林里会留规则的半格棕色土网格（地图 4，32639,32985
//  附近），因为就是这些地块盖住它们。`decodificar_s32` 把它们作为一个 0 层块的伪对象加上（最低层，贴地），这样画在地板之上、影子之下。

struct TileObjetoMapa {
    u8 x, y;  // x 以半格计，y 以格计（相对段）
    u8 capa;
    i8 base;  // 块的脚所在行减去它自己的行（y - x/2）；>= 0
    u32 tile;  // juego << 8 | tile
};

// 一个地图对象（树、房、栅栏）：它的块在 `tiles_objetos` 里连着。矩形（以相对段的格；边缘的块可以超出 0..63）用来整个丢掉对象而不看它的块。
struct ObjetoMapa {
    u32 primera, cantidad;
    u8 x0, y0, x1, y1;
    u16 gid = 0xFFFF;  // 文件里的对象组 id（屋顶记录会引用）；0xFFFF = 没有
};

// `.s32` 的屋顶记录（地块对象之后那块）：本地玩家在某格时对象组 `gid` 淡出。类型 0 淡到 50%，类型 1 直到隐去。x 是列（半格 / 2），相对段。
struct TechoMapa {
    u8 x, y;
    u16 gid;
    u8 tipo;
};

// 地图对象的绘制顺序。一个对象（树、房、栅栏）是许多半格块；树冠在屏上占树干上面的格。为了让从后面走过的角色被挡住，每块按对象在它屏幕上那一列（以及邻近 ±`COLUMNAS_BASE` 半列）的最低行排序：树冠用树干的行，长墙
// 用自己那一段的行。块不超过 24 px 宽（在地图 2005 上核过），所以不同列不会互相盖。
constexpr int COLUMNAS_BASE = 6;

// 低层的块贴地：树的影、沙斑、花。地图 2005 上 1–9 层约 36 000 个，10–15 层几乎没有；立起来的东西（树干、树冠、栅栏、房）从 16 起，每 4 一层。它们与地板一起画，在所有角色之下，不计入对象的脚。
constexpr u8 CAPA_MAX_SUELO = 15;
// 这个对象块算不算地面。
inline bool pieza_de_suelo(const TileObjetoMapa& t) { return t.capa <= CAPA_MAX_SUELO; }

// 地图传送点（地牢入口、楼梯、路口）：原版尝试进入时用它的格发 `C_EnterPortal`。多数与服务器的 `DungeonTable` 吻合（见 `DESCUBRIMIENTOS`）。
struct PortalMapa {
    u8 x, y;  // 相对段内的格子
    u16 mapa;  // 目标
};

// 地图的固定效果（`.s32` 第 8 层）：循环精灵（蒸汽、火星、水藻）或看不见的光源（"dot range"）。原版加载段时为每条建一个对象（0x460580 → 0x45f840 → FUN_004cc980），光用 `l
// uz_efecto_mapa`。扩展条目（n 的高位，更新的 Justice 客户端）多一个不用的 i32。
struct EfectoMapa {
    u16 gfx;
    u16 x, y;  // 游戏里的绝对格
};

struct SegmentoMapa {
    u16 base_x = 0, base_y = 0;  // 段的 (0,0) 格坐标
    std::vector<u32> suelo;  // [y][x][2]
    std::vector<u16> atributos;  // [y][x][2]
    std::vector<TileObjetoMapa> tiles_objetos;  // 压平，按文件顺序
    std::vector<ObjetoMapa> objetos;
    std::vector<PortalMapa> portales;
    std::vector<TechoMapa> techos;  // 按 (y, x) 排序；见 techos_en
    std::vector<EfectoMapa> efectos;
    // 有影子块的格（半透明地块；见 `tiles.h`），每行一个 u64。要读 `.til` 才知道：渲染第一次需要时算。
    mutable std::vector<u64> sombra;

    // 取某格的底层素材。
    u32 suelo_en(int x, int y, int mitad) const { return suelo[(y * CELDAS_SEGMENTO + x) * 2 + mitad]; }
    // 取某格的属性值。
    u16 atributo_en(int x, int y, int mitad) const { return atributos[(y * CELDAS_SEGMENTO + x) * 2 + mitad]; }
};

// 某格区域类型，按它**左**半的属性（对着服务器地图在地图 4 上核过：服务器的 tile & 0x30 == 0x10 ↔ 属性第 2 位，== 0x20 ↔ 第 3 位；两位都有时服务器总说安全）。
enum class TipoZona : u8 { NORMAL, SEGURA, COMBATE };
// 由属性推区域类型（安全区、战斗区…）。
constexpr TipoZona tipo_zona_de_atributo(u16 atributo_izq) {
    if (atributo_izq & 4) return TipoZona::SEGURA;
    if (atributo_izq & 8) return TipoZona::COMBATE;
    return TipoZona::NORMAL;
}
// 原版在屏幕右下显示的标签（"Normal zone" / "Safety zone" / "Combat zone"）。
constexpr const char* rotulo_zona(TipoZona t) {
    return t == TipoZona::SEGURA ? "Safety zone" : t == TipoZona::COMBATE ? "Combat zone" : "Normal zone";
}

// 段绝对格 (x, y) 里登记的屋顶记录（在外面就空）。
std::span<const TechoMapa> techos_en(const SegmentoMapa& s, int x, int y);

// 含 (x, y) 格的段的文件名。
std::string nombre_segmento(MapId mapa, int x, int y);
bool decodificar_s32(Bytes datos, int base_x, int base_y, SegmentoMapa& salida);
// 旧格式：同样的东西但字段更小。有些段只有这样（地图 4 的 43 个）。
bool decodificar_seg(Bytes datos, int base_x, int base_y, SegmentoMapa& salida);

// 生成地图自己的轻量格式（见 `generador_mapas/`）：统一地板 + 每个挡住格一个墙块 + 64×64 网格。头 "MG01"、u16 base_x、u16 base_y、u32 piso_izq、u32 pis
// o_der、u8 pared_capa、u32 pared_tile，以及 64×64 字节（0=地板，1=墙）。
bool decodificar_mg(Bytes datos, int base_x, int base_y, SegmentoMapa& salida);
// 按路径扩展名选解码器（.mg → 生成、.seg → 旧；否则 .s32）。
bool decodificar_segmento(std::string_view ruta, Bytes datos, int base_x, int base_y, SegmentoMapa& salida);

}  // lin 命名空间结束
