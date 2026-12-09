#include <algorithm>
#include <cstdio>
#include <filesystem>
#include "recursos/des.h"
#include "recursos/pak.h"

namespace lin {

// ASCII 大写转小写。
static char minuscula(char c) { return (c >= 'A' && c <= 'Z') ? static_cast<char>(c + 32) : c; }

// 算文件名哈希（FNV-1a 64 位，名字先转小写）。
u64 hash_nombre(std::string_view nombre) {
    u64 h = 0xcbf29ce484222325ull;
    for (char c : nombre) {
        h ^= static_cast<u8>(minuscula(c));
        h *= 0x100000001b3ull;
    }
    return h;
}

// 打开一个 pak 包（可选解密索引）。
bool Pak::abrir(const std::string& base, bool indice_cifrado, bool avisar) {
    std::vector<u8> idx;
    if (!leer_archivo(base + ".idx", idx) || idx.size() < 4) {
        if (avisar) LIN_LOG("No se pudo leer %s.idx", base.c_str());
        return false;
    }
    if (!datos_.abrir(base + ".pak")) {
        if (avisar) LIN_LOG("No se pudo abrir %s.pak", base.c_str());
        return false;
    }
    LectorBinario l{idx};
    u32 n = l.u32_();
    if (static_cast<size_t>(n) * 28 + 4 > idx.size()) return false;
    if (indice_cifrado) Des(CLAVE_DES_LINEAGE).descifrar(idx.data() + 4, static_cast<size_t>(n) * 28);
    entradas_.resize(n);
    size_t validas = 0;
    for (u32 i = 0; i < n; ++i) {
        Entrada& e = entradas_[validas];
        e.offset = l.u32_();
        Bytes nom = l.tomar(20);
        e.tam = l.u32_();
        size_t len = 0;
        while (len < 20 && nom[len]) {
            e.nombre[len] = minuscula(static_cast<char>(nom[len]));
            ++len;
        }
        e.nombre[len] = 0;
        // 丢掉出 `.pak` 的条目（原索引有几条坏的）。
        if (static_cast<u64>(e.offset) + e.tam > datos_.datos().size()) continue;
        e.hash = hash_nombre({e.nombre, len});
        ++validas;
    }
    entradas_.resize(validas);
    // 重名时最后一条索引条目赢：`stable_sort` + 从尾找。
    std::stable_sort(entradas_.begin(), entradas_.end(), [](const Entrada& a, const Entrada& b) { return a.hash < b.hash; });
    return true;
}

// 按名字在包里查文件，返回解压后的字节。
Bytes Pak::buscar(std::string_view nombre) const {
    u64 h = hash_nombre(nombre);
    auto it = std::upper_bound(entradas_.begin(), entradas_.end(), h, [](u64 v, const Entrada& e) { return v < e.hash; });
    if (it == entradas_.begin() || (it - 1)->hash != h) return {};
    const Entrada& e = *(it - 1);
    return datos_.datos().subspan(e.offset, e.tam);
}

// 初始化资源目录（加载主包与附加包）。
bool Recursos::abrir(const std::string& carpeta, const std::vector<std::string>& extras) {
    carpeta_ = carpeta;
    fuentes_.clear();
    bool ok = true;
    auto agregar = [&](const std::string& c, bool primaria) {
        auto f = std::make_unique<Fuente>();
        f->carpeta = c;
        bool bien = f->sprite_base.abrir(c + "Sprite", false, primaria);
        bien = f->tile.abrir(c + "Tile", false, primaria) && bien;
        bien = f->texto.abrir(c + "Text", true, primaria) && bien;
        char nombre[16];
        for (int i = 0; i < 16; ++i) {
            std::snprintf(nombre, sizeof nombre, "Sprite%02d", i);
            f->sprite_hash[i].abrir(c + nombre, false, false);  // 可选：老版本安装里没有这些包
        }
        if (primaria) ok = bien;
        fuentes_.push_back(std::move(f));  // 不带 pak 的额外目录也能提供散装文件
    };
    agregar(carpeta, true);
    for (const std::string& e : extras) {
        if (e.empty()) continue;
        agregar(e.back() == '/' ? e : e + '/', false);
    }
    return ok;
}

// 某源的散文件 `<dir>/<名字>`（Linux 上不分大小写），映射一次并缓存。
Bytes Recursos::suelto(const Fuente& f, std::string_view dir, std::string_view nombre) {
    std::string clave(dir);
    clave += nombre;
    std::lock_guard l(f.mu);
    auto it = f.sueltos.find(clave);
    if (it == f.sueltos.end()) {
        ArchivoMapeado m;
        std::error_code ec;
        const std::string ruta = ruta_real(f.carpeta + clave);
        if (std::filesystem::is_regular_file(ruta, ec)) m.abrir(ruta);
        it = f.sueltos.emplace(std::move(clave), std::move(m)).first;
    }
    return it->second.datos();
}

// 在某个资源来源里查一个文件。
Bytes Recursos::en_fuente(const Fuente& f, std::string_view nombre) {
    unsigned suma = 0;
    for (char c : nombre) suma += static_cast<u8>(minuscula(c));
    Bytes b = f.sprite_hash[suma & 15].buscar(nombre);
    if (b.empty()) b = f.sprite_base.buscar(nombre);
    return b.empty() ? suelto(f, "sprite/", nombre) : b;
}

// 按名字取 sprite 数据。
Bytes Recursos::sprite(std::string_view nombre) const {
    for (const auto& f : fuentes_)
        if (Bytes b = en_fuente(*f, nombre); !b.empty()) return b;
    return {};
}

// 取基础 sprite 包里的同名文件。
Bytes Recursos::sprite_base(std::string_view nombre) const {
    for (const auto& f : fuentes_)
        if (Bytes b = f->sprite_base.buscar(nombre); !b.empty()) return b;
    return {};
}

// 这个 sprite 来自哪一个资源来源。
int Recursos::fuente_de_sprite(std::string_view nombre) const {
    for (size_t i = 0; i < fuentes_.size(); ++i)
        if (!en_fuente(*fuentes_[i], nombre).empty()) return static_cast<int>(i);
    return -1;
}

// 按名字取地图 tile 数据。
Bytes Recursos::tile(std::string_view nombre) const {
    for (const auto& f : fuentes_) {
        Bytes b = f->tile.buscar(nombre);
        if (b.empty()) b = suelto(*f, "Tile/", nombre);
        if (!b.empty()) return b;
    }
    return {};
}

// 判断名字是不是 HTML 页面。
static bool es_html(std::string_view n) {
    auto fin = [&](std::string_view e) { return n.size() >= e.size() && n.substr(n.size() - e.size()) == e; };
    return fin(".html") || fin(".htm");
}

// 读文本文件（自动处理编码与 HTML）。
bool Recursos::texto(std::string_view nombre, std::vector<u8>& salida) const {
    const size_t n = es_html(nombre) ? fuentes_.size() : 1;  // 文字 id 只来自主包
    for (size_t i = 0; i < n; ++i) {
        Bytes b = fuentes_[i]->texto.buscar(nombre);
        if (b.empty()) continue;
        salida.assign(b.begin(), b.end());
        Des(CLAVE_DES_LINEAGE).descifrar(salida.data(), salida.size());
        return true;
    }
    return false;
}

// 把相对路径换成资源目录下的完整路径。
std::string Recursos::ruta_archivo(const std::string& relativa) const {
    std::error_code ec;
    for (const auto& f : fuentes_)
        if (std::filesystem::exists(ruta_real(f->carpeta + relativa), ec)) return f->carpeta + relativa;
    return carpeta_ + relativa;
}

}  // lin 命名空间结束
