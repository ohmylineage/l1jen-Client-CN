// 自动药水（`PLAN_JUGABILIDAD.md` 第 5 点）：喝哪个治疗药。不碰 app 状态，给测试用；什么时候喝与界面在 `app/autopocion_ui.cpp`。
#pragma once
#include <string_view>
#include "mundo/inventario.h"

namespace lin {

struct PocionElegida {
    ObjId id = 0;  // 0 = 没有
    u32 demora_ms = 0;  // 药的 delay_time：没到之前不能喝下一瓶
};

// 服务器发的名字开头那个 `$N`（"$1251 (12)" → 1251）；不是这样开头为 0。
u32 numero_de_nombre(std::string_view nombre);
// 这个 HP 该喝的治疗药：哪一族（浓缩、旧、普通，按这个顺序），族里按缺多少选颜色（透明如果至少缺它平均治疗的量，橙如果至少缺它自己的量，否则红）。没那个颜色就族里最近的（先小的，不浪费）；一个都没有就下一族。识别按名字的 $
// N，名字没带（3.80C）就按图标。
PocionElegida elegir_pocion(const Inventario& inv, i32 hp, i32 hp_max);

}  // lin 命名空间结束
