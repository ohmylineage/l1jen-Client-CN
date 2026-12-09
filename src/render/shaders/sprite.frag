#version 450
// fs_sprite 的移植。片段：set 2 = 纹理，set 3 = uniform。
layout(set = 2, binding = 0) uniform sampler2DArray atlas;
layout(set = 2, binding = 1) uniform sampler2DArray atlas_lin;
layout(location = 0) in vec2 i_uv;
layout(location = 1) in vec4 i_color;
layout(location = 2) flat in uint i_pagina;
layout(location = 3) flat in uint i_mezcla;
layout(location = 0) out vec4 salida;
void main() {
    vec4 t;
    if ((i_mezcla & 4u) != 0u) {
        // 第 2 位 = 高清素材包的图：texel 已预乘，双线性；再转回直通 alpha 走公共通道。
        t = texture(atlas_lin, vec3(i_uv, float(i_pagina)));
        t.rgb = t.a > 0.0 ? t.rgb / t.a : vec3(0.0);
    } else {
        t = texture(atlas, vec3(i_uv, float(i_pagina)));
    }
    // 混合第 1 位 = 剪影：色调颜色配上纹理的 alpha。第 0 位 = 叠加。
    vec4 c = (i_mezcla & 2u) != 0u ? vec4(i_color.rgb, t.a * i_color.a) : t * i_color;
    // 第 5 位 = 灰度：纹理亮度乘色调（界面里的单色图标）。
    if ((i_mezcla & 32u) != 0u) c.rgb = vec3(dot(t.rgb, vec3(0.299, 0.587, 0.114))) * i_color.rgb;
    if (c.a <= 0.0) discard;
    // 预乘 alpha：alpha 为 0 时颜色直接加到背景上而不遮挡（叠加混合）。
    if ((i_mezcla & 128u) != 0u) { salida = vec4(mix(vec3(1.0), c.rgb, c.a), 0.0); return; }
    salida = vec4(c.rgb * c.a, (i_mezcla & 9u) != 0u ? 0.0 : c.a);
}
