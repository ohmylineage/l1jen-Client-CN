#include "recursos/hechizos.h"
#include <cctype>
#include <charconv>

namespace lin {

namespace {

// 用攻击动作（18）放的法术类。
constexpr std::string_view CLASES_ATAQUE[] = {
    "SpellAttack", "SpellAttackDir", "SpellMassAttack", "SpellChillTouch", "SpellBlizzard",
    "SpellTornado", "SpellIceLance", "SpellHold", "SpellFireWall", "SpellManaAttack",
    "SpellSmashAttack", "SpellTripleAttack", "SpellTripleShot",
};

// 判断字符串是否以某个前缀开头。
bool empieza(std::string_view t, std::string_view p) { return t.substr(0, p.size()) == p; }

// 把字符串转成小写（写入临时缓冲）。
std::string_view minusculas(std::string_view t, char* buf, size_t cap) {
    size_t n = std::min(t.size(), cap);
    for (size_t i = 0; i < n; ++i) buf[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(t[i])));
    return {buf, n};
}

// 从当前位置读一个数字，返回 0 表示没有。
u32 numero(std::string_view t, size_t& pos) {
    while (pos < t.size() && (t[pos] < '0' || t[pos] > '9')) ++pos;
    u32 v = 0;
    auto r = std::from_chars(t.data() + pos, t.data() + t.size(), v);
    pos = static_cast<size_t>(r.ptr - t.data());
    return v;
}

// `spells` 里一行 "键=N" 属性的整数值（没有为 0）。
u32 atributo(std::string_view linea, std::string_view clave, bool& esta) {
    size_t p = 0;
    while ((p = linea.find(clave, p)) != std::string_view::npos) {
        if ((p == 0 || linea[p - 1] == ' ') && p + clave.size() < linea.size() && linea[p + clave.size()] == '=') {
            esta = true;
            size_t q = p + clave.size() + 1;
            return numero(linea, q);
        }
        p += clave.size();
    }
    esta = false;
    return 0;
}

// 遍历一个文本的行（CRLF 或 LF）。
template <class F>
void lineas(const std::vector<u8>& datos, F&& f) {
    std::string_view t(reinterpret_cast<const char*>(datos.data()), datos.size());
    while (!t.empty()) {
        size_t fin = t.find('\n');
        std::string_view l = t.substr(0, fin);
        t = fin == std::string_view::npos ? std::string_view{} : t.substr(fin + 1);
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.remove_suffix(1);
        if (!l.empty()) f(l);
    }
}

// "<索引> <其余>"：索引与其余；行不以数字开头返回 false。
bool indice_y_resto(std::string_view l, u32& i, std::string_view& resto) {
    auto r = std::from_chars(l.data(), l.data() + l.size(), i);
    if (r.ec != std::errc() || r.ptr == l.data()) return false;
    resto = l.substr(static_cast<size_t>(r.ptr - l.data()));
    while (!resto.empty() && resto.front() == ' ') resto.remove_prefix(1);
    return true;
}

}  // 匿名命名空间结束

// 这个法术要不要选目标（依据目标字段和射程）。
bool hechizo_con_objetivo(std::string_view objetivos, bool tiene_alcance) {
    char buf[96];
    std::string_view t = minusculas(objetivos, buf, sizeof buf);
    if (t == "caster" || empieza(t, "every") || empieza(t, "all ") || empieza(t, "hidden") || empieza(t, "invisible") ||
        empieza(t, "pledge members within") || (empieza(t, "area") && t.find("caster") != std::string_view::npos))
        return false;
    // 施法者周围的区域（Tornado、Fire Storm、Blizzard、Freezing Blizzard：`spells` 里 "Area of Effect Within N cells" 且没有 range=；
    // 服务器把它们的对象设成 "none"）。Lightning Storm 与 Meteor Strike 一样但还有射程：打在一个目标上。
    if (empieza(t, "area") && !tiene_alcance) return false;
    // 背包物品（附魔武器或盔甲）：不在世界里选；客户端发已装备的武器或盔甲（`Hechizo::sobre_item`）。
    if (t.find("weapon") != std::string_view::npos || t.find("armor") != std::string_view::npos ||
        t.find("item") != std::string_view::npos)
        return false;
    for (std::string_view k : {"pc", "npc", "monster", "member", "player", "area of effect within", "target"})
        if (t.find(k) != std::string_view::npos) return true;
    return tiene_alcance;
}

// 从资源里加载法术表（spells/*.tbl 那一套）。
bool TablaHechizos::cargar(const Recursos& r) {
    hechizos_.assign(CANTIDAD_HECHIZOS, Hechizo{});
    if (!r.texto("spelldesc-e.tbl", desc_)) return false;
    r.texto("spellexdesc-e.tbl", ficha_);
    r.texto("spells", spells_);

    // 名字与消耗："Lesser Heal (4/0)"。
    bool primera = true;
    lineas(desc_, [&](std::string_view l) {
        u32 i;
        std::string_view resto;
        if (primera) {  // 数量
            primera = false;
            return;
        }
        if (!indice_y_resto(l, i, resto) || i >= CANTIDAD_HECHIZOS) return;
        Hechizo& h = hechizos_[i];
        size_t par = resto.rfind(" (");
        h.nombre = par == std::string_view::npos ? resto : resto.substr(0, par);
        if (par != std::string_view::npos) {
            size_t p = par;
            h.mp = static_cast<u16>(numero(resto, p));
            h.hp = static_cast<u16>(numero(resto, p));
        }
    });

    // 属性（每个索引的第一个定义：后面是怪物的）。
    std::vector<bool> visto(CANTIDAD_HECHIZOS, false);
    lineas(spells_, [&](std::string_view l) {
        if (l.empty() || l[0] != '"') return;
        size_t cierre = l.find('"', 1);
        if (cierre == std::string_view::npos) return;
        std::string_view resto = l.substr(cierre + 1);
        while (!resto.empty() && resto.front() == ' ') resto.remove_prefix(1);
        u32 i;
        std::string_view tras;
        if (!indice_y_resto(resto, i, tras) || i >= CANTIDAD_HECHIZOS || visto[i]) return;
        visto[i] = true;
        Hechizo& h = hechizos_[i];
        std::string_view clase = tras.substr(0, tras.find(' '));
        for (std::string_view c : CLASES_ATAQUE)
            if (clase == c) h.de_ataque = true;
        bool esta;
        h.alcance = static_cast<u8>(std::min<u32>(atributo(tras, "range", esta), 255));
        bool tiene_alcance = esta;
        h.gfx = static_cast<u16>(atributo(tras, "graphic", esta));
        h.demora_ms = static_cast<u16>(std::min<u32>(atributo(tras, "useDelay", esta), 0xFFFF));
        h.duracion_s = static_cast<u16>(std::min<u32>(atributo(tras, "duration", esta), 0xFFFF));
        if (clase == "SpellEnchantWeapon") h.sobre_item = Hechizo::SOBRE_ARMA;
        if (clase == "SpellBlessedArmor") h.sobre_item = Hechizo::SOBRE_ARMADURA;
        h.sobre_arma_actual = clase == "SpellEnchantCurrentWeapon";
        h.area = static_cast<u8>(std::min<u32>(atributo(tras, "areaEffect", esta), 255));
        if (clase == "SpellTornado") h.reparto = Hechizo::AREA_CUATRO;
        if (clase == "SpellBlizzard") h.reparto = Hechizo::AREA_LLENA;
        if (h.mp == 0) h.mp = static_cast<u16>(atributo(tras, "mpCost", esta));
        h.con_objetivo = tiene_alcance;  // 下面按表里的数据修正
    });

    // 目标，按卡： "…^\fHTargets: \f>PC/NPC^…"。
    lineas(ficha_, [&](std::string_view l) {
        u32 i;
        std::string_view resto;
        if (!indice_y_resto(l, i, resto) || i >= CANTIDAD_HECHIZOS) return;
        Hechizo& h = hechizos_[i];
        h.ficha = resto;
        constexpr std::string_view MARCA = "Targets: \\f>";
        size_t p = resto.find(MARCA);
        if (p == std::string_view::npos) return;
        std::string_view obj = resto.substr(p + MARCA.size());
        obj = obj.substr(0, obj.find('^'));
        h.con_objetivo = hechizo_con_objetivo(obj, h.con_objetivo);
    });
    // 图标：`spellicon.idx`，每索引 u16。
    Bytes iconos = r.sprite("spellicon.idx");
    for (size_t i = 0; i + 1 < iconos.size() && i / 2 < CANTIDAD_HECHIZOS; i += 2)
        hechizos_[i / 2].icono = static_cast<u16>(iconos[i] | (iconos[i + 1] << 8));
    // JP 资源集里骑士技能（87..91）没有图标。US 2009 客户端在它固定的法术图标表里（客户端 0x503c00，第 86..90 项）：Shock Stun、Reduction Armor、Bounce Att
    // ack、Solid Carriage、Counter Barrier。
    constexpr u16 ICONOS_CABALLERO[] = {1624, 1887, 1881, 2349, 2343};
    for (u32 k = 0; k < 5; ++k)
        if (hechizos_[86 + k].icono == 0) hechizos_[86 + k].icono = ICONOS_CABALLERO[k];
    return true;
}

const Hechizo& TablaHechizos::operator[](u32 id) const {
    static const Hechizo vacio;
    return id >= 1 && id <= hechizos_.size() ? hechizos_[id - 1] : vacio;
}

}  // lin 命名空间结束
