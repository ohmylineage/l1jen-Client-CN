#version 450
// 高清文字：图集里存字形距离场（0.5 = 轮廓，见 recursos/fuente_hd.h）。轮廓用屏幕空间的
// smoothstep 绘制，所以任何缩放下边框都是一个屏幕像素。
layout(set = 2, binding = 0) uniform sampler2DArray atlas;
layout(set = 2, binding = 1) uniform sampler2DArray atlas_lin;
layout(location = 0) in vec2 i_uv;
layout(location = 1) in vec4 i_color;
layout(location = 2) flat in uint i_pagina;
layout(location = 3) flat in uint i_mezcla;
// 两个目标（见 Gpu::pase_texto）：0 = 预乘的文字颜色，1 = R 通道的覆盖度。两者都用预乘的
// "over" 混合，因此一个衰减实例（给出黑色，alpha = 自己的 alpha）在两个目标里都留下 dst * (1 - alpha)。
layout(location = 0) out vec4 salida;
layout(location = 1) out vec4 cobertura;
void main() {
    // 开头两次采样（导数需要统一的控制流）；两者都读同一层。
    vec4 tn = texture(atlas, vec3(i_uv, float(i_pagina)));
    vec4 tl = texture(atlas_lin, vec3(i_uv, float(i_pagina)));
    float w = max(fwidth(tl.r) * 0.7, 0.02);
    if ((i_mezcla & 64u) != 0u) {
        float a = smoothstep(0.5 - w, 0.5 + w, tl.r) * i_color.a;
        if (a <= 0.0) discard;
        salida = vec4(i_color.rgb * a, a);
        cobertura = vec4(a, 0.0, 0.0, a);
    } else {
        // 第 2 位 = 高清素材包的图（双线性、已预乘）；其他类型都是 alpha = texel 的 alpha * 色调的 alpha。
        float a = ((i_mezcla & 4u) != 0u ? tl.a : tn.a) * i_color.a;
        if (a <= 0.0) discard;
        salida = vec4(0.0, 0.0, 0.0, a);
        cobertura = vec4(0.0, 0.0, 0.0, a);
    }
}
