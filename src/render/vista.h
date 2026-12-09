// 固定视图的计算：一个固定的逻辑网格在窗口里按比例缩放（上下/两侧黑带）。纯函数，不碰 SDL。
#pragma once
#include <algorithm>
#include <cmath>

namespace lin {

struct RectVista {
    int x = 0, y = 0, w = 1, h = 1;  // 在窗口像素里的目标矩形
};

// gw x gh 网格在 pw x ph 窗口里的缩放因子（可以分数，也可以小于 1）。
inline float factor_ajuste(int pw, int ph, int gw, int gh) {
    if (gw <= 0 || gh <= 0) return 1.0f;
    return std::min(static_cast<float>(pw) / static_cast<float>(gw), static_cast<float>(ph) / static_cast<float>(gh));
}

// 网格被画的整数缩放。`entero`：放得下的最大（像素锐）。否则盖住缩放的最小（上限 4），这样最后一遍只用线性过滤缩不到 2 倍。总是 >= 1。
inline int escala_interna(float fit, bool entero) {
    const int s = entero ? static_cast<int>(std::floor(fit + 1e-4f)) : static_cast<int>(std::ceil(fit - 1e-4f));
    return std::clamp(s, 1, entero ? 16 : 4);
}

// 网格落在窗口哪。`entero` 且缩放 >= 1：整数倍，居中。否则放得下的最大同比例矩形，居中。
inline int escala_sistema(int pw, int lw, int maxima) {
    if (pw <= 0 || lw <= 0) return 1;
    const int dpi = static_cast<int>(std::lround(static_cast<float>(pw) / static_cast<float>(lw)));
    return std::clamp(dpi, 1, std::max(1, maxima));
}

// 网格落在窗口里的位置。`entero` 且缩放 ≥ 1：取整数倍并居中；否则取能放下的最大矩形。
inline RectVista rect_vista(int pw, int ph, int gw, int gh, bool entero) {
    const float fit = factor_ajuste(pw, ph, gw, gh);
    RectVista r;
    if (entero && fit >= 1.0f) {
        const int s = escala_interna(fit, true);
        r.w = gw * s;
        r.h = gh * s;
    } else {
        r.w = std::clamp(static_cast<int>(std::lround(static_cast<float>(gw) * fit)), 1, std::max(1, pw));
        r.h = std::clamp(static_cast<int>(std::lround(static_cast<float>(gh) * fit)), 1, std::max(1, ph));
    }
    r.x = (pw - r.w) / 2;
    r.y = (ph - r.h) / 2;
    return r;
}

// 窗口像素 → 网格单元（向下取整；负数或超出网格就是黑边）。
inline void pixel_a_grilla(float px, float py, const RectVista& r, int gw, int gh, int& gx, int& gy) {
    gx = static_cast<int>(std::floor((px - static_cast<float>(r.x)) * static_cast<float>(gw) / static_cast<float>(r.w)));
    gy = static_cast<int>(std::floor((py - static_cast<float>(r.y)) * static_cast<float>(gh) / static_cast<float>(r.h)));
}

}  // lin 命名空间结束
