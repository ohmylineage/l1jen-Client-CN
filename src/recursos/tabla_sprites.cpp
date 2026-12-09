#include <algorithm>
#include <cctype>
#include "plataforma/archivo_mapeado.h"
#include "recursos/tabla_sprites.h"

namespace lin {

namespace {

// 记录上的整数读法，容忍格式里奇怪的分隔符。
struct Cursor {
    const char* p;
    const char* fin;

    // 跳过空白。
    void saltar_espacios() {
        while (p < fin && std::isspace(static_cast<u8>(*p))) ++p;
    }
    // 当前位置是不是数字。
    bool hay_numero() {
        saltar_espacios();
        return p < fin && (std::isdigit(static_cast<u8>(*p)) || (*p == '-' && p + 1 < fin && std::isdigit(static_cast<u8>(p[1]))));
    }
    // 读一个整数。
    int numero() {
        saltar_espacios();
        int signo = 1, v = 0;
        if (p < fin && *p == '-') { signo = -1; ++p; }
        while (p < fin && std::isdigit(static_cast<u8>(*p))) v = v * 10 + (*p++ - '0');
        return signo * v;
    }
    // 贴在后缀上的数字（"4<41"、"3[250"）：只要后面不带空格的那些数字。单独的后缀（"4>"、"6!"）不带数字，不能吃掉下一帧的。
    int numero_pegado() {
        int v = 0;
        while (p < fin && std::isdigit(static_cast<u8>(*p))) v = v * 10 + (*p++ - '0');
        return v;
    }
    // 前进到下一个数字（同 l1j-client 解析器帧间字段的做法）。
    void hasta_digito() {
        while (p < fin && !std::isdigit(static_cast<u8>(*p))) ++p;
    }
};

}  // 匿名命名空间结束

// 表里每个动作是旋转列出的：它的第一条是精灵文件的最后一帧，其余是 0..n−2。循环里无所谓，但原样播的死亡从躺下开始、起来又倒，停在倒数第二个姿势（1709 行死亡里 1556 行是这样，比如 Ogre 1020：6,0..
// 5）。把那条开头的移到最后，倒下就走 0..n−1 并停在尸体姿势。
void poner_cadaver_al_final(std::vector<FrameAccion>& frames, const RangoAccion& r) {
    if (r.cantidad < 3) return;
    FrameAccion* f = &frames[r.primer];
    for (u32 i = 1; i < r.cantidad; ++i)
        if (f[i].sub != f[0].sub || f[i].frame >= f[0].frame) return;
    std::rotate(f, f + 1, f + r.cantidad);
}

// 从文本内容加载 sprite 表。
bool TablaSprites::cargar(const std::vector<u8>& texto) {
    frames_.clear();
    rangos_.clear();
    indice_.limpiar();
    alias_.clear();
    sombra_.clear();
    tipo_.clear();
    atributos_.clear();
    siguiente_.clear();
    zancada_.clear();
    ropa_.clear();
    morfo_.limpiar();
    flash_.limpiar();
    transp_.limpiar();
    rects_transp_.clear();
    gfx_de_tabla_ = 0;
    const char* p = reinterpret_cast<const char*>(texto.data());
    const char* fin = p + texto.size();
    if (p < fin) ++p;  // 文件第一个字节不属于记录 0
    for (GfxId gfx = 0; p < fin; ++gfx) {
        const char* fin_reg = static_cast<const char*>(std::memchr(p, 0, fin - p));
        if (!fin_reg) fin_reg = fin;
        Cursor c{p, fin_reg};
        alias_.push_back(gfx);
        sombra_.push_back(-1);
        tipo_.push_back(0);
        atributos_.push_back(0);
        siguiente_.push_back(0);
        zancada_.push_back(false);
        ropa_.emplace_back();
        bool con_filas = false;
        u8 velocidad = 24;  // "110 N"：对同一记录的后续动作都有效
        c.numero();  // 子 sprite 的数量
        if (c.p < c.fin && *c.p == '=') {
            ++c.p;
            alias_.back() = static_cast<GfxId>(c.numero());
        }
        while (c.hay_numero()) {
            int v = c.numero();
            switch (v) {
            case 100: {  // 透视矩形：n × (x1, y1, x2, y2)
                int n = c.numero();
                std::vector<RectTransparencia> rs;
                for (int i = 0; i < n && c.hay_numero(); ++i) {
                    RectTransparencia r{};
                    r.x1 = static_cast<i16>(c.numero());
                    r.y1 = static_cast<i16>(c.numero());
                    r.x2 = static_cast<i16>(c.numero());
                    r.y2 = static_cast<i16>(c.numero());
                    rs.push_back(r);
                }
                poner_transparencia(gfx, std::move(rs));
                break;
            }
            case 101: sombra_.back() = static_cast<i16>(c.numero()); break;
            case 102: tipo_.back() = static_cast<u8>(c.numero()); break;
            case 104: atributos_.back() = static_cast<u16>(c.numero()); break;
            case 111: zancada_.back() = c.numero() != 0; break;
            case 113:  // 变身效果：对象变成这个样子时出现的 gfx
                if (const int g = c.numero(); g > 0 && g < 0xFFFF) morfo_.poner(gfx, static_cast<u32>(g));
                break;
            case 103: case 108: case 112: case 114: c.numero(); break;
            case 105: {  // 衣服：叠在身体上绘制的 n 个 gfx
                int n = c.numero();
                for (int i = 0; i < n && c.hay_numero(); ++i) ropa_.back().push_back(static_cast<GfxId>(c.numero()));
                break;
            }
            case 106: break;
            case 107: c.numero(); c.numero(); break;
            case 109: {  // "109 n gfx"：结束时（投掷物落地时）接着放这个图；-1 表示没有
                if (c.numero() == 2) flash_.poner(gfx, 1);
                int g = c.numero();
                siguiente_.back() = static_cast<GfxId>(g > 0 && g < 0xFFFF ? g : 0);
                break;
            }
            case 110: {
                int n = c.numero();
                velocidad = static_cast<u8>(n > 0 && n < 256 ? n : 24);
                break;
            }
            default: {
                if (c.p < c.fin && *c.p == '=') {  // 动作别名，指向另一个动作：未使用
                    ++c.p;
                    c.numero();
                    break;
                }
                int dir = c.numero();
                c.hasta_digito();
                int n = c.numero();
                RangoAccion r{static_cast<u32>(frames_.size()), 0, static_cast<u8>(dir), velocidad};
                for (int i = 0; i < n && c.p < c.fin; ++i) {
                    FrameAccion f{};
                    f.sonido = -1;
                    f.sub = static_cast<u16>(c.numero());
                    c.hasta_digito();
                    f.frame = static_cast<u16>(c.numero());
                    c.hasta_digito();
                    f.duracion = static_cast<u8>(c.numero());
                    while (c.p < c.fin && !std::isspace(static_cast<u8>(*c.p))) {  // 后缀
                        char s = *c.p++;
                        if (s == '!') f.impacto = true;
                        else if (s == '<' || s == '[' || s == '^') {
                            const char* antes = c.p;
                            const int id = c.numero_pegado();
                            if (c.p != antes)
                                agregar_sonido(f, s == '<' ? SONIDO_SOLAPA : s == '[' ? SONIDO_UNICO : SONIDO_DISTANCIA, id);
                        } else if (s == ']') f.efecto = static_cast<u16>(c.numero_pegado());
                        else if (s == '>' || s == '{' || s == '}') c.numero_pegado();  // flag / 新客户端的标记：跳过
                    }
                    frames_.push_back(f);
                    ++r.cantidad;
                }
                if (v == ACC_MORIR) poner_cadaver_al_final(frames_, r);
                if (v >= 0 && v < 256 && r.cantidad > 0) {
                    indice_.poner((static_cast<u64>(gfx) << 8) | static_cast<u64>(v), static_cast<u32>(rangos_.size()));
                    rangos_.push_back(r);
                    con_filas = true;
                }
            }
            }
        }
        if (con_filas) ++gfx_de_tabla_;
        p = fin_reg + 1;
    }
    return !rangos_.empty();
}

// 从文件加载 sprite 表。
bool TablaSprites::cargar_archivo(const std::string& ruta) {
    std::vector<u8> t;
    return leer_archivo(ruta, t) && cargar(t);
}

// 查某个 gfx 的某个动作。
const RangoAccion* TablaSprites::accion(GfxId gfx, u8 accion) const {
    const u32* i = indice_.buscar((static_cast<u64>(gfx) << 8) | accion);
    return i ? &rangos_[*i] : nullptr;
}

// 这个动作一共多少 tick。
u32 TablaSprites::ticks(const RangoAccion& r) const {
    u32 t = 0;
    for (u32 i = 0; i < r.cantidad; ++i) t += frames_[r.primer + i].duracion;
    return t;
}

// 从动作开始到命中帧的毫秒数。
u32 TablaSprites::ms_hasta_impacto(GfxId gfx, u8 acc) const {
    const RangoAccion* r = accion(gfx, acc);
    if (!r) return SIN_IMPACTO;
    u32 antes = 0;
    for (u32 i = 0; i < r->cantidad; ++i) {
        if (frames_[r->primer + i].impacto) return antes * 1000 / r->velocidad;
        antes += frames_[r->primer + i].duracion;
    }
    return SIN_IMPACTO;
}

// 整个动作的时长（毫秒）。
u32 TablaSprites::duracion_ms(GfxId gfx, u8 acc) const {
    const RangoAccion* r = accion(gfx, acc);
    return r ? ticks(*r) * 960 / r->velocidad : 0;
}

// 按已过时间算当前该显示哪一帧。
const FrameAccion& TablaSprites::frame_en(const RangoAccion& r, u64 transcurrido, bool& termino, u64 ciclo_ms,
                                          bool bucle) const {
    u64 total = ticks(r);
    // tick 时间：n tick 的一帧在 exe 里 n * 1000 / 节拍 ms（`list.spz` 加载 0x440ba8..0x440bb5）。服务器的边界（`duracion_ms`）保留它 `spr_ac
    // tion` 表里的 960。
    u64 t = ciclo_ms > 0 ? transcurrido * total / ciclo_ms : transcurrido * r.velocidad / 1000;
    termino = t >= total;
    if (termino && !bucle) {
        for (u32 i = r.cantidad; i-- > 0;)  // 最后一个可见帧（时长 > 0）
            if (frames_[r.primer + i].duracion > 0) return frames_[r.primer + i];
        return frames_[r.primer + r.cantidad - 1];
    }
    t = total ? t % total : 0;
    for (u32 i = 0; i < r.cantidad; ++i) {
        u64 d = frames_[r.primer + i].duracion;  // 时长为 0 的帧是瞬时的：不显示
        if (t < d) return frames_[r.primer + i];
        t -= d;
    }
    return frames_[r.primer];
}

}  // lin 命名空间结束
