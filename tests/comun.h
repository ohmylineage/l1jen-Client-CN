// 测试用的公共工具。用到游戏安装目录的用例在未定义 LINEAGE_DIR 时跳过（CI 里没有游戏资源）。
#pragma once
#include <cstdlib>
#include <string>

inline std::string carpeta_juego() {
    const char* d = std::getenv("LINEAGE_DIR");
    if (!d) return {};
    std::string s = d;
    if (!s.empty() && s.back() != '/') s += '/';
    return s;
}
