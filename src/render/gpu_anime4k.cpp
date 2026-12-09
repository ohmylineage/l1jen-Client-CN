// Anime4K CNN x2（S）缩放滤镜（设置 `escalado=anime4k`）。着色器：`src/render/shaders/anime4k_*.frag`，从 https://github.com/bloc97/
// Anime4K 生成（MIT 许可，Copyright (c) 2019-2021 bloc97）。各遍都在逻辑网格尺寸，除非另说（带滤镜时 `destino_` 已经是到逻辑网格的场景）： 1..4  conv 3x3（4→
//  4 → 4 → 4 → 4 通道，在分离上做 ReLU）  `destino_` → A → B → A → B（RGBA16F） 5     depth-to-space + bilinear（原图）  → 2 倍的图（`
// salida_`，如果 `escala` == 2，否则 X2） 6     从 X2 线性重采样到输出（`salida_`，网格 × escala），`escala` == 2 时跳过
#include "render/gpu.h"

namespace lin {

// 建 Anime4K 放大用的纹理与管线，失败返回 false。
bool Gpu::crear_anime4k() {
    if (a4k_a_ && a4k_b_ && a4k_w_ == grid_w_ && a4k_h_ == grid_h_ && (escala_ == 2 || a4k_x2_)) return true;
    SDL_ReleaseGPUTexture(dev_, a4k_a_);  // SDL 会在 GPU 用完后释放它们
    SDL_ReleaseGPUTexture(dev_, a4k_b_);
    SDL_ReleaseGPUTexture(dev_, a4k_x2_);
    a4k_a_ = a4k_b_ = a4k_x2_ = nullptr;
    SDL_GPUTextureCreateInfo td{};
    td.type = SDL_GPU_TEXTURETYPE_2D;
    td.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    td.layer_count_or_depth = 1;
    td.num_levels = 1;
    td.format = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
    td.width = static_cast<Uint32>(grid_w_);
    td.height = static_cast<Uint32>(grid_h_);
    a4k_a_ = SDL_CreateGPUTexture(dev_, &td);
    a4k_b_ = SDL_CreateGPUTexture(dev_, &td);
    if (escala_ != 2) {
        td.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        td.width = static_cast<Uint32>(grid_w_ * 2);
        td.height = static_cast<Uint32>(grid_h_ * 2);
        a4k_x2_ = SDL_CreateGPUTexture(dev_, &td);
    }
    if (!a4k_lineal_) {
        SDL_GPUSamplerCreateInfo si{};
        si.min_filter = si.mag_filter = SDL_GPU_FILTER_LINEAR;
        si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
        si.address_mode_u = si.address_mode_v = si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
        a4k_lineal_ = SDL_CreateGPUSampler(dev_, &si);
    }
    if (!a4k_a_ || !a4k_b_ || (escala_ != 2 && !a4k_x2_) || !a4k_lineal_) {
        LIN_LOG("Anime4K: texturas de %dx%d: %s", grid_w_, grid_h_, SDL_GetError());
        a4k_w_ = a4k_h_ = 0;
        return false;
    }
    a4k_w_ = grid_w_;
    a4k_h_ = grid_h_;
    return true;
}

// 跑一遍 Anime4K 放大，返回输出纹理（做不了则返回空）。
SDL_GPUTexture* Gpu::pase_anime4k(SDL_GPUCommandBuffer* cmd) {
    for (SDL_GPUGraphicsPipeline* p : a4k_pipe_)
        if (!p) return nullptr;
    if (!salida_ || !crear_anime4k()) return nullptr;
    const bool directo = escala_ == 2;  // 2 倍图已经是最终尺寸
    SDL_GPUTexture* objetivos[A4K_PASES] = {a4k_a_, a4k_b_, a4k_a_, a4k_b_, directo ? salida_ : a4k_x2_, salida_};
    SDL_GPUTexture* fuentes[A4K_PASES] = {destino_, a4k_a_, a4k_b_, a4k_a_, a4k_b_, a4k_x2_};
    const int n = directo ? A4K_PASES - 1 : A4K_PASES;
    for (int k = 0; k < n; ++k) {
        SDL_GPUColorTargetInfo ot{};
        ot.texture = objetivos[k];
        ot.load_op = SDL_GPU_LOADOP_DONT_CARE;
        ot.store_op = SDL_GPU_STOREOP_STORE;
        SDL_GPURenderPass* fp = SDL_BeginGPURenderPass(cmd, &ot, 1, nullptr);
        if (!fp) return nullptr;
        SDL_BindGPUGraphicsPipeline(fp, a4k_pipe_[k]);
        // u.z = 被采样图的每逻辑像素的像素数：1（场景已经带滤镜到逻辑网格）。
        const float u[4] = {static_cast<float>(grid_w_), static_cast<float>(grid_h_),
                            static_cast<float>(k == 0 || k == 4 ? escala_escena() : 1), 0.0f};
        SDL_GPUTextureSamplerBinding sb[2] = {{fuentes[k], k == 5 ? a4k_lineal_ : muestreo_}, {destino_, muestreo_}};
        SDL_BindGPUFragmentSamplers(fp, 0, sb, k == 4 ? 2 : 1);
        if (k != 5) SDL_PushGPUFragmentUniformData(cmd, 0, u, sizeof u);
        SDL_DrawGPUPrimitives(fp, 6, 1, 0, 0);
        SDL_EndGPURenderPass(fp);
    }
    return salida_;
}

}  // lin 命名空间结束
