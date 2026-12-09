// 线性（bump）分配器。整块一次重置，通常每帧结束：帧的临时数据不产生零散分配。
#pragma once
#include <cstdlib>
#include <new>
#include <string_view>
#include "core/tipos.h"

namespace lin {

class Arena {
public:
    // 按容量申请 arena 的整块内存。
    explicit Arena(size_t capacidad) : base_(static_cast<u8*>(std::malloc(capacidad))), cap_(capacidad) {}
    // 释放 arena 的整块内存。
    ~Arena() { std::free(base_); }
    Arena(const Arena&) = delete;
    Arena& operator=(const Arena&) = delete;

    void* reservar(size_t n, size_t alineacion = alignof(std::max_align_t)) {
        size_t inicio = (usado_ + alineacion - 1) & ~(alineacion - 1);
        if (inicio + n > cap_) return nullptr;
        usado_ = inicio + n;
        return base_ + inicio;
    }
    template <typename T>
    T* reservar_arreglo(size_t n) {
        return static_cast<T*>(reservar(sizeof(T) * n, alignof(T)));
    }
    // 把文本拷进 arena（以 \0 结尾）并返回副本的视图。
    std::string_view copiar(std::string_view s) {
        char* p = reservar_arreglo<char>(s.size() + 1);
        if (!p) return {};
        std::memcpy(p, s.data(), s.size());
        p[s.size()] = 0;
        return {p, s.size()};
    }
    // 把已用偏移归零：整块一次性回收，通常每帧末尾调用。
    void resetear() { usado_ = 0; }
    // 已经分配出去的字节数。
    size_t usado() const { return usado_; }
    // 总容量（字节）。
    size_t capacidad() const { return cap_; }

private:
    u8* base_;
    size_t cap_;
    size_t usado_ = 0;
};

}  // lin 命名空间结束
