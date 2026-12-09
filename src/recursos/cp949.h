// 韩文 CP949（EUC-KR）。服务器用 CP949 发名字与消息（`ClientLanguage=1`）。画的时候不用 Unicode：KS X 1001 的码直接给出 `kor.fnt` 里的字形索引。转 Unicode
// （给输入法与日志）还留着。
#pragma once
#include "core/tipos.h"

namespace lin {

// CP949 对 (b1, b2) 在 `kor.fnt` 里的字形索引，字体没有（汉字、符号与 KS X 1001 之外的扩展音节）为 −1。
int indice_glifo_coreano(u8 b1, u8 b2);

}  // lin 命名空间结束
