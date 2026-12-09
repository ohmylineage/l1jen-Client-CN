// 法术与技能，用原版客户端的数据（`Text.pak`）： - `spelldesc-e.tbl`："<索引> <名字> (<MP>/<HP>[/<材料>])"，显示的名字； - `spellexdesc-e.tbl`：卡片（"
// \fHTargets: \f>PC/NPC^…"），目标从这来； - `spells`："<名字> <索引> <类> mpCost=.. range=.. graphic=.. useDelay=.. …;" - `spell
// icon.idx`（在 `Sprite.pak` 里）：每索引 u16，法术的图标（`N.tbt`，32×32）。索引 i 的法术是服务器技能 id i + 1（`C_UseSkill`：行 = i / 8，位 = i % 8
// ）。 对着 L1J-JP 的 `skills` 表（183 个法术）：目标在 175 个上吻合。其余 8 个是服务器自己解决的特例（背包里的一件武器、逐格的火墙、打当前目标的 "Caster"…）。抬手用的动作：“攻击”类（`
// hechizos.cpp` 的 `CLASES_ATAQUE`）用 18（SkillAttack），其他用 19（SkillBuff），同服务器的 `action_id`，只差 1。
#pragma once
#include <string_view>
#include <vector>
#include "recursos/pak.h"

namespace lin {

constexpr u32 CANTIDAD_HECHIZOS = 28 * 8;  // S_AddSkill 是 28 行（等级）× 8 列
// 法术书的原版设计（2009 exe，格表在 0x4424xx 附近）。职业 id：0 王子、1 骑士、2 精灵、3 法师、4 黑暗精灵、5 龙骑士、6 幻术师。一格是 行 * 4 + 列；技能 id = idx + 1。空格返
// 回 0。
constexpr u32 spellbook_skill_id(int cls, int slot) {
    if (slot < 0) return 0;
    auto in = [&](int lo, int hi) { return slot >= lo && slot <= hi; };
    int idx = -1;
    switch (cls) {
    case 0:  // 王子
        if (in(0, 47)) idx = slot;
        else if (in(48, 55)) idx = slot - 48 + 112;
        break;
    case 2:  // 精灵
        if (in(0, 47)) idx = slot;
        else if (in(48, 98)) idx = slot - 48 + 128;
        break;
    case 4:  // 黑暗精灵
        if (in(0, 15)) idx = slot;
        else if (in(16, 19)) idx = slot - 16 + 96;
        else if (slot == 20) idx = 108;
        else if (in(24, 27)) idx = slot - 24 + 100;
        else if (slot == 28) idx = 109;
        else if (in(32, 35)) idx = slot - 32 + 104;
        else if (slot == 36) idx = 110;
        break;
    case 5:  // 龙骑士
        if (in(0, 14)) idx = slot + 180;
        break;
    case 6:  // 幻术师
        if (in(0, 19)) idx = slot + 200;
        break;
    case 1:  // 骑士：第 2 页是骑士的技能
        if (in(0, 79)) {
            switch (slot) {
            case 8: idx = 86; break;
            case 9: idx = 88; break;
            case 10: idx = 87; break;
            case 13: idx = 89; break;
            case 14: idx = 90; break;
            default: idx = slot;
            }
        }
        break;
    default:  // 法师与未知职业
        if (in(0, 79)) idx = slot;
    }
    return idx < 0 ? 0 : static_cast<u32>(idx + 1);
}
// 滚动条第一行网格更高的（0x47e9d0 的边界）与条图的标签数。
constexpr int spellbook_max_scroll(int cls) { return cls == 0 ? 13 : cls == 2 ? 21 : cls == 4 ? 9 : 19; }

constexpr u8 ACC_HECHIZO_ATAQUE = 18, ACC_HECHIZO = 19;  // ActionCodes.ACTION_SkillAttack / SkillBuff

struct Hechizo {
    std::string_view nombre;  // 索引不存在时为空
    std::string_view ficha;  // spellexdesc-e.tbl，带颜色码（\f）和换行（^）
    u16 mp = 0, hp = 0;
    u16 demora_ms = 0;  // useDelay：到下一个法术为止（更早的冷却服务端不看）
    u16 gfx = 0;
    u16 icono = 0;  // N.tbt；没有则为 0
    u8 alcance = 0;  // 以格为单位；0 = 没有自己的上限
    u16 duracion_s = 0;  // spells 里的 duration=（增益类）
    // 给客户端在 `C_UseSkill` 里指的物品附魔（`SpellEnchantWeapon`：武器；`SpellBlessedArmor`：盔甲）；`SpellEnchantCurrentWeapon` 用装备的、不
    // 指。
    enum : u8 { SIN_ITEM, SOBRE_ARMA, SOBRE_ARMADURA } sobre_item = SIN_ITEM;
    bool sobre_arma_actual = false;  // SpellEnchantCurrentWeapon（祝福武器、神圣武器）
    // 施法者周围的区域（`S_RangeSkill` 类型 0）：图形怎么分布。`SpellTornado`（Tornado、Fire Storm）：周围 4 份；`SpellBlizzard`（Blizzard、Freez
    // ing Blizzard）：整个区域。`area` = areaEffect（格）。
    enum : u8 { AREA_UNA, AREA_CUATRO, AREA_LLENA } reparto = AREA_UNA;
    u8 area = 0;
    bool con_objetivo = false;  // 要选角色或怪物；否则立即施放
    bool de_ataque = false;  // 用动作 18 施放；否则用 19
    // 这张表是否已加载。
    bool existe() const { return !nombre.empty(); }
};

class TablaHechizos {
public:
    bool cargar(const Recursos& r);
    // 按技能 id（1..`CANTIDAD_HECHIZOS`）；不存在返回空的。
    const Hechizo& operator[](u32 id) const;

private:
    std::vector<u8> desc_, ficha_, spells_;
    std::vector<Hechizo> hechizos_;
};

// 从卡片的 "Targets:" 文本与法术有没有射程来分目标类别（给测试单独出来）。
bool hechizo_con_objetivo(std::string_view objetivos, bool tiene_alcance);

}  // lin 命名空间结束
