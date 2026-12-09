// 最小的 PE 资源读法（Windows 可执行文件）。只取游戏二进制（`S3EP1U.bin`）里的单色 `RT_CURSOR` 资源所必需。带界限检查，无异常。
#pragma once
#include <vector>
#include "core/tipos.h"

namespace lin {

enum class PePixel : u8 { BLACK, WHITE, TRANSPARENT, INVERT };

struct PeCursor {
    int width = 0, height = 0;  // 像素自上而下排列
    int hot_x = 0, hot_y = 0;
    std::vector<PePixel> pixels;  // width * height
};

// 在 PE 映像里定位一个资源（类型, id）的原始数据（第一个语言）。没有为空。
Bytes pe_find_resource(Bytes pe, u32 type_id, u32 res_id);

// 解 `RT_CURSOR` `res_id`（4 字节热点 + 1 bpp 带 XOR 与 AND 遮罩的 DIB）。缺、格式坏或不是 1 bpp 返回 false。
bool pe_load_cursor(Bytes pe, u32 res_id, PeCursor& out);

// `RT_GROUP_CURSOR` `group_id`（`LoadCursor` 的资源名）→ 它第一张图的 `RT_CURSOR` id；没有为 0。
u32 pe_cursor_group_image(Bytes pe, u32 group_id);

}  // lin 命名空间结束
