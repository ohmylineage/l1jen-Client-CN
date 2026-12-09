// 图集打包：每张图放在页里哪，没地方时换哪一页。不碰 GPU（`Gpu` 用它上传；只在测试里单独测）。 - 每页按货架填（高度相近的行），从上到下。 - 按页的 LRU 替换：记每页上次被画是在哪一帧。全满时清掉最久没用的那页
// ，绝不清本帧用到的（它的实例已在绘制列表里），也不清第 0 页（矩形白块、字形与启动界面在那儿）。 - 存区域的（`Graficos`）必须忘掉被换那页的：见 `tomar_reemplazada()`。 - 如果某帧没地方是
// 因为所有页都在那帧被画了（大视图传送时会这样：每页都留着点还在屏上的东西，虽然几乎都是上一区的），那帧结束时清掉画得最少的那页。没这个新东西永远进不来：每帧都把同样的解码了又丢。
#pragma once
#include <vector>
#include "core/tipos.h"

namespace lin {

struct RegionAtlas {
    // x、y 与 `aura_dx` 是图集的 texel；w、h、ox、oy 是**逻辑**单位（原始像素）。
    u16 pagina = 0, x = 0, y = 0, w = 0, h = 0;
    i16 ox = 0, oy = 0;  // 原图绘制时的偏移
    u16 aura_dx = 0;  // 背包图标：祝福光晕图（(w+4) x (h+4) 逻辑）放在 x 右边 aura_dx 个 texel；0 = 没有
    u8 hd = 0;  // 高清素材：每个逻辑像素占几个 texel（4）；0 = 普通图（1 texel = 1 像素）
    // 这个区域是否有效（有图可画）。
    bool valida() const { return w != 0; }
    // 每个逻辑像素对应几个 texel。
    u32 escala_texel() const { return hd ? hd : 1u; }
    // 前 `lw` x `lh` 个逻辑像素覆盖的 texel 矩形（裁过的条等）。
    u32 texel_w(u32 lw) const { return lw * escala_texel(); }
};

class EmpaquetadoAtlas {
public:
    EmpaquetadoAtlas(u16 tam_pagina, u16 paginas);

    // w×h 图（1 px 边距）的位置。任何页都进不去（全满且本帧都用着，或图比一页还大）返回 false。
    bool reservar(u16 w, u16 h, u64 frame, RegionAtlas& r);
    // w×h 图（带边距）在空页里放得下吗？
    bool cabe(u32 w, u32 h) const { return w + 1 <= tam_ && h + 1 <= tam_; }
    // `pagina` 里有东西在 `frame` 被画。
    void usar(u16 pagina, u64 frame) {
        uso_[pagina] = frame;
        ++dibujos_[pagina];
    }
    // 每帧结束时（已呈现）：如果缺地方，清掉画得最少的那页（见上）。
    void fin_de_frame();
    // 上次 `reservar` 或 `fin_de_frame` 清的页（没有为 −1）。每次 `reservar` 后与每帧开头查。
    int tomar_reemplazada() {
        int p = reemplazada_;
        reemplazada_ = -1;
        return p;
    }
    // 有东西的页（已经开始填的）。
    u32 paginas_usadas() const { return abiertas_; }
    // 累计的图集替换次数（性能统计）。
    u32 reemplazos() const { return reemplazos_; }

private:
    struct Estante {
        u16 y, h, x;
    };
    bool en_pagina(u16 p, u16 w, u16 h, RegionAtlas& r);
    void vaciar(u16 pagina);  // 清空它准备重填，并用 tomar_reemplazada 通知

    u16 tam_, paginas_;
    std::vector<std::vector<Estante>> estantes_;
    std::vector<u16> y_libre_;
    std::vector<u64> uso_;
    std::vector<u32> dibujos_;  // 本帧每页面的实例数
    bool falta_lugar_ = false;  // 本帧有 reservar 失败过：所有页都在用
    u16 actual_ = 0;
    u32 abiertas_ = 1;
    int reemplazada_ = -1;
    u32 reemplazos_ = 0;
};

}  // lin 命名空间结束
