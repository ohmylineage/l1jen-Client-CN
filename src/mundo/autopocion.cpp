#include "mundo/autopocion.h"

namespace lin {

namespace {

// 每个治疗药的名字 `$N`（`desc-e.tbl`）与背包图标：`HealingPotion.xml` 与 L1J-JP 服务器的 `etc_items`（见 `PLAN_JUGABILIDAD.md` 第 0 节的表）；L
// 1J-EN 一样。颜色：0 红、1 橙、2 透明。3.80C（L1JGO-Whale）用中文发名字，没有 $N，用途类型又同普通物品：那里按图标认。图标是那些药水的，除 80（也是象牙塔的治疗药，治得一样）与 1161（也是黑
// 秘银溶液，一个不堆叠的任务物品）：所以 1161 只在多于一个时算。
enum Familia : u8 { CONDENSADA, ANTIGUA, NORMAL, FAMILIAS };
struct TipoPocion {
    u32 n;
    Familia familia;
    u8 color;
    u16 gfx;
};
constexpr u16 GFX_COMPARTIDO = 1161;  // 老红药和黑秘银溶液共用这个图形
constexpr TipoPocion POCIONES[] = {
    {1251, CONDENSADA, 0, 535}, {1252, CONDENSADA, 1, 532}, {1253, CONDENSADA, 2, 536},
    {2575, ANTIGUA, 0, 1161},   {2576, ANTIGUA, 1, 1162},   {2577, ANTIGUA, 2, 1163},
    {26, NORMAL, 0, 80},        {235, NORMAL, 1, 78},       {238, NORMAL, 2, 81},
};
// 每个颜色的平均治疗（`HealingPotion.xml` 范围的中心）与族的间隔。
constexpr i32 MEDIA[FAMILIAS][3] = {{35, 60, 90}, {20, 32, 57}, {35, 60, 90}};
constexpr u32 DEMORA_MS[FAMILIAS] = {1000, 500, 1000};

}  // 匿名命名空间结束

// 把物品名里的 $N 解析成编号（如「$234」）。
u32 numero_de_nombre(std::string_view nombre) {
    if (nombre.size() < 2 || nombre[0] != '$') return 0;
    u32 n = 0;
    for (size_t i = 1; i < nombre.size() && nombre[i] >= '0' && nombre[i] <= '9'; ++i) n = n * 10 + static_cast<u32>(nombre[i] - '0');
    return n;
}

// 按血量和上限挑一瓶该喝的红药，返回物品与延迟。
PocionElegida elegir_pocion(const Inventario& inv, i32 hp, i32 hp_max) {
    // 背包里有的每族每颜色的第一个。
    ObjId hay[FAMILIAS][3] = {};
    const TablaItems& t = inv.items;
    for (Slot s = 0; s < t.tamano(); ++s) {
        if (!t.col<I_CANTIDAD>()[s]) continue;
        const u32 n = numero_de_nombre(nombre_item(inv, s));
        const u16 gfx = t.col<I_GFX>()[s];
        for (const TipoPocion& p : POCIONES) {
            const bool es = n ? p.n == n : p.gfx == gfx && (gfx != GFX_COMPARTIDO || t.col<I_CANTIDAD>()[s] > 1);
            if (es && !hay[p.familia][p.color]) hay[p.familia][p.color] = t.ids()[s];
        }
    }
    const i32 falta = hp_max - hp;
    for (int f = 0; f < FAMILIAS; ++f) {
        const int deseado = falta >= MEDIA[f][2] ? 2 : falta >= MEDIA[f][1] ? 1 : 0;
        for (int c = deseado; c >= 0; --c)  // 从想要的等级往下找
            if (hay[f][c]) return {hay[f][c], DEMORA_MS[f]};
        for (int c = deseado + 1; c < 3; ++c)  // 找不到就往上找
            if (hay[f][c]) return {hay[f][c], DEMORA_MS[f]};
    }
    return {};
}

}  // lin 命名空间结束
