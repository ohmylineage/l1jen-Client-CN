#version 450
// 给 SDL_GPU（Vulkan）用的 SPIR-V。vs_sprite 的移植（gpu.cpp 里的 SHADER_MSL）。
// SDL_GPU 约定：顶点 set 0 = 纹理/storage，set 1 = uniform。
struct Instancia { vec4 destino; vec4 uv; uint pagina; uint color; uint mezcla; uint relleno; };
layout(std430, set = 0, binding = 0) readonly buffer Instancias { Instancia inst[]; };
layout(std140, set = 1, binding = 0) uniform Uniformes { vec2 pantalla; vec2 relleno; } u;
layout(location = 0) out vec2 o_uv;
layout(location = 1) out vec4 o_color;
layout(location = 2) flat out uint o_pagina;
layout(location = 3) flat out uint o_mezcla;
const vec2 esquinas[6] = vec2[6](vec2(0,0), vec2(1,0), vec2(0,1), vec2(1,0), vec2(1,1), vec2(0,1));
void main() {
    Instancia i = inst[uint(gl_InstanceIndex) + uint(u.relleno.x)];
    vec2 e = esquinas[gl_VertexIndex];
    vec2 p = i.destino.xy + e * i.destino.zw;
    gl_Position = vec4(p.x / u.pantalla.x * 2.0 - 1.0, 1.0 - p.y / u.pantalla.y * 2.0, 0.0, 1.0);
    // relleno.y：0 = 普通混合遍，1 = 滤色混合遍（混合第 3 位），3 = 正片叠底遍（第 7 位），2 = 高清文字层
    // （文字，外加所有非叠加实例，作为其下方文字的衰减）。
    const uint modo = uint(u.relleno.y + 0.5);
    const bool texto = (i.mezcla & 64u) != 0u;
    bool oculto;
    if (modo == 2u) oculto = !texto && (i.mezcla & 137u) != 0u;
    else if (modo == 1u) oculto = texto || (i.mezcla & 8u) == 0u;
    else if (modo == 3u) oculto = texto || (i.mezcla & 128u) == 0u;
    else oculto = texto || (i.mezcla & 136u) != 0u;
    if (oculto) gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    o_uv = mix(i.uv.xy, i.uv.zw, e);
    o_color = unpackUnorm4x8(i.color);
    o_pagina = i.pagina;
    o_mezcla = i.mezcla;
}
