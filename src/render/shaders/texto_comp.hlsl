// 高清文字合成：文字层（纹理 0 = 预乘颜色，纹理 1 = R 通道覆盖度；都与
// 目标同尺寸）用预乘的 "over" 混合画到它上面：out = 颜色 + dst * (1 - 覆盖度)。

[[vk::binding(0, 2)]] Texture2D<float4> capa : register(t0, space2);
[[vk::binding(0, 2)]] SamplerState muestreo_capa : register(s0, space2);
[[vk::binding(1, 2)]] Texture2D<float4> cob : register(t1, space2);
[[vk::binding(1, 2)]] SamplerState muestreo_cob : register(s1, space2);

struct Salida {
    float4 pos : SV_Position;
    float2 uv : TEXCOORD0;
};

float4 fs_texto_comp(Salida i) : SV_Target0 {
    return float4(capa.Sample(muestreo_capa, i.uv).rgb, cob.Sample(muestreo_cob, i.uv).r);
}
