// 服务器启动器：用户的一条命令，打开到服务器的本地代理并打印它的端口（见 `Servidor::lanzador`）。
#pragma once
#include <atomic>
#include <memory>
#include <string>
#include <string_view>
#include "core/tipos.h"

namespace lin {

class Lanzador {
public:
    // 命令给出端口的期限；过了算失败，可以重试。
    static constexpr u32 PLAZO_MS = 30000;
    // 退出时 "<命令> stop" 的期限：客户端关闭不再多等。
    static constexpr u32 PLAZO_STOP_MS = 2000;

    // 后台跑命令。之前有一个就先在同一线程跑 "<前一个> stop"（这样上一会话的代理不会留着，同一服务器的也不会在它重启时被停）。
    void iniciar(const std::string& comando);
    // 进程是否还在跑。
    bool en_curso() const { return estado_ && !estado_->listo.load(); }
    // 有回答了，一次为 true：端口是它打印的（0 = 没给或过期）。
    bool terminado(u16& puerto);
    // 跑最后启动那个的 "<命令> stop"，最多等 `PLAZO_STOP_MS`，然后忘掉它。
    void parar();

private:
    struct Estado {
        std::atomic<bool> listo{false};
        std::atomic<u16> puerto{0};
        u64 inicio_ms = 0;
    };
    std::shared_ptr<Estado> estado_;
    std::string comando_;  // 最后启动的那条命令，给「stop」用
};

// 启动器输出里的端口：跟着 "port" 那个词的数字（"port 25134"、"port: 7001"），否则跟着地址的（"127.0.0.1:7001 (pid 4242)"、"localhost:7001"），再否则 1
//  到 65535 的最后一个数字；没有为 0。
u16 puerto_en_salida(std::string_view salida);
// 只要标了的两种形式（"port N" 或 "地址:N"）：有它们就不用等输出结束。
u16 puerto_marcado(std::string_view salida);

}  // lin 命名空间结束
