// 地图的区域名（`Text.pak` 的 `zone3-e.tbl`）：每条有用的行是 `"名字" 类 地图 x1 y1 x2 y2 ;注释`，矩形为 0 时适用整个地图。类（0..5）索引表 2..7 行的颜色（蓝 = 野地，
// 按区域等级绿到紫）。
#pragma once
#include <string_view>
#include <vector>
#include "recursos/textos.h"

namespace lin {

struct ZonaNombre {
    std::string_view nombre;
    u8 clase = 0;
    u16 mapa = 0;
    i32 x1 = 0, y1 = 0, x2 = 0, y2 = 0;
};

class TablaZonas {
public:
    bool cargar(const Recursos& r);
    // 包含 (x, y) 的区域：某个含它的矩形的，没有就整个地图的。地图不在表里为 `nullptr`。
    const ZonaNombre* buscar(u16 mapa, i32 x, i32 y) const;
    // 区域类的颜色（0xRRGGBB）。
    u32 color(u8 clase) const { return clase < 6 ? colores_[clase] : 0xFFFFFF; }

private:
    TablaTexto tabla_;
    std::vector<ZonaNombre> zonas_;
    u32 colores_[6] = {0x2D5FD1, 0x0AAD5A, 0xAE9D0E, 0xD58217, 0xDE3C3C, 0x850EBD};
};

}  // lin 命名空间结束
