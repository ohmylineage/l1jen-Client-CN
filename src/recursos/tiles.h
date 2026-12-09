// 地块集 `N.til`（在 `Tile.pak` 里）。格式：u16 数量，(数量+1) × u32 相对数据的偏移，数据。每块以类型字节开头：第 1 位开着是带透明的地块（头 x、y、宽、高，行按 RGB555 分段）；否则
// 是 24×24 的实心半个菱形，行宽 2,4,…,24,22,…,2,0（288 像素 RGB555）。同一数据作格的左半（右对齐）或右半（左对齐）。第 2 位也在（类型 0x06/0x07）时地块是半透明：树与房子的影子（1
// –9 层；2005 地图上都是深灰或黑，立起来的东西几乎没有）。用 `ALFA_TRANSLUCIDO` 解码：原版把它们与地板混，不是画成黑。
#pragma once
#include "recursos/imagen.h"
#include "recursos/modo_mezcla.h"

namespace lin {

struct JuegoTiles {
    Bytes datos;  // 完整的 .til
    u32 cantidad = 0;

    bool abrir(Bytes til);
    Bytes tile(u32 i) const;
    // 解地块的一半；带透明的地块哪一半都无所谓。
    bool decodificar(u32 i, bool derecha, ImagenRGBA& salida) const;
    bool translucido(u32 i) const;
    // 光地块（类型位 0x10：蜡烛/火盆的火焰与光）：加法画，这样它的暗底什么都不加，而不是看成不透明矩形。
    bool aditivo(u32 i) const;
    // 地块的混合（类型字节 0x10 screen、0x04 平均、0x20 乘，按这个优先级）。
    ModoMezcla modo(u32 i) const;
    // "没有地板"的填充地块（类型位 0x08；只 47.til #199/#202）：从来不画，空处是黑。
    bool vacio(u32 i) const;
};

// 背包图标 `N.tbt`（在 `SpriteNN.pak` 里；N = 物品的背包 gfx）：格式同带透明的地块，没有类型字节。
bool decodificar_tbt(Bytes tbt, ImagenRGBA& salida);

constexpr int ANCHO_MEDIO_TILE = 24;
constexpr int ALTO_TILE = 24;
constexpr u8 ALFA_TRANSLUCIDO = 128;
// 让带透明格式的地块变半透明（50% 平均）的类型字节位：0x04（影子）。0x20 位（地牢地板上的血迹、骨头与灰）是乘混合，GPU 画，不做进 alpha。
constexpr u8 TILE_TRANSLUCIDO = 0x04;
constexpr u8 TILE_VACIO = 0x08;
constexpr u8 TILE_ADITIVO = 0x10;

}  // lin 命名空间结束
