// 高清文字：图集里存字形距离场（0.5 = 轮廓，见 recursos/fuente_hd.h）。轮廓用屏幕空间的
// smoothstep 绘制，所以任何缩放下边框都是一个屏幕像素。texto.frag 的 HLSL 对应版本（Windows/D3D12）。
// 顶点阶段：vs_sprite（sprite.hlsl）。资源约定：见 sprite.hlsl。

[[vk::binding(0, 2)]] Texture2DArray<float4> atlas : register(t0, space2);
[[vk::binding(0, 2)]] SamplerState muestreo : register(s0, space2);
[[vk::binding(1, 2)]] Texture2DArray<float4> atlas_lin : register(t1, space2);
[[vk::binding(1, 2)]] SamplerState muestreo_lin : register(s1, space2);

struct Salida {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
    float4 color : TEXCOORD1;
    nointerpolation uint pagina : TEXCOORD2;
    nointerpolation uint mezcla : TEXCOORD3;
};

// 两个目标（见 Gpu::pase_texto）：0 = 预乘的文字颜色，1 = R 通道的覆盖度。两者都用预乘的
// "over" 混合，因此一个衰减实例（给出黑色，alpha = 自己的 alpha）在两个目标里都留下 dst * (1 - alpha)。
struct SalidaTexto {
    float4 salida : SV_Target0;
    float4 cobertura : SV_Target1;
};

SalidaTexto fs_texto(Salida i) {
    // 开头两次采样（导数需要统一的控制流）；两者都读同一层。
    float4 tn = atlas.Sample(muestreo, float3(i.uv, float(i.pagina)));
    float4 tl = atlas_lin.Sample(muestreo_lin, float3(i.uv, float(i.pagina)));
    float w = max((abs(ddx(tl.r)) + abs(ddy(tl.r))) * 0.7, 0.02);  // fwidth(tl.r) * 0.7
    SalidaTexto o;
    if ((i.mezcla & 64u) != 0u) {
        float a = smoothstep(0.5 - w, 0.5 + w, tl.r) * i.color.a;
        if (a <= 0.0) discard;
        o.salida = float4(i.color.rgb * a, a);
        o.cobertura = float4(a, 0.0, 0.0, a);
    } else {
        // 第 2 位 = 高清素材包的图（双线性、已预乘）；其他类型都是 alpha = texel 的 alpha * 色调的 alpha。
        float a = ((i.mezcla & 4u) != 0u ? tl.a : tn.a) * i.color.a;
        if (a <= 0.0) discard;
        o.salida = float4(0.0, 0.0, 0.0, a);
        o.cobertura = float4(0.0, 0.0, 0.0, a);
    }
    return o;
}
