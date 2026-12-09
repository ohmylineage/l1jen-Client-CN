// 在单独线程里预取 `.pak` 的文件。`.pak` 是内存映射（`Tile.pak` 450 MB，`Sprite*.pak` 约 5 GB）：第一次读 `.til` 或 `.spr` 时系统从磁盘拉，读的人等。主线程上那曾
// 是每文件约 50 µs，一个区第一帧 20–40 ms，走路时帧 6–9 ms。现在主线程请求文件（`listo()` 返回 false），先不带它画，等这个线程碰过它的页后（一两帧）再解码。地板与地图对象在屏外一个边距里就请
// 求，所以看不出来。队列是无锁 SPSC（`AnilloBytes`），内存创建时预留。
#pragma once
#include <atomic>
#include <thread>
#include <vector>
#include "core/anillo.h"
#include "core/mapa_hash.h"

namespace lin {

class Precarga {
public:
    Precarga();
    ~Precarga();
    Precarga(const Precarga&) = delete;
    Precarga& operator=(const Precarga&) = delete;

    // 文件 `clave`（数据是 `datos`，在某个映射里）已在内存吗？第一次向线程要并返回 false；线程完了起 true。
    bool listo(u64 clave, Bytes datos);
    // 每帧开头（主线程）：标记完成的请求。
    void actualizar();
    // 还有多少项在做。
    u32 en_curso() const { return en_curso_; }

private:
    void bucle();

    MapaHash estado_{4096};  // 键 → EN_CURSO 或 LISTO
    AnilloBytes pedidos_{1u << 16}, hechos_{1u << 16};
    std::vector<u8> msg_;  // 主线程的
    u32 en_curso_ = 0;
    std::atomic<u32> senal_{0};
    std::atomic<bool> salir_{false};
    std::thread hilo_;
};

}  // lin 命名空间结束
