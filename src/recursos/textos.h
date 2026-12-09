// `Text.pak` 的 .tbl 文本表（DES 解密）：第一行 = 数量，然后每行一条。`desc-e.tbl` 解服务器发的 "$N" 名字。
#pragma once
#include <string_view>
#include <vector>
#include "recursos/pak.h"

namespace lin {

class TablaTexto {
public:
    bool cargar(const Recursos& r, std::string_view nombre);
    // 行数。
    size_t cantidad() const { return lineas_.size(); }
    // 取第 i 行。
    std::string_view linea(size_t i) const { return i < lineas_.size() ? lineas_[i] : std::string_view{}; }
    // "$1422" → 1422 那条；其他文本原样返回。
    std::string_view resolver(std::string_view texto) const;

private:
    std::vector<u8> datos_;
    std::vector<std::string_view> lineas_;
};

}  // lin 命名空间结束
