// Big5（CP950）→ UTF-8。台湾 3.80C 服务器用 Big5 发文本。
#pragma once
#include <string>
#include <string_view>
#include <vector>
#include "core/tipos.h"

namespace lin {

// 把 Big5 转 UTF-8。没有对应的字节变 '?'。ASCII 原样过。
void big5_a_utf8(std::string_view entrada, std::string& salida);
// UTF-8 → Big5，加到 `salida`（客户端发给台湾服务器的）。没有 Big5 码的字符变 '?'。注意：服务器用我们表里缺的 Big5 码发的名字已经以 '?' 到了，所以还不回去；按名字存原始字节能修，如果以后
// 要紧。
void utf8_a_big5(std::string_view entrada, std::vector<u8>& salida);

}  // lin 命名空间结束
