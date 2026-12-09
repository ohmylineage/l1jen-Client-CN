#include <algorithm>
#include "plataforma/archivo_mapeado.h"
#include "recursos/imagen.h"
#include "ui/ui.h"

namespace lin::ui {

// 指针是否在矩形内。
bool sobre(const EntradaFrame& e, int x, int y, int w, int h) { return e.mx >= x && e.my >= y && e.mx < x + w && e.my < y + h; }

// 按图片编号画一张 UI 图（可分层）。
void imagen(Graficos& g, u32 n, int x, int y, Capa capa) { g.gpu().dibujar(g.img(n), x, y, clave_orden(capa, 0)); }

// 图片按钮：画出 HUD 按钮并返回本帧是否被点。
bool boton(Graficos& g, const EntradaFrame& e, u32 n, int x, int y) {
    RegionAtlas r = g.img(n);
    bool encima = r.valida() && sobre(e, x + r.ox, y + r.oy, r.w, r.h);
    if (encima) {
        RegionAtlas r2 = g.img(n + 1);
        if (r2.valida()) r = r2;
    }
    g.gpu().dibujar(r, x, y, clave_orden(CAPA_UI, 1));
    return encima && e.clic;
}

// 单行文本输入框：显示光标、处理回车/退格/输入，返回是否提交。
bool caja_texto(Graficos& g, const EntradaFrame& e, std::string& valor, int x, int y, int ancho, bool foco,
                bool es_clave, size_t maximo) {
    if (foco) {
        for (int i = 0; i < e.ntexto; ++i) {
            char c = e.texto[i];
            if (c >= 0x20 && c < 0x7F && valor.size() < maximo) valor.push_back(c);
        }
        if (e.retroceso && !valor.empty()) valor.pop_back();
    }
    char buf[64];
    size_t n = valor.size() < sizeof buf - 1 ? valor.size() : sizeof buf - 1;
    for (size_t i = 0; i < n; ++i) buf[i] = es_clave ? '*' : valor[i];
    std::string_view t(buf, n);
    int w = g.texto(t, x, y, clave_orden(CAPA_UI_TEXTO, 0), rgba(255, 255, 254));
    // 同原版的闪烁光标。
    if (foco && (e.ahora_ms / 500) % 2 == 0 && w + 1 < ancho)
        g.gpu().rectangulo(x + w + 1, y, 1, ALTO_GLIFO, clave_orden(CAPA_UI_TEXTO, 0), rgba(255, 255, 254));
    return foco && e.enter;
}

// 纯文字按钮：画底色与文字，返回是否被点。
bool boton_texto(Graficos& g, const EntradaFrame& e, std::string_view t, int x, int y, int w, int h) {
    bool encima = sobre(e, x, y, w, h);
    u64 k = clave_orden(CAPA_UI, 100);  // 在面板之上
    g.gpu().rectangulo(x, y, w, h, k, encima ? rgba(90, 70, 40, 230) : rgba(40, 30, 20, 210));
    g.gpu().rectangulo(x, y, w, 1, k + (1u << 24), rgba(160, 130, 80));
    g.gpu().rectangulo(x, y + h - 1, w, 1, k + (1u << 24), rgba(160, 130, 80));
    int tw = ancho_texto(t.data(), t.size());
    g.texto(t, x + (w - tw) / 2, y + (h - ALTO_GLIFO) / 2, clave_orden(CAPA_UI_TEXTO, 100), rgba(255, 240, 200));
    return encima && e.clic;
}

// 上下箭头按钮（翻页/调整数值用）。
bool boton_flecha(Graficos& g, const EntradaFrame& e, bool arriba, int x, int y, int w, int h) {
    const bool clic = boton_texto(g, e, "", x, y, w, h);
    // 4 行三角（7, 5, 3, 1 px）：字体里没有箭头，"^" 与 "v" 又不像。
    const u64 k = clave_orden(CAPA_UI, 100) + (2u << 24);
    for (int f = 0; f < 4; ++f) {
        const int ancho = 7 - 2 * f, fy = arriba ? y + (h + 4) / 2 - 1 - f : y + (h - 4) / 2 + f;
        g.gpu().rectangulo(x + (w - ancho) / 2, fy, ancho, 1, k, rgba(255, 240, 200));
    }
    return clic;
}

// 画半透明底框（面板/弹窗背景）。
void recuadro(Graficos& g, int x, int y, int w, int h, u8 opacidad) {
    const u32 borde = rgba(150, 130, 90);
    const u64 k = clave_orden(CAPA_UI, 2);
    g.gpu().rectangulo(x, y, w, h, k, rgba(10, 8, 6, opacidad));
    g.gpu().rectangulo(x, y, w, 1, k + (1ull << 24), borde);
    g.gpu().rectangulo(x, y + h - 1, w, 1, k + (1ull << 24), borde);
    g.gpu().rectangulo(x, y, 1, h, k + (1ull << 24), borde);
    g.gpu().rectangulo(x + w - 1, y, 1, h, k + (1ull << 24), borde);
}

// 带边框的输入字段：聚焦时高亮，返回是否提交。
bool campo(Graficos& g, const EntradaFrame& e, std::string& valor, int x, int y, int ancho, bool foco, bool es_clave,
           size_t maximo) {
    g.gpu().rectangulo(x - 4, y - 4, ancho + 8, ALTO_GLIFO + 8, clave_orden(CAPA_UI, 3),
                       foco ? rgba(60, 48, 30, 255) : rgba(30, 24, 16, 255));
    g.gpu().rectangulo(x - 4, y + ALTO_GLIFO + 3, ancho + 8, 1, clave_orden(CAPA_UI, 4), rgba(150, 130, 90));
    return caja_texto(g, e, valor, x, y, ancho, foco, es_clave, maximo);
}

// 下拉选择框：展开列表、选中项，返回本帧是否改变。
bool desplegable(Graficos& g, EntradaFrame& e, std::span<const std::string> opciones, size_t& elegido, bool& abierto, int x,
                 int y, int ancho) {
    const int fila = ALTO_GLIFO + 8;
    const bool sobre_caja = sobre(e, x - 4, y - 4, ancho + 8, fila);
    g.gpu().rectangulo(x - 4, y - 4, ancho + 8, fila, clave_orden(CAPA_UI, 3), abierto || sobre_caja ? rgba(60, 48, 30, 255) : rgba(30, 24, 16, 255));
    g.gpu().rectangulo(x - 4, y + ALTO_GLIFO + 3, ancho + 8, 1, clave_orden(CAPA_UI, 4), rgba(150, 130, 90));
    if (elegido < opciones.size()) g.texto(opciones[elegido], x, y, clave_orden(CAPA_UI_TEXTO, 0), COLOR_TEXTO);
    g.texto("v", x + ancho - 6, y, clave_orden(CAPA_UI_TEXTO, 0), rgba(214, 190, 140));
    bool cambio = false;
    if (abierto) {
        // 列表在 `CAPA_ARRASTRE`，在所有之上：在同级窗口层里，下面控件的文本（设置窗口已经用 31）会浮在它的底上、透过来看见。
        const u32 nivel_antes = g.gpu().nivel_ventana();
        g.gpu().nivel_ventana(0);
        const u64 kf = clave_orden(CAPA_ARRASTRE, 200), kt = clave_orden(CAPA_ARRASTRE, 210);
        const int ly = y - 4 + fila, lh = fila * static_cast<int>(opciones.size());
        g.gpu().rectangulo(x - 5, ly - 1, ancho + 10, lh + 2, kf, rgba(150, 130, 90));
        for (size_t i = 0; i < opciones.size(); ++i) {
            const int fy = ly + fila * static_cast<int>(i);
            const bool encima = sobre(e, x - 4, fy, ancho + 8, fila);
            g.gpu().rectangulo(x - 4, fy, ancho + 8, fila, kf + (1ull << 24),
                               encima ? rgba(90, 70, 40, 255) : i == elegido ? rgba(50, 40, 26, 255) : rgba(20, 16, 11, 255));
            g.texto(opciones[i], x, fy + 4, kt, COLOR_TEXTO);
            if (encima && e.clic) {
                cambio = i != elegido;
                elegido = i;
            }
        }
        g.gpu().nivel_ventana(nivel_antes);
        if (e.clic || e.escape) abierto = false;  // 选择了，或者点到外面
        e.clic = e.escape = false;
    } else if (sobre_caja && e.clic) {
        abierto = true;
        e.clic = false;
    }
    return cambio;
}

// 在宽度 w 内水平居中画文本。
void texto_centrado(Graficos& g, std::string_view t, int x, int y, int w, u32 color) {
    g.texto(t, static_cast<float>(x + (w - ancho_texto(t.data(), t.size())) / 2), static_cast<float>(y),
            clave_orden(CAPA_UI_TEXTO, 0), color);
}

// 画窗口框和标题（原版风格或简易风格），返回关闭按钮是否被点。
bool ventana(Graficos& g, const EntradaFrame& e, bool simple, int x, int y, std::string_view titulo, u8 opacidad) {
    const u8 marco = static_cast<u8>(std::min(255, opacidad + 60));
    constexpr u32 IMG_MARCO = 4131;  // 待办：原版自带的窗口（状态、背包）
    const int w = VENTANA_ANCHO, h = VENTANA_ALTO;
    if (simple) {
        const u32 borde = rgba(150, 130, 90);
        g.gpu().rectangulo(x, y, w, h, clave_orden(CAPA_UI, 10), rgba(10, 8, 6, opacidad));
        g.gpu().rectangulo(x + 1, y + 1, w - 2, ALTO_TITULO - 2, clave_orden(CAPA_UI, 10) + (1ull << 24), rgba(40, 32, 22, marco));
        g.gpu().rectangulo(x, y, w, 1, clave_orden(CAPA_UI, 11), borde);
        g.gpu().rectangulo(x, y + h - 1, w, 1, clave_orden(CAPA_UI, 11), borde);
        g.gpu().rectangulo(x, y, 1, h, clave_orden(CAPA_UI, 11), borde);
        g.gpu().rectangulo(x + w - 1, y, 1, h, clave_orden(CAPA_UI, 11), borde);
        g.texto(titulo, x + 8, y + 6, clave_orden(CAPA_UI_TEXTO, 10), rgba(214, 190, 140));
        g.texto("[x]", x + w - 26, y + 6, clave_orden(CAPA_UI_TEXTO, 10), rgba(255, 255, 254));
    } else {
        // 原版边框内部是透明的：先在后面填。
        g.gpu().rectangulo(x + 6, y + 24, w - 12, h - 30, clave_orden(CAPA_UI, 10), rgba(14, 12, 10, opacidad));
        g.gpu().dibujar(g.img(IMG_MARCO), x, y, clave_orden(CAPA_UI, 11), rgba(255, 255, 255, marco));
        g.texto(titulo, x + 12, y + 8, clave_orden(CAPA_UI_TEXTO, 10), rgba(214, 190, 140));
    }
    // 关闭：边框的 X（或 "[x]"），右上。
    return e.clic && sobre(e, x + w - 28, y + 2, 26, 20);
}

// 竖直滚动条：拖动滑块、点滑道翻页，回写位置。
void barra_scroll(Graficos& g, EntradaFrame& e, BarraScroll& st, int x, int y, int ancho, int alto, u32 total,
                  u32 visibles, u32& pos, u64 clave, bool sobre_lista) {
    if (total <= visibles) {
        st = {};
        pos = 0;
        return;
    }
    const u32 max = total - visibles;
    u32 p = std::min(pos, max);
    if (sobre_lista && e.rueda) p = static_cast<u32>(std::clamp<i64>(static_cast<i64>(p) - e.rueda, 0, max));
    const int flecha = ancho, pista_y = y + flecha, pista_h = alto - 2 * flecha;
    const int pulgar_h = std::max(ancho, pista_h * static_cast<int>(visibles) / static_cast<int>(total));
    const int libre = pista_h - pulgar_h;
    auto pulgar_en = [&](u32 q) { return pista_y + static_cast<int>(static_cast<i64>(libre) * q / max); };
    const bool arriba = boton_flecha(g, e, true, x, y, ancho, flecha);
    const bool abajo = boton_flecha(g, e, false, x, y + alto - flecha, ancho, flecha);
    if (!st.arrastrando) {  // 在箭头上松开滑块不算点箭头
        if (arriba && p > 0) --p;
        if (abajo && p < max) ++p;
    }
    const int pulgar_y = pulgar_en(p);
    const bool en_pulgar = sobre(e, x, pulgar_y, ancho, pulgar_h);
    if (e.pulsado && sobre(e, x, y, ancho, alto)) {
        st.presionada = true;
        if (en_pulgar) {
            st.arrastrando = true;
            st.movido = false;
            st.agarre = e.my - pulgar_y;
            st.my0 = e.my;
        } else if (sobre(e, x, pista_y, ancho, pista_h)) {  // 点滑道：翻一页
            p = e.my < pulgar_y ? (p > visibles ? p - visibles : 0) : std::min(p + visibles, max);
        }
        e.pulsado = false;
    }
    if (st.arrastrando && e.presionado) {
        if (e.my != st.my0) st.movido = true;
        if (st.movido && libre > 0) {
            // 取最近的：`pulgar_en` 向下取整，否则位置会差一行。
            const i64 t = static_cast<i64>(e.my - st.agarre - pista_y);
            p = static_cast<u32>(std::clamp<i64>((t * max + libre / 2) / libre, 0, max));
        }
    }
    const bool activo = st.arrastrando || en_pulgar;
    if (st.presionada && !e.presionado) {
        st = {};
        e.clic = false;
    }
    g.gpu().rectangulo(x, pista_y, ancho, pista_h, clave, rgba(20, 16, 12, 230));
    g.gpu().rectangulo(x, pulgar_en(p), ancho, pulgar_h, clave + (1ull << 24),
                       activo ? rgba(200, 170, 110, 255) : rgba(130, 108, 72, 255));
    pos = p;
}

// 按窗口宽度算出关闭/最小化按钮的 x 坐标。
BotonesBarra botones_barra(int ancho) {
    constexpr int LADO = 18, M = 4;
#ifdef __APPLE__
    return {M, M + LADO + M, LADO};  // [关闭][最小化]，跟 macOS 一致
#else
    // 跨平台：Linux 与 Windows 上没测过。
    return {ancho - LADO - M, ancho - 2 * LADO - 2 * M, LADO};
#endif
}

// 画窗口标题栏：底色、标题文字，拖动时高亮。
void barra_ventana(Graficos& g, const EntradaFrame& e, std::string_view titulo, int x0, int y0, int ancho) {
    g.gpu().rectangulo(x0, y0, ancho, BARRA_VENTANA_ALTO, clave_orden(CAPA_UI, 0), rgba(44, 34, 24));
    texto_centrado(g, titulo, x0, y0 + 7, ancho, COLOR_TITULO);
    const BotonesBarra b = botones_barra(ancho);
    // 只画（点击结果由 `barra_evento` 决定）。
    boton_texto(g, e, "-", x0 + b.minimizar, y0 + 4, b.lado, b.lado);
    boton_texto(g, e, "x", x0 + b.cerrar, y0 + 4, b.lado, b.lado);
}

namespace {

constexpr int BORDE_GRUESO = 6;  // 逻辑点
constexpr int TAM_MIN_W = 320, TAM_MIN_H = 240;

// 值是否落在从 inicio 起、长度 lado 的区间里。
bool en_rango(int v, int inicio, int lado) { return v >= inicio && v < inicio + lado; }

// (gx, gy) 处条上的按钮：1 最小化、2 关闭、0 条上没按钮、−1 在外面。
int boton_bajo(const Gpu& gpu, int gx, int gy) {
    const int ancho = gpu.grid_ancho();
    if (gy < 0 || gy >= BARRA_VENTANA_ALTO || gx < 0 || gx >= ancho) return -1;
    const BotonesBarra b = botones_barra(ancho);
    if (en_rango(gx, b.cerrar, b.lado)) return 2;
    if (en_rango(gx, b.minimizar, b.lado)) return 1;
    return 0;
}

// 窗口点 (x, y) 处的边框。
int bordes_bajo(SDL_Window* v, float x, float y) {
    int ww = 0, wh = 0;
    SDL_GetWindowSize(v, &ww, &wh);
    int b = 0;
    if (x < BORDE_GRUESO) b |= BORDE_IZQ;
    if (x >= ww - BORDE_GRUESO) b |= BORDE_DER;
    if (y < BORDE_GRUESO) b |= BORDE_ARR;
    if (y >= wh - BORDE_GRUESO) b |= BORDE_ABA;
    return b;
}

// 开始拖动窗口：记下全局鼠标位置和窗口几何。
void empezar_arrastre(SDL_Window* v, Barra& b, int bordes) {
    SDL_GetGlobalMouseState(&b.raton_x, &b.raton_y);
    SDL_GetWindowPosition(v, &b.vx, &b.vy);
    SDL_GetWindowSize(v, &b.vw, &b.vh);
    b.bordes = bordes;
    b.arrastrando = true;
}

}  // 匿名命名空间结束

// 处理标题栏与边框上的鼠标事件（按下、拖动、松开），返回是否被它吃掉。
bool barra_evento(Gpu& gpu, SDL_Window* v, Barra& b, const SDL_Event& ev, bool activa) {
    if (!activa) return false;
    switch (ev.type) {
    case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        if (ev.button.button != SDL_BUTTON_LEFT) return false;
        int gx = 0, gy = 0;
        gpu.a_grilla(ev.button.x, ev.button.y, gx, gy);
        const int boton = boton_bajo(gpu, gx, gy);
        if (boton > 0) {  // 按钮优先（也要盖住上边框）
            b.pulsada = true;
            b.boton = boton;
            return true;
        }
#if !defined(__APPLE__)
        // Linux/Windows：移动与缩放由窗口管理器用命中测试做（`activar_hit_test`）；Wayland 上无边框窗口自己动不了。
        if (boton == 0) return false;
#endif
        const int bordes = b.redimensionable ? bordes_bajo(v, ev.button.x, ev.button.y) : 0;
        if (bordes) {
            b.pulsada = true;
            b.boton = 0;
            empezar_arrastre(v, b, bordes);
            return true;
        }
        if (boton == 0) {  // 没按在按钮上的拖动就是移窗口
            b.pulsada = true;
            b.boton = 0;
            empezar_arrastre(v, b, 0);
            return true;
        }
        return false;
    }
    case SDL_EVENT_MOUSE_BUTTON_UP: {
        if (ev.button.button != SDL_BUTTON_LEFT || !b.pulsada) return false;
        int gx = 0, gy = 0;
        gpu.a_grilla(ev.button.x, ev.button.y, gx, gy);
        // 按钮要求松开在按下的同一个上（且没拖）。
        if (!b.arrastrando && b.boton > 0 && boton_bajo(gpu, gx, gy) == b.boton)
            b.accion = b.boton == 1 ? AccionBarra::MINIMIZAR : AccionBarra::CERRAR;
        b.pulsada = false;
        b.arrastrando = false;
        b.boton = 0;
        return true;
    }
    case SDL_EVENT_MOUSE_MOTION:
        return b.pulsada;  // 在标题栏按下的操作不传给游戏
    default:
        return false;
    }
}

// 每帧推进拖动/缩放，返回本帧的拖动结果（如最大化/还原）。
AccionBarra barra_frame(SDL_Window* v, Barra& b) {
    if (b.arrastrando) {
        float x = 0, y = 0;
        if (!(SDL_GetGlobalMouseState(&x, &y) & SDL_BUTTON_LMASK)) {
            b.arrastrando = false;  // 在窗口外松开：后面的抬起事件收尾
        } else {
            const int dx = static_cast<int>(x - b.raton_x), dy = static_cast<int>(y - b.raton_y);
            if (b.bordes == 0) {
                SDL_SetWindowPosition(v, b.vx + dx, b.vy + dy);
            } else {
                int x0 = b.vx, y0 = b.vy, w = b.vw, h = b.vh;
                if (b.bordes & BORDE_IZQ) {
                    w = std::max(TAM_MIN_W, b.vw - dx);
                    x0 = b.vx + b.vw - w;
                }
                if (b.bordes & BORDE_DER) w = std::max(TAM_MIN_W, b.vw + dx);
                if (b.bordes & BORDE_ARR) {
                    h = std::max(TAM_MIN_H, b.vh - dy);
                    y0 = b.vy + b.vh - h;
                }
                if (b.bordes & BORDE_ABA) h = std::max(TAM_MIN_H, b.vh + dy);
                SDL_SetWindowPosition(v, x0, y0);
                SDL_SetWindowSize(v, w, h);
            }
        }
    }
    const AccionBarra acc = b.accion;
    b.accion = AccionBarra::NINGUNA;
    return acc;
}

// 给窗口设图标：从可执行文件旁的图片加载。
void poner_icono(SDL_Window* ventana, const char* archivo) {
    const char* base = SDL_GetBasePath();
    std::vector<u8> b;
    if (!leer_archivo(std::string(base ? base : "") + "datos/iconos/" + archivo, b) &&
        !leer_archivo(std::string("datos/iconos/") + archivo, b))
        return;
    ImagenRGBA img;
    if (!decodificar_png(b, img, false)) return;
    // RGBA32 = R、G、B、A 字节，同 `ImagenRGBA`。
    if (SDL_Surface* s = SDL_CreateSurfaceFrom(img.ancho, img.alto, SDL_PIXELFORMAT_RGBA32, img.px.data(), img.ancho * 4)) {
        SDL_SetWindowIcon(ventana, s);
        SDL_DestroySurface(s);
    }
}


#if !defined(__APPLE__)
namespace {
struct HitTestData {
    Gpu* gpu;
    Barra* barra;
};
HitTestData hit_test_data;

// 窗口管理器的命中测试：边框缩放，标题条（除按钮）移动窗口，同普通带装饰的窗口。macOS 不用（见 `ui.h` 里 `barra_evento` 的注）。
SDL_HitTestResult hit_test(SDL_Window* v, const SDL_Point* p, void* data) {
    const auto* d = static_cast<const HitTestData*>(data);
    if (SDL_GetWindowFlags(v) & SDL_WINDOW_FULLSCREEN) return SDL_HITTEST_NORMAL;
    const float x = static_cast<float>(p->x), y = static_cast<float>(p->y);
    int gx = 0, gy = 0;
    d->gpu->a_grilla(x, y, gx, gy);
    const int boton = boton_bajo(*d->gpu, gx, gy);
    if (boton > 0) return SDL_HITTEST_NORMAL;  // 最小化 / 关闭由 `barra_evento` 处理
    switch (d->barra->redimensionable ? bordes_bajo(v, x, y) : 0) {
    case BORDE_IZQ | BORDE_ARR: return SDL_HITTEST_RESIZE_TOPLEFT;
    case BORDE_DER | BORDE_ARR: return SDL_HITTEST_RESIZE_TOPRIGHT;
    case BORDE_IZQ | BORDE_ABA: return SDL_HITTEST_RESIZE_BOTTOMLEFT;
    case BORDE_DER | BORDE_ABA: return SDL_HITTEST_RESIZE_BOTTOMRIGHT;
    case BORDE_ARR: return SDL_HITTEST_RESIZE_TOP;
    case BORDE_ABA: return SDL_HITTEST_RESIZE_BOTTOM;
    case BORDE_IZQ: return SDL_HITTEST_RESIZE_LEFT;
    case BORDE_DER: return SDL_HITTEST_RESIZE_RIGHT;
    default: break;
    }
    return boton == 0 ? SDL_HITTEST_DRAGGABLE : SDL_HITTEST_NORMAL;
}
}  // 匿名命名空间结束
#endif

// 装上缩放边框用的 hit-test 回调，并设最小窗口尺寸。
void activar_hit_test(SDL_Window* v, Gpu& gpu, Barra& b) {
    SDL_SetWindowMinimumSize(v, TAM_MIN_W, TAM_MIN_H);
#if !defined(__APPLE__)
    hit_test_data = {&gpu, &b};
    SDL_SetWindowHitTest(v, hit_test, &hit_test_data);
#else
    (void)gpu;
    (void)b;
#endif
}

}  // lin::ui 命名空间结束
