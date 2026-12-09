// 只读的内存映射文件。游戏的 `.pak`（最多约 1.9 GB）不复制就读：操作系统加载被碰的页。
#pragma once
#include <string>
#include <vector>
#include "core/tipos.h"

namespace lin {

class ArchivoMapeado {
public:
    ArchivoMapeado() = default;
    // 析构：自动解除映射。
    ~ArchivoMapeado() { cerrar(); }
    ArchivoMapeado(const ArchivoMapeado&) = delete;
    ArchivoMapeado& operator=(const ArchivoMapeado&) = delete;
    // 移动构造：把映射的所有权接过来，源置空。
    ArchivoMapeado(ArchivoMapeado&& o) noexcept { *this = static_cast<ArchivoMapeado&&>(o); }
    ArchivoMapeado& operator=(ArchivoMapeado&& o) noexcept;

    bool abrir(const std::string& ruta);
    void cerrar();
    // 整个文件的字节视图。
    Bytes datos() const { return {datos_, tam_}; }

private:
    const u8* datos_ = nullptr;
    size_t tam_ = 0;
};

// 把映射某段的页从磁盘拉进来（免得之后用的时候等读）。阻塞到它们进内存：从预取线程调。
void traer_a_memoria(Bytes tramo);

// 完整读一个小文件（字体、地图）。不存在返回空。
bool leer_archivo(const std::string& ruta, std::vector<u8>& salida);

// Linux 上 `ruta` 原样不存在时，逐级不分大小写找（原版安装混着 "Sprite.pak"、"map/"、"Music1012.mp3"）。找不到，或 macOS 与 Windows 上（它们不分），返回 `ruta
// `。线程安全。`abrir` 与 `leer_archivo` 已经用它。
std::string ruta_real(const std::string& ruta);

}  // lin 命名空间结束
