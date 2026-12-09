// 在自有线程里连服务器；主线程从不阻塞。 - 读线程：读 [u16 长度][体]，解密并把体入队到 `entrada`。第一个包（INITPACKET，不加密）带种子并建两个加密。 - 写线程：从 `salida` 取体，加密并
// 发。每个加密只一个线程用，所以加密状态上没有锁。
#pragma once
#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include "core/anillo.h"
#include "plataforma/socket.h"
#include "proto/cifrado.h"
#include "proto/opcodes.h"

namespace lin {

enum class EstadoRed : int { INACTIVA, CONECTANDO, CONECTADA, CERRADA, ERROR };

class HiloRed {
    // 析构：停线程并收尾。
public:
    ~HiloRed() { cerrar(); }
    void iniciar(const std::string& host, u16 puerto, const TablaOpcodes& tabla);
    void cerrar();
    // 主线程。
    bool sacar(std::vector<u8>& cuerpo) { return entrada_.sacar(cuerpo); }
    void enviar(Bytes cuerpo);
    // 游戏里写线程自己每 20 秒发 `C_KeepAlive`。
    void en_juego(bool si) { en_juego_ = si; }
    // 当前连接状态。
    EstadoRed estado() const { return estado_.load(); }
    // 最近一次错误的说明。
    const std::string& error() const { return error_; }

private:
    void leer();
    void escribir();

    SocketTcp socket_;
    TablaOpcodes tabla_{};
    std::string host_, error_;
    u16 puerto_ = 0;
    std::unique_ptr<Cifrado> rx_, tx_;
    AnilloBytes entrada_{1u << 22};
    AnilloBytes salida_{1u << 18};
    std::thread lector_, escritor_;
    std::mutex mtx_;  // 只用来唤醒写线程
    std::condition_variable cv_;
    std::atomic<EstadoRed> estado_{EstadoRed::INACTIVA};
    std::atomic<bool> parar_{false};
    std::atomic<bool> en_juego_{false};
};

}  // lin 命名空间结束
