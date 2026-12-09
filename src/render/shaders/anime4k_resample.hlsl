// 把 Anime4K 的 2 倍图最终重采样到窗口大小的目标（线性采样）。
// 整数倍率已经是 2 时跳过。anime4k_resample.frag 的 HLSL 对应版本（Windows/D3D12）。
// 顶点阶段：vs_mundo（mundo.hlsl）。资源约定：见 sprite.hlsl。

[[vk::binding(0, 2)]] Texture2D<float4> x2 : register(t0, space2);
[[vk::binding(0, 2)]] SamplerState muestreo : register(s0, space2);

struct Salida {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
};

float4 fs_anime4k_resample(Salida i) : SV_Target0 {
    return float4(x2.Sample(muestreo, i.uv).rgb, 1.0);
}
