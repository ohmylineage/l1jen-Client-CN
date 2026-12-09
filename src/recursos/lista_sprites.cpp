// 纯文本精灵表：用户自己客户端的（台版 `TW13032701.txt`，或解密后的 `list.spz`）。不随发行：从安装读（见 `app.cpp`）。 `<数量> <a> <b>` 或 `S<数量> <a> <b>`：头，
// 忽略 `#<gfx> <subsprites>[=<文件 gfx>][$] <名字>`：每个 gfx 一条，'#' 在行首 `<id>.<名字>(<dir> <n>,<sub>.<frame>:<ticks>[后缀] …)`：
// 动作（id < 100 或 >= 121） `<id>.<名字>(<值> …)`：属性（100–120）：101 影、102 类型、104 属性、109 "n gfx" 下一个图形、110 速度、111 步长、105 "n g
// fx…" 衣服 贴在帧上的后缀：! 命中，[N 或 <N 声音；]N ^ > { } 忽略。格式会变（制表符、空格或没有；一行多个动作；"1 10.8.9:4" 代 "1 10,8.9:4"），所以走 token 不走行。帧同
//  `sprite_table.txt`（文件最后一帧在前），所以死亡也要旋转（`poner_cadaver_al_final`）。读法取自 fxd0h/lineage-cliente 分支（`lista_sprites.cpp
// `）。
#include <cstring>
#include "plataforma/archivo_mapeado.h"
#include "recursos/tabla_sprites.h"

namespace lin {

namespace {

// 是不是数字字符。
bool es_digito(char c) { return c >= '0' && c <= '9'; }
// 是不是空白字符。
bool es_espacio(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

struct Lector {
    const char* p;
    const char* fin;

    // 当前位置是不是数字。
    bool digito() const { return p < fin && es_digito(*p); }
    // 跳过空白。
    void saltar_espacios() {
        while (p < fin && es_espacio(*p)) ++p;
    }
    // 读一个无符号数字。
    int numero() {
        int v = 0;
        while (p < fin && es_digito(*p)) v = v * 10 + (*p++ - '0');
        return v;
    }
    // 读一个可带正负号的数字。
    int numero_con_signo() {
        saltar_espacios();
        const bool neg = p < fin && *p == '-';
        if (neg) ++p;
        const int v = numero();
        return neg ? -v : v;
    }
};

// 文本里的一条（一个 gfx），合并之前的样子。
struct Entrada {
    GfxId gfx = 0;
    GfxId archivos = 0;
    i16 sombra = -1;
    u8 tipo = 0;
    u16 atributos = 0;
    GfxId siguiente = 0;
    bool zancada = false;
    bool flash = false;  // attribute 109 type 2
    GfxId morfo = 0;  // attribute 113
    std::vector<RectTransparencia> transp;  // attribute 100
    std::vector<GfxId> ropa;
    std::vector<std::pair<u8, RangoAccion>> acciones;  // 动作 id → `frames` 里的区间
    std::vector<FrameAccion> frames;
};

// 一个动作身体的帧（"1 8,0.0:2 0.1:2<478 …"）；`r.primer` 索引 `frames`。
void leer_accion(Lector c, std::vector<FrameAccion>& frames, RangoAccion& r) {
    c.saltar_espacios();
    r.direccional = static_cast<u8>(c.numero());
    c.saltar_espacios();
    c.numero();  // 声明了多少不管：以实际帧数为准
    if (c.p < c.fin && !es_espacio(*c.p)) ++c.p;  // ','（或落单的 '.'）
    for (;;) {
        c.saltar_espacios();
        if (!c.digito()) break;
        FrameAccion f{};
        f.sonido = -1;
        f.sub = static_cast<u16>(c.numero());
        if (c.p >= c.fin || *c.p != '.') break;
        ++c.p;
        f.frame = static_cast<u16>(c.numero());
        if (c.p >= c.fin || *c.p != ':') break;
        ++c.p;
        f.duracion = static_cast<u8>(c.numero());
        while (c.p < c.fin && !es_espacio(*c.p)) {
            const char s = *c.p++;
            const bool con_numero = s == '[' || s == '<' || s == ']' || s == '^' || s == '>' || s == '{' || s == '}';
            if (s == '!') f.impacto = true;
            else if (con_numero) {
                const bool hay = c.digito();
                const int n = c.numero();
                if (hay && (s == '<' || s == '[' || s == '^'))
                    agregar_sonido(f, s == '<' ? SONIDO_SOLAPA : s == '[' ? SONIDO_UNICO : SONIDO_DISTANCIA, n);
                else if (hay && s == ']') f.efecto = static_cast<u16>(n);  // "{" 和 "}"（较新的客户端）直接跳过
            }
        }
        frames.push_back(f);
        ++r.cantidad;
    }
}

// 一条里 "<id>.<名字>(<体>)" 的 token（头里数字之后的东西）。
void leer_entrada(const char* p, const char* fin, Entrada& e) {
    u8 velocidad = 24;
    while (p < fin) {
        // token 在文本开头或空格后以数字开头，且后面跟一个 '.'。
        if (!es_digito(*p) || (p[-1] != '\n' && !es_espacio(p[-1]))) { ++p; continue; }
        Lector c{p, fin};
        const int id = c.numero();
        if (c.p >= fin || *c.p != '.') { p = c.p; continue; }
        const char* q = c.p;
        while (q < fin && *q != '(' && *q != '\n') ++q;
        if (q >= fin || *q != '(') { p = c.p; continue; }
        const char* cuerpo = q + 1;
        const char* cierre = cuerpo;
        while (cierre < fin && *cierre != ')' && *cierre != '\n') ++cierre;
        Lector b{cuerpo, cierre};
        if (id < 100 || id >= 121) {
            if (id < 256) {
                RangoAccion r{static_cast<u32>(e.frames.size()), 0, 0, velocidad};
                leer_accion(b, e.frames, r);
                if (id == ACC_MORIR) poner_cadaver_al_final(e.frames, r);
                if (r.cantidad > 0) e.acciones.emplace_back(static_cast<u8>(id), r);
            }
        } else {
            switch (id) {
            case 100: {
                const int n = b.numero_con_signo();
                for (int i = 0; i < n && i < 16; ++i) {
                    RectTransparencia r{};
                    r.x1 = static_cast<i16>(b.numero_con_signo());
                    r.y1 = static_cast<i16>(b.numero_con_signo());
                    r.x2 = static_cast<i16>(b.numero_con_signo());
                    r.y2 = static_cast<i16>(b.numero_con_signo());
                    e.transp.push_back(r);
                }
                break;
            }
            case 101: e.sombra = static_cast<i16>(b.numero_con_signo()); break;
            case 102: e.tipo = static_cast<u8>(b.numero_con_signo()); break;
            case 104: e.atributos = static_cast<u16>(b.numero_con_signo()); break;
            case 109: {
                e.flash = b.numero_con_signo() == 2;
                const int g = b.numero_con_signo();
                e.siguiente = static_cast<GfxId>(g > 0 && g < 0xFFFF ? g : 0);
                break;
            }
            case 113: {
                const int g = b.numero_con_signo();
                e.morfo = static_cast<GfxId>(g > 0 && g < 0xFFFF ? g : 0);
                break;
            }
            case 111: e.zancada = b.numero_con_signo() != 0; break;
            case 105: {
                const int n = b.numero_con_signo();
                for (int i = 0; i < n && i < 16; ++i) {
                    const int g = b.numero_con_signo();
                    if (g > 0 && g < 0xFFFF) e.ropa.push_back(static_cast<GfxId>(g));
                }
                break;
            }
            case 110: {
                const int n = b.numero_con_signo();
                velocidad = static_cast<u8>(n > 0 && n < 256 ? n : 24);
                break;
            }
            default: break;
            }
        }
        p = cierre < fin ? cierre + 1 : fin;
    }
}

// 把一条与安装的 `.spr` 比对。选文件 gfx（别名，或别名没文件就用 gfx 自己），去掉在某个会画的方向上缺图的帧。变空的动作去掉。这条一个文件都没有返回 false。
bool validar_entrada(Entrada& e, const ContadorFrames& contador, bool& recortada) {
    std::vector<std::pair<u32, u32>> cache;  // (gfx 来自文件 << 16 | 子号) → 图片数量
    auto cuenta = [&](GfxId g, u16 sub) {
        const u32 k = (static_cast<u32>(g) << 16) | sub;
        for (const auto& [kk, n] : cache)
            if (kk == k) return n;
        const u32 n = contador(g, sub);
        cache.emplace_back(k, n);
        return n;
    };
    // `g` 有这条动作会用到的任何一个文件吗？
    auto tiene_archivos = [&](GfxId g) {
        for (const auto& [id, r] : e.acciones)
            for (u32 i = 0; i < r.cantidad; ++i) {
                const FrameAccion& f = e.frames[r.primer + i];
                for (u16 d = 0; d < (r.direccional ? 8 : 1); ++d)
                    if (cuenta(g, static_cast<u16>(f.sub + d)) > 0) return true;
            }
        return false;
    };
    if (!tiene_archivos(e.archivos)) {
        if (e.archivos == e.gfx || !tiene_archivos(e.gfx)) return false;
        e.archivos = e.gfx;
    }
    std::vector<FrameAccion> nuevos;
    std::vector<std::pair<u8, RangoAccion>> acciones;
    for (auto& [id, r] : e.acciones) {
        RangoAccion n = r;
        n.primer = static_cast<u32>(nuevos.size());
        n.cantidad = 0;
        for (u32 i = 0; i < r.cantidad; ++i) {
            const FrameAccion& f = e.frames[r.primer + i];
            bool ok = true, alguno = false;
            for (u16 d = 0; d < (r.direccional ? 8 : 1); ++d) {
                const u32 c = cuenta(e.archivos, static_cast<u16>(f.sub + d));
                alguno |= c > 0;
                if (c > 0 && f.frame >= c) ok = false;  // 某个方向的文件缺失不算这一帧的错
            }
            if (ok && alguno) {
                nuevos.push_back(f);
                ++n.cantidad;
            }
        }
        if (n.cantidad != r.cantidad) recortada = true;
        if (n.cantidad > 0) acciones.emplace_back(id, n);
    }
    e.frames = std::move(nuevos);
    e.acciones = std::move(acciones);
    return !e.acciones.empty();
}

}  // 匿名命名空间结束

bool TablaSprites::fusionar_lista(std::string_view texto, ResumenLista& resumen, const ContadorFrames* contador) {
    const size_t gfx_tabla = alias_.size();  // sprite_table.txt 里已有的 gfx（含或不含动作）
    const char* p = texto.data();
    const char* fin = p + texto.size();
    // 每条以 '#' 加一个数字的行开头。
    auto inicio_entrada = [&](const char* q) { return *q == '#' && q + 1 < fin && es_digito(q[1]); };
    while (p < fin && !inicio_entrada(p)) {
        const char* nl = static_cast<const char*>(std::memchr(p, '\n', fin - p));
        p = nl ? nl + 1 : fin;
    }
    while (p < fin) {
        const char* sig = p + 1;
        for (;;) {
            const char* nl = static_cast<const char*>(std::memchr(sig, '\n', fin - sig));
            if (!nl) { sig = fin; break; }
            sig = nl + 1;
            if (sig < fin && inicio_entrada(sig)) break;
        }
        Lector c{p + 1, sig};
        Entrada e;
        e.gfx = static_cast<GfxId>(c.numero());
        e.archivos = e.gfx;
        c.saltar_espacios();
        c.numero();  // 子 sprite 的数量
        if (c.p < c.fin && *c.p == '=') {
            ++c.p;
            e.archivos = static_cast<GfxId>(c.numero());
        }
        leer_entrada(c.p, sig, e);
        if (e.gfx >= alias_.size()) {
            const size_t n = static_cast<size_t>(e.gfx) + 1;
            for (size_t g = alias_.size(); g < n; ++g) alias_.push_back(static_cast<GfxId>(g));
            sombra_.resize(n, -1);
            tipo_.resize(n, 0);
            atributos_.resize(n, 0);
            siguiente_.resize(n, 0);
            zancada_.resize(n, false);
            ropa_.resize(n);
        }
        if (e.acciones.empty()) {
            // 没有动作（地面物品、对象）：`sprite_table.txt` 没有这个 gfx 时它们的属性。类型决定，比如地面物品点一下捡。别名只在有文件时才用。
            if (e.gfx >= gfx_tabla) {
                if (!contador || (*contador)(e.archivos, 0) > 0) alias_[e.gfx] = e.archivos;
                sombra_[e.gfx] = e.sombra;
                tipo_[e.gfx] = e.tipo;
                atributos_[e.gfx] = e.atributos;
                siguiente_[e.gfx] = e.siguiente;
                zancada_[e.gfx] = e.zancada;
                ropa_[e.gfx] = e.ropa;
                if (e.morfo) morfo_.poner(e.gfx, e.morfo);
                if (e.flash) flash_.poner(e.gfx, 1);
                poner_transparencia(e.gfx, e.transp);
                ++resumen.atributos;
            } else {
                ++resumen.omitidos;
            }
        } else {
            // 只有 `sprite_table.txt` 没有的 gfx：列表可能来自更新的客户端，它给已有 gfx 的行可能指名我们没有的帧或动作。
            bool existia = false;
            for (u64 a = 0; a < 256 && !existia; ++a) existia = indice_.buscar((static_cast<u64>(e.gfx) << 8) | a);
            if (existia) {
                ++resumen.reemplazados;  // 以 sprite_table.txt 的为准
                p = sig;
                continue;
            }
            if (contador) {
                bool recortada = false;
                const GfxId pedido = e.archivos;
                const bool ok = validar_entrada(e, *contador, recortada);
                if (!ok || e.archivos != pedido) ++resumen.sin_archivo;
                if (!ok) {
                    ++resumen.omitidos;
                    p = sig;
                    continue;
                }
                if (recortada) ++resumen.recortados;
            }
            ++resumen.nuevos;
            alias_[e.gfx] = e.archivos;
            sombra_[e.gfx] = e.sombra;
            tipo_[e.gfx] = e.tipo;
            atributos_[e.gfx] = e.atributos;
            siguiente_[e.gfx] = e.siguiente;
            zancada_[e.gfx] = e.zancada;
            ropa_[e.gfx] = e.ropa;
            if (e.morfo) morfo_.poner(e.gfx, e.morfo);
                if (e.flash) flash_.poner(e.gfx, 1);
                poner_transparencia(e.gfx, e.transp);
            const u32 base = static_cast<u32>(frames_.size());
            frames_.insert(frames_.end(), e.frames.begin(), e.frames.end());
            for (auto& [id, r] : e.acciones) {
                r.primer += base;
                indice_.poner((static_cast<u64>(e.gfx) << 8) | id, static_cast<u32>(rangos_.size()));
                rangos_.push_back(r);
            }
        }
        p = sig;
    }
    return resumen.nuevos + resumen.reemplazados > 0;
}

bool TablaSprites::fusionar_lista_archivo(const std::string& ruta, ResumenLista& resumen,
                                          const ContadorFrames* contador) {
    std::vector<u8> t;
    return leer_archivo(ruta, t) &&
           fusionar_lista({reinterpret_cast<const char*>(t.data()), t.size()}, resumen, contador);
}

}  // lin 命名空间结束
