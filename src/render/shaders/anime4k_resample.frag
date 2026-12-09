#version 450
// 把 Anime4K 的 2 倍图最终重采样到窗口大小的目标（线性采样）。
// 整数倍率已经是 2 时跳过。MSL 对应版本：shaders_msl_anime4k.h 里的 fs_anime4k_resample。
layout(set = 2, binding = 0) uniform sampler2D x2;
layout(location = 0) in vec2 i_uv;
layout(location = 0) out vec4 salida;
void main() { salida = vec4(texture(x2, i_uv).rgb, 1.0); }
