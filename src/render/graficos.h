// 图形缓存：游戏资源 → 图集里的区域。第一次请求时解码，也记住失败（无效区域）免得每帧重试。地块与精灵帧要等它的 `.til` 或 `.spr` 在内存里（`Precarga`）：那之前返回空区域、不记住，一两帧后才画出来。界
// 面图、图标与字形当场读（数量少，且在固定画面里）。
#pragma once
#include <deque>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>
#include "core/mapa_hash.h"
#include "recursos/fuente.h"
#include "recursos/hd_pack.h"
#include "recursos/pak.h"
#include "recursos/precarga.h"
#include "recursos/sprites.h"
#include "recursos/tabla_sprites.h"
#include "recursos/tiles.h"
#include "render/gpu.h"

namespace lin {

class Graficos {
    // 构造：绑定 GPU、资源与位图字体。
public:
    Graficos(Gpu& gpu, const Recursos& rec, const FuenteBitmap& fuente) : gpu_(gpu), rec_(rec), fuente_(fuente) {}

    // 界面图 N："Ne.img"、"N.img"（带自己的透明色）。
    const RegionAtlas& img(u32 n);
    // 世界地图第 n 张图（原版解码，无 HD），在 (px, py) 裁出前 `mw` x `mh` 像素，乘 `alfa`（mw*mh 字节，"0.alp" 遮罩：软边缘）。缓存的区域：只在 n 或裁剪位置变了才重做（复
    // 用缓冲区）。
    const RegionAtlas& img_base(u32 n);  // img(n) 只用基础 Sprite.pak（底栏按钮的静止态）
    const RegionAtlas& img_mascara(u32 n, int px, int py, const u8* alfa, int mw, int mh);
    // N.png 图（壁纸、选角动画）。
    const RegionAtlas& png(u32 n);
    // 游戏外的 PNG（自家 logo），带它的 alpha。读不了就是空区域。
    const RegionAtlas& png_archivo(const std::string& ruta);
    // 半块地面：`.s32` 的值（game << 8 | tile）与半边。
    const RegionAtlas& medio_tile(u32 valor, bool derecha);
    // 半透明地块（影子；见 `tiles.h`）。`pendiente`：它的 `.til` 还不在内存里。
    bool tile_translucido(u32 valor, bool& pendiente);
    ModoMezcla tile_modo(u32 valor, bool& pendiente);
    // 已合成的精灵帧："<gfx>-<sub>.spr" 文件，帧。
    const RegionAtlas& frame_sprite(GfxId gfx_archivos, u16 sub, u16 frame);
    // 读出的 `.spr`（在缓存里）；缺或还在加载（`pendiente`）时为 `nullptr`。它的部件给绘制顺序。
    const ArchivoSpr* archivo_spr(GfxId gfx, u16 sub, bool& pendiente);
    // 因为数据还没到（正在加载，或本帧图集没地方）而返回的区域：不是失败，下一帧再要。比较的是地址：要把返回的引用传进去，不是副本。
    bool pendiente(const RegionAtlas& r) const { return &r == &pendiente_; }
    const RegionAtlas& glifo(u32 g);
    // 背包图标 `N.tbt`（N = 物品的背包 gfx）。
    const RegionAtlas& icono(u32 n);
    // 血盟徽章（`S_Emblem`：16 × 12 像素 RGB555）；还没到就是空区域。
    const RegionAtlas& emblema(u32 clan);
    void poner_emblema(u32 clan, Bytes datos, u32 ahora_ms);
    // 徽章缓存文件，同原版的 `Emblem.dat`（0x424640 / 0x424870）：u32 0x200（容量）、u32 数量、数量 x {u32 血盟, u32 数据位移, u32 时间} 按血盟排序、数量 x
    //  384 字节 RGB555。最多 512 个血盟；缓存满就替换最旧的。有变化才写。
    void emblemas_cargar(const std::string& ruta);
    bool emblemas_guardar(const std::string& ruta);
    // checkbmp 的预览：16 x 12 的 RGB555 图，用 `emblema(CLAN_VISTA)` 显示；从不进缓存或磁盘。
    static constexpr u32 CLAN_VISTA = 0xFFFFFFFFu;
    void poner_emblema_vista(Bytes datos);
    // 血盟徽章是否有未保存的改动。
    bool emblemas_sucios() const { return emblemas_sucios_; }
    void emblemas_vaciar();

    // CP949 文本，用原版字体；返回像素宽度。HD 文本：字形作为一个字段（`recursos/fuente_hd.h`），与像素字形分开缓存。空白就是无效区域。
    const RegionAtlas& glifo_hd(u32 g);
    // 用这个绘制顺序键的文本经过 HD 通道（`CAPA_EFECTOS` 及以上，HD 开着且可用）时为 true。
    bool texto_hd_para(u64 clave_orden) const;
    // 给定字形的 HD 字段，作 1 位掩码（`filas` 行、每行 `ancho` 位，第 0 位是最左，每行一字节）；`id` 必须每字形唯一。HUD 的数字字体用它，那些不在字体文件里。
    const RegionAtlas& glifo_hd_mascara(u32 id, int ancho, int filas, const u8* bits);
    int texto(std::string_view t, float x, float y, u64 clave, u32 color = BLANCO);
    // 原版界面 HTML 页面的文本：比例字体，无阴影无描边。
    int texto_html(std::string_view t, float x, float y, u64 clave, u32 color = BLANCO, bool negrita = false);
    // 带 1 px 黑阴影的文本（同角色上的名字）。
    int texto_sombra(std::string_view t, float x, float y, u64 clave, u32 color = BLANCO);
    // 同样这些，但用整数或混合坐标（界面按整数像素）：这里转成 float，而不是每次调用 `static_cast`。用模板而不是 int 重载，这样 float 与 int 混用的调用不产生歧义。
    template <class X, class Y>
        requires std::is_arithmetic_v<X> && std::is_arithmetic_v<Y>
    int texto(std::string_view t, X x, Y y, u64 clave, u32 color = BLANCO) {
        return texto(t, static_cast<float>(x), static_cast<float>(y), clave, color);
    }
    template <class X, class Y>
        requires std::is_arithmetic_v<X> && std::is_arithmetic_v<Y>
    int texto_sombra(std::string_view t, X x, Y y, u64 clave, u32 color = BLANCO) {
        return texto_sombra(t, static_cast<float>(x), static_cast<float>(y), clave, color);
    }

    // `eng.fnt` 的文本，带 0x4334f0 的四向 1 px 描边（颜色 `color`，描边 `contorno`，默认黑 0x5004f0）。
    int texto_contorno(std::string_view t, float x, float y, u64 clave, u32 color = BLANCO, u32 contorno = 0xFF000000u);

    // 原版客户端世界里的名字标签：1 px 黑描边；`nivel` != 0 时先一圈约 8x14 的黑晕，再把 `nivel` 作 1 px 彩色描边（怪物等级范围，0x433a90 + 0x4334f0）；填充保留 `c
    // olor`。
    int texto_nombre(std::string_view t, float x, float y, u64 clave, u32 color, u32 nivel = 0);

    // 在 `dir` 启用界面 HD 包（`img()`/`icono()` 优先用它的图）。读不了返回 false（并关掉 HD）。
    bool abrir_hd(const std::string& dir) { return hd_abierto_ = hd_.abrir(dir); }
    // 高清素材包是否已打开。
    bool hd_activo() const { return hd_abierto_; }

    // 底层的 GPU 对象。
    Gpu& gpu() { return gpu_; }
    // 每帧开头：预取完了的东西，并忘掉上一帧结束时清空的图集页（`EmpaquetadoAtlas::fin_de_frame`）。
    void nuevo_frame() {
        precarga_.actualizar();
        if (int p = gpu_.tomar_pagina_reemplazada(); p >= 0) olvidar_pagina(static_cast<u16>(p));
    }
    // 还在进行中的预解码数量。
    u32 precargas_en_curso() const { return precarga_.en_curso(); }
    // 测量：上次调用以来的解码时间与新图形数。
    double tomar_ms_decodificacion() { double v = ms_decodificacion_; ms_decodificacion_ = 0; return v; }
    // 取走本帧解码耗时（毫秒）计数。
    u32 tomar_decodificados() { u32 v = decodificados_; decodificados_ = 0; return v; }

private:
    enum Tipo : u64 { T_IMG = 1, T_PNG, T_TILE, T_SPR, T_GLIFO, T_ICONO, T_EMBLEMA, T_ARCHIVO, T_MAPA };
    // 缓存键：类型 + 值。
    static u64 clave(Tipo t, u64 v) { return (static_cast<u64>(t) << 56) | v; }
    enum class Carga { OK, FALLO, PENDIENTE };
    // 找 k；没有就用 `decodificar` 在 `tmp_` 里解码（返回 `Carga`）并上传到图集。
    template <class F>
    const RegionAtlas& cargar(u64 k, F&& decodificar);
    const RegionAtlas& guardar(u64 k, bool ok);
    void olvidar(u32 casillero);
    void olvidar_pagina(u16 pagina);
    const RegionAtlas* buscar(u64 k) const;
    // 不存在或还不在内存里（`pendiente`）时为 `nullptr`。
    const JuegoTiles* juego_tiles(u32 n, bool& pendiente);

    Gpu& gpu_;
    const Recursos& rec_;
    const FuenteBitmap& fuente_;
    MapaHash indice_{4096};
    // 用 `deque`：增长不挪区域，所以已返回的引用仍然有效（要图标之后画文本可能在同一帧加字形）。
    std::deque<RegionAtlas> regiones_;
    RegionAtlas pendiente_;  // 还有东西没准备好时返回的空区域（不入缓存）
    std::vector<u64> claves_;  // 每个区域的键（用于遗忘）
    std::vector<u32> libres_;  // 被遗忘的区域，可复用
    MapaHash indice_tiles_, indice_spr_;
    MapaHash datos_emblema_{64};  // 血盟 -> 在 emblemas_ 里的偏移
    std::vector<u8> emblemas_;  // 各血盟 S_Emblem 的 RGB555 字节
    std::vector<u32> emblema_clan_, emblema_t_;  // 按槽位（偏移 / 384）：血盟与进入时刻
    bool emblemas_sucios_ = false;
    u8 emblema_vista_[384] = {};
    std::vector<JuegoTiles> juegos_;
    std::vector<ArchivoSpr> sprs_;
    Precarga precarga_;
    ImagenRGBA tmp_;
    ImagenRGBA mapa_src_;  // img_mascara：解码后的图，同一请求期间保留
    u32 mapa_src_n_ = 0;
    u64 mapa_clave_ = 0;  // 缓存里遮罩裁切的键（0 = 没有）
    HdPack hd_;
    bool hd_abierto_ = false;
    u32 escala_tmp_ = 1;  // tmp_ 里每个逻辑像素占几个 texel（高清素材包是 HD_SCALE）
    u16 aura_w_ = 0;  // tmp_ 里放的是图标 + 光晕时图标的宽度（见 RegionAtlas::aura_dx）
    std::vector<GlifoTexto> glifos_tmp_;
    double ms_decodificacion_ = 0;

    u32 decodificados_ = 0;
};

}  // lin 命名空间结束
