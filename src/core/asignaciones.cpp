// 替换全局 operator new：按线程统计分配次数，实际内存交给 malloc。放在可执行文件的源里（不放静态库，链接器可能把它丢掉）。
#include <cstdlib>
#include <new>
#if defined(_WIN32)
#include <malloc.h>  // `_aligned_malloc`：Windows 没有 `aligned_alloc`
#endif
#include "core/asignaciones.h"

namespace lin {
namespace {
thread_local u64 contador = 0;
}
// 返回当前线程累计的分配次数（只读计数器）。
u64 asignaciones_hilo() { return contador; }
}  // lin 命名空间结束

namespace {
// 计一次分配后转给 malloc；失败直接 abort（本工程不开异常）。
void* reservar(std::size_t n) {
    ++lin::contador;
    if (void* p = std::malloc(n ? n : 1)) return p;
    std::abort();  // 不开异常（-fno-exceptions）：拿不到内存就没法继续
}
// 计一次对齐分配：Windows 用 `_aligned_malloc`，其他平台用 `aligned_alloc`。
void* reservar_alineado(std::size_t n, std::align_val_t al) {
    ++lin::contador;
    std::size_t a = static_cast<std::size_t>(al);
#if defined(_WIN32)
    if (void* p = _aligned_malloc(n ? n : 1, a)) return p;
#else
    if (void* p = std::aligned_alloc(a, (n + a - 1) / a * a)) return p;
#endif
    std::abort();  // 不开异常（-fno-exceptions）：拿不到内存就没法继续
}
// 用 `_aligned_malloc` 分配的要用 `_aligned_free` 释放，不是 `free`。
// 释放对齐分配的内存：Windows 必须配 `_aligned_free`。
void liberar_alineado(void* p) {
#if defined(_WIN32)
    _aligned_free(p);
#else
    std::free(p);
#endif
}
}  // 匿名命名空间结束

// 替换 `operator new`：只计数，实际交给 malloc。
void* operator new(std::size_t n) { return reservar(n); }
// 替换 `operator new[]`：同 new 的数组版本。
void* operator new[](std::size_t n) { return reservar(n); }
// 替换带对齐参数的 `operator new`。
void* operator new(std::size_t n, std::align_val_t al) { return reservar_alineado(n, al); }
// 替换带对齐参数的 `operator new[]`。
void* operator new[](std::size_t n, std::align_val_t al) { return reservar_alineado(n, al); }
// nothrow 版 `operator new`：计数后走 malloc，失败返回空指针。
void* operator new(std::size_t n, const std::nothrow_t&) noexcept { ++lin::contador; return std::malloc(n ? n : 1); }
// nothrow 版 `operator new[]`：同上。
void* operator new[](std::size_t n, const std::nothrow_t&) noexcept { ++lin::contador; return std::malloc(n ? n : 1); }
// 替换 `operator delete`：直接 free。
void operator delete(void* p) noexcept { std::free(p); }
// 替换 `operator delete[]`：直接 free。
void operator delete[](void* p) noexcept { std::free(p); }
// 替换带尺寸参数的 `operator delete`：忽略尺寸，直接 free。
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
// 替换带尺寸参数的 `operator delete[]`：同上。
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }
// 替换带对齐参数的 `operator delete`。
void operator delete(void* p, std::align_val_t) noexcept { liberar_alineado(p); }
// 替换带对齐参数的 `operator delete[]`。
void operator delete[](void* p, std::align_val_t) noexcept { liberar_alineado(p); }
// 替换同时带尺寸与对齐参数的 `operator delete`。
void operator delete(void* p, std::size_t, std::align_val_t) noexcept { liberar_alineado(p); }
// 替换同时带尺寸与对齐参数的 `operator delete[]`。
void operator delete[](void* p, std::size_t, std::align_val_t) noexcept { liberar_alineado(p); }
