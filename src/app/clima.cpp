// 交付项 10：天气。`S_Weather` 分别给雪与雨的强度（见 `mundo.cpp` 的 `Ev::CLIMA`）。L1J 的 `WeatherTimeController` 每小时随机选；GM 用 ".weather"
//  改（语法看服务器）。两个都来就画雨。粒子没有状态：每个的位置是时间与它编号（一个哈希）的函数，所以没有要建要删的。只在户外地图。
#include <cmath>
#include "app/app.h"
#include "mundo/luz.h"

namespace lin {

namespace {

// 天气噪声的哈希。
u32 hash(u32 x) {
    x ^= x >> 16;
    x *= 0x7feb352d;
    x ^= x >> 15;
    x *= 0x846ca68b;
    return x ^ (x >> 16);
}

// 原版暗地图不画天气（4666a6）。水下也没意义，虽然那张表外面有海底地图。
bool hay_clima(const Mundo& m) { return !mapa_oscuro(m.mapa) && !m.submarino; }

}  // 匿名命名空间结束

// 绘制当前天气效果（雨、雪、雾）。
void dibujar_clima(App& a, int w, int h, u64 ahora) {
    const bool lluvia = a.mundo.lluvia > 0;
    const int intensidad = lluvia ? a.mundo.lluvia : a.mundo.nieve;
    if (intensidad == 0 || !hay_clima(a.mundo)) return;
    Gpu& gpu = a.g->gpu();
    // 在世界全部之上，但在世界里：原版它被夜压暗，名字不。
    const u64 k = clave_orden(CAPA_MUNDO, 0xFFFFFFFFu);
    if (lluvia) gpu.rectangulo(0, 0, w, h, k, rgba(10, 16, 30, static_cast<u8>(35 + 20 * intensidad)));  // 阴天
    const int n = (w * h / 4000) * intensidad;
    for (int i = 0; i < n; ++i) {
        const u32 r = hash(static_cast<u32>(i) * 2654435761u + 17);
        const double fase = (r & 0xFFFF) / 65536.0;
        if (lluvia) {
            // 14 px 的雨滴，斜着以约 700 px/s 落。
            const double vel = 600 + (r >> 24) % 200;
            const double recorrido = h + 40;
            const double t = std::fmod(ahora * vel / 1000.0 + fase * recorrido, recorrido);
            const int x = static_cast<int>((r >> 8) % static_cast<u32>(w + 60)) - static_cast<int>(t * 0.25);
            const int y = static_cast<int>(t) - 20;
            gpu.rectangulo(x, y, 1, 7, k, rgba(190, 210, 240, 170));
            gpu.rectangulo(x - 1, y + 7, 1, 7, k, rgba(190, 210, 240, 140));
        } else {
            // 2 px 的雪花，慢慢落并左右摆。
            const double vel = 30 + (r >> 24) % 40;
            const double recorrido = h + 10;
            const double t = std::fmod(ahora * vel / 1000.0 + fase * recorrido, recorrido);
            const double vaiven = std::sin(ahora / 900.0 + fase * 6.283) * 12;
            const int x = static_cast<int>((r >> 8) % static_cast<u32>(w)) + static_cast<int>(vaiven);
            const int lado = 2 + static_cast<int>((r >> 4) & 1), y = static_cast<int>(t) - 5;
            gpu.rectangulo(x, y, lado, lado, k, rgba(250, 252, 255, 235));
            gpu.rectangulo(x - 1, y + 1, lado + 2, lado - 2, k, rgba(250, 252, 255, 110));  // 边缘柔和
        }
    }
}

}  // lin 命名空间结束
