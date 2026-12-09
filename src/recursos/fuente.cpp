#include "plataforma/archivo_mapeado.h"
#include "recursos/cp949.h"
#include "recursos/fuente.h"
#include "recursos/fuente_hd.h"
#include "recursos/fuente_ttf.h"

namespace lin {

namespace {
bool fuente_original = false;
// UTF-8 文本里一个 Unicode 点的字形与宽度。
GlifoTexto glifo_cp(u32 cp) {
    if (fuente_original && cp >= 0x20 && cp < 0x7F) return {cp - 0x20, ANCHO_GLIFO_ASCII};
    return {GLIFO_TTF_BASE + cp, static_cast<u8>(ancho_ttf(cp))};
}
}  // 匿名命名空间结束

// 切换是否使用游戏自带的 eng.fnt。
void usar_fuente_original(bool si) { fuente_original = si; }

// 按目录加载位图字体（eng.fnt / kor.fnt）。
bool FuenteBitmap::cargar(const std::string& carpeta) {
    if (!leer_archivo(carpeta + "font/eng.fnt", ascii) || ascii.size() < 95 * 12) return false;
    if (!leer_archivo(carpeta + "font/kor.fnt", coreana) || coreana.size() < 2401 * 24) coreana.clear();
    return true;
}

// 把一个字形渲染成 RGBA 图。
bool FuenteBitmap::rasterizar(u32 glifo, ImagenRGBA& salida) const {
    if (glifo >= GLIFO_HTML_NEGRITA_BASE) return rasterizar_html(glifo - GLIFO_HTML_NEGRITA_BASE, salida, true);
    if (glifo >= GLIFO_HTML_BASE) return rasterizar_html(glifo - GLIFO_HTML_BASE, salida);
    if (glifo >= GLIFO_TTF_BASE) return rasterizar_ttf(glifo - GLIFO_TTF_BASE, salida);
    if (glifo < 95) {
        salida.preparar(ANCHO_GLIFO_ASCII, ALTO_GLIFO_BITMAP);
        for (int y = 0; y < ALTO_GLIFO_BITMAP; ++y) {
            u8 fila = ascii[glifo * 12 + y];
            for (int x = 0; x < ANCHO_GLIFO_ASCII; ++x)
                if (fila & (0x80 >> x)) salida.px[y * ANCHO_GLIFO_ASCII + x] = 0xFFFFFFFFu;
        }
        return true;
    }
    u32 k = glifo - 1000;
    if (glifo < 1000 || coreana.empty() || k >= 2401) return false;
    salida.preparar(ANCHO_GLIFO_KOR, ALTO_GLIFO_BITMAP);
    for (int y = 0; y < ALTO_GLIFO_BITMAP; ++y) {
        u16 fila = static_cast<u16>((coreana[k * 24 + y * 2] << 8) | coreana[k * 24 + y * 2 + 1]);
        for (int x = 0; x < ANCHO_GLIFO_KOR; ++x)
            if (fila & (0x8000 >> x)) salida.px[y * ANCHO_GLIFO_KOR + x] = 0xFFFFFFFFu;
    }
    return true;
}

// 按高清倍数渲染同一个字形。
bool FuenteBitmap::rasterizar_hd(u32 glifo, ImagenRGBA& salida) const {
    if (glifo >= GLIFO_HTML_NEGRITA_BASE) return rasterizar_html_hd(glifo - GLIFO_HTML_NEGRITA_BASE, salida, true);
    if (glifo >= GLIFO_HTML_BASE) return rasterizar_html_hd(glifo - GLIFO_HTML_BASE, salida);
    static thread_local ImagenRGBA mascara;  // 复用同一个单元
    if (!rasterizar(glifo, mascara)) return false;
    return campo_de_mascara(mascara, salida);
}

// 解析下一个 UTF-8 码点，返回它的字节数。
size_t largo_utf8(const char* t, size_t n, size_t i, u32& cp) {
    const u8 c = static_cast<u8>(t[i]);
    const size_t largo = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 0;
    if (largo == 0 || i + largo > n) return 0;
    cp = largo == 1 ? c : largo == 2 ? (c & 0x1Fu) : largo == 3 ? (c & 0x0Fu) : (c & 0x07u);
    for (size_t k = 1; k < largo; ++k) {
        const u8 b = static_cast<u8>(t[i + k]);
        if ((b & 0xC0) != 0x80) return 0;
        cp = (cp << 6) | (b & 0x3Fu);
    }
    // 拒绝过长编码、代理与 Unicode 之外的点。
    if ((largo == 2 && cp < 0x80) || (largo == 3 && cp < 0x800) || (largo == 4 && (cp < 0x10000 || cp > 0x10FFFF)) ||
        (cp >= 0xD800 && cp <= 0xDFFF))
        return 0;
    return largo;
}

// 这段字节是不是合法的 UTF-8。
bool es_utf8(const char* t, size_t n) {
    for (size_t i = 0; i < n;) {
        u32 cp = 0;
        const size_t largo = largo_utf8(t, n, i, cp);
        if (largo == 0) return false;
        i += largo;
    }
    return true;
}

// 把文本拆成可绘制的字形序列（含位置与宽度）。
void glifos_de_texto(const char* t, size_t n, std::vector<GlifoTexto>& salida) {
    salida.clear();
    if (es_utf8(t, n)) {  // 界面文字：TTF，等宽比例
        for (size_t i = 0; i < n;) {
            u32 cp = 0;
            const size_t largo = largo_utf8(t, n, i, cp);
            salida.push_back(glifo_cp(cp));
            i += largo;
        }
        return;
    }
    for (size_t i = 0; i < n; ++i) {  // 服务器的 CP949：位图字体
        u8 c = static_cast<u8>(t[i]);
        if (c >= 0x20 && c < 0x7F) {
            salida.push_back({static_cast<u32>(c - 0x20), ANCHO_GLIFO_ASCII});
        } else if (c >= 0x81 && i + 1 < n) {
            int k = indice_glifo_coreano(c, static_cast<u8>(t[i + 1]));
            salida.push_back({k >= 0 ? 1000u + static_cast<u32>(k) : static_cast<u32>('?' - 0x20),
                              static_cast<u8>(k >= 0 ? ANCHO_GLIFO_KOR : ANCHO_GLIFO_ASCII)});
            ++i;
        }
    }
}

// 同上去拆 HTML 用的文本（支持粗体）。
void glifos_de_texto_html(const char* t, size_t n, std::vector<GlifoTexto>& salida, bool negrita) {
    salida.clear();
    const bool utf8 = es_utf8(t, n);
    for (size_t i = 0; i < n;) {
        u32 cp = static_cast<u8>(t[i]);
        size_t largo = 1;
        if (utf8) largo = largo_utf8(t, n, i, cp);
        salida.push_back({(negrita ? GLIFO_HTML_NEGRITA_BASE : GLIFO_HTML_BASE) + cp, static_cast<u8>(ancho_html(cp, negrita))});
        i += largo;
    }
}

// 算 HTML 文本的宽度。
int ancho_texto_html(const char* t, size_t n, bool negrita) {
    int w = 0;
    const bool utf8 = es_utf8(t, n);
    for (size_t i = 0; i < n;) {
        u32 cp = static_cast<u8>(t[i]);
        size_t largo = 1;
        if (utf8) largo = largo_utf8(t, n, i, cp);
        w += ancho_html(cp, negrita);
        i += largo;
    }
    return w;
}

// 算普通文本的宽度。
int ancho_texto(const char* t, size_t n) {
    int w = 0;
    if (es_utf8(t, n)) {
        for (size_t i = 0; i < n;) {
            u32 cp = 0;
            i += largo_utf8(t, n, i, cp);
            w += glifo_cp(cp).ancho;
        }
        return w;
    }
    for (size_t i = 0; i < n; ++i) {
        u8 c = static_cast<u8>(t[i]);
        if (c >= 0x20 && c < 0x7F) w += ANCHO_GLIFO_ASCII;
        else if (c >= 0x81 && i + 1 < n) {
            w += indice_glifo_coreano(c, static_cast<u8>(t[i + 1])) >= 0 ? ANCHO_GLIFO_KOR : ANCHO_GLIFO_ASCII;
            ++i;
        }
    }
    return w;
}

// 在宽度上限内能放下多少字节（换行/截断用）。
size_t bytes_que_caben(const char* t, size_t n, int ancho_max) {
    // 一个字符（UTF-8 或 CP949）绝不切。有空格就切在最后一个空格。
    const bool utf8 = es_utf8(t, n);
    int w = 0;
    size_t i = 0, ultimo_espacio = 0;
    while (i < n) {
        size_t largo = 1;
        int cw = 0;
        if (utf8) {
            u32 cp = 0;
            largo = largo_utf8(t, n, i, cp);
            cw = glifo_cp(cp).ancho;
        } else {
            u8 c = static_cast<u8>(t[i]);
            largo = (c >= 0x81 && i + 1 < n) ? 2 : 1;
            cw = ancho_texto(t + i, largo);
        }
        if (w + cw > ancho_max && i > 0) return ultimo_espacio > 0 ? ultimo_espacio : i;
        if (t[i] == ' ') ultimo_espacio = i + 1;
        w += cw;
        i += largo;
    }
    return n;
}

}  // lin 命名空间结束
