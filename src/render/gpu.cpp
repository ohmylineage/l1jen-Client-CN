#include <cmath>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include "render/gpu.h"
#include "render/shaders_msl_anime4k.h"
#include "render/shaders_spirv.h"
#ifdef _WIN32
#include "shaders.h"  // 字节数组 DXIL SHADER_<入口>，由 cmake/shaders.cmake 从 shaders/*.hlsl 生成
#endif

namespace lin {

namespace {

// 跨平台：SDL_GPU 在 macOS 上用 Metal，所以这个 shader 是 MSL。Vulkan（Linux）与 D3D12（Windows）要写成 HLSL，用 `SDL_shadercross` 编到 SPIR-
// V 与 DXIL，并用 `SDL_GetGPUShaderFormats()` 选格式。SDL_GPU 在 MSL 里的资源约定：buffer(0) = uniform，buffer(1) = 第一个 storage buff
// er；texture(0)/sampler(0)。亮度纹理的初始大小（格）；视图要大就扩容（见 `asegurar_luz`）。
constexpr int LUZ_TAM = 1024;
constexpr int FILAS_TAM = 1024;  // 逐行着色用的纹理高度
// 醉酒摇晃按行的幅度（像素）（`S_Liquor` 1）。同 `desplazamiento_borracho`。
constexpr float AMPLITUD_BORRACHO = 3.5f;

const char* SHADER_MSL = R"(
#include <metal_stdlib>
using namespace metal;

struct Instancia { float4 destino; float4 uv; uint pagina; uint color; uint mezcla; uint relleno; };
struct Uniformes { float2 pantalla; float2 relleno; };
struct Salida {
    float4 pos [[position]];
    float2 uv;
    float4 color;
    uint pagina [[flat]];
    uint mezcla [[flat]];
};

vertex Salida vs_sprite(uint vid [[vertex_id]], uint iid [[instance_id]],
                        constant Uniformes& u [[buffer(0)]],
                        const device Instancia* inst [[buffer(1)]]) {
    const float2 esquinas[6] = { float2(0,0), float2(1,0), float2(0,1), float2(1,0), float2(1,1), float2(0,1) };
    Instancia i = inst[iid + uint(u.relleno.x)];
    float2 e = esquinas[vid];
    float2 p = i.destino.xy + e * i.destino.zw;
    Salida o;
    o.pos = float4(p.x / u.pantalla.x * 2.0 - 1.0, 1.0 - p.y / u.pantalla.y * 2.0, 0.0, 1.0);
    // `relleno.y`：0 = 普通混合那一趟，1 = screen 混合趟（混合位 3），3 = 乘法趟（位 7），2 = 高清文字层（文字，以及所有非加色实例，作为其下文字的压暗层）。
    const uint modo = uint(u.relleno.y + 0.5);
    const bool texto = (i.mezcla & 64u) != 0u;
    bool oculto;
    if (modo == 2u) oculto = !texto && (i.mezcla & 137u) != 0u;
    else if (modo == 1u) oculto = texto || (i.mezcla & 8u) == 0u;
    else if (modo == 3u) oculto = texto || (i.mezcla & 128u) == 0u;
    else oculto = texto || (i.mezcla & 136u) != 0u;
    if (oculto) o.pos = float4(2.0, 2.0, 2.0, 1.0);
    o.uv = mix(i.uv.xy, i.uv.zw, e);
    o.color = unpack_unorm4x8_to_float(i.color);
    o.pagina = i.pagina;
    o.mezcla = i.mezcla;
    return o;
}

fragment float4 fs_sprite(Salida in [[stage_in]], texture2d_array<float> atlas [[texture(0)]],
                          texture2d_array<float> atlas_lin [[texture(1)]],
                          sampler s [[sampler(0)]], sampler s_lin [[sampler(1)]]) {
    float4 t;
    if ((in.mezcla & 4) != 0) {
        // 高清包里的图：texel 预乘，双线性；再转回直通 alpha 走公共路径。
        t = atlas_lin.sample(s_lin, in.uv, in.pagina);
        t.rgb = t.a > 0.0 ? t.rgb / t.a : float3(0.0);
    } else {
        t = atlas.sample(s, in.uv, in.pagina);
    }
    // 混合位 1 = 剪影：染色色 + 纹理 alpha。位 0 = 加色。
    float4 c = (in.mezcla & 2) != 0 ? float4(in.color.rgb, t.a * in.color.a) : t * in.color;
    // 位 5 = 灰度：纹理亮度乘染色（HUD 的单色图标）。
    if ((in.mezcla & 32) != 0) c.rgb = float3(dot(t.rgb, float3(0.299, 0.587, 0.114))) * in.color.rgb;
    if (c.a <= 0.0) discard_fragment();
    // 预乘 alpha：alpha 0 时颜色加到背景上而不遮它（加色）。位 7 = 乘法：混合是 dst * src，所以透明 texel 必须输出白色（dst 不变）。
    if ((in.mezcla & 128) != 0) return float4(mix(float3(1.0), c.rgb, c.a), 0.0);
    return float4(c.rgb * c.a, (in.mezcla & 9) != 0 ? 0.0 : c.a);
}

// 高清文字层：图集存字形场（0,5 = 轮廓，见 `recursos/fuente_hd.h`），在屏幕空间用 smoothstep 阈值化，使边缘在任何缩放下都只有一屏幕像素。其他实例只压暗该层（黑，alpha = 其 alp
// ha；预乘的 "over" 混合给出 dst * (1 − alpha)）。两个目标：0 = 文字颜色（预乘），1 = R 通道的覆盖度。与 `shaders/texto.frag` 对应。
struct SalidaTexto {
    float4 color [[color(0)]];
    float4 cobertura [[color(1)]];
};
fragment SalidaTexto fs_texto(Salida in [[stage_in]], texture2d_array<float> atlas [[texture(0)]],
                              texture2d_array<float> atlas_lin [[texture(1)]],
                              sampler s [[sampler(0)]], sampler s_lin [[sampler(1)]]) {
    float4 tn = atlas.sample(s, in.uv, in.pagina);
    float4 tl = atlas_lin.sample(s_lin, in.uv, in.pagina);
    float w = max(fwidth(tl.r) * 0.7, 0.02);
    SalidaTexto o;
    if ((in.mezcla & 64u) != 0u) {
        float a = smoothstep(0.5 - w, 0.5 + w, tl.r) * in.color.a;
        if (a <= 0.0) discard_fragment();
        o.color = float4(in.color.rgb * a, a);
        o.cobertura = float4(a, 0.0, 0.0, a);
    } else {
        float a = ((in.mezcla & 4u) != 0u ? tl.a : tn.a) * in.color.a;
        if (a <= 0.0) discard_fragment();
        o.color = float4(0.0, 0.0, 0.0, a);
        o.cobertura = float4(0.0, 0.0, 0.0, a);
    }
    return o;
}

// 世界乘法：亮度（每格 R8 纹理）× 每行颜色（1 × N 纹理）× 染色。
struct BrilloSalida {
    float4 pos [[position]];
    float2 uv;
    float2 uvf;
};

vertex BrilloSalida vs_brillo(uint vid [[vertex_id]], constant float4& escala [[buffer(0)]]) {
    const float2 esquinas[6] = { float2(0,0), float2(1,0), float2(0,1), float2(1,0), float2(1,1), float2(0,1) };
    float2 e = esquinas[vid];
    BrilloSalida o;
    o.pos = float4(e.x * 2.0 - 1.0, 1.0 - e.y * 2.0, 0.0, 1.0);
    o.uv = e * escala.xy;
    o.uvf = float2(0.0, e.y * escala.z);
    return o;
}

fragment float4 fs_brillo(BrilloSalida in [[stage_in]], texture2d<float> luz [[texture(0)]],
                          texture2d<float> filas [[texture(1)]], sampler s0 [[sampler(0)]],
                          sampler s1 [[sampler(1)]], constant float4& tinte [[buffer(0)]]) {
    float b = luz.sample(s0, in.uv).r;
    float3 f = filas.sample(s1, in.uvf).rgb;
    return float4(tinte.rgb * b * f, 1.0);
}

// 重写世界：已画内容的副本，按波（按列位移；`p.z` = 相位，< 0 无波）与/或视觉（`p.w`：1 精灵、2 黑暗精灵）变换读取。
struct MundoSalida {
    float4 pos [[position]];
    float2 uv;
};

vertex MundoSalida vs_mundo(uint vid [[vertex_id]]) {
    const float2 esquinas[6] = { float2(0,0), float2(1,0), float2(0,1), float2(1,0), float2(1,1), float2(0,1) };
    float2 e = esquinas[vid];
    MundoSalida o;
    o.pos = float4(e.x * 2.0 - 1.0, 1.0 - e.y * 2.0, 0.0, 1.0);
    o.uv = e;
    return o;
}

fragment float4 fs_mundo(MundoSalida in [[stage_in]], texture2d<float> escena [[texture(0)]],
                         sampler s [[sampler(0)]], constant float4* u [[buffer(0)]]) {
    float4 p = u[0];  // 宽、高、波浪相位（< 0 表示没有波浪）、视野模式
    float4 b = u[1];  // 醉酒相位（< 0 表示没有）、幅度
    float2 uv = in.uv;
    if (b.x >= 0.0) {
        float fila = floor(uv.y * p.y);
        float dx = trunc(sin((fila + b.x) * 3.14159265 * 2.0 / 100.0) * b.y);
        float x = clamp(floor(uv.x * p.x) + dx, 0.0, p.x - 1.0);
        uv.x = (x + 0.5) / p.x;
    }
    if (p.z >= 0.0) {
        float xl = floor(uv.x * p.x);
        float yl = floor(uv.y * p.y);
        float dy = trunc(sin((xl + p.z) * 3.14159265 / 50.0) * 6.0);
        float y = clamp(yl + dy, 0.0, p.y - 1.0);
        uv = float2((xl + 0.5) / p.x, (y + 0.5) / p.y);
    }
    float3 c = escena.sample(s, uv).rgb;
    if (p.w == 1.0) c = c * float3(1.0 / 16.0, 0.5, 1.0 / 16.0);
    else if (p.w == 2.0) c = c * ((2.0 * c.r + 7.0 * c.g + c.b) / 10.0);
    return float4(c, 1.0);
}

// 高清文字合成：颜色层（纹理 0）与覆盖层（纹理 1，R）用预乘 "over" 混合叠到目标上。顶点阶段是 `vs_mundo`。与 `shaders/texto_comp.frag` 对应。
fragment float4 fs_texto_comp(MundoSalida in [[stage_in]], texture2d<float> capa [[texture(0)]],
                              texture2d<float> cob [[texture(1)]], sampler s [[sampler(0)]],
                              sampler s2 [[sampler(1)]]) {
    return float4(capa.sample(s, in.uv).rgb, cob.sample(s2, in.uv).r);
}

// 最终呈现的缩放器（与 `src/render/shaders/escalado_*.frag` 对应；顶点阶段是 `vs_mundo`）。`u.xy` = 源尺寸，`u.zw` = 输出尺寸。**未在 Metal 上测过**（
// 没有 Mac）：只是看起来能编译。
float3 esc_P(texture2d<float> t, sampler s, float4 u, float2 p) {
    return t.sample(s, (clamp(p, float2(0.0), u.xy - 1.0) + 0.5) / u.xy).rgb;
}
float esc_d(float3 a, float3 b) { return dot(abs(a - b), float3(0.299, 0.587, 0.114)); }

fragment float4 fs_escalado_xbr(MundoSalida in [[stage_in]], texture2d<float> escena [[texture(0)]],
                                sampler sm [[sampler(0)]], constant float4& u [[buffer(0)]]) {
    float2 sp = in.uv * u.xy;
    float2 c = floor(sp);
    float2 f = sp - c - 0.5;
    float2 s = float2(f.x < 0.0 ? -1.0 : 1.0, f.y < 0.0 ? -1.0 : 1.0);
    float3 E = esc_P(escena, sm, u, c);
    float3 H = esc_P(escena, sm, u, c + float2(s.x, 0.0));
    float3 V = esc_P(escena, sm, u, c + float2(0.0, s.y));
    float3 I = esc_P(escena, sm, u, c + s);
    float3 Hb = esc_P(escena, sm, u, c + float2(-s.x, 0.0));
    float3 Vb = esc_P(escena, sm, u, c + float2(0.0, -s.y));
    float3 C = esc_P(escena, sm, u, c + float2(s.x, -s.y));
    float3 G = esc_P(escena, sm, u, c + float2(-s.x, s.y));
    float3 H2 = esc_P(escena, sm, u, c + float2(2.0 * s.x, s.y));
    float3 V2 = esc_P(escena, sm, u, c + float2(s.x, 2.0 * s.y));
    float e = esc_d(E, C) + esc_d(E, G) + esc_d(I, H2) + esc_d(I, V2) + 4.0 * esc_d(V, H);
    float i = esc_d(V, Hb) + esc_d(V, V2) + esc_d(H, H2) + esc_d(H, Vb) + 4.0 * esc_d(E, I);
    float3 col = E;
    if (e < i && esc_d(E, I) > 0.02) {
        float3 n = esc_d(E, H) <= esc_d(E, V) ? H : V;
        float t = abs(f.x) + abs(f.y);
        float w = 0.5 * length(u.xy / u.zw) * 1.5;
        float a = smoothstep(0.5 - w, 0.5 + w, t);
        col = mix(E, n, a);
    }
    return float4(col, 1.0);
}

// FSR 1.0 EASU，Copyright (c) 2021 Advanced Micro Devices, Inc.，MIT 许可（见 `escalado_fsr.frag`）。
float esc_L(float3 c) { return c.b * 0.5 + (c.r * 0.5 + c.g); }
void esc_tap(thread float3& aC, thread float& aW, float2 off, float2 dir, float2 len, float lob, float clp, float3 c) {
    float2 v = float2(off.x * dir.x + off.y * dir.y, off.x * (-dir.y) + off.y * dir.x);
    v *= len;
    float d2 = min(v.x * v.x + v.y * v.y, clp);
    float wB = 2.0 / 5.0 * d2 - 1.0;
    float wA = lob * d2 - 1.0;
    wB *= wB;
    wA *= wA;
    wB = 25.0 / 16.0 * wB - (25.0 / 16.0 - 1.0);
    float w = wB * wA;
    aC += c * w;
    aW += w;
}
void esc_set(thread float2& dir, thread float& len, float w, float lA, float lB, float lC, float lD, float lE) {
    float lenX = max(abs(lD - lC), abs(lC - lB));
    float dirX = lD - lB;
    dir.x += dirX * w;
    lenX = clamp(abs(dirX) / lenX, 0.0, 1.0);
    len += lenX * lenX * w;
    float lenY = max(abs(lE - lC), abs(lC - lA));
    float dirY = lE - lA;
    dir.y += dirY * w;
    lenY = clamp(abs(dirY) / lenY, 0.0, 1.0);
    len += lenY * lenY * w;
}
fragment float4 fs_escalado_fsr(MundoSalida in [[stage_in]], texture2d<float> escena [[texture(0)]],
                                sampler sm [[sampler(0)]], constant float4& u [[buffer(0)]]) {
    float2 pp = in.uv * u.xy - 0.5;
    float2 fp = floor(pp);
    pp -= fp;
    float3 b = esc_P(escena, sm, u, fp + float2(0, -1)), c = esc_P(escena, sm, u, fp + float2(1, -1));
    float3 e = esc_P(escena, sm, u, fp + float2(-1, 0)), f = esc_P(escena, sm, u, fp);
    float3 g = esc_P(escena, sm, u, fp + float2(1, 0)), h = esc_P(escena, sm, u, fp + float2(2, 0));
    float3 i = esc_P(escena, sm, u, fp + float2(-1, 1)), j = esc_P(escena, sm, u, fp + float2(0, 1));
    float3 k = esc_P(escena, sm, u, fp + float2(1, 1)), l = esc_P(escena, sm, u, fp + float2(2, 1));
    float3 n = esc_P(escena, sm, u, fp + float2(0, 2)), o = esc_P(escena, sm, u, fp + float2(1, 2));
    float bL = esc_L(b), cL = esc_L(c), eL = esc_L(e), fL = esc_L(f), gL = esc_L(g), hL = esc_L(h);
    float iL = esc_L(i), jL = esc_L(j), kL = esc_L(k), lL = esc_L(l), nL = esc_L(n), oL = esc_L(o);
    float2 dir = float2(0.0);
    float len = 0.0;
    esc_set(dir, len, (1.0 - pp.x) * (1.0 - pp.y), bL, eL, fL, gL, jL);
    esc_set(dir, len, pp.x * (1.0 - pp.y), cL, fL, gL, hL, kL);
    esc_set(dir, len, (1.0 - pp.x) * pp.y, fL, iL, jL, kL, nL);
    esc_set(dir, len, pp.x * pp.y, gL, jL, kL, lL, oL);
    float2 dir2 = dir * dir;
    float dirR = dir2.x + dir2.y;
    bool zro = dirR < (1.0 / 32768.0);
    dirR = rsqrt(dirR);
    dirR = zro ? 1.0 : dirR;
    dir.x = zro ? 1.0 : dir.x;
    dir *= float2(dirR);
    len = len * 0.5;
    len *= len;
    float stretch = (dir.x * dir.x + dir.y * dir.y) / max(abs(dir.x), abs(dir.y));
    float2 len2 = float2(1.0 + (stretch - 1.0) * len, 1.0 - 0.5 * len);
    float lob = 0.5 + ((1.0 / 4.0 - 0.04) - 0.5) * len;
    float clp = 1.0 / lob;
    float3 min4 = min(min(f, g), min(j, k));
    float3 max4 = max(max(f, g), max(j, k));
    float3 aC = float3(0.0);
    float aW = 0.0;
    esc_tap(aC, aW, float2(0, -1) - pp, dir, len2, lob, clp, b);
    esc_tap(aC, aW, float2(1, -1) - pp, dir, len2, lob, clp, c);
    esc_tap(aC, aW, float2(-1, 1) - pp, dir, len2, lob, clp, i);
    esc_tap(aC, aW, float2(0, 1) - pp, dir, len2, lob, clp, j);
    esc_tap(aC, aW, float2(0, 0) - pp, dir, len2, lob, clp, f);
    esc_tap(aC, aW, float2(-1, 0) - pp, dir, len2, lob, clp, e);
    esc_tap(aC, aW, float2(1, 1) - pp, dir, len2, lob, clp, k);
    esc_tap(aC, aW, float2(2, 1) - pp, dir, len2, lob, clp, l);
    esc_tap(aC, aW, float2(2, 0) - pp, dir, len2, lob, clp, h);
    esc_tap(aC, aW, float2(1, 0) - pp, dir, len2, lob, clp, g);
    esc_tap(aC, aW, float2(1, 2) - pp, dir, len2, lob, clp, o);
    esc_tap(aC, aW, float2(0, 2) - pp, dir, len2, lob, clp, n);
    return float4(min(max4, max(min4, aC / aW)), 1.0);
}

fragment float4 fs_escalado_crt(MundoSalida in [[stage_in]], texture2d<float> escena [[texture(0)]],
                                sampler sm [[sampler(0)]], constant float4& u [[buffer(0)]]) {
    float2 sp = in.uv * u.xy;
    float2 c = floor(sp);
    float2 f = sp - c;
    float nx = f.x < 0.5 ? -1.0 : 1.0;
    float k = abs(f.x - 0.5);
    float3 col = mix(esc_P(escena, sm, u, c), esc_P(escena, sm, u, c + float2(nx, 0.0)), smoothstep(0.0, 1.0, k * 0.8));
    float scan = 0.82 + 0.18 * cos(6.2831853 * (f.y - 0.25));
    int ox = int(in.uv.x * u.z);
    float3 mask = float3(0.8);
    mask[ox % 3] = 1.0;
    return float4(clamp(col * scan * mask * 1.12, 0.0, 1.0), 1.0);
}
)";

}  // 匿名命名空间结束

// 初始化 GPU：建设备、管线、图集与目标纹理，失败返回 false。
bool Gpu::iniciar(SDL_Window* ventana, int ancho_logico, int alto_logico) {
    ventana_ = ventana;
    ancho_ = ancho_min_ = ancho_logico;
    alto_ = alto_min_ = alto_logico;
    grid_w_ = ancho_logico;
    grid_h_ = alto_logico;
    // macOS 用 MSL（Metal），Linux 用 SPIR-V（Vulkan），Windows 用 DXIL（D3D12；那里仍嵌 SPIR-V 给 Vulkan）。
    SDL_GPUShaderFormat pedidos = SDL_GPU_SHADERFORMAT_MSL | SDL_GPU_SHADERFORMAT_SPIRV;
#ifdef _WIN32
    pedidos |= SDL_GPU_SHADERFORMAT_DXIL;
#endif
    dev_ = SDL_CreateGPUDevice(pedidos, false, nullptr);
    if (!dev_) {
        LIN_LOG("SDL_CreateGPUDevice: %s", SDL_GetError());
        return false;
    }
    {
        const SDL_GPUShaderFormat f = SDL_GetGPUShaderFormats(dev_);
        usar_spirv_ = !(f & SDL_GPU_SHADERFORMAT_MSL);
        // D3D12 只报 DXIL；Windows 上的 Vulkan 设备仍保留 SPIR-V。
        usar_dxil_ = usar_spirv_ && !(f & SDL_GPU_SHADERFORMAT_SPIRV) && (f & SDL_GPU_SHADERFORMAT_DXIL);
        if (usar_dxil_) usar_spirv_ = false;
    }
    {
        // SDL 选了哪个适配器与驱动（D3D12 下 "Microsoft Basic Render Driver" 就是 WARP，软件渲染）。
        const SDL_PropertiesID pr = SDL_GetGPUDeviceProperties(dev_);
        LIN_LOG("GPU: %s (%s), %s (driver %s %s)", SDL_GetGPUDeviceDriver(dev_), usar_dxil_ ? "DXIL" : usar_spirv_ ? "SPIR-V" : "MSL",
                SDL_GetStringProperty(pr, SDL_PROP_GPU_DEVICE_NAME_STRING, "?"),
                SDL_GetStringProperty(pr, SDL_PROP_GPU_DEVICE_DRIVER_NAME_STRING, "?"),
                SDL_GetStringProperty(pr, SDL_PROP_GPU_DEVICE_DRIVER_VERSION_STRING, ""));
    }
    if (!SDL_ClaimWindowForGPUDevice(dev_, ventana_)) {
        LIN_LOG("SDL_ClaimWindowForGPUDevice: %s", SDL_GetError());
        return false;
    }
    // 优先 MAILBOX（不撕裂，但从不阻塞）：用 FIFO（VSYNC）时，Wayland 下窗口隐藏或被遮住会让帧循环卡住，也卡住实时控制的 socket。`LIN_VSYNC=0` 优先 IMMEDIATE（不等刷新
    // ），用来量 GPU 在没有显示器上限时的水平。
    SDL_GPUPresentMode modo = SDL_WindowSupportsGPUPresentMode(dev_, ventana_, SDL_GPU_PRESENTMODE_MAILBOX)
                                  ? SDL_GPU_PRESENTMODE_MAILBOX
                                  : SDL_GPU_PRESENTMODE_VSYNC;
    if (const char* v = std::getenv("LIN_VSYNC"); v && v[0] == '0') {
        if (SDL_WindowSupportsGPUPresentMode(dev_, ventana_, SDL_GPU_PRESENTMODE_IMMEDIATE)) modo = SDL_GPU_PRESENTMODE_IMMEDIATE;
        LIN_LOG("LIN_VSYNC=0: present mode %s", modo == SDL_GPU_PRESENTMODE_IMMEDIATE ? "immediate" : "unchanged (no immediate)");
    }
    SDL_SetGPUSwapchainParameters(dev_, ventana_, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, modo);
    mailbox_ = modo == SDL_GPU_PRESENTMODE_MAILBOX;
    if (!crear_pipeline()) return false;

    SDL_GPUTextureCreateInfo ti{};
    ti.type = SDL_GPU_TEXTURETYPE_2D_ARRAY;
    ti.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    ti.width = TAM_PAGINA;
    ti.height = TAM_PAGINA;
    ti.layer_count_or_depth = PAGINAS_ATLAS;
    ti.num_levels = 1;
    atlas_ = SDL_CreateGPUTexture(dev_, &ti);

    ajustar_vista(false, 0);
    crear_destino();

    SDL_GPUSamplerCreateInfo si{};
    si.min_filter = SDL_GPU_FILTER_NEAREST;
    si.mag_filter = SDL_GPU_FILTER_NEAREST;
    si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    muestreo_ = SDL_CreateGPUSampler(dev_, &si);
    si.min_filter = si.mag_filter = SDL_GPU_FILTER_LINEAR;
    muestreo_lineal_ = SDL_CreateGPUSampler(dev_, &si);

    SDL_GPUBufferCreateInfo bi{};
    bi.usage = SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ;
    bi.size = MAX_INSTANCIAS * sizeof(Instancia);
    instancias_gpu_ = SDL_CreateGPUBuffer(dev_, &bi);

    SDL_GPUTransferBufferCreateInfo tb{};
    tb.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    tb.size = MAX_INSTANCIAS * sizeof(Instancia);
    subida_inst_ = SDL_CreateGPUTransferBuffer(dev_, &tb);
    tb.size = TAM_SUBIDA_ATLAS;
    subida_atlas_ = SDL_CreateGPUTransferBuffer(dev_, &tb);
    SDL_GPUTextureCreateInfo tl{};
    tl.type = SDL_GPU_TEXTURETYPE_2D;
    tl.format = SDL_GPU_TEXTUREFORMAT_R8_UNORM;
    tl.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    tl.width = tl.height = LUZ_TAM;
    tl.layer_count_or_depth = 1;
    tl.num_levels = 1;
    luz_ = SDL_CreateGPUTexture(dev_, &tl);
    tb.size = LUZ_TAM * LUZ_TAM;
    subida_luz_ = SDL_CreateGPUTransferBuffer(dev_, &tb);
    luz_w_ = luz_h_ = LUZ_TAM;
    brillo_buf_.reserve(LUZ_TAM * LUZ_TAM);
    brillo_filas_.reserve(FILAS_TAM);
    tl.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;  // 逐行着色：RGBA，不是亮度图那种 R8
    tl.width = 1;
    tl.height = FILAS_TAM;
    filas_tex_ = SDL_CreateGPUTexture(dev_, &tl);
    tb.size = FILAS_TAM * 4;
    subida_filas_ = SDL_CreateGPUTransferBuffer(dev_, &tb);
    if (!atlas_ || !destino_ || !muestreo_ || !muestreo_lineal_ || !instancias_gpu_ || !subida_inst_ || !subida_atlas_ || !luz_ ||
        !subida_luz_ || !filas_tex_ || !subida_filas_) {
        LIN_LOG("Recursos GPU: %s", SDL_GetError());
        return false;
    }

    // 为测替换：少几页，或每页只看一角。
    const char* paginas = std::getenv("LIN_ATLAS_PAGINAS");
    const char* tam = std::getenv("LIN_ATLAS_TAM");
    if (paginas || tam)
        empaquetado_ = EmpaquetadoAtlas(static_cast<u16>(tam ? std::clamp(std::atoi(tam), 256, TAM_PAGINA) : TAM_PAGINA),
                                        static_cast<u16>(paginas ? std::clamp(std::atoi(paginas), 2, PAGINAS_ATLAS) : PAGINAS_ATLAS));
    inst_.reserve(MAX_INSTANCIAS);
    claves_.reserve(MAX_INSTANCIAS);
    orden_.reserve(MAX_INSTANCIAS);
    orden_tmp_.reserve(MAX_INSTANCIAS);
    inst_ordenadas_.reserve(MAX_INSTANCIAS);
    staging_atlas_.reserve(TAM_SUBIDA_ATLAS);

    ImagenRGBA b;
    b.preparar(2, 2);
    for (u32& p : b.px) p = BLANCO;
    subir(b, blanco_);
    return true;
}

// 建精灵/世界/混合各种图形管线（着色器按平台取自编译好的字节码）。
bool Gpu::crear_pipeline() {
    // SPIR-V 下每个阶段是独立模块（入口 "main"）；MSL 下都共用 `SHADER_MSL`，按名字选。
    auto crear = [this](SDL_GPUShaderCreateInfo ci) -> SDL_GPUShader* {
#ifdef _WIN32
        if (usar_dxil_) {
            struct Modulo { const char* nombre; const unsigned char* code; size_t size; };
#define LIN_DXIL(n, A) {n, A, sizeof A}
            static const Modulo modulos[] = {
                LIN_DXIL("vs_sprite", SHADER_VS_SPRITE),
                LIN_DXIL("fs_sprite", SHADER_FS_SPRITE),
                LIN_DXIL("fs_texto", SHADER_FS_TEXTO),
                LIN_DXIL("fs_texto_comp", SHADER_FS_TEXTO_COMP),
                LIN_DXIL("vs_brillo", SHADER_VS_BRILLO),
                LIN_DXIL("fs_brillo", SHADER_FS_BRILLO),
                LIN_DXIL("vs_mundo", SHADER_VS_MUNDO),
                LIN_DXIL("fs_mundo", SHADER_FS_MUNDO),
                LIN_DXIL("fs_escalado_xbr", SHADER_FS_ESCALADO_XBR),
                LIN_DXIL("fs_escalado_fsr", SHADER_FS_ESCALADO_FSR),
                LIN_DXIL("fs_escalado_crt", SHADER_FS_ESCALADO_CRT),
                LIN_DXIL("fs_anime4k_c1", SHADER_FS_ANIME4K_C1),
                LIN_DXIL("fs_anime4k_c2", SHADER_FS_ANIME4K_C2),
                LIN_DXIL("fs_anime4k_c3", SHADER_FS_ANIME4K_C3),
                LIN_DXIL("fs_anime4k_c4", SHADER_FS_ANIME4K_C4),
                LIN_DXIL("fs_anime4k_d2s", SHADER_FS_ANIME4K_D2S),
                LIN_DXIL("fs_anime4k_resample", SHADER_FS_ANIME4K_RESAMPLE),
            };
#undef LIN_DXIL
            const Modulo* m = nullptr;
            for (const Modulo& x : modulos)
                if (std::strcmp(x.nombre, ci.entrypoint) == 0) m = &x;
            if (!m) return nullptr;
            ci.code = m->code;
            ci.code_size = m->size;
            ci.format = SDL_GPU_SHADERFORMAT_DXIL;  // 入口点名字保持不变：dxc 用 -E <名字> 编译的
            return SDL_CreateGPUShader(dev_, &ci);
        }
#endif
        if (usar_spirv_) {
            struct Modulo { const char* nombre; const unsigned char* code; size_t size; };
            static const Modulo modulos[] = {
                {"vs_sprite", spirv::sprite_vert, sizeof spirv::sprite_vert},
                {"fs_sprite", spirv::sprite_frag, sizeof spirv::sprite_frag},
                {"fs_texto", spirv::texto_frag, sizeof spirv::texto_frag},
                {"fs_texto_comp", spirv::texto_comp_frag, sizeof spirv::texto_comp_frag},
                {"vs_brillo", spirv::brillo_vert, sizeof spirv::brillo_vert},
                {"fs_brillo", spirv::brillo_frag, sizeof spirv::brillo_frag},
                {"vs_mundo", spirv::mundo_vert, sizeof spirv::mundo_vert},
                {"fs_mundo", spirv::mundo_frag, sizeof spirv::mundo_frag},
                {"fs_escalado_xbr", spirv::escalado_xbr_frag, sizeof spirv::escalado_xbr_frag},
                {"fs_escalado_fsr", spirv::escalado_fsr_frag, sizeof spirv::escalado_fsr_frag},
                {"fs_escalado_crt", spirv::escalado_crt_frag, sizeof spirv::escalado_crt_frag},
                {"fs_anime4k_c1", spirv::anime4k_c1_frag, sizeof spirv::anime4k_c1_frag},
                {"fs_anime4k_c2", spirv::anime4k_c2_frag, sizeof spirv::anime4k_c2_frag},
                {"fs_anime4k_c3", spirv::anime4k_c3_frag, sizeof spirv::anime4k_c3_frag},
                {"fs_anime4k_c4", spirv::anime4k_c4_frag, sizeof spirv::anime4k_c4_frag},
                {"fs_anime4k_d2s", spirv::anime4k_d2s_frag, sizeof spirv::anime4k_d2s_frag},
                {"fs_anime4k_resample", spirv::anime4k_resample_frag, sizeof spirv::anime4k_resample_frag},
            };
            const Modulo* m = nullptr;
            for (const Modulo& x : modulos)
                if (std::strcmp(x.nombre, ci.entrypoint) == 0) m = &x;
            if (!m) return nullptr;
            ci.code = m->code;
            ci.code_size = m->size;
            ci.entrypoint = "main";
            ci.format = SDL_GPU_SHADERFORMAT_SPIRV;
        }
        return SDL_CreateGPUShader(dev_, &ci);
    };
    SDL_GPUShaderCreateInfo vs{};
    vs.code = reinterpret_cast<const Uint8*>(SHADER_MSL);
    vs.code_size = std::strlen(SHADER_MSL);
    vs.entrypoint = "vs_sprite";
    vs.format = SDL_GPU_SHADERFORMAT_MSL;
    vs.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    vs.num_uniform_buffers = 1;
    vs.num_storage_buffers = 1;
    SDL_GPUShader* v = crear(vs);
    SDL_GPUShaderCreateInfo fs = vs;
    fs.entrypoint = "fs_sprite";
    fs.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    fs.num_uniform_buffers = 0;
    fs.num_storage_buffers = 0;
    fs.num_samplers = 2;  // 图集最近邻 + 图集线性（高清图）两个采样器
    SDL_GPUShader* f = crear(fs);
    if (!v || !f) {
        LIN_LOG("SDL_CreateGPUShader: %s", SDL_GetError());
        return false;
    }
    SDL_GPUColorTargetDescription ct{};
    ct.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    ct.blend_state.enable_blend = true;
    // 预乘 alpha（shader 里已乘）：一种混合就够普通与加色，且全在一个绘制调用里。
    ct.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    ct.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    ct.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
    ct.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    ct.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    ct.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    SDL_GPUGraphicsPipelineCreateInfo pi{};
    pi.vertex_shader = v;
    pi.fragment_shader = f;
    pi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    pi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    pi.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    pi.target_info.color_target_descriptions = &ct;
    pi.target_info.num_color_targets = 1;
    pipeline_ = SDL_CreateGPUGraphicsPipeline(dev_, &pi);
    {
        SDL_GPUShaderCreateInfo tf = fs;
        tf.entrypoint = "fs_texto";
        if (SDL_GPUShader* ft = crear(tf)) {
            crear_pipelines_texto(pi, ft);
            SDL_ReleaseGPUShader(dev_, ft);
        }
    }
    if (!pipeline_) LIN_LOG("SDL_CreateGPUGraphicsPipeline: %s", SDL_GetError());
    // screen 混合：src + dst * (1 − src)，逐通道（src = shader 的预乘颜色）。
    ct.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR;
    pipeline_pantalla_ = SDL_CreateGPUGraphicsPipeline(dev_, &pi);
    if (!pipeline_pantalla_) LIN_LOG("SDL_CreateGPUGraphicsPipeline (pantalla): %s", SDL_GetError());
    // 乘法混合：dst * src（shader 对透明 texel 给白）；目标的 alpha 不动。
    ct.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_DST_COLOR;
    ct.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    ct.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    ct.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    pipeline_mult_ = SDL_CreateGPUGraphicsPipeline(dev_, &pi);
    if (!pipeline_mult_) LIN_LOG("SDL_CreateGPUGraphicsPipeline (multiplicar): %s", SDL_GetError());
    // 现在才释放：`pi` 还给 screen 混合的管线指着（Metal 立刻释放函数）。
    SDL_ReleaseGPUShader(dev_, v);
    SDL_ReleaseGPUShader(dev_, f);

    SDL_GPUShaderCreateInfo bv = vs;
    bv.entrypoint = "vs_brillo";
    bv.num_storage_buffers = 0;
    SDL_GPUShaderCreateInfo bf = fs;
    bf.entrypoint = "fs_brillo";
    bf.num_uniform_buffers = 1;
    bf.num_samplers = 2;
    SDL_GPUShader* bvs = crear(bv);
    SDL_GPUShader* bfs = crear(bf);
    if (!bvs || !bfs) {
        LIN_LOG("SDL_CreateGPUShader (brillo): %s", SDL_GetError());
        return false;
    }
    SDL_GPUColorTargetDescription mt{};
    mt.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    mt.blend_state.enable_blend = true;
    // 目标 = 目标 * 源：乘法，不改目标 alpha。
    mt.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    mt.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_COLOR;
    mt.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
    mt.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    mt.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    mt.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    SDL_GPUGraphicsPipelineCreateInfo mi{};
    mi.vertex_shader = bvs;
    mi.fragment_shader = bfs;
    mi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    mi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    mi.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    mi.target_info.color_target_descriptions = &mt;
    mi.target_info.num_color_targets = 1;
    pipeline_brillo_ = SDL_CreateGPUGraphicsPipeline(dev_, &mi);
    SDL_ReleaseGPUShader(dev_, bvs);
    SDL_ReleaseGPUShader(dev_, bfs);
    if (!pipeline_brillo_) LIN_LOG("SDL_CreateGPUGraphicsPipeline (brillo): %s", SDL_GetError());
    // 重写世界（波与视觉）：不混合，写出变换后的副本。
    SDL_GPUShaderCreateInfo mv = vs;
    mv.entrypoint = "vs_mundo";
    mv.num_uniform_buffers = 0;
    mv.num_storage_buffers = 0;
    SDL_GPUShaderCreateInfo mf = fs;
    mf.entrypoint = "fs_mundo";
    mf.num_uniform_buffers = 1;
    mf.num_samplers = 1;
    mf.num_storage_buffers = 0;
    SDL_GPUShader* mvs = crear(mv);
    SDL_GPUShader* mfs = crear(mf);
    if (!mvs || !mfs) {
        LIN_LOG("SDL_CreateGPUShader (mundo): %s", SDL_GetError());
        return false;
    }
    SDL_GPUColorTargetDescription ctm{};
    ctm.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    SDL_GPUGraphicsPipelineCreateInfo mpi{};
    mpi.vertex_shader = mvs;
    mpi.fragment_shader = mfs;
    mpi.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    mpi.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    mpi.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    mpi.target_info.color_target_descriptions = &ctm;
    mpi.target_info.num_color_targets = 1;
    pipeline_mundo_ = SDL_CreateGPUGraphicsPipeline(dev_, &mpi);
    SDL_ReleaseGPUShader(dev_, mvs);
    SDL_ReleaseGPUShader(dev_, mfs);
    if (!pipeline_mundo_) LIN_LOG("SDL_CreateGPUGraphicsPipeline (mundo): %s", SDL_GetError());
    // 高清文字合成（`vs_mundo` 的 quad + `fs_texto_comp`）：文字层叠到一个目标上，预乘。RGBA8 纹理用 [0]，交换链格式用 [1]。
    {
        SDL_GPUShaderCreateInfo cf = mf;
        cf.entrypoint = "fs_texto_comp";
        cf.num_uniform_buffers = 0;
        cf.num_samplers = 2;
        SDL_GPUShader* cvs = crear(mv);
        SDL_GPUShader* cfs = crear(cf);
        if (cvs && cfs) {
            const SDL_GPUTextureFormat formatos[2] = {SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                                                       SDL_GetGPUSwapchainTextureFormat(dev_, ventana_)};
            for (int k = 0; k < 2; ++k) {
                SDL_GPUColorTargetDescription cc{};
                cc.format = formatos[k];
                cc.blend_state.enable_blend = true;
                cc.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
                cc.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
                cc.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
                cc.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
                cc.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
                cc.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
                SDL_GPUGraphicsPipelineCreateInfo cpi = mpi;
                cpi.vertex_shader = cvs;
                cpi.fragment_shader = cfs;
                cpi.target_info.color_target_descriptions = &cc;
                pipe_comp_[k] = SDL_CreateGPUGraphicsPipeline(dev_, &cpi);
                if (!pipe_comp_[k]) LIN_LOG("HD text composite pipeline: %s", SDL_GetError());
            }
        }
        SDL_ReleaseGPUShader(dev_, cvs);
        SDL_ReleaseGPUShader(dev_, cfs);
    }
    // 最终呈现的滤镜：`vs_mundo`（全屏 quad）+ 各一个片元 shader，不混合。
    for (int k = 1; k < static_cast<int>(Escalado::ANIME4K); ++k) {
        const char* nombres[N_ESCALADOS] = {"", "fs_escalado_xbr", "fs_escalado_fsr", "fs_escalado_crt", ""};
        SDL_GPUShaderCreateInfo ev = mv;
        SDL_GPUShaderCreateInfo ef = mf;
        ef.entrypoint = nombres[k];
        SDL_GPUShader* evs = crear(ev);
        SDL_GPUShader* efs = crear(ef);
        if (evs && efs) {
            SDL_GPUGraphicsPipelineCreateInfo epi = mpi;
            epi.vertex_shader = evs;
            epi.fragment_shader = efs;
            pipeline_esc_[k] = SDL_CreateGPUGraphicsPipeline(dev_, &epi);
        }
        if (!pipeline_esc_[k]) LIN_LOG("Escalado %s: %s", nombres[k], SDL_GetError());
        SDL_ReleaseGPUShader(dev_, evs);
        SDL_ReleaseGPUShader(dev_, efs);
    }
    // Anime4K 的趟：conv1..4 写 RGBA16F 中间图，depth-to-space 与 resample 写 RGBA8。
    {
        static const char* nombres[A4K_PASES] = {"fs_anime4k_c1", "fs_anime4k_c2", "fs_anime4k_c3",
                                                 "fs_anime4k_c4", "fs_anime4k_d2s", "fs_anime4k_resample"};
        static const int muestras[A4K_PASES] = {1, 1, 1, 1, 2, 1};
        for (int k = 0; k < A4K_PASES; ++k) {
            SDL_GPUShaderCreateInfo ev = mv;
            SDL_GPUShaderCreateInfo ef = mf;
            ef.entrypoint = nombres[k];
            ef.code = reinterpret_cast<const Uint8*>(SHADER_MSL_ANIME4K);
            ef.code_size = std::strlen(SHADER_MSL_ANIME4K);
            ef.num_samplers = static_cast<Uint32>(muestras[k]);
            ef.num_uniform_buffers = k == 5 ? 0 : 1;
            SDL_GPUShader* evs = crear(ev);
            SDL_GPUShader* efs = crear(ef);
            if (evs && efs) {
                SDL_GPUColorTargetDescription cta = ctm;
                if (k < 4) cta.format = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
                SDL_GPUGraphicsPipelineCreateInfo epi = mpi;
                epi.target_info.color_target_descriptions = &cta;
                epi.vertex_shader = evs;
                epi.fragment_shader = efs;
                a4k_pipe_[k] = SDL_CreateGPUGraphicsPipeline(dev_, &epi);
            }
            if (!a4k_pipe_[k]) LIN_LOG("Anime4K %s: %s", nombres[k], SDL_GetError());
            SDL_ReleaseGPUShader(dev_, evs);
            SDL_ReleaseGPUShader(dev_, efs);
        }
    }
    return pipeline_ != nullptr && pipeline_brillo_ != nullptr && pipeline_mundo_ != nullptr;
}

// 建高清文字用的两条管线：文本合成与覆盖合成。
void Gpu::crear_pipelines_texto(SDL_GPUGraphicsPipelineCreateInfo pi, SDL_GPUShader* fs_texto) {
    // 层那一趟，两个目标用精灵管线的预乘 "over" 混合：[0] RGBA8 = 预乘文字颜色，[1] R8 = 文字覆盖度。压暗实例给 (0, 0, 0, alpha)，混合后在两边都变成 dst * (1 − alp
    // ha)（源为黑时普通的 "over" 保不住 alpha 通道里的覆盖度）。
    SDL_GPUColorTargetDescription cts[2] = {pi.target_info.color_target_descriptions[0],
                                            pi.target_info.color_target_descriptions[0]};
    cts[1].format = SDL_GPU_TEXTUREFORMAT_R8_UNORM;
    pi.target_info.color_target_descriptions = cts;
    pi.target_info.num_color_targets = 2;
    pi.fragment_shader = fs_texto;
    pipe_texto_ = SDL_CreateGPUGraphicsPipeline(dev_, &pi);
    if (!pipe_texto_) LIN_LOG("HD text pipeline: %s", SDL_GetError());
}

// 把高清文字那一层叠到目标纹理上。
void Gpu::pase_texto(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* destino, int w, int h, int formato, const RectVista* rect) {
    const u32 n = static_cast<u32>(inst_ordenadas_.size());
    if (!texto_hd_ || primer_texto_ >= n || !pipe_texto_ || !pipe_comp_[formato] || w < 1 || h < 1) return;
    if (!capa_texto_ || !capa_cob_ || capa_w_ != w || capa_h_ != h) {
        SDL_ReleaseGPUTexture(dev_, capa_texto_);
        SDL_ReleaseGPUTexture(dev_, capa_cob_);
        SDL_GPUTextureCreateInfo td{};
        td.type = SDL_GPU_TEXTURETYPE_2D;
        td.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        td.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
        td.width = static_cast<Uint32>(w);
        td.height = static_cast<Uint32>(h);
        td.layer_count_or_depth = 1;
        td.num_levels = 1;
        capa_texto_ = SDL_CreateGPUTexture(dev_, &td);
        td.format = SDL_GPU_TEXTUREFORMAT_R8_UNORM;
        capa_cob_ = SDL_CreateGPUTexture(dev_, &td);
        capa_w_ = w;
        capa_h_ = h;
        if (!capa_texto_ || !capa_cob_) return;
    }
    // 第 1 趟：文字层。从第一个文字实例起的所有已排序实例一次画完：文字累加其覆盖度，所有非加色的其他实例（窗口、面板）按其 alpha 压暗层里已有的内容，于是半透明窗口下的文字被该窗口压暗、不透明窗口下消失，同逐像素路
    // 径（窗口混在文字之上）。顺序 = 排序后的实例顺序。
    SDL_GPUColorTargetInfo ct[2]{};
    ct[0].texture = capa_texto_;
    ct[1].texture = capa_cob_;
    for (SDL_GPUColorTargetInfo& c : ct) {
        c.clear_color = {0.0f, 0.0f, 0.0f, 0.0f};
        c.load_op = SDL_GPU_LOADOP_CLEAR;
        c.store_op = SDL_GPU_STOREOP_STORE;
    }
    SDL_GPURenderPass* p = SDL_BeginGPURenderPass(cmd, ct, 2, nullptr);
    if (!p) return;
    if (rect) {
        SDL_GPUViewport vp{static_cast<float>(rect->x), static_cast<float>(rect->y), static_cast<float>(rect->w),
                           static_cast<float>(rect->h), 0.0f, 1.0f};
        SDL_SetGPUViewport(p, &vp);
    }
    SDL_BindGPUVertexStorageBuffers(p, 0, &instancias_gpu_, 1);
    const SDL_GPUTextureSamplerBinding tsb[2] = {{atlas_, muestreo_}, {atlas_, muestreo_lineal_}};
    SDL_BindGPUFragmentSamplers(p, 0, tsb, 2);
    const float uni[4] = {static_cast<float>(grid_w_), static_cast<float>(grid_h_), static_cast<float>(primer_texto_), 2};
    SDL_BindGPUGraphicsPipeline(p, pipe_texto_);
    SDL_PushGPUVertexUniformData(cmd, 0, uni, sizeof uni);
    SDL_DrawGPUPrimitives(p, 6, n - primer_texto_, 0, 0);
    SDL_EndGPURenderPass(p);
    // 第 2 趟：层叠到目标上（预乘）。
    SDL_GPUColorTargetInfo cd{};
    cd.texture = destino;
    cd.load_op = SDL_GPU_LOADOP_LOAD;
    cd.store_op = SDL_GPU_STOREOP_STORE;
    p = SDL_BeginGPURenderPass(cmd, &cd, 1, nullptr);
    if (!p) return;
    SDL_BindGPUGraphicsPipeline(p, pipe_comp_[formato]);
    const SDL_GPUTextureSamplerBinding csb[2] = {{capa_texto_, muestreo_}, {capa_cob_, muestreo_}};
    SDL_BindGPUFragmentSamplers(p, 0, csb, 2);
    SDL_DrawGPUPrimitives(p, 6, 1, 0, 0);
    llamadas_ += 2;
    SDL_EndGPURenderPass(p);
}

// 释放全部 GPU 资源。
void Gpu::cerrar() {
    if (!dev_) return;
    SDL_WaitForGPUIdle(dev_);
    SDL_ReleaseGPUTransferBuffer(dev_, subida_atlas_);
    SDL_ReleaseGPUTransferBuffer(dev_, subida_inst_);
    SDL_ReleaseGPUBuffer(dev_, instancias_gpu_);
    SDL_ReleaseGPUSampler(dev_, muestreo_);
    SDL_ReleaseGPUSampler(dev_, muestreo_lineal_);
    SDL_ReleaseGPUTexture(dev_, destino_);
    SDL_ReleaseGPUTexture(dev_, atlas_);
    SDL_ReleaseGPUGraphicsPipeline(dev_, pipeline_);
    SDL_ReleaseGPUGraphicsPipeline(dev_, pipeline_pantalla_);
    SDL_ReleaseGPUGraphicsPipeline(dev_, pipeline_mult_);
    SDL_ReleaseGPUGraphicsPipeline(dev_, pipeline_brillo_);
    SDL_ReleaseGPUGraphicsPipeline(dev_, pipe_texto_);
    for (SDL_GPUGraphicsPipeline* pc : pipe_comp_) SDL_ReleaseGPUGraphicsPipeline(dev_, pc);
    SDL_ReleaseGPUTexture(dev_, capa_texto_);
    SDL_ReleaseGPUTexture(dev_, capa_cob_);
    SDL_ReleaseGPUTexture(dev_, luz_);
    SDL_ReleaseGPUTransferBuffer(dev_, subida_luz_);
    SDL_ReleaseGPUTexture(dev_, copia_);
    SDL_ReleaseGPUTexture(dev_, salida_);
    for (SDL_GPUGraphicsPipeline* p : a4k_pipe_) SDL_ReleaseGPUGraphicsPipeline(dev_, p);
    SDL_ReleaseGPUTexture(dev_, a4k_a_);
    SDL_ReleaseGPUTexture(dev_, a4k_b_);
    SDL_ReleaseGPUTexture(dev_, a4k_x2_);
    SDL_ReleaseGPUSampler(dev_, a4k_lineal_);
    SDL_ReleaseGPUTexture(dev_, filas_tex_);
    SDL_ReleaseGPUTransferBuffer(dev_, subida_filas_);
    SDL_ReleaseGPUGraphicsPipeline(dev_, pipeline_mundo_);
    SDL_ReleaseWindowFromGPUDevice(dev_, ventana_);
    SDL_DestroyGPUDevice(dev_);
    dev_ = nullptr;
}

// 把一张 RGBA 图上传进图集并返回区域；这帧放不下返回 false。
bool Gpu::subir(const ImagenRGBA& img, RegionAtlas& r, u32 escala_hd) {
    if (img.vacia()) return false;
    size_t bytes = img.px.size() * 4;
    if (staging_atlas_.size() + bytes > TAM_SUBIDA_ATLAS) return false;  // 这一帧放不下：下一帧再试
    if (!empaquetado_.reservar(img.ancho, img.alto, frame_, r)) {
        if (!atlas_lleno_avisado_) LIN_LOG("Atlas: no hay lugar para %ux%u", img.ancho, img.alto);
        atlas_lleno_avisado_ = true;
        return false;
    }
    if (escala_hd < 1) escala_hd = 1;
    r.w = static_cast<u16>(img.ancho / escala_hd);  // 逻辑尺寸
    r.h = static_cast<u16>(img.alto / escala_hd);
    r.hd = escala_hd > 1 ? static_cast<u8>(escala_hd) : 0;
    r.ox = img.ox;
    r.oy = img.oy;
    SubidaPendiente p{r, static_cast<u32>(staging_atlas_.size())};
    const u8* src = reinterpret_cast<const u8*>(img.px.data());
    staging_atlas_.insert(staging_atlas_.end(), src, src + bytes);
    pendientes_.push_back(p);
    return true;
}

// 把区域按给定尺寸、颜色与混合方式排进绘制列表。
void Gpu::dibujar_escalado(const RegionAtlas& r, float x, float y, float w, float h, u64 clave, u32 color, Mezcla mezcla) {
    if (!r.valida()) return;
    const u64 capa_pedida = clave >> 56;
    const u32 tope = capa_pedida >= CAPA_UI ? MAX_INSTANCIAS
                     : capa_pedida >= CAPA_MUNDO ? MAX_INSTANCIAS - RESERVA_CAPAS
                                                 : MAX_INSTANCIAS - 2 * RESERVA_CAPAS;
    if (inst_.size() >= tope) {
        // 只要还在发生，每约 10 秒报一次（不是每个进程只报一次）。
        if (frame_ >= proximo_aviso_instancias_) {
            LIN_LOG("Gpu: lista de dibujo llena (%zu instancias): se descarta la capa %llu", inst_.size(),
                    static_cast<unsigned long long>(capa_pedida));
            proximo_aviso_instancias_ = frame_ + 600;
        }
        return;
    }
    if (capa_pedida < CAPA_UI && escala_mundo_ != escala_ && !sin_zoom_mundo_) {  // 世界层，带自己的缩放
        const float z = zoom_mundo();
        x *= z;
        y *= z;
        w *= z;
        h *= z;
    }
    // 内容按自己的原点位移；按窗口格子裁剪。
    x += origen_x_;
    y += origen_y_;
    if (x >= grid_w_ || y >= grid_h_ || x + w <= 0 || y + h <= 0) return;  // 在屏幕外：跳过
    empaquetado_.usar(r.pagina, frame_);
    // 取最近的物理像素：用 "nearest" 采样，分数位置上的美术不变形（每个 texel 总是占 scale × scale 像素）。用缩放滤镜时场景进逻辑格子，所以对齐逻辑像素：滤镜每帧收到整幅图，边缘不糊。
    const float e = static_cast<float>(escala_escena() > 0 ? escala_escena() : 1);
    x = std::round(x * e) / e;
    y = std::round(y * e) / e;
    constexpr float inv = 1.0f / TAM_PAGINA;
    const float s = static_cast<float>(r.escala_texel());
    u32 modo = static_cast<u32>(mezcla);
    // 高清图用线性过滤：留在区域内半 texel，边距不会渗进来。
    const float inset = r.hd ? 0.5f : 0.0f;
    if (r.hd) modo |= 4;
    if (mezcla == Mezcla::PANTALLA) ++n_pantalla_;
    if (mezcla == Mezcla::MULTIPLICAR) ++n_mult_;
    inst_.push_back({x, y, w, h, (r.x + inset) * inv, (r.y + inset) * inv, (r.x + r.w * s - inset) * inv,
                     (r.y + r.h * s - inset) * inv, r.pagina, color, modo, 0});
    const u64 capa = clave >> 56;
    if (nivel_ventana_ && (capa == CAPA_UI || capa == CAPA_UI_TEXTO)) {
        // 深度：窗口层（5 位）、压在其他的文字（1 位）与原深度（26 位；界面用很小的值）。
        const u64 prof = std::min<u64>((clave >> 24) & 0xFFFFFFFFu, (1u << 26) - 1);
        clave = (static_cast<u64>(CAPA_VENTANAS) << 56) | (static_cast<u64>(nivel_ventana_ & 31) << 51) |
                ((capa - CAPA_UI) << 50) | (prof << 24);
    }
    claves_.push_back(clave);
}

// 按整数逻辑坐标画一张图。
void Gpu::dibujar(const RegionAtlas& r, int x, int y, u64 clave, u32 color) {
    dibujar_escalado(r, static_cast<float>(x + r.ox), static_cast<float>(y + r.oy), r.w, r.h, clave, color);
}

// 按浮点逻辑坐标画一张图（世界摄像机平滑时用）。
void Gpu::dibujar_en(const RegionAtlas& r, float x, float y, u64 clave, u32 color, Mezcla mezcla) {
    dibujar_escalado(r, x + r.ox, y + r.oy, r.w, r.h, clave, color, mezcla);
}

// 画一个纯色矩形。
void Gpu::rectangulo(int x, int y, int w, int h, u64 clave, u32 color, Mezcla mezcla) {
    // 只采 2×2 白块的中心，不碰图集边距。
    RegionAtlas c = blanco_;
    c.w = c.h = 1;
    dibujar_escalado(c, static_cast<float>(x), static_cast<float>(y), static_cast<float>(w), static_cast<float>(h), clave, color, mezcla);
}

// 对键的高 5 字节做稳定的 LSD 基数排序（低 3 字节总是 0）。
void Gpu::ordenar() {
    size_t n = inst_.size();
    orden_.resize(n);
    orden_tmp_.resize(n);
    for (u32 i = 0; i < n; ++i) orden_[i] = i;
    for (int byte = 3; byte < 8; ++byte) {
        u32 cuenta[257] = {};
        int desp = byte * 8;
        for (u32 i : orden_) ++cuenta[((claves_[i] >> desp) & 0xFF) + 1];
        if (cuenta[1 + ((claves_[orden_[0]] >> desp) & 0xFF)] == n) continue;  // 所有实例的这个字节相同
        for (int k = 0; k < 256; ++k) cuenta[k + 1] += cuenta[k];
        for (u32 i : orden_) orden_tmp_[cuenta[(claves_[i] >> desp) & 0xFF]++] = i;
        orden_.swap(orden_tmp_);
    }
    inst_ordenadas_.resize(n);
    for (size_t i = 0; i < n; ++i) inst_ordenadas_[i] = inst_[orden_[i]];
    // 层是键的高字节，所以 `CAPA_EFECTOS` 之前的是前缀。
    n_mundo_ = 0;
    while (n_mundo_ < n && (claves_[orden_[n_mundo_]] >> 56) < CAPA_EFECTOS) ++n_mundo_;
    primer_texto_ = 0;
    while (primer_texto_ < n && !(inst_ordenadas_[primer_texto_].mezcla & 64u)) ++primer_texto_;
}

// 大的逻辑视图（高像素屏上小缩放）可能要的格比纹理多。扩到下一个 2 的幂：只会在视图尺寸变化时发生。
bool Gpu::asegurar_luz(int bw, int bh) {
    if (bw <= luz_w_ && bh <= luz_h_) return true;
    int w = luz_w_, h = luz_h_;
    while (w < bw) w *= 2;
    while (h < bh) h *= 2;
    SDL_GPUTextureCreateInfo tl{};
    tl.type = SDL_GPU_TEXTURETYPE_2D;
    tl.format = SDL_GPU_TEXTUREFORMAT_R8_UNORM;
    tl.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    tl.width = static_cast<Uint32>(w);
    tl.height = static_cast<Uint32>(h);
    tl.layer_count_or_depth = 1;
    tl.num_levels = 1;
    SDL_GPUTexture* tex = SDL_CreateGPUTexture(dev_, &tl);
    SDL_GPUTransferBufferCreateInfo tb{};
    tb.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    tb.size = static_cast<Uint32>(w) * static_cast<Uint32>(h);
    SDL_GPUTransferBuffer* subida = SDL_CreateGPUTransferBuffer(dev_, &tb);
    if (!tex || !subida) {
        LIN_LOG("Textura de brillo de %dx%d: %s", w, h, SDL_GetError());
        if (tex) SDL_ReleaseGPUTexture(dev_, tex);
        if (subida) SDL_ReleaseGPUTransferBuffer(dev_, subida);
        return false;
    }
    SDL_ReleaseGPUTexture(dev_, luz_);  // SDL 会在 GPU 用完后释放它
    SDL_ReleaseGPUTransferBuffer(dev_, subida_luz_);
    luz_ = tex;
    subida_luz_ = subida;
    luz_w_ = w;
    luz_h_ = h;
    brillo_buf_.reserve(static_cast<size_t>(w) * h);
    return true;
}

// 本帧把世界乘上亮度图、整体色调与逐行颜色。
void Gpu::multiplicar_mundo(const u8* brillo, int bw, int bh, int celda, u32 tinte, const u32* filas, int n_filas) {
    if (!brillo || bw < 1 || bh < 1 || celda < 1 || !asegurar_luz(bw, bh)) return;
    brillo_buf_.assign(brillo, brillo + static_cast<size_t>(bw) * bh);
    if (filas && n_filas >= 1 && n_filas <= FILAS_TAM) brillo_filas_.assign(filas, filas + n_filas);
    else brillo_filas_.assign(1, BLANCO);
    brillo_w_ = bw;
    brillo_h_ = bh;
    brillo_celda_ = celda;
    brillo_tinte_ = tinte;
    brillo_activo_ = true;
}

// 本帧世界重写一遍：波浪、视野模式与醉酒晃动。
void Gpu::reemplazar_mundo(int fase_ola, int modo_vision, int fase_borracho) {
    reemplazo_fase_ = fase_ola;
    reemplazo_modo_ = modo_vision;
    reemplazo_fase_b_ = fase_borracho;
    reemplazo_activo_ = fase_ola >= 0 || modo_vision != 0 || fase_borracho >= 0;
}

// 当前窗口下能容纳最小尺寸的最大缩放。
int Gpu::escala_maxima(int franja) const {
    int pw = 0, ph = 0;
    SDL_GetWindowSizeInPixels(ventana_, &pw, &ph);
    // 标题栏（窗口条）不算进缩放：放不进就盖住世界上面几行。于是 1080 屏（窗口约 1010 px）能到 ×2，同原版的 640×480。
    (void)franja;
    return std::max(1, std::min(pw / ancho_min_, ph / alto_min_));
}

// 按窗口尺寸和选项算出网格、内容起点与各层缩放。
void Gpu::ajustar_vista(bool ampliable, int zoom, int franja, bool solo_mundo) {
    int pw = 0, ph = 0;
    SDL_GetWindowSizeInPixels(ventana_, &pw, &ph);
    if (vista_fija_) {
        // 逻辑视图固定，同原版客户端；窗口只改最终缩放。
        const bool entero = escalado_ == Escalado::ENTERO;
        ancho_ = grid_w_ = ancho_min_;
        alto_ = alto_min_;
        grid_h_ = alto_min_ + franja;
        origen_x_ = 0;
        origen_y_ = franja;
        ventana_pw_ = std::max(1, pw);
        ventana_ph_ = std::max(1, ph);
        const float fit = factor_ajuste(ventana_pw_, ventana_ph_, grid_w_, grid_h_);
        escala_ = escala_interna(fit, entero);
        // 缩放只作用于地图，直到内部缩放：640×480 的格子（与界面）不变。
        escala_mundo_ = ampliable && zoom > 0 ? std::min(zoom, escala_) : escala_;
        rect_ = rect_vista(ventana_pw_, ventana_ph_, grid_w_, grid_h_, entero);
        return;
    }
    const int maxima = escala_maxima(franja);
    // 界面不随窗口变大：它的比例跟着系统 DPI。于是大窗口显示更多地图，而不是把面板拉到边角。只有宽视野模式会缩放它（简易界面下缩放只作用于地图，界面尺寸不变）。
    int lw = 0, lh = 0;
    SDL_GetWindowSize(ventana_, &lw, &lh);
    const int escala_ui = escala_sistema(pw, lw, maxima);
    const int escala_zoom = zoom > 0 ? std::min(std::max(1, zoom), maxima) : escala_ui;
    if (ampliable && solo_mundo) {
        escala_ = escala_ui;
        escala_mundo_ = escala_zoom;
    } else {
        escala_ = escala_mundo_ = ampliable ? escala_zoom : maxima;
    }
    grid_w_ = std::max(ancho_min_, pw / escala_);
    grid_h_ = std::max(alto_min_, ph / escala_);
    if (ampliable) {
        // 内容占满网格，位于顶部条带之下。
        ancho_ = grid_w_;
        alto_ = grid_h_ - franja;
        origen_x_ = 0;
        origen_y_ = franja;
    } else {
        // 640×480 的屏幕：在条带下方居中；网格多出来的部分是空的。
        ancho_ = ancho_min_;
        alto_ = alto_min_;
        origen_x_ = (grid_w_ - ancho_) / 2;
        origen_y_ = franja + (grid_h_ - franja - alto_) / 2;
    }
}

// 按当前网格重建目标纹理与中间图像。
bool Gpu::crear_destino() {
    // 有缩放滤镜时，场景按逻辑网格绘制：滤镜每个逻辑像素取一个点自己放大（按 缩放×缩放 画是没有用的重复劳动）。
    salida_w_ = grid_w_ * escala_;
    salida_h_ = grid_h_ * escala_;
    if (escalado_ != Escalado::ENTERO && (!salida_ || salida_tw_ != salida_w_ || salida_th_ != salida_h_)) {
        SDL_ReleaseGPUTexture(dev_, salida_);  // SDL 会在 GPU 用完后释放它
        SDL_GPUTextureCreateInfo ts{};
        ts.type = SDL_GPU_TEXTURETYPE_2D;
        ts.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        ts.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
        ts.width = static_cast<Uint32>(salida_w_);
        ts.height = static_cast<Uint32>(salida_h_);
        ts.layer_count_or_depth = 1;
        ts.num_levels = 1;
        salida_ = SDL_CreateGPUTexture(dev_, &ts);
        salida_tw_ = salida_ ? salida_w_ : 0;
        salida_th_ = salida_ ? salida_h_ : 0;
        if (!salida_) LIN_LOG("Textura de salida de %dx%d: %s", salida_w_, salida_h_, SDL_GetError());
    }
    int w = grid_w_ * escala_escena(), h = grid_h_ * escala_escena();
    if (destino_ && w == destino_w_ && h == destino_h_) return true;
    if (destino_) SDL_ReleaseGPUTexture(dev_, destino_);  // SDL 会在 GPU 用完后释放它
    SDL_GPUTextureCreateInfo td{};
    td.type = SDL_GPU_TEXTURETYPE_2D;
    td.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    td.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    td.width = static_cast<Uint32>(w);
    td.height = static_cast<Uint32>(h);
    td.layer_count_or_depth = 1;
    td.num_levels = 1;
    destino_ = SDL_CreateGPUTexture(dev_, &td);
    if (copia_) SDL_ReleaseGPUTexture(dev_, copia_);  // 世界的副本，给波浪和视野用
    copia_ = SDL_CreateGPUTexture(dev_, &td);
    if (!destino_ || !copia_) {
        LIN_LOG("Textura de destino de %dx%d: %s", w, h, SDL_GetError());
        destino_w_ = destino_h_ = 0;  // 下一帧重建
        return false;
    }
    destino_w_ = w;
    destino_h_ = h;
    return true;
}

// 收尾这一帧：上传、排序、绘制并呈现，然后清空列表。
void Gpu::terminar_frame(u32 n) {
    empaquetado_.fin_de_frame();  // 缺地方的话，给下一帧留一页空出来
    instancias_previas_ = n;
    inst_.clear();
    claves_.clear();
    n_pantalla_ = 0;
    n_mult_ = 0;
    brillo_activo_ = false;
    reemplazo_activo_ = false;
    reemplazo_fase_ = -1;
    reemplazo_fase_b_ = -1;
    reemplazo_modo_ = 0;
    ++frame_;
}

// 开新一帧：取命令缓冲并清空绘制列表。
void Gpu::preparar_frame() {
    if (!inst_.empty()) ordenar();
    else {
        inst_ordenadas_.clear();
        n_mundo_ = 0;
        primer_texto_ = 0;
    }
    preparado_ = true;
}

// 排序并提交，呈现这一帧；有截图请求就顺便保存。
void Gpu::presentar() {
    if (!preparado_) preparar_frame();
    preparado_ = false;
    // 没有目标或没有命令缓冲这帧就不画；图集上传留到下一帧。
    SDL_GPUCommandBuffer* cmd = crear_destino() ? SDL_AcquireGPUCommandBuffer(dev_) : nullptr;
    if (!cmd) return terminar_frame(0);

    // 1. 上传：图集的新像素与本帧的实例。
    SDL_GPUCopyPass* copia = SDL_BeginGPUCopyPass(cmd);
    void* p_atlas = pendientes_.empty() ? nullptr : SDL_MapGPUTransferBuffer(dev_, subida_atlas_, true);
    if (p_atlas) {
        std::memcpy(p_atlas, staging_atlas_.data(), staging_atlas_.size());
        SDL_UnmapGPUTransferBuffer(dev_, subida_atlas_);
        for (const SubidaPendiente& s : pendientes_) {
            SDL_GPUTextureTransferInfo src{};
            src.transfer_buffer = subida_atlas_;
            src.offset = s.offset;
            const u32 tw = s.r.w * s.r.escala_texel(), th = s.r.h * s.r.escala_texel();  // texel 数（r.w/h 是逻辑尺寸）
            src.pixels_per_row = tw;
            src.rows_per_layer = th;
            SDL_GPUTextureRegion dst{};
            dst.texture = atlas_;
            dst.layer = s.r.pagina;
            dst.x = s.r.x;
            dst.y = s.r.y;
            dst.w = tw;
            dst.h = th;
            dst.d = 1;
            SDL_UploadToGPUTexture(copia, &src, &dst, false);
        }
        pendientes_.clear();
        staging_atlas_.clear();
    }
    void* p_luz = brillo_activo_ ? SDL_MapGPUTransferBuffer(dev_, subida_luz_, true) : nullptr;
    void* p_filas = p_luz ? SDL_MapGPUTransferBuffer(dev_, subida_filas_, true) : nullptr;
    if (p_luz && !p_filas) SDL_UnmapGPUTransferBuffer(dev_, subida_luz_);
    brillo_activo_ = p_filas != nullptr;  // 亮度没传上去：这一帧不画光照
    if (brillo_activo_) {
        std::memcpy(p_luz, brillo_buf_.data(), brillo_buf_.size());
        SDL_UnmapGPUTransferBuffer(dev_, subida_luz_);
        SDL_GPUTextureTransferInfo src{};
        src.transfer_buffer = subida_luz_;
        src.pixels_per_row = static_cast<Uint32>(brillo_w_);
        src.rows_per_layer = static_cast<Uint32>(brillo_h_);
        SDL_GPUTextureRegion dst{};
        dst.texture = luz_;
        dst.w = static_cast<Uint32>(brillo_w_);
        dst.h = static_cast<Uint32>(brillo_h_);
        dst.d = 1;
        SDL_UploadToGPUTexture(copia, &src, &dst, true);
        std::memcpy(p_filas, brillo_filas_.data(), brillo_filas_.size() * sizeof(u32));
        SDL_UnmapGPUTransferBuffer(dev_, subida_filas_);
        SDL_GPUTextureTransferInfo fsrc{};
        fsrc.transfer_buffer = subida_filas_;
        fsrc.pixels_per_row = 1;
        fsrc.rows_per_layer = static_cast<Uint32>(brillo_filas_.size());
        SDL_GPUTextureRegion fdst{};
        fdst.texture = filas_tex_;
        fdst.w = 1;
        fdst.h = static_cast<Uint32>(brillo_filas_.size());
        fdst.d = 1;
        SDL_UploadToGPUTexture(copia, &fsrc, &fdst, true);
    }
    u32 n = static_cast<u32>(inst_ordenadas_.size());
    void* p_inst = n ? SDL_MapGPUTransferBuffer(dev_, subida_inst_, true) : nullptr;
    // 实例没传上去（缓冲里是上一帧的）或图集新像素没传上去（区域会显示旧内容）：这帧就不画。
    if (!p_inst || (!pendientes_.empty() && !p_atlas)) {
        if (p_inst) SDL_UnmapGPUTransferBuffer(dev_, subida_inst_);
        n = 0;
    }
    if (n) {
        std::memcpy(p_inst, inst_ordenadas_.data(), n * sizeof(Instancia));
        SDL_UnmapGPUTransferBuffer(dev_, subida_inst_);
        SDL_GPUTransferBufferLocation src{subida_inst_, 0};
        SDL_GPUBufferRegion dst{instancias_gpu_, 0, n * static_cast<u32>(sizeof(Instancia))};
        SDL_UploadToGPUBuffer(copia, &src, &dst, true);
    }
    SDL_EndGPUCopyPass(copia);

    // 2. 画到目标纹理（逻辑 × 缩放）：一次实例化调用。着色器仍按逻辑坐标工作（destino_ 在开头就按逻辑尺寸建好）。
    SDL_GPUColorTargetInfo objetivo{};
    objetivo.texture = destino_;
    objetivo.clear_color = {0, 0, 0, 1};
    objetivo.load_op = SDL_GPU_LOADOP_CLEAR;
    objetivo.store_op = SDL_GPU_STOREOP_STORE;
    // 第 1 遍：CAPA_EFECTOS 以下。世界之上有效果时只画这些，其余留到第 4 遍；没有效果时一遍画完，和以前一样。
    const bool efectos = brillo_activo_ || reemplazo_activo_;
    const u32 corte = efectos ? std::min(n_mundo_, n) : n;
    llamadas_ = 0;
    auto dibujar = [&](SDL_GPURenderPass* p, u32 desde, u32 cuantas, auto&& self) -> void {
        if (!cuantas) return;
        // 世界和它上面的层（特效、界面）分开发调用（开销很小；分区间绘制保证顺序）。
        if ((n_pantalla_ || n_mult_) && n_mundo_ > desde && n_mundo_ < desde + cuantas) {
            self(p, desde, n_mundo_ - desde, self);
            self(p, n_mundo_, desde + cuantas - n_mundo_, self);
            return;
        }
        SDL_BindGPUVertexStorageBuffers(p, 0, &instancias_gpu_, 1);
        const SDL_GPUTextureSamplerBinding tsb[2] = {{atlas_, muestreo_}, {atlas_, muestreo_lineal_}};
        SDL_BindGPUFragmentSamplers(p, 0, tsb, 2);
        // 画家顺序：同一混合类别（0 普通、1 加色、3 乘法）的连续实例算一次绘制；顶点着色器也按类别过滤，所以一个区间里可以有高清文字实例（这里跳过，既不开启也不切断区间）。没有加色/乘法实例时就是一次绘制。
        auto clase = [&](u32 m) -> int { return (m & 8u) ? 1 : (m & 128u) ? 3 : 0; };
        SDL_GPUGraphicsPipeline* const tuberias[4] = {pipeline_, pipeline_pantalla_, nullptr, pipeline_mult_};
        const bool mezclas = (n_pantalla_ || n_mult_);
        u32 i = desde;
        const u32 fin = desde + cuantas;
        while (i < fin) {
            int c = clase(inst_ordenadas_[i].mezcla);
            u32 j = i + 1;
            if (mezclas) {
                while (j < fin) {
                    const u32 m = inst_ordenadas_[j].mezcla;
                    if (!(m & 64u) && clase(m) != c) break;
                    ++j;
                }
            } else {
                j = fin;
            }
            if (tuberias[c]) {
                SDL_BindGPUGraphicsPipeline(p, tuberias[c]);
                const float uni[4] = {static_cast<float>(grid_w_), static_cast<float>(grid_h_), static_cast<float>(i),
                                      static_cast<float>(c)};
                SDL_PushGPUVertexUniformData(cmd, 0, uni, sizeof uni);
                SDL_DrawGPUPrimitives(p, 6, j - i, 0, 0);
                ++llamadas_;
            }
            i = j;
        }
    };
    SDL_GPURenderPass* pase = SDL_BeginGPURenderPass(cmd, &objetivo, 1, nullptr);
    dibujar(pase, 0, corte, dibujar);
    SDL_EndGPURenderPass(pase);
    if (reemplazo_activo_) {
        // 第 2 遍：复制世界，再用波浪和/或视野模式重写一遍。
        SDL_GPUCopyPass* cp = SDL_BeginGPUCopyPass(cmd);
        SDL_GPUTextureLocation origen{};
        origen.texture = destino_;
        SDL_GPUTextureLocation copia_dst{};
        copia_dst.texture = copia_;
        SDL_CopyGPUTextureToTexture(cp, &origen, &copia_dst, static_cast<Uint32>(destino_w_), static_cast<Uint32>(destino_h_), 1, false);
        SDL_EndGPUCopyPass(cp);
        objetivo.load_op = SDL_GPU_LOADOP_LOAD;
        pase = SDL_BeginGPURenderPass(cmd, &objetivo, 1, nullptr);
        SDL_BindGPUGraphicsPipeline(pase, pipeline_mundo_);
        SDL_GPUTextureSamplerBinding csb{copia_, muestreo_};
        SDL_BindGPUFragmentSamplers(pase, 0, &csb, 1);
        const float z = zoom_mundo();  // 波浪和醉酒按世界的列与行走
        float p[8] = {grid_w_ / z, grid_h_ / z, static_cast<float>(reemplazo_fase_),
                      static_cast<float>(reemplazo_modo_), static_cast<float>(reemplazo_fase_b_), AMPLITUD_BORRACHO, 0, 0};
        SDL_PushGPUFragmentUniformData(cmd, 0, p, sizeof p);
        SDL_DrawGPUPrimitives(pase, 6, 1, 0, 0);
        ++llamadas_;
        SDL_EndGPURenderPass(pase);
    }
    if (brillo_activo_) {
        // 第 3 遍：在世界之上叠亮度和色调（光照、带色调的地图、水）。
        objetivo.load_op = SDL_GPU_LOADOP_LOAD;
        pase = SDL_BeginGPURenderPass(cmd, &objetivo, 1, nullptr);
        SDL_BindGPUGraphicsPipeline(pase, pipeline_brillo_);
        SDL_GPUTextureSamplerBinding lsb[2] = {{luz_, muestreo_}, {filas_tex_, muestreo_}};
        SDL_BindGPUFragmentSamplers(pase, 0, lsb, 2);
        const float celda = static_cast<float>(brillo_celda_);
        // 0.9999：让右边和下边落在最后一格之内，而不是外面。
        const float z = zoom_mundo();  // 亮度格是世界的逻辑像素
        float escala[4] = {grid_w_ / z / (celda * luz_w_) * 0.9999f, grid_h_ / z / (celda * luz_h_) * 0.9999f,
                           static_cast<float>(brillo_filas_.size()) / FILAS_TAM * 0.9999f, 0};
        SDL_PushGPUVertexUniformData(cmd, 0, escala, sizeof escala);
        const u32 t = brillo_tinte_;
        float tinte[4] = {(t & 0xFF) / 255.0f, ((t >> 8) & 0xFF) / 255.0f, ((t >> 16) & 0xFF) / 255.0f, 1.0f};
        SDL_PushGPUFragmentUniformData(cmd, 0, tinte, sizeof tinte);
        SDL_DrawGPUPrimitives(pase, 6, 1, 0, 0);
        ++llamadas_;
        SDL_EndGPURenderPass(pase);
    }
    if (efectos) {
        // 第 4 遍：世界之上的东西（特效、界面、窗口），不参与光照。
        objetivo.load_op = SDL_GPU_LOADOP_LOAD;
        pase = SDL_BeginGPURenderPass(cmd, &objetivo, 1, nullptr);
        dibujar(pase, corte, n - corte, dibujar);
        SDL_EndGPURenderPass(pase);
    }
    if (!ruta_captura_.empty()) cmd = guardar_captura(cmd, destino_, destino_w_, destino_h_, ruta_captura_, true);
    if (!cmd) return terminar_frame(n);  // 截图之后的命令缓冲拿不到

    // 2b. 缩放滤镜：destino_（逻辑网格的场景）→ salida_（网格 × 缩放）。最终截图从这里读回。
    SDL_GPUTexture* final_tex = destino_;
    const bool hay_texto = texto_hd_ && primer_texto_ < n;
    if (escalado_ == Escalado::ANIME4K) {
        if (SDL_GPUTexture* t = pase_anime4k(cmd)) final_tex = t;
    } else if (escalado_ != Escalado::ENTERO && pipeline_esc_[static_cast<int>(escalado_)] && salida_) {
        SDL_GPUColorTargetInfo ot{};
        ot.texture = salida_;
        ot.load_op = SDL_GPU_LOADOP_DONT_CARE;
        ot.store_op = SDL_GPU_STOREOP_STORE;
        if (SDL_GPURenderPass* fp = SDL_BeginGPURenderPass(cmd, &ot, 1, nullptr)) {
            SDL_BindGPUGraphicsPipeline(fp, pipeline_esc_[static_cast<int>(escalado_)]);
            SDL_GPUTextureSamplerBinding sb{destino_, muestreo_};
            SDL_BindGPUFragmentSamplers(fp, 0, &sb, 1);
            const float u[4] = {static_cast<float>(grid_w_), static_cast<float>(grid_h_),
                                static_cast<float>(salida_w_), static_cast<float>(salida_h_)};
            SDL_PushGPUFragmentUniformData(cmd, 0, u, sizeof u);
            SDL_DrawGPUPrimitives(fp, 6, 1, 0, 0);
            SDL_EndGPURenderPass(fp);
            final_tex = salida_;
        }
    }
    // 滤镜没跑成（缺管线或缺纹理）时，按最近邻把逻辑场景放大。
    if (final_tex == destino_ && escala_escena() != escala_ && salida_) {
        SDL_GPUBlitInfo b{};
        b.source.texture = destino_;
        b.source.w = static_cast<Uint32>(destino_w_);
        b.source.h = static_cast<Uint32>(destino_h_);
        b.destination.texture = salida_;
        b.destination.w = static_cast<Uint32>(salida_w_);
        b.destination.h = static_cast<Uint32>(salida_h_);
        b.load_op = SDL_GPU_LOADOP_DONT_CARE;
        b.filter = SDL_GPU_FILTER_NEAREST;
        SDL_BlitGPUTexture(cmd, &b);
        final_tex = salida_;
    }
    if (hay_texto && !vista_fija_) pase_texto(cmd, final_tex, salida_w_, salida_h_, 0, nullptr);
    if (!ruta_final_.empty()) {
        SDL_GPUTexture* ventana_tex = nullptr;
        if (vista_fija_) {
            // 按窗口尺寸的离屏图像，走与交换链相同的带黑边 blit。
            SDL_GPUTextureCreateInfo td{};
            td.type = SDL_GPU_TEXTURETYPE_2D;
            td.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
            td.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
            td.width = static_cast<Uint32>(ventana_pw_);
            td.height = static_cast<Uint32>(ventana_ph_);
            td.layer_count_or_depth = 1;
            td.num_levels = 1;
            ventana_tex = SDL_CreateGPUTexture(dev_, &td);
            if (ventana_tex) {
                blit_vista(cmd, final_tex, ventana_tex);
                if (hay_texto) pase_texto(cmd, ventana_tex, ventana_pw_, ventana_ph_, 0, &rect_);
            }
        }
        if (ventana_tex) {
            cmd = guardar_captura(cmd, ventana_tex, ventana_pw_, ventana_ph_, ruta_final_, false);
            SDL_ReleaseGPUTexture(dev_, ventana_tex);
        } else {
            cmd = guardar_captura(cmd, final_tex, salida_w_, salida_h_, ruta_final_, false);
        }
    }
    if (!cmd) return terminar_frame(n);

    // 3. 1:1 拷到窗口，居中（纹理已经是放大后的尺寸）。
    SDL_GPUTexture* swap = nullptr;
    Uint32 sw = 0, sh = 0;
    if (SDL_WaitAndAcquireGPUSwapchainTexture(cmd, ventana_, &swap, &sw, &sh) && swap) {
        if (vista_fija_) {
            // 用交换链的真实尺寸，保证鼠标坐标与看到的画面永远对得上。
            ventana_pw_ = static_cast<int>(sw);
            ventana_ph_ = static_cast<int>(sh);
            rect_ = rect_vista(ventana_pw_, ventana_ph_, grid_w_, grid_h_, escalado_ == Escalado::ENTERO);
            blit_vista(cmd, final_tex, swap);
            if (hay_texto) pase_texto(cmd, swap, static_cast<int>(sw), static_cast<int>(sh), 1, &rect_);
        } else {
            Uint32 dw = static_cast<Uint32>(salida_w_), dh = static_cast<Uint32>(salida_h_);
            SDL_GPUBlitInfo b{};
            b.source.texture = final_tex;
            b.destination.texture = swap;
            b.destination.x = sw > dw ? (sw - dw) / 2 : 0;
            b.destination.y = sh > dh ? (sh - dh) / 2 : 0;
            b.destination.w = std::min(dw, sw);
            b.destination.h = std::min(dh, sh);
            b.source.w = b.destination.w;
            b.source.h = b.destination.h;
            b.load_op = SDL_GPU_LOADOP_CLEAR;
            b.clear_color = {0, 0, 0, 1};
            b.filter = SDL_GPU_FILTER_NEAREST;
            SDL_BlitGPUTexture(cmd, &b);
        }
    }
    if (SDL_GPUFence* f = medir_gpu_ ? SDL_SubmitGPUCommandBufferAndAcquireFence(cmd) : nullptr) {
        const Uint64 t0 = SDL_GetTicksNS();
        SDL_WaitForGPUFences(dev_, true, &f, 1);
        SDL_ReleaseGPUFence(dev_, f);
        ms_gpu_ += static_cast<double>(SDL_GetTicksNS() - t0) / 1e6;
        ++cuadros_gpu_;
    } else if (!medir_gpu_) {
        SDL_SubmitGPUCommandBuffer(cmd);
    }
    terminar_frame(n);
    pace_frame();
}

// 固定视图：最终图像 → `dst`（交换链或离屏），带黑边。整数倍时逐点 1:1；其余情况用线性滤镜从内部图像重采样（最多 2 倍）。
void Gpu::blit_vista(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* src, SDL_GPUTexture* dst) {
    SDL_GPUBlitInfo b{};
    b.source.texture = src;
    b.source.w = static_cast<Uint32>(salida_w_);
    b.source.h = static_cast<Uint32>(salida_h_);
    b.destination.texture = dst;
    b.destination.x = static_cast<Uint32>(rect_.x);
    b.destination.y = static_cast<Uint32>(rect_.y);
    b.destination.w = static_cast<Uint32>(rect_.w);
    b.destination.h = static_cast<Uint32>(rect_.h);
    b.load_op = SDL_GPU_LOADOP_CLEAR;
    b.clear_color = {0, 0, 0, 1};
    const bool uno_a_uno = rect_.w == salida_w_ && rect_.h == salida_h_;
    b.filter = uno_a_uno ? SDL_GPU_FILTER_NEAREST : SDL_GPU_FILTER_LINEAR;
    SDL_BlitGPUTexture(cmd, &b);
}

// MAILBOX 不等屏幕，所以循环限在 ~60 帧（开垂直同步时本来就是这个节奏）。
void Gpu::pace_frame() {
    if (!mailbox_) return;
    constexpr Uint64 FRAME_NS = 1'000'000'000ull / 60;
    const Uint64 now = SDL_GetTicksNS();
    if (next_frame_ns_ > now) SDL_DelayPrecise(next_frame_ns_ - now);
    next_frame_ns_ = std::max(next_frame_ns_ + FRAME_NS, SDL_GetTicksNS());
}

// 把渲染结果导出成 BMP 文件（整幅或逻辑分辨率）。
SDL_GPUCommandBuffer* Gpu::guardar_captura(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* tex, int w, int h, std::string& ruta, bool logica) {
    SDL_GPUTransferBufferCreateInfo tb{};
    tb.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    tb.size = static_cast<Uint32>(w * h * 4);
    SDL_GPUTransferBuffer* bajada = SDL_CreateGPUTransferBuffer(dev_, &tb);
    if (!bajada) {
        LIN_LOG("Captura: sin buffer de %dx%d (%s)", w, h, SDL_GetError());
        ruta.clear();
        return cmd;  // 这一帧继续用同一个命令缓冲
    }
    SDL_GPUCopyPass* copia = SDL_BeginGPUCopyPass(cmd);
    SDL_GPUTextureRegion src{};
    src.texture = tex;
    src.w = static_cast<Uint32>(w);
    src.h = static_cast<Uint32>(h);
    src.d = 1;
    SDL_GPUTextureTransferInfo dst{};
    dst.transfer_buffer = bajada;
    SDL_DownloadFromGPUTexture(copia, &src, &dst);
    SDL_EndGPUCopyPass(copia);
    // 截图按逻辑分辨率存（每个 scale × scale 块取一个像素）。
    SDL_GPUFence* f = SDL_SubmitGPUCommandBufferAndAcquireFence(cmd);
    if (!f) {  // 上传失败：没有像素可读
        LIN_LOG("Captura: no se pudo enviar el comando (%s)", SDL_GetError());
        SDL_ReleaseGPUTransferBuffer(dev_, bajada);
        ruta.clear();
        return SDL_AcquireGPUCommandBuffer(dev_);
    }
    SDL_WaitForGPUFences(dev_, true, &f, 1);
    SDL_ReleaseGPUFence(dev_, f);
    // 截图按逻辑分辨率保存（每个 缩放×缩放 的块取一个像素）。
    if (const u32* px = static_cast<const u32*>(SDL_MapGPUTransferBuffer(dev_, bajada, false))) {
        // `logica`：每个 缩放×缩放 的块取一个像素；否则整幅原样输出。
        std::vector<u32> img;
        const u32* datos = px;
        int iw = w, ih = h;
        if (logica) {
            iw = grid_w_;
            ih = grid_h_;
            img.resize(static_cast<size_t>(iw) * ih);
            for (int y = 0; y < ih; ++y)
                for (int x = 0; x < iw; ++x) img[static_cast<size_t>(y) * iw + x] = px[static_cast<size_t>(y * escala_escena()) * w + x * escala_escena()];
            datos = img.data();
        }
        SDL_Surface* s = SDL_CreateSurfaceFrom(iw, ih, SDL_PIXELFORMAT_ABGR8888, const_cast<u32*>(datos), iw * 4);
        if (s && SDL_SaveBMP(s, ruta.c_str())) LIN_LOG("Captura guardada en %s", ruta.c_str());
        SDL_DestroySurface(s);
        SDL_UnmapGPUTransferBuffer(dev_, bajada);
    }
    SDL_ReleaseGPUTransferBuffer(dev_, bajada);
    ruta.clear();
    return SDL_AcquireGPUCommandBuffer(dev_);  // 其余部分换一个新的命令缓冲
}

// 窗口像素 → 网格坐标。
void Gpu::a_grilla(float wx, float wy, int& gx, int& gy) const {
    int pw = 0, ph = 0, ww = 0, wh = 0;
    SDL_GetWindowSizeInPixels(ventana_, &pw, &ph);
    SDL_GetWindowSize(ventana_, &ww, &wh);
    const float densidad = ww > 0 ? static_cast<float>(pw) / ww : 1.0f;
    if (vista_fija_) {
        pixel_a_grilla(wx * densidad, wy * densidad, rect_, grid_w_, grid_h_, gx, gy);
        return;
    }
    float x = wx * densidad - (pw - grid_w_ * escala_) / 2.0f;
    float y = wy * densidad - (ph - grid_h_ * escala_) / 2.0f;
    gx = static_cast<int>(x / escala_);
    gy = static_cast<int>(y / escala_);
}

// 窗口像素 → 逻辑坐标。
void Gpu::a_logico(float wx, float wy, int& lx, int& ly) const {
    int gx = 0, gy = 0;
    a_grilla(wx, wy, gx, gy);
    lx = gx - origen_x_;
    ly = gy - origen_y_;
}

}  // lin 命名空间结束
