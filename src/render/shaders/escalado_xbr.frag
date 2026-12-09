#version 450
// 最终画面的 "xbr" 缩放器：xBR 风格的边缘导向像素画缩放器（自写实现）。
// 使用 xBR 的边缘判定（每个源像素四个角上，沿两条对角线做加权颜色距离，
// 如 Hyllian 的 xBR 家族所公开）加一条切角规则（lv1 型，带平滑）；
// **不是** xBR-lv2 的移植。为本项目所写，与客户端其余部分一样是 GPL-3.0。
// 来源：逻辑图按最近邻在 texel 中心采样。u.xy = 源尺寸，u.zw = 输出尺寸。
layout(set = 2, binding = 0) uniform sampler2D escena;
layout(std140, set = 3, binding = 0) uniform Params { vec4 u; };
layout(location = 0) in vec2 i_uv;
layout(location = 0) out vec4 salida;
vec3 P(vec2 p) { return texture(escena, (clamp(p, vec2(0.0), u.xy - 1.0) + 0.5) / u.xy).rgb; }
float d(vec3 a, vec3 b) { return dot(abs(a - b), vec3(0.299, 0.587, 0.114)); }
void main() {
    vec2 sp = i_uv * u.xy;
    vec2 c = floor(sp);
    vec2 f = sp - c - 0.5;                 // -0.5..0.5 落在源像素内
    vec2 s = vec2(f.x < 0.0 ? -1.0 : 1.0, f.y < 0.0 ? -1.0 : 1.0);  // 最近的角
    vec3 E = P(c);
    vec3 H = P(c + vec2(s.x, 0.0));        // 角所在方向的水平邻居
    vec3 V = P(c + vec2(0.0, s.y));        // 角所在方向的垂直邻居
    vec3 I = P(c + s);                     // 对角线
    vec3 Hb = P(c + vec2(-s.x, 0.0));      // E 的反方向邻居
    vec3 Vb = P(c + vec2(0.0, -s.y));
    vec3 C = P(c + vec2(s.x, -s.y));       // 角周围的反斜对角一对
    vec3 G = P(c + vec2(-s.x, s.y));
    vec3 H2 = P(c + vec2(2.0 * s.x, s.y)); // 紧挨 I 的外侧采样
    vec3 V2 = P(c + vec2(s.x, 2.0 * s.y));
    // 角的边缘判定：'e' = 用对角线 E-I 作为分隔 H 与 V 的直线的代价
    float e = d(E, C) + d(E, G) + d(I, H2) + d(I, V2) + 4.0 * d(V, H);
    float i = d(V, Hb) + d(V, V2) + d(H, H2) + d(H, Vb) + 4.0 * d(E, I);
    vec3 col = E;
    if (e < i && d(E, I) > 0.02) {
        vec3 n = d(E, H) <= d(E, V) ? H : V;           // 离 E 最近的邻居决定边界
        float t = abs(f.x) + abs(f.y);                // 0 = 中心 .. 1 = 角
        float w = 0.5 * length(u.xy / u.zw) * 1.5;    // 约 1 个输出像素（以 t 为单位）
        float a = smoothstep(0.5 - w, 0.5 + w, t);
        col = mix(E, n, a);
    }
    salida = vec4(col, 1.0);
}
