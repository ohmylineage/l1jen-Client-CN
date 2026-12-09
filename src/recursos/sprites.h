// 精灵文件 "G-S.spr"（G = gfx，S = 子精灵；带方向的动作，子精灵是 base + heading）。格式（l1j-client 的 `sprite_motion.cpp`）： [可选 "SPR_0"]  i8
//  n 若 n < 0：u8 调色板条目数（0 = 256），RGB555 调色板，i8 n n × 帧 { i16 x1, y1, x2, y2; u32 ?; u16 ntiles; ntiles × {i8 x, i8 y
// , u8 h, u16 tile} } u32 ntiles, ntiles × u32 偏移, u32 大小, tile 数据 ​每个 tile 是带透明的图：x、y、宽、高（字节）与分段的行；有调色板时像素是 1 字节索引
// ，否则 RGB555。tile 在帧里的位置用半格坐标：x 以半格，y 以格（等距投影 24×12）。
#pragma once
#include <vector>
#include "recursos/imagen.h"

namespace lin {

struct TileDeFrame {
    i8 x, y;
    u8 h;
    u16 tile;
};

struct FrameSpr {
    i16 x1, y1, x2, y2;
    u32 primer_tile, ntiles;  // 在 ArchivoSpr::tiles_frame 里的区间
};

struct ArchivoSpr {
    std::vector<FrameSpr> frames;
    std::vector<TileDeFrame> tiles_frame;  // 压平：所有帧的 tile 串在一起
    std::vector<Bytes> tiles;  // 每个 tile 的数据（指向 .spr）
    std::vector<u16> paleta;  // 像素是 RGB555 时为空

    bool abrir(Bytes spr);
    // 把整帧合成一张图；ox/oy 相对格的锚点。
    bool componer_frame(u32 frame, ImagenRGBA& salida) const;
};

// 一个部件在屏上从帧锚点到格角的位移：x 以半格，y 以格（24 x 12 等距）。
void posicion_tile(const TileDeFrame& t, int& px, int& py);

// 只读头算 `.spr` 的图数；空或坏了为 0。
u32 contar_frames_spr(Bytes spr);

}  // lin 命名空间结束
