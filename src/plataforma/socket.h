// 网络线程用的最小阻塞 TCP socket，以及实时控制用的非阻塞本地连接。描述符是不透明的（`intptr_t`）：POSIX 上是 int，Windows 上是 `SOCKET`。
#pragma once
#include <atomic>
#include <cstdint>
#include <string>
#include "core/tipos.h"

namespace lin {

// 初始化系统网络一次（Windows 是 `WSAStartup`；POSIX 什么都不做）。任何线程都能调，调几次都行。
bool iniciar_red();

class SocketTcp {
    // 析构：自动关闭连接。
public:
    ~SocketTcp() { cerrar(); }
    // 等连接直到 `timeout_ms`；`cancelar` 置 true 后 ≤ 100 ms 放弃。注意：名字解析（`getaddrinfo`）取消不了；用 IP 时是即时的。
    bool conectar(const std::string& host, u16 puerto, int timeout_ms = 5000, const std::atomic<bool>* cancelar = nullptr);
    // 正好读 n 字节（阻塞）。连接关了或出错返回 false。
    bool leer_exacto(u8* destino, size_t n);
    bool escribir(const u8* datos, size_t n);
    // 从另一个线程解除一个挂起的 `leer_exacto`（shutdown）并释放 socket。
    void cerrar();

private:
    // 原子的：`cerrar()` 来自与连接并读取不同的线程。
    std::atomic<std::intptr_t> fd_{-1};
};

// 实时控制的本地连接（只开发用）。`direccion` 是文件套接字的路径（AF_UNIX，只有 POSIX）或 127.0.0.1 上的 "tcp:<端口>"（端口 0：一个空闲的）。全是非阻塞，每帧查一次。
using DescLocal = std::intptr_t;
constexpr DescLocal SIN_DESC = -1;

// 开监听。`descripcion` 里留下它在哪（路径，或 "tcp:127.0.0.1:<端口>"），失败则原因。
DescLocal local_escuchar(const std::string& direccion, int max_conexiones, std::string& descripcion);
DescLocal local_aceptar(DescLocal escucha);  // 没有等待中的连接时返回 SIN_DESC
// 读到的字节；什么都还没到为 0；连接关了或失败为 −1。
i64 local_recibir(DescLocal d, char* destino, size_t n);
// 发出的字节；系统缓冲满为 0；失败为 −1。
i64 local_enviar(DescLocal d, const char* datos, size_t n);
void local_cerrar(DescLocal d);
// 关监听，若是文件套接字就删掉它。
void local_dejar_de_escuchar(DescLocal escucha, const std::string& direccion);

}  // lin 命名空间结束
