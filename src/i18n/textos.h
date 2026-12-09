// 客户端界面语言：西班牙语、英语、葡萄牙语、德语与法语。文本在 `src/i18n/catalogo.def`；用 `tr()` 按键取。服务器文本（CP949）不翻：原样从服务器来。
#pragma once
#include <string_view>
#include "core/tipos.h"

namespace lin {

enum class Idioma : u8 { ES, EN, PT, DE, FR, CANTIDAD };

// "es"、"en"、"pt"、"de"、"fr" → 语言。不是这五个返回 false。
bool idioma_de_codigo(std::string_view codigo, Idioma& salida);
const char* codigo_de_idioma(Idioma i);
// 我们有的第一个系统语言（`SDL_GetPreferredLocales`）；一个都没有是英语。
Idioma idioma_del_sistema();

void fijar_idioma(Idioma i);
Idioma idioma_actual();

// 目录的键（`catalogo.def`）：`UI_F2_ORIGINAL`、`LOGIN_CUENTA`…
enum class Tx : u16 {
#define X(clave, ...) clave,
#include "i18n/catalogo.def"
#undef X
    CANTIDAD
};

// 当前语言的文本（UTF-8，到下次 `fijar_idioma` 前有效）。
const char* tr(Tx clave);
// 某个具体语言的文本（给测试）。
const char* tr_en(Tx clave, Idioma i);
// 目录在该语言里有这条吗（`tr_en` 缺时回英语）。
bool hay_traduccion(Tx clave, Idioma i);

}  // lin 命名空间结束
