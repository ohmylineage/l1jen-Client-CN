#include "recursos/fuente_ttf.h"
#include <algorithm>
#include <cmath>
#include <vector>
#define STB_TRUETYPE_IMPLEMENTATION
#include <stb_truetype.h>
#include "recursos/fuente.h"
#include "recursos/fuente_hd.h"
#include "recursos/fuente_html_datos.inc"
#include "recursos/fuente_html_hd_datos.inc"
#include "recursos/fuente_html_negrita_datos.inc"
#include "recursos/fuente_html_negrita_hd_datos.inc"
#include "recursos/fuente_ui_datos.inc"

namespace lin {
namespace {

// Departure Mono 画在每像素 50 单位的格上，它的 em 是 550 单位：11 px 的 em 下，字体的每个像素正好落在屏幕一个像素上，无平滑。前进 7 px、大写 8、x 高 6、波浪号到 11、下伸 2：
// 放得进 `ALTO_GLIFO`（14）。注意：换字体或格高要复核 em（必须给出整格）。
constexpr float PX_EM = 11.0f;
// 一个像素亮起的覆盖度阈值（0–255）。格对齐时几乎都在 0 或 255；阈值只裁那些没落整的像素边缘。
constexpr unsigned char UMBRAL_TRAZO = 128;

// 常用码位的预计算前进（字体是 Latin-1）：测文本每字符每帧要问几次，而在字体里找字形还多一次二分查找。
constexpr u32 CODEPUNTOS_TABLA = 0x800;

struct Ttf {
    stbtt_fontinfo info{};
    float escala = 0;  // em 的像素高度
    int ascenso = 0;  // 从单元顶部到基线的像素
    bool ok = false;
    u8 ancho[CODEPUNTOS_TABLA] = {};
};

// `cp` 的字形索引；字体没有就用 '?' 的。
int indice_de(const Ttf& t, u32& cp) {
    int idx = stbtt_FindGlyphIndex(&t.info, static_cast<int>(cp));
    if (idx == 0 && cp != '?') {
        cp = '?';
        idx = stbtt_FindGlyphIndex(&t.info, '?');
    }
    return idx;
}

// 算某个码点的前进宽度。
int calcular_ancho(const Ttf& t, u32 cp) {
    const int idx = indice_de(t, cp);
    int adv = 0, lsb = 0;
    stbtt_GetGlyphHMetrics(&t.info, idx, &adv, &lsb);
    return static_cast<int>(std::lround(adv * t.escala));
}

// 只加载一次；局部 `static` 的初始化是线程安全的。
const Ttf& ttf() {
    static const Ttf t = [] {
        Ttf r;
        r.ok = stbtt_InitFont(&r.info, FUENTE_UI_DATOS, 0) != 0;
        if (r.ok) {
            // em，不是 上升+下降（`ScaleForPixelHeight` 在这个字体上给出另一个缩放）。
            r.escala = stbtt_ScaleForMappingEmToPixels(&r.info, PX_EM);
            int asc = 0, desc = 0, gap = 0;
            stbtt_GetFontVMetrics(&r.info, &asc, &desc, &gap);
            r.ascenso = static_cast<int>(std::lround(asc * r.escala));
            for (u32 cp = 0; cp < CODEPUNTOS_TABLA; ++cp) r.ancho[cp] = static_cast<u8>(std::clamp(calcular_ancho(r, cp), 0, 255));
        }
        return r;
    }();
    return t;
}


// ---- HTML 页面的字体（原版界面）---- 2009 客户端用 GDI 字体画 NPC 页面，不是 `eng.fnt`：0x4359f0 组一个 LOGFONT（高 13、字重 400/700、字符集 0、族 0x22
// 、质量 0 = 默认），0x435520 设字体 "Arial"（文本在 0x5037a2）。`lfHeight` 13 是格高：等于 11 ppem（升 10 + 降 3 = 13，也是 0x43d90c 用的行高）。Win
// dows XP 在这个尺寸用 hinting、无平滑画 Arial，所以字形是 1 位、hinting 过的位图，由 `tools/generar_fuente_html.py` 从 Liberation Sans（Arial
//  度量，OFL）预渲染，前进是 hinting 过的整数。
constexpr int ALTO_CELDA_HTML = ALTO_LINEA_HTML_ORIGINAL;

// HTML 页面的 hinting 像素字体：普通，或粗体（<b>：LOGFONT 字重 700，0x4359f0 / 标签处理 0x437a2c）。两张表覆盖同样的码位、同样的顺序。
struct CaraHtml {
    const unsigned short* cp;
    const unsigned char* ancho;
    const unsigned short (*filas)[ALTO_CELDA_HTML];
    int n, pluma, ascenso;
};
constexpr CaraHtml CARA_REGULAR{FUENTE_HTML_CP, FUENTE_HTML_ANCHO, FUENTE_HTML_FILAS, FUENTE_HTML_N, FUENTE_HTML_PLUMA,
                                FUENTE_HTML_ASCENSO};
constexpr CaraHtml CARA_NEGRITA{FUENTE_HTML_B_CP, FUENTE_HTML_B_ANCHO, FUENTE_HTML_B_FILAS, FUENTE_HTML_B_N,
                                FUENTE_HTML_B_PLUMA, FUENTE_HTML_B_ASCENSO};
// 选粗体还是常规字形集。
const CaraHtml& cara(bool negrita) { return negrita ? CARA_NEGRITA : CARA_REGULAR; }

// 在字形集里查码点（含回退）。
int indice_html(const CaraHtml& c, u32 cp) {
    const unsigned short* fin = c.cp + c.n;
    const unsigned short* it = std::lower_bound(c.cp, fin, cp);
    if (it != fin && *it == cp) return static_cast<int>(it - c.cp);
    if (cp == '?') return 0;
    return indice_html(c, '?');
}

}  // 匿名命名空间结束

// 取一个字的宽度。
int ancho_ttf(u32 cp) {
    const Ttf& t = ttf();
    if (!t.ok) return ANCHO_GLIFO_ASCII;
    return cp < CODEPUNTOS_TABLA ? t.ancho[cp] : calcular_ancho(t, cp);
}

// 把码点渲染成 RGBA 位图。
bool rasterizar_ttf(u32 cp, ImagenRGBA& salida) {
    const Ttf& t = ttf();
    if (!t.ok) return false;
    const int idx = indice_de(t, cp);
    const int ancho = std::max(1, ancho_ttf(cp));
    salida.preparar(static_cast<u16>(ancho), ALTO_GLIFO);
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    stbtt_GetGlyphBitmapBox(&t.info, idx, t.escala, t.escala, &x0, &y0, &x1, &y1);
    const int w = x1 - x0, h = y1 - y0;
    if (w <= 0 || h <= 0) return true;  // 空格：只有前进量
    static thread_local std::vector<unsigned char> alfa;  // 每个字形都不再分配
    alfa.assign(static_cast<size_t>(w) * h, 0);
    stbtt_MakeGlyphBitmap(&t.info, alfa.data(), w, h, w, t.escala, t.escala, idx);
    for (int y = 0; y < h; ++y) {
        const int cy = t.ascenso + y0 + y;
        for (int x = 0; x < w; ++x) {
            const int cx = x0 + x;
            if (cx < 0 || cy < 0 || cx >= ancho || cy >= ALTO_GLIFO) continue;
            // 无平滑：同原字体，每个像素亮或灭。
            const u32 a = alfa[static_cast<size_t>(y) * w + x] >= UMBRAL_TRAZO ? 255u : 0u;
            // 预乘（GPU 混合是预乘的）：a = 0 或 255 时是白色不透明或透明。
            salida.px[static_cast<size_t>(cy) * ancho + cx] = a * 0x01010101u;
        }
    }
    return true;
}

// 取 HTML 用的字宽（可选粗体）。
int ancho_html(u32 cp, bool negrita) {
    const CaraHtml& c = cara(negrita);
    return c.ancho[indice_html(c, cp)];
}

// 渲染 HTML 用的字形（可选粗体）。
bool rasterizar_html(u32 cp, ImagenRGBA& salida, bool negrita) {
    const CaraHtml& c = cara(negrita);
    const int idx = indice_html(c, cp);
    const int avance = std::max(1, static_cast<int>(c.ancho[idx]));
    salida.preparar(static_cast<u16>(avance), ALTO_CELDA_HTML);
    for (int y = 0; y < ALTO_CELDA_HTML; ++y) {
        const unsigned bits = c.filas[idx][y];
        for (int col = 0; col < 16; ++col) {
            const int x = col - c.pluma;
            if (!(bits & (0x8000u >> col)) || x < 0 || x >= avance) continue;
            salida.px[static_cast<size_t>(y) * avance + x] = 0xFFFFFFFFu;  // 不透明白（预乘 alpha）
        }
    }
    return true;
}

// HTML 字体的 HD 变体：Liberation Sans 的真实轮廓（无 hinting）栅格化到 11 ppem 的 `HD_ESCALA` 倍，放在与像素字形相同的笔位与基线，所以只有边缘变。
bool rasterizar_html_hd(u32 cp, ImagenRGBA& salida, bool negrita) {
    static const stbtt_fontinfo* infos[2] = {
        [] {
            static stbtt_fontinfo f;
            return stbtt_InitFont(&f, FUENTE_HTML_HD_DATOS, 0) ? &f : nullptr;
        }(),
        [] {
            static stbtt_fontinfo f;
            return stbtt_InitFont(&f, FUENTE_HTML_B_HD_DATOS, 0) ? &f : nullptr;
        }()};
    const stbtt_fontinfo* info = infos[negrita ? 1 : 0];
    if (!info) return false;
    const CaraHtml& c = cara(negrita);
    const int fila = indice_html(c, cp);
    const int avance = std::max(1, static_cast<int>(c.ancho[fila]));
    u32 real = c.cp[fila];  // 真正画出来的码点（未知字符用 '?'）
    const int idx = stbtt_FindGlyphIndex(info, static_cast<int>(real));
    const float escala = stbtt_ScaleForMappingEmToPixels(info, 11.0f * HD_ESCALA);
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    stbtt_GetGlyphBitmapBox(info, idx, escala, escala, &x0, &y0, &x1, &y1);
    const int w = x1 - x0, h = y1 - y0;
    if (w <= 0 || h <= 0) return false;
    static thread_local std::vector<unsigned char> cob;
    cob.assign(static_cast<size_t>(w) * h, 0);
    stbtt_MakeGlyphBitmap(info, cob.data(), w, h, w, escala, escala, idx);
    return campo_de_cobertura(cob.data(), w, h, x0, c.ascenso * HD_ESCALA + y0, avance, ALTO_CELDA_HTML, salida);
}

}  // lin 命名空间结束
