#include "i18n/textos.h"
#include <SDL3/SDL.h>
#include <cstddef>
#include <string>

namespace lin {
namespace {

Idioma g_idioma = Idioma::EN;

struct Fila {
    const char* t[static_cast<size_t>(Idioma::CANTIDAD)];
};

#define X(clave, es, en, pt, de, fr) {{es, en, pt, de, fr}},
const Fila CATALOGO[] = {
#include "i18n/catalogo.def"
};
#undef X

static_assert(sizeof(CATALOGO) / sizeof(CATALOGO[0]) == static_cast<size_t>(Tx::CANTIDAD),
              "catalogo.def: cada clave de Tx necesita su fila (y al revés)");

constexpr const char* CODIGOS[] = {"es", "en", "pt", "de", "fr"};

}  // 匿名命名空间结束

// 把语言代码（`es`、`en`…）解析成 Idioma 枚举，认得返回 true。
bool idioma_de_codigo(std::string_view codigo, Idioma& salida) {
    // 接受 "es_MX"、"pt-BR"：只看语言那部分。
    const std::string_view lengua = codigo.substr(0, codigo.find_first_of("_-"));
    for (size_t i = 0; i < static_cast<size_t>(Idioma::CANTIDAD); ++i) {
        if (lengua == CODIGOS[i]) {
            salida = static_cast<Idioma>(i);
            return true;
        }
    }
    return false;
}

// Idioma 枚举对应的语言代码。
const char* codigo_de_idioma(Idioma i) { return CODIGOS[static_cast<size_t>(i)]; }

// 按系统区域猜默认语言，猜不到给西语。
Idioma idioma_del_sistema() {
    int n = 0;
    SDL_Locale** locales = SDL_GetPreferredLocales(&n);
    Idioma elegido = Idioma::EN;
    for (int i = 0; locales && i < n; ++i) {
        if (locales[i] && locales[i]->language && idioma_de_codigo(locales[i]->language, elegido)) break;
        elegido = Idioma::EN;
    }
    SDL_free(locales);
    return elegido;
}

// 切换当前语言（影响后续 `tr()` 的结果）。
void fijar_idioma(Idioma i) { g_idioma = i; }
// 当前语言。
Idioma idioma_actual() { return g_idioma; }

// 取某条文案在指定语言下的文本，缺了用英文。
const char* tr_en(Tx clave, Idioma i) {
    const Fila& f = CATALOGO[static_cast<size_t>(clave)];
    const char* s = f.t[static_cast<size_t>(i)];
    return (s && *s) ? s : f.t[static_cast<size_t>(Idioma::EN)];  // 理论上不该缺；兜底用英文
}

// 这条文案在指定语言下是否有译文。
bool hay_traduccion(Tx clave, Idioma i) {
    const char* s = CATALOGO[static_cast<size_t>(clave)].t[static_cast<size_t>(i)];
    return s && *s;
}

// 取当前语言下的文案（界面文本都走这里）。
const char* tr(Tx clave) { return tr_en(clave, g_idioma); }

}  // lin 命名空间结束
