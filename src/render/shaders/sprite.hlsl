// Instanced sprites: one draw call for the whole frame (see render/gpu.cpp).
// HLSL source compiled to DXIL for Windows/D3D12 (cmake/shaders.cmake). Linux/Vulkan uses the GLSL twins
// (sprite.vert/sprite.frag, SPIR-V embedded by herramientas/compilar_shaders.sh) and macOS/Metal the MSL in
// gpu.cpp: keep the three in sync.
//
// 按 SDL_GPU 约定（SDL_CreateGPUShader）：顶点阶段，storage buffer 在
// t[n]/space0（SPIR-V 的 set 0），uniform 在 b[n]/space1（set 1）；片段阶段，纹理与
// sampler 在 space2 的 t[n]/s[n]（set 2），uniform 在 space3 的 b[n]（set 3）。[[vk::binding]] 对 SPIR-V 效果相同；
// glslang 把纹理和 sampler 合并（--auto-sampled-textures）。

struct Instancia {
    float4 destino;  // x、y、宽、高（逻辑像素）
    float4 uv;       // u0, v0, u1, v1
    uint pagina;
    uint color;      // RGBA8 multiplicativo (0xAABBGGRR)
    uint mezcla;     // 1: aditiva
    uint relleno;
};

// 在 MSL（spirv-cross --msl-decoration-binding）里 binding 就是 [[buffer]] 下标，而 SDL_GPU 先放
// uniform：buffer(0) = Uniformes，buffer(1) = 这个 storage buffer。
#ifdef LIN_MSL
[[vk::binding(1, 0)]]
#else
[[vk::binding(0, 0)]]
#endif
StructuredBuffer<Instancia> instancias : register(t0, space0);
[[vk::binding(0, 1)]] cbuffer Uniformes : register(b0, space1) {
    float2 pantalla;
    float2 base;  // x：本次绘制的第一个实例；y：通道模式（0 普通混合，1 滤色混合，2 高清文字层）
};

[[vk::binding(0, 2)]] Texture2DArray<float4> atlas : register(t0, space2);
[[vk::binding(0, 2)]] SamplerState muestreo : register(s0, space2);
[[vk::binding(1, 2)]] Texture2DArray<float4> atlas_lin : register(t1, space2);  // same pages, bilinear (HD images)
[[vk::binding(1, 2)]] SamplerState muestreo_lin : register(s1, space2);

struct Salida {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
    float4 color : TEXCOORD1;
    nointerpolation uint pagina : TEXCOORD2;
    nointerpolation uint mezcla : TEXCOORD3;
};

static const float2 ESQUINAS[6] = {float2(0, 0), float2(1, 0), float2(0, 1), float2(1, 0), float2(1, 1), float2(0, 1)};

// 与 Metal 的 unpack_unorm4x8_to_float 一致：低字节是 x。
float4 desempacar(uint c) {
    return float4(c & 0xFF, (c >> 8) & 0xFF, (c >> 16) & 0xFF, c >> 24) / 255.0;
}

Salida vs_sprite(uint vid : SV_VertexID, uint iid : SV_InstanceID) {
    Instancia i = instancias[iid + uint(base.x)];
    float2 e = ESQUINAS[vid];
    float2 p = i.destino.xy + e * i.destino.zw;
    Salida o;
    o.pos = float4(p.x / pantalla.x * 2.0 - 1.0, 1.0 - p.y / pantalla.y * 2.0, 0.0, 1.0);
    // 遍的过滤：模式 0 = 普通混合，1 = 滤色混合（混合第 3 位），3 = 正片叠底混合（第 7 位），2 = 高清文字层（文字，外加所有
    // 非叠加实例，作为其下方文字的衰减）。被隐藏的实例移到裁剪体之外。
    const uint modo = uint(base.y + 0.5);
    const bool texto = (i.mezcla & 64u) != 0u;
    bool oculto;
    if (modo == 2u) oculto = !texto && (i.mezcla & 137u) != 0u;
    else if (modo == 1u) oculto = texto || (i.mezcla & 8u) == 0u;
    else if (modo == 3u) oculto = texto || (i.mezcla & 128u) == 0u;
    else oculto = texto || (i.mezcla & 136u) != 0u;
    if (oculto) o.pos = float4(2.0, 2.0, 2.0, 1.0);
    o.uv = lerp(i.uv.xy, i.uv.zw, e);
    o.color = desempacar(i.color);
    o.pagina = i.pagina;
    o.mezcla = i.mezcla;
    return o;
}

float4 fs_sprite(Salida i) : SV_Target0 {
    float4 t;
    if ((i.mezcla & 4u) != 0u) {
        // 第 2 位 = 高清素材包的图：texel 已预乘，双线性；再转回直通 alpha 走公共通道。
        t = atlas_lin.Sample(muestreo_lin, float3(i.uv, float(i.pagina)));
        t.rgb = t.a > 0.0 ? t.rgb / t.a : float3(0.0, 0.0, 0.0);
    } else {
        t = atlas.Sample(muestreo, float3(i.uv, float(i.pagina)));
    }
    // 混合第 1 位 = 剪影：色调颜色配上纹理的 alpha。第 0 位 = 叠加。
    float4 c = (i.mezcla & 2u) != 0u ? float4(i.color.rgb, t.a * i.color.a) : t * i.color;
    // 第 5 位 = 灰度：纹理亮度乘色调（界面里的单色图标）。
    if ((i.mezcla & 32u) != 0u) c.rgb = dot(t.rgb, float3(0.299, 0.587, 0.114)) * i.color.rgb;
    if (c.a <= 0.0) discard;
    // 预乘 alpha：alpha 为 0 时颜色直接加到背景上而不遮挡（叠加混合）。
    if ((i.mezcla & 128u) != 0u) return float4(lerp(float3(1.0, 1.0, 1.0), c.rgb, c.a), 0.0);
    return float4(c.rgb * c.a, (i.mezcla & 9u) != 0u ? 0.0 : c.a);
}
