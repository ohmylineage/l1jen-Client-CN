// 原版游戏的 .idx/.pak 容器。`.idx`：u32 数量 + 数量 × {u32 偏移, char 名字[20], u32 大小}。`Text.idx` 的条目用 DES 加密。`.pak` 映射进内存，一个文件是它的
// 一个切片。精灵：文件先在 `SpriteNN.pak` 找，NN =（名字字节和）& 15，没有再到 `Sprite.pak`（l1j-client 的 `getHashIndex`）。`SpriteNN` 里是较新的版本（比
// 如登录的 814.png 在 `Sprite00`，不在 `Sprite.pak`）。
#pragma once
#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <string_view>
#include <vector>
#include "plataforma/archivo_mapeado.h"

namespace lin {

class Pak {
public:
    bool abrir(const std::string& ruta_sin_extension, bool indice_cifrado, bool avisar = true);  // avisar：失败时写日志
    // 返回内容（映射文件的视图），不存在为空。名字小写。
    Bytes buscar(std::string_view nombre) const;
    // 包内文件数。
    size_t cantidad() const { return entradas_.size(); }
    // 给浏览器的：第 i 个条目的名字。
    std::string_view nombre(size_t i) const { return entradas_[i].nombre; }

private:
    struct Entrada {
        u64 hash;
        u32 offset, tam;
        char nombre[21];
    };
    std::vector<Entrada> entradas_;  // 按哈希排序，便于二分查找
    ArchivoMapeado datos_;
};

u64 hash_nombre(std::string_view nombre);  // 对转小写的名字算 64 位 FNV-1a

// 游戏的全部容器。第一个源是主安装（`juego=`）；后面是 `juego_extra=` 的目录，按顺序给前面缺的（精灵、地块、`sprite/` 与 `map/` 的散文件、html 页面）。文本表（.tbl、.def、h
// echizos）只从主要的来。
class Recursos {
public:
    bool abrir(const std::string& carpeta_juego, const std::vector<std::string>& extras = {});
    // 资源目录路径。
    const std::string& carpeta() const { return carpeta_; }

    Bytes sprite(std::string_view nombre) const;  // SpriteNN.pak、Sprite.pak，以及各来源的散装 sprite/
    Bytes tile(std::string_view nombre) const;  // Tile.pak，以及各来源的散装 Tile/
    // `Text.pak`：文件也用 DES 加密；返回的已解密。
    bool texto(std::string_view nombre, std::vector<u8>& salida) const;
    // 有 `relativa` 的第一个源（比如 "map/4/7fff8000.s32"、"sound/12.wav"）；都没有就是主源的路径。
    std::string ruta_archivo(const std::string& relativa) const;
    // 不记哪个源（0 = 主）满足了上次的查找；这说精灵名在哪里解。同样的查找但只在 `Sprite.pak`（基础文件）：跳过按哈希的 `SpriteNN.pak` 补丁。截图的那个 2009 客户端仍显示某些界面图（底条
    // 按钮）的基础美术，那些被补丁换过。
    Bytes sprite_base(std::string_view nombre) const;
    int fuente_de_sprite(std::string_view nombre) const;
    // 资源来源个数。
    size_t fuentes() const { return fuentes_.size(); }
    // 第 i 个来源的目录。
    const std::string& carpeta_de(size_t i) const { return fuentes_[i]->carpeta; }

    // 基础 sprite 包。
    const Pak& pak_sprites_base() const { return fuentes_[0]->sprite_base; }
    // 文字包（Text.pak）。
    const Pak& pak_textos() const { return fuentes_[0]->texto; }

private:
    struct Fuente {
        std::string carpeta;
        Pak sprite_base, sprite_hash[16], tile, texto;
        mutable std::mutex mu;  // 散装文件缓存（sprite() 会被多个线程调用）
        mutable std::unordered_map<std::string, ArchivoMapeado> sueltos;  // 映射为空 = 已知缺失
    };
    static Bytes suelto(const Fuente& f, std::string_view dir, std::string_view nombre);
    static Bytes en_fuente(const Fuente& f, std::string_view nombre);
    std::string carpeta_;
    std::vector<std::unique_ptr<Fuente>> fuentes_;
};

}  // lin 命名空间结束
