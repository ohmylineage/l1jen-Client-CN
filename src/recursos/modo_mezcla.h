// 地图精灵或地块的混合方式，从对象的属性标志解出来，同原版客户端（S3EP1U 的帧渲染 0x465c30，见 `docs/fork/RE_SPRITES_RENDER.md`）。
#pragma once
#include "core/tipos.h"

namespace lin {

enum class ModoMezcla : u8 {
    NORMAL,
    OCULTO,  // flag 0x2：不绘制
    PANTALLA,  // flag 0x8：滤色，max + min * (1 - max)
    PROMEDIO,  // flag 0x1 / 0x100：两者各占一半
    MULTIPLICAR,  // flag 0x80：dst * src（白色不改变背景）
    ADITIVA,  // flag 0x10：叠加，带截断
};

// 精灵的属性 104 → 混合，按 exe 的优先级（0x40 / 0x20 / 0x200 / 0xc00 没实现）。
constexpr ModoMezcla modo_de_atributo(u32 flags) {
    if (flags & 0x02) return ModoMezcla::OCULTO;
    if (flags & 0x08) return ModoMezcla::PANTALLA;
    if (flags & 0x101) return ModoMezcla::PROMEDIO;
    if (flags & 0x80) return ModoMezcla::MULTIPLICAR;
    if (flags & 0x10) return ModoMezcla::ADITIVA;
    return ModoMezcla::NORMAL;
}

// 地图地块的类型字节 → 混合（加载器 0x461ff0 把 0x10 → 0x8、0x04 → 0x100、0x20 → 0x80，按这个顺序）。
constexpr ModoMezcla modo_de_tile(u32 tipo) {
    if (tipo & 0x10) return ModoMezcla::PANTALLA;
    if (tipo & 0x04) return ModoMezcla::PROMEDIO;
    if (tipo & 0x20) return ModoMezcla::MULTIPLICAR;
    return ModoMezcla::NORMAL;
}

}  // lin 命名空间结束
