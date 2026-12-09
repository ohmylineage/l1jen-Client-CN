// 精灵动作表（等同原版的 `list.spr`）。本安装只有 `list.enx`（加密，格式未知），所以用 l1j-client 的 `datos/sprite_table.txt`（GPLv3）。记录用 \0 分隔，每个 g
// fx 一条："<subsprites>[=<文件 gfx>]"，然后 "<n> …" 条目： - 100–114：属性（101 影、102 类型、104 属性…）。"110 N" 设记录里后面动作的速度：一个 tick 是 4
// 0 × 24 / N ms（N 默认 24，即 40 ms），同服务器 `spr_actions` 的公式（frame_count × 40 × 24 / frame_rate）。 - 其他 n：动作 n："<n> <dir>
//  <frames>"，以及 frames × "<sub> <frame> <时长>[后缀]"，后缀 !（命中）、[n / <n（声音）、] ^ > { n（其他）。一帧用文件 "<文件 gfx>-<sub + heading
// >.spr" 的 <frame> 画。数据驱动设计：所有动作的所有帧放一个数组，一个哈希表 (gfx, 动作) → 范围。
#pragma once
#include <functional>
#include <span>
#include <string>
#include <string_view>
#include <vector>
#include "core/mapa_hash.h"
#include "recursos/modo_mezcla.h"

namespace lin {

struct FrameAccion {
    u16 sub;  // 基础子 sprite（带方向的动作再叠加朝向）
    u16 frame;  // 在 .spr 里的帧号
    u8 duracion;  // 以 tick 计
    bool impacto;  // 后缀 "!"：这一帧命中目标
    i16 sonido;  // 第一个音效 id，没有为 -1（后缀 "<N"、"[N"、"^N"；每帧最多 3 个，见 agregar_sonido）
    i16 sonido_mas[2];  // 第二、第三个音效 id（每帧最多 3 个，每次显示该帧时随机选一个）
    u8 modo_sonido[3];  // 每个 id 的 ModoSonido
    u8 n_sonidos;
    u16 efecto;  // 后缀 "]N"：显示这一帧时生成图形 N（尘土、火花…）；0 = 没有
};

// 帧的声音后缀（S3EP1U）："<N" 可以与自己重叠，"[N" 只在没在响时才开始，"^N" 按到听者的距离缩放。
enum ModoSonido : u8 { SONIDO_SOLAPA = 0, SONIDO_UNICO = 1, SONIDO_DISTANCIA = 2 };

// 给一帧追加一个音效（最多 3 个）。
inline void agregar_sonido(FrameAccion& f, ModoSonido modo, int id) {
    if (f.n_sonidos >= 3) return;
    if (f.n_sonidos == 0) f.sonido = static_cast<i16>(id);
    else f.sonido_mas[f.n_sonidos - 1] = static_cast<i16>(id);
    f.modo_sonido[f.n_sonidos++] = modo;
}

struct RangoAccion {
    u32 primer;
    u16 cantidad;
    u8 direccional;
    u8 velocidad;  // "110 N" 生效（默认 24）：一个 tick 为 960 / 速度 毫秒
};

// gfx 类型（表属性 102；用 `etc_items` 与 `weapons` 的地面物品 gfx、`npcs` 的怪物与角色核过）。村庄 NPC 是 6 或 12。
enum TipoGfx : u8 { TIPO_CARTEL = 4, TIPO_PERSONAJE = 5, TIPO_ITEM = 9, TIPO_MONSTRUO = 10 };

// 已知动作（L1J 的 `ActionCodes`）。走、攻击、受伤与静止各有一个按武器分的变体：动作 + 武器码（4 剑、11 斧、20 弓…）；死没有。
enum Accion : u8 { ACC_CAMINAR = 0, ACC_ATACAR = 1, ACC_DANADO = 2, ACC_QUIETO = 3, ACC_MORIR = 8 };

// 把死亡行开头那条放到最后（精灵文件最后一帧）；见 `tabla_sprites.cpp`。
void poner_cadaver_al_final(std::vector<FrameAccion>& frames, const RangoAccion& r);

// 把 `list.spz` 并进表的结果。
struct ResumenLista {
    u32 nuevos = 0;  // 原本在 sprite_table.txt 里没有行的 gfx（新加的）
    u32 reemplazados = 0;  // 已在 sprite_table.txt 里的 gfx：保留原样，忽略 list.spz 的行
    u32 omitidos = 0;  // 已经没有动作、或没有任何文件的条目，保持原样
    u32 atributos = 0;  // 新增但没有动作的 gfx（地面物件、道具）：只有类型、阴影、别名…
    u32 sin_archivo = 0;  // 新增但我们的 pak 里缺 sprite 文件（别名）的 gfx：重定向或丢弃
    u32 recortados = 0;  // 新增的 gfx 中因 pak 缺图而丢掉某些帧（或整个动作）的
};

// 属性 100 的矩形：x 以半格为单位（exe 按 2 步进），y 以格为单位，相对对象的格。
struct RectTransparencia {
    i16 x1, y1, x2, y2;
};

// "<gfx>-<sub>.spr" 文件在已加载 pak 里的图数；文件不在为 0。
using ContadorFrames = std::function<u32(GfxId gfx, u16 sub)>;

class TablaSprites {
public:
    bool cargar(const std::vector<u8>& texto);
    bool cargar_archivo(const std::string& ruta);
    // 把纯文本 `list.spz` 并进来（见 `lista_sprites.cpp`）：它的 gfx 替换或加到已加载的。在 `cargar()` 之后调。文本里没有可用条目返回 false。有 `contador` 时
    // 每行都对着我们的精灵 pak 检查（`list.spz` 来自更新的客户端）：指向我们没有的图的帧丢掉，没有文件的别名回到 gfx 自己的文件，一个可画文件都没有的条目被剔除（该 gfx 保留"没有行"的行为）。
    bool fusionar_lista(std::string_view texto, ResumenLista& resumen, const ContadorFrames* contador = nullptr);
    bool fusionar_lista_archivo(const std::string& ruta, ResumenLista& resumen,
                                const ContadorFrames* contador = nullptr);
    // 在 `sprite_table.txt` 里（任何合并之前）至少有一个动作行的 gfx。
    u32 gfx_de_tabla() const { return gfx_de_tabla_; }

    const RangoAccion* accion(GfxId gfx, u8 accion) const;
    // 取第 i 帧。
    const FrameAccion& frame(u32 i) const { return frames_[i]; }
    // 表里没有行的 gfx 的子精灵：文件每 8 个方向一组，第 0 组先；0–7 之外的方向回到 sub 0。
    static u16 sub_sin_fila(u8 dir) { return dir < 8 ? dir : 0; }
    // 这个 gfx 实际用哪个 .spr 文件。
    GfxId gfx_archivos(GfxId gfx) const { return gfx < alias_.size() ? alias_[gfx] : gfx; }
    // 这个 gfx 的阴影大小。
    i16 sombra(GfxId gfx) const { return gfx < sombra_.size() ? sombra_[gfx] : -1; }
    // gfx 类型（属性 102）：地面物品是 `TIPO_ITEM`，`TIPO_MONSTRUO`… 没有就是 0。
    u8 tipo(GfxId gfx) const { return gfx < tipo_.size() ? tipo_[gfx] : 0; }
    // 属性 104 → 混合方式（法术效果与火焰用 screen，火把的盘用 multiply…）。
    ModoMezcla modo(GfxId gfx) const { return gfx < atributos_.size() ? modo_de_atributo(atributos_[gfx]) : ModoMezcla::NORMAL; }
    // 属性 111（步长）：走路是两个半步，动作 0 与动作 4（各自从对方的姿势开始），交替步里播放。Valakas、Antharas、跑得快的 bugbear、狗…
    bool zancada(GfxId gfx) const { return gfx < zancada_.size() && zancada_[gfx]; }
    // 有步长的精灵一步的走路动作（S3EP1U 0x4c6ff0：每对象一个步计数器在 {0, 4} 里选，不管武器状态）：偶数步用 0，奇数步用 4（精灵有的话）。
    u8 accion_caminar(GfxId gfx, u8 paso) const { return paso & 1 && accion(gfx, 4) ? 4 : 0; }
    // 属性 105（衣服）：画在身体上的 gfx，在身体之后、按列表顺序，用身体的子精灵与帧，以及它自己的属性 104（S3EP1U 0x4cbc50 / 0x4cbdb0）。Valakas → 2003。
    std::span<const GfxId> ropa(GfxId gfx) const {
        return gfx < ropa_.size() ? std::span<const GfxId>(ropa_[gfx]) : std::span<const GfxId>{};
    }
    // 属性 109 类型 2（"109.effect(2 x)"）：`S_UseAttackSkill` 造的效果，从它第 3 帧起保持最亮的光。
    bool flash_de_luz(GfxId gfx) const { return flash_.buscar(gfx) != nullptr; }
    // 属性 113（变身效果，S3EP1U 0x488f60）：变成这个 gfx 的对象身上出现的效果 gfx；没有为 0。
    GfxId morfo(GfxId gfx) const {
        const u32* i = morfo_.buscar(gfx);
        return i ? static_cast<GfxId>(*i) : 0;
    }
    // 属性 100（透明触发，S3EP1U）：本地玩家在任何矩形里时（dx、dy = 玩家的格减对象的格）对象按 50% 画。gfx 没登记任何矩形时为 true。
    bool dentro_transparencia(GfxId gfx, int dx, int dy) const {
        const u32* i = transp_.buscar(gfx);
        if (!i) return false;
        for (const RectTransparencia& r : rects_transp_[*i])
            if (dx >= (r.x1 >> 1) && dx <= (r.x2 >> 1) && dy >= r.y1 && dy <= r.y2) return true;
        return false;
    }
    // 这个 gfx 有没有透视矩形。
    bool tiene_transparencia(GfxId gfx) const { return transp_.buscar(gfx) != nullptr; }
    // 属性 109：这个结束后跟着的图形（Energy Bolt 到的时候的爆炸）；没有为 0。
    GfxId siguiente(GfxId gfx) const { return gfx < siguiente_.size() ? siguiente_[gfx] : 0; }
    // 动作总时长 ms（各帧 × 每 tick ms 的和）；不存在为 0。走路时与服务器用的移动速度（L1J 的 `spr_actions`）一致。
    u32 duracion_ms(GfxId gfx, u8 accion) const;
    u32 ticks(const RangoAccion& r) const;  // 各帧时长之和（相当于服务端的 frame_count）
    // 动作开始 `transcurrido_ms` 后的帧（`termino`：一个周期已过）。循环，或 !bucle 时停在最后一帧（死）。`ciclo_ms` > 0 时动作被拉长或缩短到那么长（走路 = 一步）。
    const FrameAccion& frame_en(const RangoAccion& r, u64 transcurrido_ms, bool& termino, u64 ciclo_ms = 0,
                                bool bucle = true) const;
    // 从动作开始到第一个命中帧（"!"）的 ms；没有就是动作的一半。ms from the action start to its "!" frame（帧长 n * 1000 / rate，exe 0x440ba8）；动作
    // 缺或没有 "!" 时是 `SIN_IMPACTO`（exe 那就不让目标受击）。
    static constexpr u32 SIN_IMPACTO = 0xFFFFFFFFu;
    u32 ms_hasta_impacto(GfxId gfx, u8 accion) const;
    // 表里一共有多少 gfx。
    size_t cantidad_gfx() const { return alias_.size(); }

private:
    u32 gfx_de_tabla_ = 0;
    std::vector<FrameAccion> frames_;
    std::vector<bool> zancada_;
    std::vector<std::vector<GfxId>> ropa_;
    std::vector<RangoAccion> rangos_;
    MapaHash indice_;  // (gfx << 8 | 动作) → 在 rangos_ 里的下标
    std::vector<GfxId> alias_;  // 按 gfx：实际用哪个 gfx 的 .spr 文件
    std::vector<i16> sombra_;
    std::vector<u8> tipo_;
    std::vector<u16> atributos_;
    std::vector<GfxId> siguiente_;
    MapaHash transp_;  // gfx → rects_transp_ 里的下标（属性 100），只收有矩形的 gfx
    std::vector<std::vector<RectTransparencia>> rects_transp_;
    // 给某个 gfx 设置透视矩形。
    void poner_transparencia(GfxId gfx, std::vector<RectTransparencia> r) {
        if (r.empty()) return;
        transp_.poner(gfx, static_cast<u32>(rects_transp_.size()));
        rects_transp_.push_back(std::move(r));
    }
    MapaHash flash_;  // gfx → 1 表示该 sprite 的属性 109 是类型 2（闪光效果，RE_ROUND4 第 4 节）
    MapaHash morfo_;  // gfx → 变身效果用的 gfx（属性 113），只收有该属性的
};

}  // lin 命名空间结束
