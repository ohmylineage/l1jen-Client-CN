// 在单独线程里载地图段（`.s32`）。读并解一个要 0.5–1 ms，跨到新区时同一帧进好几个（最多约 5 ms）。渲染在屏外一个边距里请求它们（`segmento_cargado`），一两帧后收到。请求少（每个新段一个）：一
// 个带 mutex 的队列够。
#pragma once
#include <condition_variable>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "recursos/mapa.h"

namespace lin {

class CargadorSegmentos {
public:
    struct Hecho {
        u64 clave;
        bool ok;  // false：磁盘上没有这个文件
        SegmentoMapa s;
    };

    CargadorSegmentos();
    ~CargadorSegmentos();
    CargadorSegmentos(const CargadorSegmentos&) = delete;
    CargadorSegmentos& operator=(const CargadorSegmentos&) = delete;

    void pedir(std::string ruta, u64 clave, int base_x, int base_y);
    // 把上次调用以来完成的段加进 `salida`。
    void recoger(std::vector<Hecho>& salida);

private:
    struct Pedido {
        std::string ruta;
        u64 clave;
        int base_x, base_y;
    };
    void bucle();

    std::mutex mu_;
    std::condition_variable cv_;
    std::vector<Pedido> pedidos_;
    std::vector<Hecho> hechos_;
    bool salir_ = false;
    std::thread hilo_;
};

}  // lin 命名空间结束
