#include "plataforma/socket.h"

#include <cstdlib>
#include <cstring>

#if defined(_WIN32)
// Winsock2：除 `WSAStartup`、`closesocket`、`ioctlsocket` 与 `WSAGetLastError` 外函数同 POSIX。Windows 没有 SIGPIPE，所以 `send` 不
// 用标志。
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/un.h>
#include <unistd.h>
#include <cerrno>
#endif

namespace lin {

namespace {

#if defined(_WIN32)
using Nativo = SOCKET;
// 把系统 socket 句柄转成内部表示。
Nativo nativo(std::intptr_t d) { return static_cast<Nativo>(d); }
// 把内部表示转回系统句柄。
std::intptr_t opaco(Nativo s) { return s == INVALID_SOCKET ? -1 : static_cast<std::intptr_t>(s); }
// 关闭底层 socket。
void cerrar_nativo(Nativo s) { ::closesocket(s); }
bool no_bloquear(Nativo s, bool si = true) {
    u_long v = si ? 1 : 0;
    return ::ioctlsocket(s, FIONBIO, &v) == 0;
}
bool reintentar() { return false; }  // Winsock 不会被信号打断调用
// 这次失败是不是「会阻塞」。
bool bloquearia() { return ::WSAGetLastError() == WSAEWOULDBLOCK; }
constexpr int CERRAR_AMBOS = SD_BOTH;
constexpr int SIN_SIGPIPE = 0;
// 最近一次错误的文字描述。
std::string ultimo_error() { return "WSA " + std::to_string(::WSAGetLastError()); }
#else
using Nativo = int;
// 把系统 socket 句柄转成内部表示（POSIX 版）。
Nativo nativo(std::intptr_t d) { return static_cast<Nativo>(d); }
// 把内部表示转回系统句柄（POSIX 版）。
std::intptr_t opaco(Nativo s) { return s < 0 ? -1 : s; }
// 关闭底层 socket（POSIX 版）。
void cerrar_nativo(Nativo s) { ::close(s); }
bool no_bloquear(Nativo s, bool si = true) {
    const int f = ::fcntl(s, F_GETFL);
    return f >= 0 && ::fcntl(s, F_SETFL, si ? f | O_NONBLOCK : f & ~O_NONBLOCK) == 0;
}
// 失败值不值得重试（POSIX 版）。
bool reintentar() { return errno == EINTR; }
// 失败是不是「会阻塞」（POSIX 版）。
bool bloquearia() { return errno == EAGAIN || errno == EWOULDBLOCK; }
constexpr int CERRAR_AMBOS = SHUT_RDWR;
#if defined(__linux__)
constexpr int SIN_SIGPIPE = MSG_NOSIGNAL;  // Linux：发数据时避免 SIGPIPE
#else
constexpr int SIN_SIGPIPE = 0;  // macOS：在 socket 上设 SO_NOSIGPIPE
#endif
// 最近一次错误的文字描述（POSIX 版）。
std::string ultimo_error() { return std::strerror(errno); }
#endif

// 按各自系统要的长度调 `recv`/`send`（Windows 是 int，POSIX 是 `size_t`）。
i64 recibir(Nativo s, void* destino, size_t n) {
#if defined(_WIN32)
    return ::recv(s, static_cast<char*>(destino), static_cast<int>(n > 0x40000000 ? 0x40000000 : n), 0);
#else
    return ::recv(s, destino, n, 0);
#endif
}
// 发 n 个字节，返回实际发出的数量。
i64 enviar(Nativo s, const void* datos, size_t n) {
#if defined(_WIN32)
    return ::send(s, static_cast<const char*>(datos), static_cast<int>(n > 0x40000000 ? 0x40000000 : n), 0);
#else
    return ::send(s, datos, n, SIN_SIGPIPE);
#endif
}

// 非阻塞连接：每 100 ms 一段地等（为了能取消）直到 `timeout_ms`，再让 socket 回到阻塞（`leer_exacto` 与 `escribir` 用）。
bool conectar_con_plazo(Nativo s, const sockaddr* dir, int largo, int timeout_ms, const std::atomic<bool>* cancelar) {
    if (!no_bloquear(s)) return false;
    bool ok = ::connect(s, dir, largo) == 0;
#if defined(_WIN32)
    const bool en_curso = !ok && ::WSAGetLastError() == WSAEWOULDBLOCK;
#else
    const bool en_curso = !ok && errno == EINPROGRESS;
#endif
    if (en_curso) {
        for (int esperado = 0; esperado < timeout_ms && !(cancelar && cancelar->load()); esperado += 100) {
#if defined(_WIN32)
            // `select` 而不是 `WSAPoll`：`WSAPoll` 到 Windows 10 2004 才报告连接失败。Windows 上失败从异常集来。
            fd_set escribir, fallo;
            FD_ZERO(&escribir);
            FD_ZERO(&fallo);
            FD_SET(s, &escribir);
            FD_SET(s, &fallo);
            timeval tv{0, 100 * 1000};
            const int r = ::select(0, nullptr, &escribir, &fallo, &tv);
            if (r < 0) break;
#else
            pollfd p{s, POLLOUT, 0};
            const int r = ::poll(&p, 1, 100);
            if (r < 0 && errno != EINTR) break;
#endif
            if (r > 0) {
                int error = 0;
                socklen_t n = sizeof error;
                ok = getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&error), &n) == 0 && error == 0;
                break;
            }
        }
    }
    return ok && no_bloquear(s, false);
}

// 关掉这个 socket 上的 SIGPIPE。
void sin_sigpipe(Nativo s) {
#if defined(__APPLE__)
    int uno = 1;
    setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &uno, sizeof uno);
#else
    (void)s;
#endif
}

}  // 匿名命名空间结束

// 初始化网络子系统（Windows 要 WSAStartup）。
bool iniciar_red() {
#if defined(_WIN32)
    static const bool ok = [] {
        WSADATA d;
        return ::WSAStartup(MAKEWORD(2, 2), &d) == 0;
    }();
    return ok;
#else
    return true;
#endif
}

// 带超时地连到 host:port，可中途取消。
bool SocketTcp::conectar(const std::string& host, u16 puerto, int timeout_ms, const std::atomic<bool>* cancelar) {
    cerrar();
    if (!iniciar_red()) return false;
    addrinfo pista{};
    pista.ai_family = AF_UNSPEC;
    pista.ai_socktype = SOCK_STREAM;
    addrinfo* res = nullptr;
    std::string p = std::to_string(puerto);
    if (getaddrinfo(host.c_str(), p.c_str(), &pista, &res) != 0) return false;
    for (addrinfo* a = res; a && !(cancelar && cancelar->load()); a = a->ai_next) {
        Nativo s = ::socket(a->ai_family, a->ai_socktype, a->ai_protocol);
        if (opaco(s) < 0) continue;
        if (conectar_con_plazo(s, a->ai_addr, static_cast<int>(a->ai_addrlen), timeout_ms, cancelar)) {
            int uno = 1;
            setsockopt(s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&uno), sizeof uno);
            sin_sigpipe(s);
            fd_ = opaco(s);
            break;
        }
        cerrar_nativo(s);
    }
    freeaddrinfo(res);
    return fd_ >= 0;
}

// 读到正好 n 个字节；连接断了返回 false。
bool SocketTcp::leer_exacto(u8* destino, size_t n) {
    size_t leido = 0;
    while (leido < n) {
        const i64 r = recibir(nativo(fd_), destino + leido, n - leido);
        if (r <= 0) {
            if (r < 0 && reintentar()) continue;
            return false;
        }
        leido += static_cast<size_t>(r);
    }
    return true;
}

// 写 n 个字节（必要时分几次发）。
bool SocketTcp::escribir(const u8* datos, size_t n) {
    size_t enviado = 0;
    while (enviado < n) {
        const i64 r = enviar(nativo(fd_), datos + enviado, n - enviado);
        if (r <= 0) {
            if (r < 0 && reintentar()) continue;
            return false;
        }
        enviado += static_cast<size_t>(r);
    }
    return true;
}

// 关闭连接。
void SocketTcp::cerrar() {
    // `exchange`：两个线程同时关，只有一个真关描述符（另一个可能关掉已被别的文件复用的）。
    if (const std::intptr_t fd = fd_.exchange(-1); fd >= 0) {
        ::shutdown(nativo(fd), CERRAR_AMBOS);
        cerrar_nativo(nativo(fd));
    }
}

// --- 实时控制的本地连接 ---

namespace {
// 这个地址是不是 TCP（而不是本地 socket）。
bool es_tcp(const std::string& direccion) { return direccion.rfind("tcp:", 0) == 0; }
}  // 匿名命名空间结束

// 监听本地 socket（给调试控制通道用）。
DescLocal local_escuchar(const std::string& direccion, int max_conexiones, std::string& descripcion) {
    if (!iniciar_red()) {
        descripcion = "no se pudo iniciar la red";
        return SIN_DESC;
    }
    Nativo s;
    bool ok;
    if (es_tcp(direccion)) {
        // 只 127.0.0.1：不在网络上听。本机任何用户都能连，不像文件套接字；控制只在开发版里。
        sockaddr_in dir{};
        dir.sin_family = AF_INET;
        dir.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        dir.sin_port = htons(static_cast<u16>(std::strtoul(direccion.c_str() + 4, nullptr, 10)));
        s = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        ok = opaco(s) >= 0 && ::bind(s, reinterpret_cast<sockaddr*>(&dir), sizeof dir) == 0 &&
             ::listen(s, max_conexiones) == 0;
        socklen_t largo = sizeof dir;
        if (ok && ::getsockname(s, reinterpret_cast<sockaddr*>(&dir), &largo) == 0)
            descripcion = "tcp:127.0.0.1:" + std::to_string(ntohs(dir.sin_port));
    } else {
#if defined(_WIN32)
        // AF_UNIX 从 Windows 10 1803 起有，但 Windows 上的 Python 不给（`lin_ctl.py`）。
        descripcion = "en Windows el control va por TCP (LIN_CONTROL=tcp:<puerto>)";
        return SIN_DESC;
#else
        sockaddr_un dir{};
        dir.sun_family = AF_UNIX;
        if (direccion.size() >= sizeof dir.sun_path) {
            descripcion = "la ruta es demasiado larga (" + std::to_string(direccion.size()) + " bytes): " + direccion;
            return SIN_DESC;
        }
        std::memcpy(dir.sun_path, direccion.c_str(), direccion.size() + 1);
        ::unlink(direccion.c_str());
        s = ::socket(AF_UNIX, SOCK_STREAM, 0);
        const mode_t antes = ::umask(0077);  // 只有本人能访问
        ok = s >= 0 && ::bind(s, reinterpret_cast<sockaddr*>(&dir), sizeof dir) == 0 && ::listen(s, max_conexiones) == 0;
        ::umask(antes);
        descripcion = direccion;
#endif
    }
    if (!ok || !no_bloquear(s)) {
        descripcion = "no se pudo abrir " + direccion + " (" + ultimo_error() + ")";
        if (opaco(s) >= 0) cerrar_nativo(s);
        return SIN_DESC;
    }
    return opaco(s);
}

// 接受一个等待中的连接。
DescLocal local_aceptar(DescLocal escucha) {
    const Nativo s = ::accept(nativo(escucha), nullptr, nullptr);
    if (opaco(s) < 0) return SIN_DESC;
    // Windows 上 `accept` 来的 socket 继承非阻塞模式；POSIX 不继承。
    no_bloquear(s);
    sin_sigpipe(s);
    return opaco(s);
}

// 从本地连接读数据。
i64 local_recibir(DescLocal d, char* destino, size_t n) {
    for (;;) {
        const i64 r = recibir(nativo(d), destino, n);
        if (r > 0) return r;
        if (r == 0) return -1;  // 对方已经关掉连接
        if (reintentar()) continue;
        return bloquearia() ? 0 : -1;
    }
}

// 往本地连接写数据。
i64 local_enviar(DescLocal d, const char* datos, size_t n) {
    for (;;) {
        const i64 r = enviar(nativo(d), datos, n);
        if (r >= 0) return r;
        if (reintentar()) continue;
        return bloquearia() ? 0 : -1;
    }
}

// 关掉本地连接。
void local_cerrar(DescLocal d) {
    if (d >= 0) cerrar_nativo(nativo(d));
}

// 停止监听并删掉 socket 文件。
void local_dejar_de_escuchar(DescLocal escucha, const std::string& direccion) {
    if (escucha < 0) return;
    cerrar_nativo(nativo(escucha));
#if !defined(_WIN32)
    if (!es_tcp(direccion)) ::unlink(direccion.c_str());
#else
    (void)direccion;
#endif
}

}  // lin 命名空间结束
