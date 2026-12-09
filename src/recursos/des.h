// 标准 DES（FIPS 46-3），ECB 模式，只 `Text.pak` / `Text.idx` 要的。游戏的密钥是 "~!@#%^$<"（见 l1j-client 的 `resources/pack.cpp`）。
#pragma once
#include "core/tipos.h"

namespace lin {

class Des {
public:
    explicit Des(const u8 clave[8]);
    void cifrar_bloque(u8 bloque[8]) const;
    void descifrar_bloque(u8 bloque[8]) const;
    // 原地解完整的 8 字节块；末尾剩下的不变（同游戏）。
    void descifrar(u8* datos, size_t n) const;

private:
    void procesar(u8 bloque[8], bool descifrando) const;
    u64 subclaves_[16];
};

extern const u8 CLAVE_DES_LINEAGE[8];

}  // lin 命名空间结束
