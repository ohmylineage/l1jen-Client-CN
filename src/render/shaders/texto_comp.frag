#version 450
// 高清文字合成：文字层（binding 0 = 预乘颜色，binding 1 = R 通道覆盖度；都与
// 目标同尺寸）用预乘的 "over" 混合画到它上面：out = color + dst * (1 - cobertura)。
// 顶点阶段：mundo.vert（全屏 quad）。MSL 对应版本：gpu.cpp 里的 fs_texto_comp。
layout(set = 2, binding = 0) uniform sampler2D capa;
layout(set = 2, binding = 1) uniform sampler2D cob;
layout(location = 0) in vec2 i_uv;
layout(location = 0) out vec4 salida;
void main() { salida = vec4(texture(capa, i_uv).rgb, texture(cob, i_uv).r); }
