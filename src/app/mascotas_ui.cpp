// 宠物与召唤。 - `S_PetCtrlMenu` 往列表里加一个或去一个：在快捷栏左边，带它的血（`S_HpMeter`）。点名字，或点它的身体，就跟它说话（服务器回它 "anicom" 或 "moncom" 菜单：攻击、防御
// 、留守、收物品、放走…），"Bag" 要它的背包（`C_PetMenu` → `S_PetInventory`，显示在 NPC 窗口里：点一下用或装备，`C_UsePetItem`）。 - 菜单的 "Attack" 让服务器发
//  `S_SelectTarget`：下次点角色或怪物就是它的目标（`C_SelectTarget`）；右键或 Esc 取消。 - `S_TrueTarget`（精灵技能）：目标上 16 秒的标记。
#include "app/app.h"

namespace lin {

namespace {

constexpr int FILA = ALTO_GLIFO + 8, ANCHO_LISTA = 122, BOTON = 32;
constexpr u64 MS_MARCA = 16000;

// 在快捷栏左边，最后一行与它同高（窗口之下）。
int y_lista(const App& a) { return a.barra_y + 36 - static_cast<int>(a.mascotas.size()) * FILA; }

}  // 匿名命名空间结束

// 处理宠物窗口的输入。
void eventos_mascotas(App& a, const Evento& e) {
    switch (e.tipo) {
    case Ev::MASCOTA: {
        auto it = std::find_if(a.mascotas.begin(), a.mascotas.end(), [&](const Mascota& m) { return m.id == e.id; });
        if (!e.v[MA_AGREGAR]) {
            if (it != a.mascotas.end()) a.mascotas.erase(it);
        } else if (it == a.mascotas.end()) {
            a.mascotas.push_back({e.id, std::string(e.s[0])});
            a.ventana_mascota = true;  // 召唤会打开它的窗口（S_PetCtrlMenu，0x495473）
        }
        break;
    }
    case Ev::ELEGIR_OBJETIVO_MASCOTA: a.mascota_eligiendo = e.id; break;
    case Ev::MARCA_OBJETIVO:
        a.marca_objetivo = e.id;
        a.marca_texto.assign(e.s[0]);
        a.fin_marca = a.entrada.ahora_ms + MS_MARCA;
        break;
    default: break;
    }
}

// 指针是否在宠物窗口上。
bool sobre_mascotas(const App& a) {
    return a.cfg.ui_simple && !a.mascotas.empty() && ui::sobre(a.entrada, 4, y_lista(a), ANCHO_LISTA + 4, static_cast<int>(a.mascotas.size()) * FILA);
}

// 每帧处理宠物相关状态。
void procesar_mascotas(App& a) {
    if (!a.mascota_eligiendo) return;
    EntradaFrame& e = a.entrada;
    if (a.mundo.objetos.buscar(a.mascota_eligiendo) == SIN_SLOT || e.clic_derecho || e.escape) {
        a.mascota_eligiendo = 0;
        e.escape = false;  // Esc 只取消这一件事
        return;
    }
    if (e.pulsado && !sobre_alguna_ventana(a) && !sobre_barra(a) && !sobre_mascotas(a)) {
        a.clic_consumido = true;  // 点自己身上不会让角色攻击或走动
        const ObjId obj = objeto_bajo_puntero(a);
        if (obj == a.mascota_eligiendo) return;  // 同一只宠物：继续选中
        if (obj) enviar(a, cmd::objetivo_mascota(a.op, a.mascota_eligiendo, obj));
        a.mascota_eligiendo = 0;  // 点地面即取消
    }
}

// ---- 原版宠物窗口（框 1170；S3EP1U.bin 的 ctor 0x495473、绘制 0x494880、命令处理 0x494650）---- - 背景 1169 在 (7,7)，框 1170，装饰 1171，关闭1
// 177 在 (165,17)，拖拽区 (1,5,189,20)； - 命令按钮（图，hover = 图 + 1）在 x 45 / 79 / 113，y 180 与 214：攻击 1183、防御 1185、留守 1193、散开1
// 187、警戒 1179 与 1191（exe 的第 7 个情形关窗口：本分支在那里放 "attackchr"，唯一能命令攻击的方式）。每个发宠物那条 NPC 动作（0x4a7df0 "cdss" 0x41 + 名字；这里是宠物
// 上的 `C_NPCAction`）。 - 宠物的 HP 是 `S_HpMeter` 的百分比（服务器不发宠物的等级/经验/饥饿：美术上 NAME / LEVEL / Exp MP / State / Hunger 那些字段空着
// ）。包（1351，窗口第二变体的 0x547）打开宠物的背包。未核实：名字与血条的位置（在美术上估的）、US 客户端对被驯服的宠物用两个 ctor 变体的哪个（本分支宠物与召唤都显示这个）、提示（文本 884..892）。
namespace {

struct PetBtn { u32 img; int x, y; const char* accion; int tip; };
constexpr PetBtn PET_BTNS[] = {{1183, 45, 180, "aggressive", 884}, {1185, 79, 180, "defensive", 888}, {1193, 113, 180, "stay", 887},
                               {1187, 45, 214, "extend", 889},     {1179, 79, 214, "alert", 890},     {1191, 113, 214, "attackchr", 892}};
constexpr u32 IMG_PET_BG = 1169, IMG_PET_FRAME = 1170, IMG_PET_ORN = 1171, IMG_PET_CLOSE = 1177, IMG_PET_BAG = 1351;

}  // 匿名命名空间结束

// 原版宠物窗口是否打开。
bool mascota_orig_abierta(const App& a) { return !a.cfg.ui_simple && a.ventana_mascota && !a.mascotas.empty(); }

// 原版宠物窗口的矩形。
Rect rect_mascota_orig(const App& a) {
    const RegionAtlas f = a.g ? a.g->img(IMG_PET_FRAME) : RegionAtlas{};
    return {16, 60, f.w, f.h};
}

// 绘制原版宠物窗口。
void dibujar_mascota_orig(App& a) {
    if (!mascota_orig_abierta(a)) return;
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    arrastrar_ventana(a, IdVentana::MASCOTA);
    const Rect r = rect_ventana(a, IdVentana::MASCOTA);
    if (a.mascota_activa >= a.mascotas.size()) a.mascota_activa = 0;
    const Mascota& m = a.mascotas[a.mascota_activa];
    const u64 kt = clave_orden(CAPA_UI_TEXTO, 16), ko = clave_orden(CAPA_UI, 15), kc = clave_orden(CAPA_UI, 16);
    if (draw_original_frame(a, r.x, r.y, IMG_PET_BG, 7, 7, IMG_PET_FRAME, 165, 17) || e.escape) {
        a.ventana_mascota = false;
        e.escape = false;
        return;
    }
    (void)IMG_PET_CLOSE;
    g.gpu().dibujar(g.img(IMG_PET_ORN), r.x - 2, r.y + 11, ko);
    const TablaObjetos& o = a.mundo.objetos;
    const Slot s = o.buscar(m.id);
    char nombre[128];
    const size_t n = expandir_desc(a.desc, s != SIN_SLOT ? texto(a.mundo, o.col<O_NOMBRE>()[s]) : std::string_view(m.nombre), nombre, sizeof nombre);
    if (a.mascotas.size() > 1 && ui::sobre(e, r.x + 20, r.y + 34, 140, ALTO_GLIFO + 4) && e.clic) a.mascota_activa = (a.mascota_activa + 1) % a.mascotas.size();
    g.texto_sombra({nombre, n}, static_cast<float>(r.x + 62), static_cast<float>(r.y + 38), kt, rgba(255, 255, 254));
    const u8 hp = s != SIN_SLOT ? o.col<O_HP>()[s] : 0xFF;
    if (hp <= 100) {
        RegionAtlas fill = g.img(1173);
        const int full = fill.w;
        fill.w = static_cast<u16>(full * hp / 100);
        if (fill.w > 0) g.gpu().dibujar(fill, r.x + 53, r.y + 70, kc);
    }
    for (const PetBtn& b : PET_BTNS) {
        if (draw_original_button(a, r.x + b.x, r.y + b.y, b.img, b.img + 1) && s != SIN_SLOT) enviar(a, cmd::accion_npc(a.op, m.id, b.accion));
    }
    if (draw_original_button(a, r.x + 73, r.y + 135, IMG_PET_BAG, IMG_PET_BAG + 1)) enviar(a, cmd::inventario_mascota(a.op, m.id));
}

// 绘制宠物列表（新界面）。
void dibujar_mascotas(App& a) {
    Graficos& g = *a.g;
    const EntradaFrame& e = a.entrada;
    const u64 kf = clave_orden(CAPA_UI, 4), kt = clave_orden(CAPA_UI_TEXTO, 4);
    const TablaObjetos& o = a.mundo.objetos;
    int y = y_lista(a);
    for (size_t i = 0; a.cfg.ui_simple && i < a.mascotas.size(); ++i, y += FILA) {  // 原版界面：宠物窗口
        const Mascota& m = a.mascotas[i];
        const Slot s = o.buscar(m.id);
        const int x = 4, w_nombre = ANCHO_LISTA - BOTON - 4;
        const bool encima = ui::sobre(e, x, y, w_nombre, FILA - 2);
        g.gpu().rectangulo(x, y, w_nombre, FILA - 2, kf, encima ? rgba(60, 50, 35, 220) : rgba(20, 18, 15, 190));
        // 血，如果服务器发了（`S_HpMeter`：% 或 0xFF 未知）。
        const u8 hp = s != SIN_SLOT ? o.col<O_HP>()[s] : 0xFF;
        if (hp <= 100) g.gpu().rectangulo(x, y + FILA - 4, w_nombre * hp / 100, 2, kf + (1ull << 24), rgba(220, 50, 40));
        // 世界里对象的名字（"$N" 已译）；`S_PetCtrlMenu` 带的是服务器语言那份。
        char nombre[128];
        const size_t n = expandir_desc(a.desc, s != SIN_SLOT ? texto(a.mundo, o.col<O_NOMBRE>()[s]) : std::string_view(m.nombre),
                                       nombre, sizeof nombre);
        g.texto({nombre, n}, static_cast<float>(x + 5), static_cast<float>(y + 3), kt,
                s != SIN_SLOT ? ui::COLOR_TEXTO : rgba(130, 120, 100));  // 灰色：不在视野内
        if (encima && e.clic) enviar(a, cmd::hablar_npc(a.op, m.id));
        if (ui::boton_texto(g, e, "Bag", x + w_nombre + 4, y, BOTON, FILA - 2)) enviar(a, cmd::inventario_mascota(a.op, m.id));
    }
    if (a.mascota_eligiendo)
        g.texto_sombra("Choose the pet's target", static_cast<float>(e.mx + 14), static_cast<float>(e.my + 4),
                       clave_orden(CAPA_ARRASTRE, 1), rgba(255, 230, 120));
    if (a.marca_objetivo && e.ahora_ms >= a.fin_marca) a.marca_objetivo = 0;
}

}  // lin 命名空间结束
