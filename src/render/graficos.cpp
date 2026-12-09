#include "render/graficos.h"
#include "recursos/fuente_hd.h"
#include <algorithm>
#include <cstdio>
#include "render/icon_aura.h"
#include "plataforma/archivo_mapeado.h"

namespace lin {

// 按键查已缓存的图集区域，没有返回空。
const RegionAtlas* Graficos::buscar(u64 k) const {
    const u32* i = indice_.buscar(k);
    return i ? &regiones_[*i] : nullptr;
}

template <class F>
const RegionAtlas& Graficos::cargar(u64 k, F&& decodificar) {
    if (const RegionAtlas* r = buscar(k)) return *r;
    u64 t0 = SDL_GetPerformanceCounter();
    Carga c = decodificar();
    if (c == Carga::PENDIENTE) {
        return pendiente_;  // 不记在缓存里：下一帧再请求一次
    }
    const RegionAtlas& r = guardar(k, c == Carga::OK);
    ms_decodificacion_ += static_cast<double>(SDL_GetPerformanceCounter() - t0) * 1000.0 / SDL_GetPerformanceFrequency();
    ++decodificados_;
    return r;
}

// 按键取区域：命中有缓存，没命中就上传/解码后存进缓存。
const RegionAtlas& Graficos::guardar(u64 k, bool ok) {
    RegionAtlas r;
    if (!ok) aura_w_ = 0;
    const u32 escala = escala_tmp_;
    escala_tmp_ = 1;
    if (ok && !gpu_.cabe_en_atlas(tmp_)) {
        // 比一页还大：永远装不进。记成失败，否则每帧都要重读重解码。
        LIN_LOG("Imagen de %ux%u: no entra en el atlas", tmp_.ancho, tmp_.alto);
        ok = false;
    }
    if (ok && !gpu_.subir(tmp_, r, escala)) {
        // 本帧没地方（上传缓冲满或图集没空页）：不记，重试。
        aura_w_ = 0;
        return pendiente_;
    }
    if (aura_w_) {  // 图标和光晕是一张图传上去的：这个区域只盖住图标
        r.aura_dx = aura_w_;  // texel
        r.w = static_cast<u16>(aura_w_ / escala);
        r.h = static_cast<u16>(r.h - AURA_PAD);  // 逻辑尺寸：上传时把 (h + pad × 缩放) 个 texel 除过缩放
        aura_w_ = 0;
    }
    if (int p = gpu_.tomar_pagina_reemplazada(); p >= 0) olvidar_pagina(static_cast<u16>(p));
    u32 i;
    if (!libres_.empty()) {
        i = libres_.back();
        libres_.pop_back();
    } else {
        i = static_cast<u32>(regiones_.size());
        regiones_.emplace_back();
        claves_.emplace_back();
    }
    regiones_[i] = ok ? r : RegionAtlas{};
    claves_[i] = k;
    indice_.poner(k, i);
    return regiones_[i];
}

// 释放第 i 格：它的键移出索引，再要时重新解码。
void Graficos::olvidar(u32 i) {
    indice_.quitar(claves_[i]);
    regiones_[i] = {};
    libres_.push_back(i);
}

// 图集里那一页被替换：在那里面的东西再要时重新解码。
void Graficos::olvidar_pagina(u16 pagina) {
    for (u32 i = 0; i < regiones_.size(); ++i)
        if (regiones_[i].valida() && regiones_[i].pagina == pagina) olvidar(i);
}

// 取编号 n 的界面图（按需解码进图集）。
const RegionAtlas& Graficos::img(u32 n) {
    return cargar(clave(T_IMG, n), [&] {
        if (hd_abierto_ && hd_.cargar(HdPack::Tipo::IMG, n, tmp_, TAM_PAGINA - 1, TAM_PAGINA - 1)) {
            escala_tmp_ = HD_SCALE;
            return Carga::OK;
        }
        char nombre[32];
        std::snprintf(nombre, sizeof nombre, "%ue.img", n);
        Bytes b = rec_.sprite(nombre);
        if (b.empty()) {
            std::snprintf(nombre, sizeof nombre, "%u.img", n);
            b = rec_.sprite(nombre);
        }
        return !b.empty() && decodificar_img(b, tmp_) ? Carga::OK : Carga::FALLO;
    });
}

// 界面第 n 张图只用基础 `Sprite.pak`。底条按钮（奇数 id 1005..1017）的静止美术有两份：基础文件里是 2009 截图静止时显示的棕色单色图标，某个 `SpriteNN.pak` 补丁把它换成暗地块版。
// exe 静止时画第一个 id（0x47c760），所以这里用它被截图那个客户端的样子。
const RegionAtlas& Graficos::img_base(u32 n) {
    return cargar(clave(T_IMG, n | 0x40000000u), [&] {
        char nombre[32];
        std::snprintf(nombre, sizeof nombre, "%ue.img", n);
        Bytes b = rec_.sprite_base(nombre);
        if (b.empty()) {
            std::snprintf(nombre, sizeof nombre, "%u.img", n);
            b = rec_.sprite_base(nombre);
        }
        if (b.empty() || !decodificar_img(b, tmp_)) return Carga::FALLO;
        return Carga::OK;
    });
}

// 按遮罩裁出 img(n) 的一块（用于半透明/形状遮罩）。
const RegionAtlas& Graficos::img_mascara(u32 n, int px, int py, const u8* alfa, int mw, int mh) {
    const u64 k = clave(T_MAPA, static_cast<u64>(n) | static_cast<u64>(px & 0xFFFF) << 16 | static_cast<u64>(py & 0xFFFF) << 32);
    if (k != mapa_clave_) {  // 视图移动了或换了图：上次的裁切作废
        if (const u32* i = indice_.buscar(mapa_clave_)) olvidar(*i);
        mapa_clave_ = k;
    }
    return cargar(k, [&] {
        if (mapa_src_n_ != n) {
            mapa_src_n_ = 0;
            char nombre[32];
            std::snprintf(nombre, sizeof nombre, "%ue.img", n);
            Bytes b = rec_.sprite(nombre);
            if (b.empty()) {
                std::snprintf(nombre, sizeof nombre, "%u.img", n);
                b = rec_.sprite(nombre);
            }
            if (b.empty() || !decodificar_img(b, mapa_src_)) return Carga::FALLO;
            mapa_src_n_ = n;
        }
        const int cw = std::min<int>(mw, mapa_src_.ancho - px), ch = std::min<int>(mh, mapa_src_.alto - py);
        if (px < 0 || py < 0 || cw <= 0 || ch <= 0) return Carga::FALLO;
        tmp_.preparar(static_cast<u16>(cw), static_cast<u16>(ch));
        for (int y = 0; y < ch; ++y)
            for (int x = 0; x < cw; ++x) {
                const u32 c = mapa_src_.px[static_cast<size_t>(y + py) * mapa_src_.ancho + x + px];
                const u32 a = (c >> 24) * alfa[static_cast<size_t>(y) * mw + x] / 255;
                tmp_.px[static_cast<size_t>(y) * cw + x] = (c & 0x00FFFFFFu) | a << 24;
            }
        return Carga::OK;
    });
}

// 取背包图标（带祝福光晕）。
const RegionAtlas& Graficos::icono(u32 n) {
    return cargar(clave(T_ICONO, n), [&] {
        // 光晕与图标在同一次上传里：给它留位置（2 个图标宽 + 填充）。
        if (hd_abierto_ && hd_.cargar(HdPack::Tipo::TBT, n, tmp_, (TAM_PAGINA - 1 - AURA_PAD * HD_SCALE) / 2, TAM_PAGINA - 1 - AURA_PAD * HD_SCALE)) {
            escala_tmp_ = HD_SCALE;
            aura_w_ = tmp_.ancho;
            agregar_aura(tmp_, HD_SCALE);
            return Carga::OK;
        }
        char nombre[32];
        std::snprintf(nombre, sizeof nombre, "%u.tbt", n);
        Bytes b = rec_.sprite(nombre);
        if (b.empty() || !decodificar_tbt(b, tmp_)) return Carga::FALLO;
        aura_w_ = tmp_.ancho;
        agregar_aura(tmp_);
        return Carga::OK;
    });
}

namespace {
constexpr int ANCHO_EMBLEMA = 16, ALTO_EMBLEMA = 12, BYTES_EMBLEMA = ANCHO_EMBLEMA * ALTO_EMBLEMA * 2;
}

// 如果它的图集页被替换，就从存的数据重传（服务器不再发：app 每血盟只请求一次）。
const RegionAtlas& Graficos::emblema(u32 clan) {
    static const RegionAtlas vacia;
    const u64 k = clave(T_EMBLEMA, clan);
    if (const RegionAtlas* r = buscar(k)) return *r;  // 常见情况：已经在图集里（只查一次）
    const u32* i = datos_emblema_.buscar(clan);
    if (!i && clan != CLAN_VISTA) return vacia;
    return cargar(k, [&] {
        const u8* d = clan == CLAN_VISTA ? emblema_vista_ : emblemas_.data() + *i;
        tmp_.preparar(ANCHO_EMBLEMA, ALTO_EMBLEMA);
        for (int k = 0; k < ANCHO_EMBLEMA * ALTO_EMBLEMA; ++k) {  // 纯黑就是透明背景
            const u16 c = static_cast<u16>(d[2 * k] | (d[2 * k + 1] << 8));
            tmp_.px[k] = (c & 0x7FFF) == 0 ? 0 : rgb555(c);
        }
        return Carga::OK;
    });
}

// 收到某血盟的徽章数据，转成图集里的图。
void Graficos::poner_emblema(u32 clan, Bytes datos, u32 ahora_ms) {
    if (datos.size() < BYTES_EMBLEMA) return;
    constexpr size_t MAX_EMBLEMAS = 512;
    size_t casillero;
    if (const u32* i = datos_emblema_.buscar(clan)) {
        casillero = *i / BYTES_EMBLEMA;
    } else if (emblema_clan_.size() < MAX_EMBLEMAS) {
        casillero = emblema_clan_.size();
        emblemas_.resize(emblemas_.size() + BYTES_EMBLEMA);
        emblema_clan_.push_back(clan);
        emblema_t_.push_back(ahora_ms);
    } else {  // 满了：替换最老的那个（0x424b17）
        casillero = 0;
        for (size_t k = 1; k < emblema_t_.size(); ++k)
            if (emblema_t_[k] < emblema_t_[casillero]) casillero = k;
        // 被替换的血盟已不在：它的图集区域释放，索引忘掉它。
        const u32 viejo = emblema_clan_[casillero];
        datos_emblema_.quitar(viejo);
        if (const u32* r = indice_.buscar(clave(T_EMBLEMA, viejo))) olvidar(*r);
        emblema_clan_[casillero] = clan;
    }
    emblema_t_[casillero] = ahora_ms;
    datos_emblema_.poner(clan, static_cast<u32>(casillero * BYTES_EMBLEMA));
    std::memcpy(emblemas_.data() + casillero * BYTES_EMBLEMA, datos.data(), BYTES_EMBLEMA);
    emblemas_sucios_ = true;
    // 新的替换旧的：下一次 `emblema()` 时上传。旧的格释放（否则 `olvidar_pagina` 用同一个键会从索引里删掉新的）。它在图集里的位置到换页前都空着：按货架的打包不释放空洞。
    if (const u32* r = indice_.buscar(clave(T_EMBLEMA, clan))) olvidar(*r);
}

// 用界面上看到的徽章字节直接画（不走缓存）。
void Graficos::poner_emblema_vista(Bytes datos) {
    if (datos.size() < BYTES_EMBLEMA) return;
    std::memcpy(emblema_vista_, datos.data(), BYTES_EMBLEMA);
    if (const u32* r = indice_.buscar(clave(T_EMBLEMA, CLAN_VISTA))) olvidar(*r);
}

// 清空所有徽章。
void Graficos::emblemas_vaciar() {
    for (u32 clan : emblema_clan_) {
        datos_emblema_.quitar(clan);
        if (const u32* r = indice_.buscar(clave(T_EMBLEMA, clan))) olvidar(*r);
    }
    emblema_clan_.clear();
    emblema_t_.clear();
    emblemas_.clear();
    emblemas_sucios_ = false;
}

// 从磁盘读回缓存的血盟徽章。
void Graficos::emblemas_cargar(const std::string& ruta) {
    emblemas_vaciar();
    std::FILE* f = std::fopen(ruta.c_str(), "rb");
    if (!f) return;
    u32 cab[2] = {};
    std::vector<u32> tabla;
    std::vector<u8> datos;
    bool ok = std::fread(cab, 4, 2, f) == 2 && cab[0] == 0x200 && cab[1] > 0 && cab[1] <= 0x200;
    if (ok) {
        tabla.resize(size_t{cab[1]} * 3);
        datos.resize(size_t{cab[1]} * BYTES_EMBLEMA);
        ok = std::fread(tabla.data(), 4, tabla.size(), f) == tabla.size() &&
             std::fread(datos.data(), 1, datos.size(), f) == datos.size();
    }
    std::fclose(f);
    if (!ok) return;  // 文件损坏：从头开始，跟原版一样（0x42476a）
    std::vector<bool> usado(cab[1]);
    for (u32 k = 0; k < cab[1]; ++k) {
        const u32 ofs = tabla[k * 3 + 1];
        if (ofs % BYTES_EMBLEMA || ofs / BYTES_EMBLEMA >= cab[1] || usado[ofs / BYTES_EMBLEMA]) return;  // 槽位唯一
        usado[ofs / BYTES_EMBLEMA] = true;
    }
    emblemas_ = std::move(datos);
    emblema_clan_.assign(cab[1], 0);
    emblema_t_.assign(cab[1], 0);
    for (u32 k = 0; k < cab[1]; ++k) {
        const u32 clan = tabla[k * 3], ofs = tabla[k * 3 + 1];
        emblema_clan_[ofs / BYTES_EMBLEMA] = clan;
        emblema_t_[ofs / BYTES_EMBLEMA] = tabla[k * 3 + 2];
        datos_emblema_.poner(clan, ofs);
    }
}

// 把血盟徽章缓存写到磁盘。
bool Graficos::emblemas_guardar(const std::string& ruta) {
    emblemas_sucios_ = false;
    const u32 n = static_cast<u32>(emblema_clan_.size());
    if (n == 0) return true;
    std::vector<u32> orden(n);
    for (u32 k = 0; k < n; ++k) orden[k] = k;
    std::sort(orden.begin(), orden.end(), [&](u32 a, u32 b) { return emblema_clan_[a] < emblema_clan_[b]; });
    const std::string tmp = ruta + ".tmp";
    std::FILE* f = std::fopen(tmp.c_str(), "wb");
    if (!f) return false;
    const u32 cab[2] = {0x200, n};
    bool ok = std::fwrite(cab, 4, 2, f) == 2;
    for (u32 k : orden) {
        const u32 e[3] = {emblema_clan_[k], k * BYTES_EMBLEMA, emblema_t_[k]};
        ok = ok && std::fwrite(e, 4, 3, f) == 3;
    }
    ok = ok && std::fwrite(emblemas_.data(), 1, emblemas_.size(), f) == emblemas_.size();
    ok = std::fclose(f) == 0 && ok;
    if (!ok || std::rename(tmp.c_str(), ruta.c_str()) != 0) {
        std::remove(tmp.c_str());
        emblemas_sucios_ = true;
        return false;
    }
    return true;
}

// 按编号取高清素材包里的 PNG。
const RegionAtlas& Graficos::png(u32 n) {
    return cargar(clave(T_PNG, n), [&] {
        char nombre[32];
        std::snprintf(nombre, sizeof nombre, "%u.png", n);
        Bytes b = rec_.sprite(nombre);
        return !b.empty() && decodificar_png(b, tmp_) ? Carga::OK : Carga::FALLO;
    });
}

// 按路径取一张 PNG（界面用）。
const RegionAtlas& Graficos::png_archivo(const std::string& ruta) {
    return cargar(clave(T_ARCHIVO, std::hash<std::string>{}(ruta) >> 8), [&] {
        std::vector<u8> b;
        bool ok = leer_archivo(ruta, b) && decodificar_png(b, tmp_, false) && gpu_.cabe_en_atlas(tmp_);
        if (!ok) std::fprintf(stderr, "No se pudo cargar la imagen %s (PNG de hasta %d×%d)\n", ruta.c_str(), TAM_PAGINA - 1, TAM_PAGINA - 1);
        return ok ? Carga::OK : Carga::FALLO;
    });
}

// 取某张地图地块集（没加载好时给出 pending）。
const JuegoTiles* Graficos::juego_tiles(u32 n, bool& pendiente) {
    pendiente = false;
    if (const u32* i = indice_tiles_.buscar(n)) return juegos_[*i].cantidad ? &juegos_[*i] : nullptr;
    char nombre[32];
    std::snprintf(nombre, sizeof nombre, "%u.til", n);
    Bytes b = rec_.tile(nombre);
    if (!b.empty() && !precarga_.listo(clave(T_TILE, n), b)) {
        pendiente = true;
        return nullptr;
    }
    JuegoTiles j;
    if (!j.abrir(b)) j.cantidad = 0;
    indice_tiles_.poner(n, static_cast<u32>(juegos_.size()));
    juegos_.push_back(j);
    return j.cantidad ? &juegos_.back() : nullptr;
}

// 取半块 tile（地图边缘拼接用）。
const RegionAtlas& Graficos::medio_tile(u32 valor, bool derecha) {
    return cargar(clave(T_TILE, (static_cast<u64>(valor) << 1) | (derecha ? 1 : 0)), [&] {
        bool pendiente;
        const JuegoTiles* j = juego_tiles(valor >> 8, pendiente);
        if (pendiente) return Carga::PENDIENTE;
        return j && j->decodificar(valor & 0xFF, derecha, tmp_) ? Carga::OK : Carga::FALLO;
    });
}

// 这块 tile 是否半透明。
bool Graficos::tile_translucido(u32 valor, bool& pendiente) {
    const JuegoTiles* j = juego_tiles(valor >> 8, pendiente);
    return j && j->translucido(valor & 0xFF);
}

// 这块 tile 的混合方式。
ModoMezcla Graficos::tile_modo(u32 valor, bool& pendiente) {
    const JuegoTiles* j = juego_tiles(valor >> 8, pendiente);
    return j ? j->modo(valor & 0xFF) : ModoMezcla::NORMAL;
}

// 取某个 gfx 的 .spr 文件（缺了就报 pending）。
const ArchivoSpr* Graficos::archivo_spr(GfxId gfx, u16 sub, bool& pendiente) {
    pendiente = false;
    u64 k = (static_cast<u64>(gfx) << 16) | sub;
    if (const u32* i = indice_spr_.buscar(k)) return sprs_[*i].frames.empty() ? nullptr : &sprs_[*i];
    char nombre[32];
    std::snprintf(nombre, sizeof nombre, "%u-%u.spr", gfx, sub);
    Bytes b = rec_.sprite(nombre);
    if (!b.empty() && !precarga_.listo(clave(T_SPR, k), b)) {
        pendiente = true;
        return nullptr;
    }
    ArchivoSpr a;
    if (b.empty() || !a.abrir(b)) a.frames.clear();
    indice_spr_.poner(k, static_cast<u32>(sprs_.size()));
    sprs_.push_back(std::move(a));
    return sprs_.back().frames.empty() ? nullptr : &sprs_.back();
}

// 取精灵某一帧的图集区域。
const RegionAtlas& Graficos::frame_sprite(GfxId gfx, u16 sub, u16 frame) {
    return cargar(clave(T_SPR, (static_cast<u64>(gfx) << 32) | (static_cast<u64>(sub) << 16) | frame), [&] {
        bool pendiente;
        const ArchivoSpr* a = archivo_spr(gfx, sub, pendiente);
        if (pendiente) return Carga::PENDIENTE;
        return a && a->componer_frame(frame, tmp_) ? Carga::OK : Carga::FALLO;
    });
}

// 取一个位图字形的区域。
const RegionAtlas& Graficos::glifo(u32 g) {
    return cargar(clave(T_GLIFO, g), [&] { return fuente_.rasterizar(g, tmp_) ? Carga::OK : Carga::FALLO; });
}

// 取一个高清字形的区域。
const RegionAtlas& Graficos::glifo_hd(u32 g) {
    constexpr u32 VARIANTE_HD = 1u << 28;  // 缓存键里与像素字形的键区分开
    return cargar(clave(T_GLIFO, g | VARIANTE_HD), [&] {
        if (!fuente_.rasterizar_hd(g, tmp_)) return Carga::FALLO;
        escala_tmp_ = HD_ESCALA;
        return Carga::OK;
    });
}

// 按掩码生成高清字形（避免整表上传）。
const RegionAtlas& Graficos::glifo_hd_mascara(u32 id, int ancho, int filas, const u8* bits) {
    return cargar(clave(T_GLIFO, (1u << 29) | id), [&] {
        ImagenRGBA m;
        m.preparar(static_cast<u16>(ancho), static_cast<u16>(filas));
        for (int y = 0; y < filas; ++y)
            for (int x = 0; x < ancho; ++x)
                if (bits[y] >> x & 1) m.px[static_cast<size_t>(y) * ancho + x] = 0xFFFFFFFFu;
        if (!campo_de_mascara(m, tmp_)) return Carga::FALLO;
        escala_tmp_ = HD_ESCALA;
        return Carga::OK;
    });
}

// 界面之下的层在缩放过滤之前画，所以只有界面文本能过 HD 通道。
bool Graficos::texto_hd_para(u64 clave_orden) const { return (clave_orden >> 56) >= CAPA_UI && gpu_.texto_hd(); }

// 画一行文本，返回画出的宽度。
int Graficos::texto(std::string_view t, float x, float y, u64 clave_orden, u32 color) {
    glifos_de_texto(t.data(), t.size(), glifos_tmp_);
    const bool hd = texto_hd_para(clave_orden);
    int ancho = 0;
    for (const GlifoTexto& g : glifos_tmp_) {
        if (hd) gpu_.dibujar_en(glifo_hd(g.glifo), x + ancho, y, clave_orden, color, Mezcla::TEXTO_HD);
        else gpu_.dibujar_en(glifo(g.glifo), x + ancho, y, clave_orden, color);
        ancho += g.ancho;
    }
    return ancho;
}

// 画 HTML 用的文本（支持粗体与排版）。
int Graficos::texto_html(std::string_view t, float x, float y, u64 clave_orden, u32 color, bool negrita) {
    glifos_de_texto_html(t.data(), t.size(), glifos_tmp_, negrita);
    const bool hd = texto_hd_para(clave_orden);
    int ancho = 0;
    for (const GlifoTexto& g : glifos_tmp_) {
        if (hd) gpu_.dibujar_en(glifo_hd(g.glifo), x + ancho, y, clave_orden, color, Mezcla::TEXTO_HD);
        else gpu_.dibujar_en(glifo(g.glifo), x + ancho, y, clave_orden, color);
        ancho += g.ancho;
    }
    return ancho;
}

// 画带描边的文本（名字/提示）。
int Graficos::texto_contorno(std::string_view t, float x, float y, u64 clave_orden, u32 color, u32 contorno) {
    for (const auto& [dx, dy] : {std::pair{-1.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, -1.0f}, {0.0f, 1.0f}}) texto(t, x + dx, y + dy, clave_orden, contorno);
    return texto(t, x, y, clave_orden + (1u << 24), color);
}

// 画角色名字（按等级取颜色）。
int Graficos::texto_nombre(std::string_view t, float x, float y, u64 clave_orden, u32 color, u32 nivel) {
    constexpr u32 NEGRO = 0xFF000000u;
    if (nivel == 0) return texto_contorno(t, x, y, clave_orden, color, NEGRO);
    for (const auto& [dx, dy] : {std::pair{-2.0f, -2.0f}, {2.0f, -2.0f}, {-2.0f, 2.0f}, {2.0f, 2.0f}, {-2.0f, 0.0f},
                                 {2.0f, 0.0f}, {0.0f, -2.0f}, {0.0f, 2.0f}, {-1.0f, -1.0f}, {1.0f, -1.0f},
                                 {-1.0f, 1.0f}, {1.0f, 1.0f}})
        texto(t, x + dx, y + dy, clave_orden, NEGRO);
    for (const auto& [dx, dy] : {std::pair{-1.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, -1.0f}, {0.0f, 1.0f}})
        texto(t, x + dx, y + dy, clave_orden + (1u << 23), nivel);
    return texto(t, x, y, clave_orden + (1u << 24), color);
}

// 画带阴影的文本。
int Graficos::texto_sombra(std::string_view t, float x, float y, u64 clave_orden, u32 color) {
    texto(t, x + 1, y + 1, clave_orden, rgba(0, 0, 0));
    return texto(t, x, y, clave_orden + (1u << 24), color);
}

}  // lin 命名空间结束
