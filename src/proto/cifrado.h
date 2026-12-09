// Lineage 的流加密（`PROTOCOLO_RED.md` §4；同 L1J-JP 的 `Cipher.java`）。8 字节密钥由初始包的种子推出，每方向独立状态。每个包之后：k[0..3] ^= 明文前 4 字节；k[
// 4..7] += 0x287EFFC3。
#pragma once
#include "core/tipos.h"

namespace lin {

class Cifrado {
public:
    explicit Cifrado(u32 semilla);
    // 体至少 4 字节（客户端补到 4 的倍数）。
    void cifrar(u8* d, size_t n);
    void descifrar(u8* d, size_t n);

private:
    u8 k_[8];
    void actualizar(const u8 claro[4]);
};

}  // lin 命名空间结束
