#include "mundo/autobuffs.h"
#include <iterator>
#include "mundo/autopocion.h"

namespace lin {

// `S_SkillIconShield` 与 `S_SkillBrave`：类型 → 法术，按服务器的 `L1SkillUse.sendIcon`。
u32 hechizo_de_efecto(const EfectoActivo& ef) {
    switch (ef.clase) {
    case EA_HASTE: return ef.tipo == 2 ? 29 : 43;  // 减速；加速（药水也算）
    case EA_BRAVE: return (ef.tipo & 15) == 4 ? 52 : ef.tipo == 6 ? 186 : 0;  // 圣行者；嗜血
    case EA_ESCUDO:
        return ef.tipo == 5 ? 3 : ef.tipo == 3 ? 99 : ef.tipo == 7 ? 159 : ef.tipo == 10 ? 168 : ef.tipo == 6 ? 151 : 0;
    case EA_AURA: return ef.tipo + 1u;  // 光环：类型 + 1 就是法术编号
    case EA_ICONO: return ef.tipo == 40 ? 68 : 0;  // 防魔法伤害
    case EA_FUERZA: return ef.tipo == 5 ? 42 : ef.tipo == 2 ? 109 : 0;  // 附魔力量；装备加力量
    case EA_DESTREZA: return ef.tipo == 5 ? 26 : ef.tipo == 2 ? 110 : 0;  // 附魔敏捷；装备加敏捷
    case EA_HECHIZO: return ef.tipo;
    default: return 0;
    }
}

// 按 id 取自动药水配方，没有返回空。
const PocionAuto* pocion_auto(u32 id) {
    return id >= POCION_AUTO && id - POCION_AUTO < std::size(POCIONES_AUTO) ? &POCIONES_AUTO[id - POCION_AUTO] : nullptr;
}

// 背包槽位里放的是哪一条自动药水配方（按物品图形查）。
u32 pocion_auto_de_item(const Inventario& inv, Slot s) {
    const u32 n = numero_de_nombre(nombre_item(inv, s));
    const u16 gfx = inv.items.col<I_GFX>()[s];
    for (u32 i = 0; i < std::size(POCIONES_AUTO); ++i)
        if (n ? POCIONES_AUTO[i].n == n : POCIONES_AUTO[i].gfx == gfx) return POCION_AUTO + i;
    return 0;
}

// 在背包里找这类自动药水的第一个格子，返回它的 ObjId。
ObjId buscar_pocion_auto(const Inventario& inv, u32 id) {
    const TablaItems& t = inv.items;
    for (Slot s = 0; s < t.tamano(); ++s)
        if (t.col<I_CANTIDAD>()[s] && pocion_auto_de_item(inv, s) == id) return t.ids()[s];
    return 0;
}

// 算出某个法术在身上的剩余时间（毫秒），没有则为 0。
u64 resta_efecto_de_hechizo(const EstadoJugador& j, u32 hechizo, u64 ahora) {
    u64 resta = 0;
    const PocionAuto* p = pocion_auto(hechizo);
    for (u32 i = 0; i < j.n_efectos; ++i) {
        const EfectoActivo& ef = j.efectos[i];
        const bool es = p ? ef.clase == p->clase && ef.tipo == p->tipo : hechizo_de_efecto(ef) == hechizo;
        if (es && ef.fin > ahora) resta = std::max(resta, ef.fin - ahora);
    }
    return resta;
}

// 这个法术能不能进自动增益列表（按类型过滤）。
bool acepta_autobuff(const Hechizo& h) {
    return h.existe() && !h.de_ataque && h.duracion_s > 0 && h.sobre_item == Hechizo::SIN_ITEM;
}

// 挑一个该补的增益：按顺序找剩余时间少于余量的第一个。
int elegir_autobuff(const EstadoJugador& j, const CasilleroAuto* c, int n, u64 ahora) {
    if (j.muerto || j.inmovil) return -1;
    for (int i = 0; i < n; ++i) {
        const CasilleroAuto& k = c[i];
        if (!k.hechizo || ahora < k.reintentar_ms || j.mp < k.mp) continue;
        if (k.lanzado_ms && ahora < k.lanzado_ms + ESPERA_RESPUESTA_MS) continue;
        const u64 resta = resta_efecto_de_hechizo(j, k.hechizo, ahora);
        if (resta >= MARGEN_AUTO_MS) continue;
        // 看不到它的动作
        if (!resta && !k.efecto_visto && k.lanzado_ms && ahora < k.lanzado_ms + k.duracion_ms) continue;
        return i;
    }
    return -1;
}

}  // lin 命名空间结束
