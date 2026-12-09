// 无锁的单生产者单消费者队列（SPSC），给变长消息。每条存成 [u16 长度][字节]。连接网络线程与主线程。
#pragma once
#include <atomic>
#include <vector>
#include "core/tipos.h"

namespace lin {

class AnilloBytes {
public:
    explicit AnilloBytes(size_t capacidad_pot2 = 1u << 20) : buf_(capacidad_pot2), mascara_(capacidad_pot2 - 1) {}

    // 生产者。没空间返回 false（消息不入队）。
    bool empujar(Bytes msg) {
        if (msg.size() > 0xFFFF) return false;
        size_t total = 2 + msg.size();
        size_t cab = cabeza_.load(std::memory_order_relaxed);
        size_t cola = cola_.load(std::memory_order_acquire);
        if (buf_.size() - (cab - cola) < total) return false;
        u8 len[2] = {static_cast<u8>(msg.size()), static_cast<u8>(msg.size() >> 8)};
        copiar_en(cab, len, 2);
        copiar_en(cab + 2, msg.data(), msg.size());
        cabeza_.store(cab + total, std::memory_order_release);
        return true;
    }

    // 消费者。把下一条拷到 `salida` 并返回 true；空返回 false。
    bool sacar(std::vector<u8>& salida) {
        size_t cola = cola_.load(std::memory_order_relaxed);
        size_t cab = cabeza_.load(std::memory_order_acquire);
        if (cab == cola) return false;
        u8 len[2];
        copiar_de(cola, len, 2);
        size_t n = len[0] | (len[1] << 8);
        salida.resize(n);
        copiar_de(cola + 2, salida.data(), n);
        cola_.store(cola + 2 + n, std::memory_order_release);
        return true;
    }

    // 队列是否为空（原子读取头尾指针后比较）。
    bool vacio() const { return cabeza_.load(std::memory_order_acquire) == cola_.load(std::memory_order_acquire); }
    // 全丢掉。只在没有生产者也没有消费者在跑时（线程启动前）。
    void vaciar() {
        cabeza_.store(0, std::memory_order_relaxed);
        cola_.store(0, std::memory_order_relaxed);
    }

// 把 n 个字节写到环形缓冲区 pos 处（按掩码回绕）。
private:
    void copiar_en(size_t pos, const u8* src, size_t n) {
        for (size_t i = 0; i < n; ++i) buf_[(pos + i) & mascara_] = src[i];
    }
    // 从环形缓冲区 pos 处读 n 个字节（按掩码回绕）。
    void copiar_de(size_t pos, u8* dst, size_t n) const {
        for (size_t i = 0; i < n; ++i) dst[i] = buf_[(pos + i) & mascara_];
    }

    std::vector<u8> buf_;
    size_t mascara_;
    alignas(64) std::atomic<size_t> cabeza_{0};
    alignas(64) std::atomic<size_t> cola_{0};
};

}  // lin 命名空间结束
