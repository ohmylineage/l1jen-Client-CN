#include "proto/hilo_red.h"
#include "proto/comandos.h"

namespace lin {

namespace {
constexpr auto INTERVALO_MANTENER_VIVO = std::chrono::seconds(20);
}

// 起网络线程并连到服务器（异步，连接在后台完成）。
void HiloRed::iniciar(const std::string& host, u16 puerto, const TablaOpcodes& tabla) {
    cerrar();
    host_ = host;
    puerto_ = puerto;
    tabla_ = tabla;
    error_.clear();
    // 上一个连接剩下的（崩时入队的一步、keepalive）不能在这一版的版本与登录之前发出去。线程已经结束了：没人再碰队列。
    entrada_.vaciar();
    salida_.vaciar();
    en_juego_ = false;
    parar_ = false;
    estado_ = EstadoRed::CONECTANDO;
    lector_ = std::thread(&HiloRed::leer, this);
}

// 断开并停掉网络线程。
void HiloRed::cerrar() {
    parar_ = true;
    socket_.cerrar();  // 解开 recv 的阻塞（cerrar 会打断连接）
    {
        std::lock_guard<std::mutex> lk(mtx_);
    }
    cv_.notify_all();
    if (lector_.joinable()) lector_.join();
    if (escritor_.joinable()) escritor_.join();
    socket_.cerrar();  // 关闭期间读线程可能已经连上了
    if (estado_ != EstadoRed::INACTIVA) estado_ = EstadoRed::CERRADA;
}

// 把一条待发的包体排进发送队列。
void HiloRed::enviar(Bytes cuerpo) {
    salida_.empujar(cuerpo);
    {
        std::lock_guard<std::mutex> lk(mtx_);  // 持锁：写线程不会在「查看」与「等待」之间漏掉通知
    }
    cv_.notify_one();
}

// 读线程主循环：收到 TCP 数据，解密并写进接收环。
void HiloRed::leer() {
    if (!socket_.conectar(host_, puerto_, 5000, &parar_)) {
        if (!parar_) {
            error_ = "No se pudo conectar a " + host_ + ":" + std::to_string(puerto_);
            estado_ = EstadoRed::ERROR;
        }
        return;
    }
    std::vector<u8> buf(65536);
    bool primero = true;
    while (!parar_) {
        u8 cab[2];
        if (!socket_.leer_exacto(cab, 2)) break;
        size_t n = static_cast<size_t>(cab[0] | (cab[1] << 8));
        if (n < 2) break;
        n -= 2;
        if (!socket_.leer_exacto(buf.data(), n)) break;
        if (primero) {
            // `INITPACKET`：[opcode][u32 种子][…] 不加密。
            if (n < 5 || buf[0] != tabla_.cable_init) {
                error_ = "El servidor no envió el paquete inicial esperado. Recibido " + std::to_string(n ? buf[0] : 0) +
                         " vs Esperado " + std::to_string(tabla_.cable_init);
                estado_ = EstadoRed::ERROR;
                return;  // socket 由 cerrar() 在主线程关掉
            }
            u32 semilla = static_cast<u32>(buf[1]) | (static_cast<u32>(buf[2]) << 8) | (static_cast<u32>(buf[3]) << 16) |
                          (static_cast<u32>(buf[4]) << 24);
            rx_ = std::make_unique<Cifrado>(semilla);
            tx_ = std::make_unique<Cifrado>(semilla);
            primero = false;
            escritor_ = std::thread(&HiloRed::escribir, this);
            estado_ = EstadoRed::CONECTADA;
            continue;
        }
        if (n == 0) continue;  // 没有 opcode：不用解码
        rx_->descifrar(buf.data(), n);
        // 队列满（主线程不取：窗口隐藏、调试器）：等而不烧 CPU。
        while (!entrada_.empujar({buf.data(), n}) && !parar_) std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    if (!parar_) {
        if (error_.empty()) error_ = "El servidor cerró la conexión";
        estado_ = EstadoRed::CERRADA;
    }
    {
        std::lock_guard<std::mutex> lk(mtx_);
    }
    cv_.notify_all();
}

// 写线程主循环：从发送队列取数据，加密后发出去。
void HiloRed::escribir() {
    std::vector<u8> cuerpo, trama;
    auto mandar = [&] {
        tx_->cifrar(cuerpo.data(), cuerpo.size());
        trama.resize(cuerpo.size() + 2);
        trama[0] = static_cast<u8>(trama.size());
        trama[1] = static_cast<u8>(trama.size() >> 8);
        std::memcpy(trama.data() + 2, cuerpo.data(), cuerpo.size());
        return socket_.escribir(trama.data(), trama.size());
    };
    // `C_KeepAlive` 从这里发不从帧发：主循环停了（窗口最小化或 macOS 上隐藏），服务器照样收到，不会因为不活动切断。
    auto ultimo_vivo = std::chrono::steady_clock::now();
    while (!parar_) {
        const auto ahora = std::chrono::steady_clock::now();
        if (!en_juego_) ultimo_vivo = ahora;
        if (ahora - ultimo_vivo >= INTERVALO_MANTENER_VIVO) {
            Escritor vivo = cmd::mantener_vivo(tabla_);
            const Bytes b = vivo.cuerpo();
            cuerpo.assign(b.begin(), b.end());
            if (!mandar()) break;
            ultimo_vivo = ahora;
        }
        if (salida_.sacar(cuerpo)) {
            if (!mandar()) break;
            continue;
        }
        std::unique_lock<std::mutex> lk(mtx_);
        cv_.wait_for(lk, std::chrono::seconds(1), [&] { return parar_.load() || !salida_.vacio(); });
    }
}

}  // lin 命名空间结束
