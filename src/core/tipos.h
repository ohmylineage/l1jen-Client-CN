// 客户端的基础类型。没有外部依赖（不重 SDL，也不重 STL）。
#pragma once
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <span>

namespace lin {

using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;
using i8 = int8_t;
using i16 = int16_t;
using i32 = int32_t;
using i64 = int64_t;

using Bytes = std::span<const u8>;

// 域 id。`ObjId` 是服务器的 id；`Slot` 是表里的本地索引。
using ObjId = u32;
using Slot = u32;
using GfxId = u16;
using MapId = u16;
constexpr Slot SIN_SLOT = 0xFFFFFFFFu;

struct TilePos {
    u16 x, y;
};

// L1J 协议的方向（heading）：0 = 上（y−1），顺时针。每个方向前进的格增量（在 `S_MoveCharPacket.java` 里核过）。
constexpr i8 DIR_DX[8] = {0, 1, 1, 1, 0, -1, -1, -1};
constexpr i8 DIR_DY[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

// 带界限的小端读：绝不读到 span 之外（返回 0 并标记错）。
struct LectorBinario {
    Bytes datos;
    size_t pos = 0;
    bool error = false;

    // 剩下的字节够不够读 n 个（只看不读）。
    bool quedan(size_t n) const { return pos + n <= datos.size(); }
    // 读一个 u8；越界则置 error 并返回 0。
    u8 u8_() {
        if (!quedan(1)) { error = true; return 0; }
        return datos[pos++];
    }
    // 读一个有符号字节。
    i8 i8_() { return static_cast<i8>(u8_()); }
    // 读小端 u16；越界则置 error。
    u16 u16_() {
        if (!quedan(2)) { error = true; pos = datos.size(); return 0; }
        u16 v = static_cast<u16>(datos[pos] | (datos[pos + 1] << 8));
        pos += 2;
        return v;
    }
    // 读有符号 16 位。
    i16 i16_() { return static_cast<i16>(u16_()); }
    // 读小端 u32；越界则置 error。
    u32 u32_() {
        if (!quedan(4)) { error = true; pos = datos.size(); return 0; }
        u32 v = static_cast<u32>(datos[pos]) | (static_cast<u32>(datos[pos + 1]) << 8) |
                (static_cast<u32>(datos[pos + 2]) << 16) | (static_cast<u32>(datos[pos + 3]) << 24);
        pos += 4;
        return v;
    }
    // 跳过 n 个字节；不够则置 error 并停在末尾。
    void saltar(size_t n) {
        if (!quedan(n)) { error = true; pos = datos.size(); return; }
        pos += n;
    }
    // 取 n 个字节的子视图并把位置前移。
    Bytes tomar(size_t n) {
        if (!quedan(n)) { error = true; pos = datos.size(); return {}; }
        Bytes b = datos.subspan(pos, n);
        pos += n;
        return b;
    }
};

#define LIN_LOG(...) (std::fprintf(stderr, __VA_ARGS__), std::fputc('\n', stderr))

}  // lin 命名空间结束
