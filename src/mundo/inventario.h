// 玩家背包（计划的 "Inventory" 模块）：按物品 id 的列式表。`S_InvList` 进入时填；`S_AddItem`、`S_DeleteInventoryItem`、`S_ItemName`、`S_ItemAmo
// unt` 与 `S_ItemColor` 更新它。名字由服务器拼好（"$N"、数量、附魔以及是否装备：" ($9)" 武器、" ($117)" 盔甲）。
#pragma once
#include <string_view>
#include <vector>
#include "core/tabla_soa.h"
#include "proto/eventos.h"
#include "recursos/textos.h"

namespace lin {

struct TextoRef {
    u32 ofs = 0;
    u16 len = 0;
};

// 文本内存池只增长（每个新名或改名都加到最后）：超过这个大小就压缩，只拷还在用的。
constexpr size_t MAX_ARENA_TEXTOS = 256 * 1024;

// `cada(f)` 对每个活引用调 f(TextoRef&)；它们继续指向新的内存池。
template <class F>
void compactar_textos(std::vector<char>& textos, F&& cada) {
    std::vector<char> nueva;
    nueva.reserve(textos.size() / 4);
    cada([&](TextoRef& r) {
        const u32 ofs = static_cast<u32>(nueva.size());
        nueva.insert(nueva.end(), textos.begin() + r.ofs, textos.begin() + r.ofs + r.len);
        r.ofs = ofs;
    });
    textos.swap(nueva);
}

enum ColItem : size_t {
    I_GFX,  // 背包图标（N.tbt）
    I_USO,  // 用途类型（L1J ItemTable：1 武器，2 防具，59 治疗……）
    I_BENDICION,  // S_AddItem 协议里的值：0 祝福，1 普通，2 诅咒，3 未鉴定，+128 已封印
    I_CANTIDAD,
    I_IDENTIFICADO,
    I_NOMBRE,
    I_ATRIBUTOS,  // getStatusBytes 的字节（在 `textos` 里）；未鉴定则为空
};
using TablaItems = TablaSoa<u16, u8, u8, u32, u8, TextoRef, TextoRef>;

constexpr u8 USO_ARMA = 1, USO_ARMADURA = 2;

// `S_AddItem` / `S_InvList` / `S_ItemColor` / `S_Trade*` 的祝福字节：`L1ItemInstance.getStatusForPacket`（原版客户端也这么读，0x4458
// f0 的 `FUN_004458f0` 存到 item+0x6c）。封印时加 128。
enum : u8 { BLESS_BLESSED = 0, BLESS_NORMAL = 1, BLESS_CURSED = 2, BLESS_UNIDENTIFIED = 3, BLESS_SEALED_FLAG = 128 };
// 把协议里的祝福值（含 +128 封印位）映射成 0..3。
constexpr u8 bless_kind(u8 wire) { return static_cast<u8>(wire & ~BLESS_SEALED_FLAG); }

struct Inventario {
    TablaItems items;
    std::vector<char> textos;  // 名字与属性；每次 S_InvList 都清空
    bool recien_cargado = false;  // 刚收到 S_InvList：应用层会套上保存的顺序并清标志
    // 清空整个背包。
    void limpiar() {
        items.limpiar();
        textos.clear();
    }
};

// `itemquest.tbl` 的条目：物品的 gfx 与 `desc-e.tbl` 里带它名字的那行（原版界面的 "Quest" 标签）。
struct ItemMision { u16 gfx; u32 desc; };
std::string_view nombre_item(const Inventario& inv, Slot s);
std::string_view atributos_item(const Inventario& inv, Slot s);
// 已鉴定物品的属性文本，每个属性一行（"Damage 6/8"、"AC 3"、"STR +1"、"Usable by: Knight, Elf"…），用 '\n' 分隔。返回写入的长度。
size_t describir_atributos(std::string_view bytes, char* salida, size_t capacidad);
// 原版背包 hover 框的文本（0x446490 / 0x446520 / 绘制 0x44e45b）：名字切到 23 列（只有更长才有第二行），然后属性文本切到 22 列（'\n' 强制换行）。前 `nombre` 行是名字的
// 。
struct LineasTip {
    static constexpr size_t MAX_LINEAS = 22, ANCHO = 32;
    char texto[MAX_LINEAS][ANCHO]{};
    u8 n = 0, nombre = 0;
};
void armar_tooltip_item(std::string_view nombre, std::string_view detalles, LineasTip& salida);
// 按服务器加在名字后的后缀判断是否装备。
bool item_equipado(std::string_view nombre);
// 背包网格的顺序（原版客户端）：已装备的在前，其余保持服务器的顺序（稳定）。把前 `cap` 个位置的格写进 `salida` 并返回写了几个；`cap` 之后的位置保留它们的自然格。
size_t orden_inventario(const Inventario& inv, Slot* salida, size_t cap);
// 把 `mover`（按表里的顺序）移到 `destino` 旁：`destino` 在它们第一个之前就放前面，否则后面。手动整理背包就这样。
void mover_items(Inventario& inv, std::span<const ObjId> mover, ObjId destino);
// 把 `ids` 里的物品按那个顺序放前面（已不在的忽略）；其余保持原来的顺序排在后面。存下的顺序就这样恢复。
void ordenar_por_ids(Inventario& inv, std::span<const ObjId> ids);
// 应用物品事件（其他忽略）。
void aplicar_inventario(Inventario& inv, std::span<const Evento> eventos);

void cargar_item_quest(const TablaTexto& tabla, std::vector<ItemMision>& salida);
bool item_de_mision(const std::vector<ItemMision>& quest, const TablaTexto& desc, u16 gfx, std::string_view name);

}  // lin 命名空间结束
