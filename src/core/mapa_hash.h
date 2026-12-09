// 开放寻址的 u64 → u32 哈希表，线性探测，向后移位删除（没有墓碑）。内存连续；到 70% 占用时增长。
#pragma once
#include <algorithm>
#include <vector>
#include "core/tipos.h"

namespace lin {

class MapaHash {
public:
    static constexpr u64 VACIA = ~0ull;  // 保留键值，表示空槽

    explicit MapaHash(size_t capacidad_inicial = 64) { redimensionar(potencia2(capacidad_inicial)); }

    // 按键查找：返回值的指针，没有返回空（线性探测）。
    const u32* buscar(u64 clave) const {
        size_t m = claves_.size() - 1;
        for (size_t i = mezclar(clave) & m;; i = (i + 1) & m) {
            if (claves_[i] == clave) return &valores_[i];
            if (claves_[i] == VACIA) return nullptr;
        }
    }
    // 非 const 版本：复用 const 查找后去掉 const。
    u32* buscar(u64 clave) { return const_cast<u32*>(static_cast<const MapaHash*>(this)->buscar(clave)); }

    // 插入或覆盖键值；占用超过 70% 先扩容一倍。
    void poner(u64 clave, u32 valor) {
        if ((n_ + 1) * 10 > claves_.size() * 7) redimensionar(claves_.size() * 2);
        size_t m = claves_.size() - 1;
        for (size_t i = mezclar(clave) & m;; i = (i + 1) & m) {
            if (claves_[i] == clave) { valores_[i] = valor; return; }
            if (claves_[i] == VACIA) { claves_[i] = clave; valores_[i] = valor; ++n_; return; }
        }
    }

    // 按键删除：用向后移位填坑，不留墓碑。
    bool quitar(u64 clave) {
        size_t m = claves_.size() - 1;
        size_t i = mezclar(clave) & m;
        while (claves_[i] != clave) {
            if (claves_[i] == VACIA) return false;
            i = (i + 1) & m;
        }
        // 向后移位：把后面同组的元素移进空位。
        size_t j = i;
        for (;;) {
            j = (j + 1) & m;
            if (claves_[j] == VACIA) break;
            size_t ideal = mezclar(claves_[j]) & m;
            bool mover = (i <= j) ? (ideal <= i || ideal > j) : (ideal <= i && ideal > j);
            if (mover) {
                claves_[i] = claves_[j];
                valores_[i] = valores_[j];
                i = j;
            }
        }
        claves_[i] = VACIA;
        --n_;
        return true;
    }

    // 清空所有槽位，计数归零。
    void limpiar() {
        std::fill(claves_.begin(), claves_.end(), VACIA);
        n_ = 0;
    }
    // 当前键值对数量。
    size_t tamano() const { return n_; }

// 把容量向上取到 2 的幂。
private:
    static size_t potencia2(size_t n) {
        size_t p = 16;
        while (p < n) p <<= 1;
        return p;
    }
    static u64 mezclar(u64 x) {  // splitmix64 混洗
        x += 0x9e3779b97f4a7c15ull;
        x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ull;
        x = (x ^ (x >> 27)) * 0x94d049bb133111ebull;
        return x ^ (x >> 31);
    }
    // 按新容量重建表，并把现有键值重新插进去。
    void redimensionar(size_t nueva) {
        std::vector<u64> ck = std::move(claves_);
        std::vector<u32> cv = std::move(valores_);
        claves_.assign(nueva, VACIA);
        valores_.assign(nueva, 0);
        n_ = 0;
        for (size_t i = 0; i < ck.size(); ++i)
            if (ck[i] != VACIA) poner(ck[i], cv[i]);
    }

    std::vector<u64> claves_;
    std::vector<u32> valores_;
    size_t n_ = 0;
};

}  // lin 命名空间结束
