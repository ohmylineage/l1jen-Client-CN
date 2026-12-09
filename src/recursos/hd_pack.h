// 可选的界面 HD 包：`img_<id>.png` / `tbt_<id>.png` 是 `HD_SCALE` 倍原尺寸，加 `manifest.tsv`（名字、sha、w、h、ox、oy、duplicate_of）。图保留原
// 逻辑尺寸与绘制位移；只有 texel 密度变。不在仓库里：运行时从 `hd=` 指的目录读。
#pragma once
#include <string>
#include <string_view>
#include <vector>
#include "core/mapa_hash.h"
#include "recursos/imagen.h"

namespace lin {

constexpr int HD_SCALE = 4;

class HdPack {
public:
    enum class Tipo : u8 { IMG = 0, TBT = 1 };

    // 读 `<dir>/manifest.tsv`（清单也可在 `manifest_dir`，默认 = dir）。缺或空返回 false。
    bool abrir(const std::string& dir);
    // 素材包是否已打开。
    bool abierto() const { return !entradas_.empty(); }
    // 清单里的条目数。
    size_t cantidad() const { return entradas_.size(); }
    // 解析清单文本（与打开分开，给测试）。
    void leer_manifest(std::string_view texto);

    // 一个条目的逻辑尺寸/位移；包里没那张图返回 false。
    bool info(Tipo t, u32 id, u16& w, u16& h, i16& ox, i16& oy) const;
    // 把 HD PNG 解到 `out`（预乘 alpha，逻辑 ox/oy）。缺、读不了、尺寸不是 `HD_SCALE` 倍逻辑尺寸、或大于 `max_w` x `max_h` texel 返回 false。
    bool cargar(Tipo t, u32 id, ImagenRGBA& out, u32 max_w, u32 max_h) const;

private:
    struct Entrada {
        u16 w = 0, h = 0;
        i16 ox = 0, oy = 0;
        std::string archivo;  // 图像是另一张的副本时给的基础文件名；空 = 用自己
    };
    // 缓存键：类型 + id。
    static u64 clave(Tipo t, u32 id) { return (static_cast<u64>(t) << 32) | id; }
    std::string dir_;
    std::vector<Entrada> entradas_;
    MapaHash indice_{16384};
};

// 直 alpha → 预乘（所以双线性过滤不会把透明 texel 的颜色拖出来）。
void premultiplicar(ImagenRGBA& img);

// 裁过的 HD 区域逻辑 → texel 对应：前 `logical` 个像素覆盖 logical * scale 个 texel。
constexpr u32 hd_texels(u32 logical, u32 scale) { return logical * scale; }

}  // lin 命名空间结束
