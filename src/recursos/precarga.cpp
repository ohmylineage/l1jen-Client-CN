#include "recursos/precarga.h"
#include "plataforma/archivo_mapeado.h"

namespace lin {

namespace {
constexpr u32 EN_CURSO = 0, LISTO = 1;

// 请求：段的指针与大小，以及完时返回的键。
struct Pedido {
    const u8* datos;
    size_t tam;
    u64 clave;
};
}  // 匿名命名空间结束

Precarga::Precarga() : hilo_([this] { bucle(); }) { msg_.reserve(sizeof(Pedido)); }

// 析构：停掉后台线程。
Precarga::~Precarga() {
    salir_.store(true);
    senal_.fetch_add(1);
    senal_.notify_one();
    hilo_.join();
}

// 登记某个键已准备完成。
bool Precarga::listo(u64 clave, Bytes datos) {
    if (const u32* e = estado_.buscar(clave)) return *e == LISTO;
    Pedido p{datos.data(), datos.size(), clave};
    if (!pedidos_.empujar({reinterpret_cast<const u8*>(&p), sizeof p})) return false;  // 队列满了就稍后重试
    estado_.poner(clave, EN_CURSO);
    ++en_curso_;
    senal_.fetch_add(1, std::memory_order_release);
    senal_.notify_one();
    return false;
}

// 主线程取回已完成的预载结果。
void Precarga::actualizar() {
    while (hechos_.sacar(msg_)) {
        u64 clave;
        std::memcpy(&clave, msg_.data(), sizeof clave);
        estado_.poner(clave, LISTO);
        --en_curso_;
    }
}

// 后台线程主循环。
void Precarga::bucle() {
    std::vector<u8> msg;
    msg.reserve(sizeof(Pedido));
    while (!salir_.load()) {
        u32 visto = senal_.load(std::memory_order_acquire);
        if (!pedidos_.sacar(msg)) {
            senal_.wait(visto);  // 等到下一次请求（或退出）
            continue;
        }
        Pedido p;
        std::memcpy(&p, msg.data(), sizeof p);
        traer_a_memoria({p.datos, p.tam});
        // 完成队列与请求队列一样大：总是有地方。
        while (!hechos_.empujar({reinterpret_cast<const u8*>(&p.clave), sizeof p.clave}) && !salir_.load())
            std::this_thread::yield();
    }
}

}  // lin 命名空间结束
