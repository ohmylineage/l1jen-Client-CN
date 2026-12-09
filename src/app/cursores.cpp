// 游戏光标，同原版客户端。原版是游戏二进制（`S3EP1U.bin`，否则 `S3EP1.bin` / `Lineage.exe`）里的 32x32 单色 `RT_CURSOR` 资源（id 1..17），运行时用 `recur
// sos/pe_resources` 读、用 `SDL_CreateCursor` 建（数据/遮罩位，反转像素就这样工作），按游戏的整数缩放放大，变了就重建。角色 → 资源 id（对照参考视频选的；视频里默认指针是白色指人的手）
// ：手 2、剑 6、目标圈 8、说话 7（"?"）、商店 13。缺二进制或缺资源就用下面手画的光标（16x16 美术，同系统的彩色光标）。
#include <algorithm>
#include <cmath>
#include "app/app.h"
#include "plataforma/archivo_mapeado.h"
#include "recursos/pe_resources.h"

namespace lin {

namespace {

// 调色板：K 描边、Y/y 浅/深金、W/G/g 浅/中/深钢、B 皮革、R/r 浅/深红、P 粉（嘴唇高光）。
u32 color(char c) {
    switch (c) {
    case 'K': return rgba(24, 16, 8);
    case 'Y': return rgba(240, 204, 104);
    case 'y': return rgba(186, 136, 52);
    case 'W': return rgba(244, 244, 236);
    case 'G': return rgba(176, 182, 194);
    case 'g': return rgba(112, 118, 130);
    case 'B': return rgba(128, 76, 34);
    case 'R': return rgba(226, 54, 42);
    case 'r': return rgba(150, 28, 30);
    case 'P': return rgba(255, 160, 150);
    default: return 0;
    }
}

// 指人的金手（热点：食指指头）。
constexpr const char* MANO[16] = {
    "..KK............", ".KYYK...........", ".KYyK...........", ".KYyK...........",
    ".KYyKKK.........", ".KYyKYyKKK......", ".KYyKYyKYyKK....", ".KYyyYyyYyKyK...",
    ".KYyyyyyyyyyyK..", "KKYyyyyyyyyyyK..", "KYKyyyyyyyyyyK..", "KYYyyyyyyyyyK...",
    ".KYyyyyyyyyyK...", "..KYyyyyyyyK....", "...KYyyyyyK.....", "...KKKKKKKK.....",
};
// 斜的剑（热点：刃尖）。
constexpr const char* ESPADA[16] = {
    "KK..............", "KWGK............", ".KWGK...........", "..KWGK..........",
    "...KWGK.........", "....KWGK........", ".....KWGK.......", "......KWGK......",
    ".......KWGK..K..", "........KWGKKYK.", ".........KWYYK..", "..........KYyK..",
    ".........KYKKBK.", "........KYK..KBK", ".........K....KB", "..............KK",
};

// 带 $ 的硬币：玩家商店（在卖家上；点击走到他那里并要他的列表）。
constexpr const char* MONEDA[16] = {
    "................",
    ".......KK.......",
    "....KKKYYKKK....",
    "...KYYYYYYYYK...",
    "...KYyKKKKKyK...",
    "...KYyK.........",
    "....KYYYYK......",
    ".....KYYYYKK....",
    "......KKKYyK....",
    ".........KyYK...",
    "...KKKKKKyYK....",
    "...KYYYYYYYYK...",
    "....KKKKKKKKK...",
    "................",
    "................",
    "................",
};

// 嘴唇（与 NPC 说话；热点：嘴的中心）。
constexpr const char* LABIOS[16] = {
    "................", "................", "................", "................",
    "....KKK..KKK....", "...KRRRKKRRRK...", "..KRPRRRRRRPRK..", ".KRRRRRRRRRRRRK.",
    ".KKKKKKKKKKKKKK.", ".KrRRRRRRRRRRrK.", "..KrRRPPPPRRrK..", "...KrRRRRRRrK...",
    "....KKrrrrKK....", "......KKKK......", "................", "................",
};

// 目标圈：带描边的红环、十字刻度与中心点。
char objetivo(int x, int y) {
    const double dx = x - 7.5, dy = y - 7.5, r = std::sqrt(dx * dx + dy * dy);
    if (r > 7.6) return '.';
    if (r > 6.6) return 'K';
    if (r > 5.0) return 'R';
    if (r > 4.2) return 'K';
    if ((x == 7 || x == 8) && (y <= 4 || y >= 11)) return 'Y';
    if ((y == 7 || y == 8) && (x <= 4 || x >= 11)) return 'Y';
    if (r < 1.3) return 'R';
    return '.';
}

// 用逐像素函数建一张光标图。
SDL_Surface* superficie(char (*pixel)(int, int, const char* const*), const char* const* arte, int escala) {
    SDL_Surface* s = SDL_CreateSurface(16 * escala, 16 * escala, SDL_PIXELFORMAT_RGBA32);
    if (!s) return nullptr;
    u8* px = static_cast<u8*>(s->pixels);
    for (int y = 0; y < 16 * escala; ++y)
        for (int x = 0; x < 16 * escala; ++x) {
            u32 c = color(pixel(x / escala, y / escala, arte));
            std::memcpy(px + y * s->pitch + x * 4, &c, 4);  // RGBA32 = 内存里 R、G、B、A（同 rgba()）
        }
    return s;
}

// 从字符画里取一个像素（普通光标）。
char de_arte(int x, int y, const char* const* arte) { return arte[y][x]; }
// 从字符画里取一个像素（目标光标）。
char de_objetivo(int x, int y, const char* const*) { return objetivo(x, y); }

// 由字符画创建 SDL 光标。
SDL_Cursor* crear(char (*pixel)(int, int, const char* const*), const char* const* arte, int hx, int hy) {
    SDL_Surface* base = superficie(pixel, arte, 2);
    SDL_Surface* doble = superficie(pixel, arte, 4);  // Retina 屏
    if (!base) return nullptr;
    if (doble) SDL_AddSurfaceAlternateImage(base, doble);
    SDL_Cursor* c = SDL_CreateColorCursor(base, hx * 2, hy * 2);
    SDL_DestroySurface(doble);
    SDL_DestroySurface(base);
    return c;
}

// 每个角色的原版光标资源 id（Cursor 顺序：HAND、SWORD、TARGET、LIPS、COIN）。
constexpr u32 ORIGINAL_IDS[] = {2, 6, 8, 7, 13};
static_assert(std::size(ORIGINAL_IDS) == static_cast<size_t>(Cursor::ESTADO_1), "one id per role, then the 16 states");

// 光标状态 → `LoadCursor` 资源组 id（表 0x6e0de8、0x477c50）；`RT_CURSOR` 图来自它的组。
constexpr u32 STATE_GROUPS[16] = {130, 131, 105, 127, 132, 133, 144, 136, 138, 139, 140, 141, 142, 143, 145, 150};

std::vector<PeCursor> g_originals;  // 只读一次；没有则为空
bool g_originals_tried = false;
int g_scale = 0;

// 从游戏目录读原版的 .cur 光标。
void load_originals(const std::string& game_dir) {
    g_originals_tried = true;
    for (const char* name : {"S3EP1U.bin", "S3EP1.bin", "Lineage.exe"}) {
        ArchivoMapeado f;
        if (!f.abrir(ruta_real(game_dir + name))) continue;
        std::vector<PeCursor> all;
        bool any = false;
        // 本分支的 5 个角色（简单界面）与 16 个原版状态各自单独加载：`S3EP1U.bin` 有状态的（组在 0x6e0de8）但没有老执行文件的角色 id，少一个那格就空着。
        for (u32 id : ORIGINAL_IDS) {
            PeCursor c;
            if (!pe_load_cursor(f.datos(), id, c) || c.width % 8 != 0) c = {};
            any = any || c.width > 0;
            all.push_back(std::move(c));
        }
        for (u32 group : STATE_GROUPS) {
            PeCursor c;
            const u32 rt = pe_cursor_group_image(f.datos(), group);
            const bool ok = rt && pe_load_cursor(f.datos(), rt, c);
            if (!ok || c.width % 8 != 0) c = {};
            any = any || c.width > 0;
            all.push_back(std::move(c));
        }
        if (any) {
            g_originals = std::move(all);
            return;
        }
    }
}

// 把 PE 光标转成 SDL 光标（可缩放）。
SDL_Cursor* from_original(const PeCursor& c, int scale) {
    const int w = c.width * scale, h = c.height * scale, stride = w / 8;
    std::vector<u8> data(static_cast<size_t>(stride) * h, 0), mask(data.size(), 0);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const PePixel p = c.pixels[static_cast<size_t>(y / scale) * c.width + x / scale];
            const u8 bit = static_cast<u8>(0x80 >> (x & 7));
            const size_t i = static_cast<size_t>(y) * stride + x / 8;
            if (p == PePixel::BLACK || p == PePixel::INVERT) data[i] |= bit;  // 反色：data=1，mask=0
            if (p == PePixel::BLACK || p == PePixel::WHITE) mask[i] |= bit;
        }
    return SDL_CreateCursor(data.data(), mask.data(), w, h, c.hot_x * scale, c.hot_y * scale);
}

// 光标缩放：游戏的逻辑像素到屏幕点。`SDL_CreateCursor` 按点取位图（Retina 上 macOS 按双倍显示），所以内部缩放（按像素）除以密度。
int escala_cursor(const App& a) {
    const float densidad = a.ventana ? std::max(1.0f, SDL_GetWindowPixelDensity(a.ventana)) : 1.0f;
    return std::clamp(static_cast<int>(std::lround(static_cast<float>(a.gpu.escala()) / densidad)), 1, 4);
}

// 生成全部光标。
void build(App& a) {
    g_scale = escala_cursor(a);
    for (int i = 0; i < static_cast<int>(Cursor::CANTIDAD); ++i)
        if (i < static_cast<int>(g_originals.size()) && g_originals[i].width > 0)
            a.cursores[i] = from_original(g_originals[i], g_scale);
    // 没有原版图的角色（见 `load_originals`）保留手画的。
    auto art = [&](Cursor role, SDL_Cursor* made) {
        if (!a.cursores[static_cast<int>(role)]) a.cursores[static_cast<int>(role)] = made;
        else if (made) SDL_DestroyCursor(made);
    };
    if (!a.cursores[static_cast<int>(Cursor::MANO)]) {
        art(Cursor::MANO, crear(de_arte, MANO, 2, 0));
        art(Cursor::ESPADA, crear(de_arte, ESPADA, 0, 0));
        art(Cursor::OBJETIVO, crear(de_objetivo, nullptr, 7, 7));
        art(Cursor::LABIOS, crear(de_arte, LABIOS, 7, 8));
        art(Cursor::MONEDA, crear(de_arte, MONEDA, 7, 7));
    }
}

}  // 匿名命名空间结束

// 初始化所有光标。
void crear_cursores(App& a) {
    if (!g_originals_tried) load_originals(a.cfg.carpeta_juego);
    build(a);
}

// 按当前状态切换光标。
void aplicar_cursor(App& a) {
    if (!g_originals.empty() && escala_cursor(a) != g_scale) {
        SDL_Cursor* old[static_cast<int>(Cursor::CANTIDAD)];
        std::memcpy(old, a.cursores, sizeof old);
        std::memset(a.cursores, 0, sizeof old);
        build(a);
        a.cursor_aplicado = Cursor::CANTIDAD;
        if (SDL_Cursor* c = a.cursores[static_cast<int>(a.cursor)]) SDL_SetCursor(c);
        for (SDL_Cursor* c : old)
            if (c) SDL_DestroyCursor(c);
    }
    if (a.cursor == a.cursor_aplicado) return;
    if (SDL_Cursor* c = a.cursores[static_cast<int>(a.cursor)]) SDL_SetCursor(c);
    a.cursor_aplicado = a.cursor;
}

// 释放光标资源。
void destruir_cursores(App& a) {
    for (SDL_Cursor*& c : a.cursores) {
        if (c) SDL_DestroyCursor(c);
        c = nullptr;
    }
}

}  // lin 命名空间结束
