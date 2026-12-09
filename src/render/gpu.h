// 基于 SDL_GPU 的 2D 渲染器。 - **图集：** 所有图都在一个图集里：2048×2048 RGBA8 页面的纹理数组。满了就替换最久没用的页（见 `atlas.h`）。 - **每帧：** 拼一个命令列表（48字
// 节实例 + u64 排序键），用（稳定）基数排序，一个实例化调用画完：所有页在同一个纹理数组里，不用按纹理切批。 - **坐标：** 逻辑坐标。游戏外逻辑尺寸同原版（640×480）；游戏内可放大：窗口 / 缩放，于是更大的窗
// 口或更小的缩放看到更多地图（最小 640×480）。画到"逻辑尺寸 × 缩放"的纹理：用 "nearest" 采样，美术像素仍清晰，分数位置（相机）按 1/缩放 逻辑像素步进，Retina 上也平滑。
#pragma once
#include "render/vista.h"
#include <SDL3/SDL.h>
#include <string>
#include <string_view>
#include <vector>
#include "recursos/imagen.h"
#include "render/atlas.h"

namespace lin {

struct Instancia {
    float x, y, w, h;
    float u0, v0, u1, v1;
    u32 pagina;
    u32 color;  // RGBA8 乘法色（0xAABBGGRR）
    u32 mezcla;  // 混合方式
    u32 relleno;
};
static_assert(sizeof(Instancia) == 48, "debe coincidir con el struct del shader");

// **普通**（按 alpha 遮盖）或**加色**（把光加到背景：法术效果）。**剪影**：忽略纹理颜色，用染色色配纹理 alpha（位 1）；加色变体把这个平色加到背景。**screen**：dst' = src + dst
//  * (1 − src) 逐通道（原版的 buff 图标）；在同一趟的普通之后第二次调用画。**灰度**（位 5）：纹理亮度乘染色，给原版下方条的单色图标。**TEXTO_HD**（位 6）：高清文字字形（图集区域是一个场，`
// recursos/fuente_hd.h`）。滤镜前的趟跳过它，`Gpu::pase_texto` 在缩放滤镜之后按输出分辨率画。
enum class Mezcla : u32 { NORMAL = 0, ADITIVA = 1, SILUETA = 2, SILUETA_ADITIVA = 3, PANTALLA = 8, GRIS = 32, MULTIPLICAR = 128, TEXTO_HD = 64 };

// 绘制层（排序键的高字节）。`CAPA_VENTANAS` 不直接用：是 `Gpu::nivel_ventana` 把画在 `CAPA_UI` 与 `CAPA_UI_TEXTO` 的东西挪过去的地方（画窗口时）。`CAPA_AR
// RASTRE`：鼠标拖的东西，在最上面。
enum Capa : u8 {
    CAPA_FONDO = 0, CAPA_SUELO = 1, CAPA_MUNDO = 2, CAPA_EFECTOS = 3, CAPA_UI = 4, CAPA_UI_TEXTO = 5,
    CAPA_VENTANAS = 6, CAPA_ARRASTRE = 7,
};

// 生成绘制排序键：层 + 该层内的深度。
inline u64 clave_orden(Capa capa, u32 profundidad) { return (static_cast<u64>(capa) << 56) | (static_cast<u64>(profundidad) << 24); }

constexpr u32 BLANCO = 0xFFFFFFFFu;
constexpr u32 rgba(u8 r, u8 g, u8 b, u8 a = 255) { return r | (g << 8) | (b << 16) | (static_cast<u32>(a) << 24); }

constexpr int TAM_PAGINA = 2048;
constexpr int PAGINAS_ATLAS = 8;  // 8 × 16 MB；LIN_ATLAS_PAGINAS 与 LIN_ATLAS_TAM 可以缩小图集来测替换
// 6 MB 缓冲。大视图（5K 缩放 ×1）光地面就要约 55 000，再加雨。
constexpr u32 MAX_INSTANCIAS = 1u << 17;
// 各层上限，因为列表满了后来的会被丢，而地面先发：背景与地面最多 MAX − 2 × RESERVA，物体、角色与效果最多 MAX − RESERVA，界面不限。于是超大视图丢的是边缘的地面，不是角色或界面。
constexpr u32 RESERVA_CAPAS = 1u << 14;
constexpr u32 TAM_SUBIDA_ATLAS = 32u << 20;  // 每帧新像素的上限

// 最终呈现的滤镜（`settings.ini` 的 "escalado"）：整数 = 最近邻 blit，其余是一次全屏趟。
enum class Escalado : int { ENTERO = 0, XBR = 1, FSR = 2, CRT = 3, ANIME4K = 4 };
inline constexpr int N_ESCALADOS = 5;
// 滤镜的配置名（写 settings.ini 用）。
inline const char* nombre_escalado(Escalado e) {
    constexpr const char* n[N_ESCALADOS] = {"entero", "xbr", "fsr", "crt", "anime4k"};
    return n[static_cast<int>(e)];
}
// 从名字解析滤镜，认不出给默认值。
inline Escalado escalado_desde(std::string_view s) {
    for (int i = 0; i < N_ESCALADOS; ++i)
        if (s == nombre_escalado(static_cast<Escalado>(i))) return static_cast<Escalado>(i);
    return Escalado::ENTERO;
}

class Gpu {
public:
    // 最小的逻辑宽/高（原版的）。
    bool iniciar(SDL_Window* ventana, int ancho_logico, int alto_logico);
    // 每帧开头：按窗口定缩放与逻辑尺寸。`zoom` 是想要的缩放（每逻辑像素多少物理像素；0 = 系统缩放，见 `escala_sistema`，界面不随窗口变大）。没有 `ampliable` 时逻辑尺寸是最小值，图像居
    // 中。`franja`：顶部预留的逻辑像素（窗口标题条）；内容在其下。`solo_mundo`：缩放只改世界（`CAPA_UI` 之下的层）；界面保持系统缩放。世界仍按自己的逻辑坐标画（见 `zoom_mundo`）。
    void ajustar_vista(bool ampliable, int zoom, int franja = 0, bool solo_mundo = false);
    // 最小尺寸在当前窗口里能容纳的最大缩放。
    int escala_maxima(int franja = 0) const;
    // 固定视图（默认）：逻辑网格是常数（640 × (480 + 条带)），在窗口内等比缩放；宽视野模式下网格随窗口变大。
    void fijar_vista_fija(bool fija) { vista_fija_ = fija; }
    // 是否固定视图（640×480 等比缩放）。
    bool vista_fija() const { return vista_fija_; }
    void cerrar();

    // 在图集里留位置并把上传排进队列；这帧放不下返回 false。`escala_hd` > 1：图里每个逻辑像素有 escala_hd 个 texel（高清素材），区域仍按逻辑尺寸记录。
    bool subir(const ImagenRGBA& img, RegionAtlas& salida, u32 escala_hd = 1);
    // 图比图集的一页还大时返回 false：它永远放不进去。
    bool cabe_en_atlas(const ImagenRGBA& img) const { return empaquetado_.cabe(img.ancho, img.alto); }
    // 上一次 subir 清空的那一页，或 -1：那一页上的区域都失效了。
    int tomar_pagina_reemplazada() { return empaquetado_.tomar_reemplazada(); }

    void dibujar(const RegionAtlas& r, int x, int y, u64 clave, u32 color = BLANCO);
    // 同 dibujar，但用带小数的逻辑坐标（世界摄像机平滑）。
    void dibujar_en(const RegionAtlas& r, float x, float y, u64 clave, u32 color = BLANCO, Mezcla mezcla = Mezcla::NORMAL);
    void dibujar_escalado(const RegionAtlas& r, float x, float y, float w, float h, u64 clave, u32 color = BLANCO,
                          Mezcla mezcla = Mezcla::NORMAL);
    void rectangulo(int x, int y, int w, int h, u64 clave, u32 color, Mezcla mezcla = Mezcla::NORMAL);
    // 本帧 CAPA_EFECTOS 以下的（世界，不含界面）都乘上 `tinte`、亮度图 `brillo`（bw × bh 个格，每格 celda × celda 个逻辑像素，255 = 不变），以及（可选）逐行颜色 `
    // filas`（n_filas 个 RGBA，从上到下覆盖视图高度；空 = 白）。只想染色时用 1 × 1 的亮度图和一个比视图大的格。作用于当前帧。顺便把亮度纹理准备好，免得在帧里再分配。
    void reservar_brillo(int bw, int bh) { asegurar_luz(bw, bh); }
    void multiplicar_mundo(const u8* brillo, int bw, int bh, int celda, u32 tinte, const u32* filas = nullptr,
                           int n_filas = 0);
    // 本帧世界重写一遍：`fase_ola` ≥ 0 按时它按列位移（水下波浪；相位 0..99），`modo_vision` 变换它（1 精灵，2 黑暗精灵；0 不变）。`fase_borracho` ≥ 0 按行摇晃（醉
    // 酒，S_Liquor 1；相位 0..99）。
    void reemplazar_mundo(int fase_ola, int modo_vision, int fase_borracho = -1);
    // 绘制窗口期间设置（层级 1..30，自下而上；0 = 无）：CAPA_UI 与 CAPA_UI_TEXTO 的东西画到 CAPA_VENTANAS，一起放在该层级，于是窗口连同文字整块盖住下面。
    void nivel_ventana(u32 nivel) { nivel_ventana_ = nivel; }
    // 当前窗口层级（0 = 没有）。
    u32 nivel_ventana() const { return nivel_ventana_; }

    // 排序帧列表（presentar 会顺带做；单独拆出来是为了把这段耗时与等垂直同步分开）。
    void preparar_frame();
    // 需要则排序、上传并呈现这一帧；有截图请求时保存逻辑分辨率的图像。
    void presentar();
    // 请求本帧末尾把图像存成 BMP。
    void pedir_captura(const std::string& ruta_bmp) { ruta_captura_ = ruta_bmp; }
    // 把最终图像（缩放滤镜之后、窗口网格分辨率）存成 BMP。
    void pedir_captura_final(const std::string& ruta_bmp) { ruta_final_ = ruta_bmp; }
    // 切换最终缩放滤镜（下次建资源时生效）。
    void fijar_escalado(Escalado e) { escalado_ = e; }
    // 高清文字（settings.ini 的 "texto_hd"）：字形在缩放滤镜之后按输出分辨率绘制。SPIR-V 与 MSL 都支持（两边的 fs_texto）；有待处理的逻辑截图时暂时关掉，好让 `captura`也
    // 能拍到文字。
    void fijar_texto_hd(bool si) { texto_hd_ = si; }
    // 是否启用高清文字。
    bool texto_hd() const { return texto_hd_ && pipe_texto_ && pipe_comp_[0] && ruta_captura_.empty(); }

    // 窗口像素 → 逻辑坐标。
    void a_logico(float wx, float wy, int& lx, int& ly) const;
    // 窗口像素 → 网格（不扣内容起点）。
    void a_grilla(float wx, float wy, int& gx, int& gy) const;
    // 网格覆盖整个窗口。内容（ancho() × alto()）从起点开始偏移；内容之外（条带）用内容坐标的负值绘制。
    int grid_ancho() const { return grid_w_; }
    // 网格高度（逻辑像素）。
    int grid_alto() const { return grid_h_; }
    // 内容在网格里的起点 x。
    int origen_x() const { return origen_x_; }
    // 内容在网格里的起点 y。
    int origen_y() const { return origen_y_; }

    // 内容宽度（逻辑像素）。
    int ancho() const { return ancho_; }
    // 每个逻辑像素占几个真实像素（取上一帧的值）。用来把摄像机对齐到 1/缩放。
    int escala() const { return escala_; }
    // 每个逻辑像素在场景（destino_）里占几个像素：有缩放滤镜时为 1（缩放交给滤镜做）。
    int escala_escena() const { return escalado_ != Escalado::ENTERO ? 1 : escala_; }
    // 世界每个逻辑像素对应的真实像素，以及世界相对界面的比例（escala_mundo / escala，≤ 1）：世界点 (x, y) 显示在界面的 (x, y) × zoom_mundo，所以可见世界宽 = ancho(
    // ) / zoom_mundo()。
    int escala_mundo() const { return escala_mundo_; }
    // 世界相对界面的缩放（≤ 1）。
    float zoom_mundo() const { return static_cast<float>(escala_mundo_) / static_cast<float>(escala_); }
    // 开关打开时，画在世界层里的东西已经是界面坐标（角色头顶的文字）：不再对它们应用世界缩放。
    void sin_zoom_mundo(bool v) { sin_zoom_mundo_ = v; }
    // 世界层是否跳过缩放。
    bool sin_zoom_mundo() const { return sin_zoom_mundo_; }
    // 内容高度（逻辑像素）。
    int alto() const { return alto_; }
    // 上一帧的绘制调用数。
    u32 llamadas_ultimo_frame() const { return llamadas_; }
    // 上一帧的实例数。
    u32 instancias_ultimo_frame() const { return instancias_previas_; }
    // 每帧的 GPU 耗时（命令提交 → 完成），给 `perf on` 用。打开后每帧要等 GPU：能测，但 CPU 与 GPU 不再并行。
    void medir_gpu(bool si) { medir_gpu_ = si; }
    // 取走上次测得的 GPU 毫秒数并清零。
    double tomar_ms_gpu() { const double v = cuadros_gpu_ ? ms_gpu_ / cuadros_gpu_ : 0; ms_gpu_ = 0; cuadros_gpu_ = 0; return v; }
    // 图集用了几页。
    u32 paginas_usadas() const { return empaquetado_.paginas_usadas(); }
    // 图集累计替换次数。
    u32 reemplazos_atlas() const { return empaquetado_.reemplazos(); }

private:
    struct SubidaPendiente {
        RegionAtlas r;
        u32 offset;  // 在上传缓冲里的偏移
    };
    bool crear_pipeline();
    bool crear_destino();
    void blit_vista(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* src, SDL_GPUTexture* dst);
    // Anime4K CNN ×2（S）：6 遍，中间纹理第一次用和网格变化时才建。
    bool crear_anime4k();
    SDL_GPUTexture* pase_anime4k(SDL_GPUCommandBuffer* cmd);  // destino_ → salida_；做不了返回空
    // 清空本帧的绘制列表与特效（不管这帧呈不呈现）。
    void terminar_frame(u32 instancias_dibujadas);
    bool asegurar_luz(int bw, int bh);
    void ordenar();
    // 把 `tex`（尺寸同 destino_）读回并存成 BMP；`logica` 时每个逻辑像素存一个。
    SDL_GPUCommandBuffer* guardar_captura(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* tex, int w, int h, std::string& ruta, bool logica);

    SDL_Window* ventana_ = nullptr;
    SDL_GPUDevice* dev_ = nullptr;
    bool medir_gpu_ = false;
    double ms_gpu_ = 0;
    u32 cuadros_gpu_ = 0;
    bool mailbox_ = false;  // MAILBOX 呈现模式：循环由 pace_frame() 控速
    Uint64 next_frame_ns_ = 0;
    void pace_frame();
    bool usar_dxil_ = false;  // Windows（D3D12）：从 shaders/*.hlsl 编译出的 DXIL（cmake/shaders.cmake）
    bool usar_spirv_ = false;  // Vulkan（Linux）：render/shaders 里的 SPIR-V
    SDL_GPUGraphicsPipeline* pipeline_ = nullptr;
    SDL_GPUGraphicsPipeline* pipeline_pantalla_ = nullptr;  // 同样的着色器，屏幕混合因子
    SDL_GPUGraphicsPipeline* pipeline_mult_ = nullptr;  // 乘法混合（dst * src），见 sprite 着色器
    u32 n_mult_ = 0;  // 本帧排队的乘法实例数
    u32 n_pantalla_ = 0;  // 本帧排队的加色实例数
    SDL_GPUGraphicsPipeline* pipeline_brillo_ = nullptr;
    // 高清文字遍：排序后从第一条文字实例开始画到 `capa_texto_`（颜色 + 覆盖度），用 pipe_texto_（文字相加，其余非加色实例按 alpha 衰减），再用 pipe_comp_ 把这一层叠到目标：R8
    // G8B8A8 用 [0]，交换链格式用 [1]。
    SDL_GPUGraphicsPipeline* pipe_texto_ = nullptr;
    SDL_GPUGraphicsPipeline* pipe_comp_[2] = {};
    SDL_GPUTexture* capa_texto_ = nullptr;  // RGBA8：预乘 alpha 的文字颜色
    SDL_GPUTexture* capa_cob_ = nullptr;  // R8：文字覆盖度
    int capa_w_ = 0, capa_h_ = 0;
    bool texto_hd_ = false;
    u32 primer_texto_ = 0;  // 排序后第一条 TEXTO_HD 实例的下标（没有则等于 n）
    void crear_pipelines_texto(SDL_GPUGraphicsPipelineCreateInfo pi, SDL_GPUShader* fs_texto);
    // 把高清文字画到 `destino`（`w` × `h`）；`rect`：逻辑网格落在哪里（空 = 全幅）。
    void pase_texto(SDL_GPUCommandBuffer* cmd, SDL_GPUTexture* destino, int w, int h, int formato, const RectVista* rect);
    SDL_GPUGraphicsPipeline* pipeline_esc_[N_ESCALADOS] = {};  // [0] 未用（最近邻 blit）
    Escalado escalado_ = Escalado::ENTERO;
    // Anime4K：conv1..conv4、depth-to-space、resample。a4k_a_/a4k_b_ 按逻辑网格尺寸交替（RGBA16F）；a4k_x2_ 是 2 倍图像（整数缩放不是 2 时才用）。
    static constexpr int A4K_PASES = 6;
    SDL_GPUGraphicsPipeline* a4k_pipe_[A4K_PASES] = {};
    SDL_GPUTexture* a4k_a_ = nullptr;
    SDL_GPUTexture* a4k_b_ = nullptr;
    SDL_GPUTexture* a4k_x2_ = nullptr;
    SDL_GPUSampler* a4k_lineal_ = nullptr;
    int a4k_w_ = 0, a4k_h_ = 0;
    std::string ruta_final_;
    SDL_GPUGraphicsPipeline* pipeline_mundo_ = nullptr;  // 重写世界（波浪、视野）
    SDL_GPUTexture* copia_ = nullptr;  // destino_ 的副本，重写时读它
    // 有缩放滤镜时，场景（destino_、copia_）在逻辑网格，滤镜写到这里（网格 × 缩放）。
    SDL_GPUTexture* salida_ = nullptr;
    int salida_tw_ = 0, salida_th_ = 0;  // salida_ 建立时的尺寸
    SDL_GPUTexture* filas_tex_ = nullptr;  // 逐行颜色（1 × LUZ_TAM RGBA）
    SDL_GPUTransferBuffer* subida_filas_ = nullptr;
    std::vector<u32> brillo_filas_;
    bool reemplazo_activo_ = false;
    int reemplazo_fase_ = -1, reemplazo_modo_ = 0, reemplazo_fase_b_ = -1;
    SDL_GPUTexture* luz_ = nullptr;  // 世界亮度（R8）；随视图变大
    SDL_GPUTransferBuffer* subida_luz_ = nullptr;
    std::vector<u8> brillo_buf_;  // 帧的副本，启动时预留
    bool brillo_activo_ = false;
    int luz_w_ = 0, luz_h_ = 0;  // luz_ 的尺寸
    int brillo_w_ = 0, brillo_h_ = 0, brillo_celda_ = 1;
    u32 brillo_tinte_ = 0xFFFFFFFFu;
    u32 n_mundo_ = 0;  // CAPA_FONDO..CAPA_MUNDO 的实例（列表前缀）
    SDL_GPUTexture* atlas_ = nullptr;
    SDL_GPUTexture* destino_ = nullptr;  // 逻辑分辨率
    SDL_GPUSampler* muestreo_lineal_ = nullptr;
    SDL_GPUSampler* muestreo_ = nullptr;
    SDL_GPUBuffer* instancias_gpu_ = nullptr;
    SDL_GPUTransferBuffer* subida_inst_ = nullptr;
    SDL_GPUTransferBuffer* subida_atlas_ = nullptr;
    int ancho_ = 0, alto_ = 0;  // 本帧的逻辑尺寸
    int grid_w_ = 0, grid_h_ = 0;  // 窗口网格（逻辑像素，≥ 内容）
    int origen_x_ = 0, origen_y_ = 0;  // 内容在网格里的起点
    int ancho_min_ = 0, alto_min_ = 0;
    int escala_ = 1;
    bool vista_fija_ = true;
    RectVista rect_{0, 0, 1, 1};  // 固定视图：网格落在窗口的哪里（像素）
    int ventana_pw_ = 1, ventana_ph_ = 1;
    int escala_mundo_ = 1;
    bool sin_zoom_mundo_ = false;
    int destino_w_ = 0, destino_h_ = 0;  // destino_ 的真实尺寸（场景）
    int salida_w_ = 0, salida_h_ = 0;  // 最终图像的尺寸：网格 × 缩放

    EmpaquetadoAtlas empaquetado_{TAM_PAGINA, PAGINAS_ATLAS};
    u64 frame_ = 1;
    std::vector<SubidaPendiente> pendientes_;
    std::vector<u8> staging_atlas_;
    bool atlas_lleno_avisado_ = false;
    u64 proximo_aviso_instancias_ = 0;  // 从这个帧起重新提示列表已满

    // 本帧的绘制列表。
    std::vector<Instancia> inst_;
    std::vector<u64> claves_;
    u32 nivel_ventana_ = 0;
    std::vector<u32> orden_, orden_tmp_;
    std::vector<Instancia> inst_ordenadas_;
    u32 llamadas_ = 0, instancias_previas_ = 0;
    RegionAtlas blanco_;

    std::string ruta_captura_;
    bool preparado_ = false;
};

}  // lin 命名空间结束
