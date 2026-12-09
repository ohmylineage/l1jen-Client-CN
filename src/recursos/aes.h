// 标准 AES-128（FIPS-197），只解密：`Text.pak`（`list.spz`）与 Remastered（`.xml`、`.json`、`.ui`）加密文件要的。格式见 `docs/analisis/FORMAT
// OS_PAK.md`。
#pragma once
#include "core/tipos.h"

namespace lin {

class Aes128 {
public:
    explicit Aes128(const u8 clave[16]);
    void descifrar_bloque(u8 bloque[16]) const;

private:
    u8 subclaves_[176];
};

// 原地像游戏那样解：CBC 无填充，走完整的 16 字节块；末尾 n % 16 字节不过 AES，与最后一个密文块的前几字节 XOR。不到 16 字节没有块，数据不变。
void descifrar_cbc(const Aes128& aes, const u8 iv[16], u8* datos, size_t n);
// 用客户端密钥与向量调 `descifrar_cbc`。
void descifrar_aes_lineage(u8* datos, size_t n);

}  // lin 命名空间结束
