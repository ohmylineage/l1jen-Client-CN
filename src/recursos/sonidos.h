// 原版客户端的声音定义（`Text.pak`，CP949 文本带 ";" 注释）： - `music.def`：按区域的音乐。先是 "System Setting Begin … SystemMenu Exit" 固定曲子（"L
// ogin=0;"、"Death=120;"…），然后区域：`LOC <地图> [x1 y1 x2 y2] \ <地图> …`（多个矩形；没坐标就是整个地图）`MUSIC <n>`（`sound/music<n>.mp3`）`I
// NTERVAL [秒]`（重复之间的停顿；空 = 不停）。按文件顺序第一个含该位置的区域算（村子在围着它的地图之前）。 - `envsound.def`：环境声。组 "[名字:秒] id id … [/名字]"（每多少秒随机一
// 个）与区域：`<LOC>…</LOC>`（同 `music.def`），以及每个 `<TIME>DAY|NIGHT</TIME>`（没有 TIME 就是总是）一个循环的 `<MAIN_SOUND>id</MAIN_SOUND>
// ` 与 `<ONE_SOUND>组 组</ONE_SOUND>`。声音是 `sound/<id>.wav`。
#pragma once
#include <string_view>
#include <vector>
#include "core/tipos.h"

namespace lin {

struct RectZona {
    u16 mapa;
    bool todo_el_mapa;
    i32 x1, y1, x2, y2;
};

struct ZonaMusica {
    u32 primer_rect, n_rects;  // 在 DefSonidos::rects 里
    i16 musica = -1;
    u16 intervalo_s = 0;
};

struct GrupoSonido {
    std::string_view nombre;  // 指向已加载的文本
    u16 intervalo_s = 0;
    u32 primero, cantidad;  // 在 DefSonidos::ids_grupos 里
};

struct AmbienteZona {
    u32 primer_rect, n_rects;
    u8 momento;  // 0 总是，1 白天，2 夜晚
    i32 principal = -1;  // 循环播放的音效；-1 表示没有
    u32 primer_grupo, n_grupos;  // 在 DefSonidos::grupos_ambiente 里（组索引）
};

struct DefSonidos {
    std::vector<RectZona> rects;
    std::vector<ZonaMusica> musica;
    std::vector<GrupoSonido> grupos;
    std::vector<u16> ids_grupos;
    std::vector<u32> grupos_ambiente;
    std::vector<AmbienteZona> ambiente;
    i16 musica_login = 0, musica_muerte = -1;
    i16 musica_caza = -1, musica_pk = -1;  // "Hunting" 与 "PlayrtKilling"（原文如此）：战斗音乐

    // `music_def` 与 `envsound_def` 要在用表期间活着（名字指着它们）。
    void cargar(std::string_view music_def, std::string_view envsound_def);
    // 那个位置的音乐区域；没有为 `nullptr`。
    const ZonaMusica* musica_en(u16 mapa, i32 x, i32 y) const;
    // 那个位置与一天时刻的环境；没有为 `nullptr`。
    const AmbienteZona* ambiente_en(u16 mapa, i32 x, i32 y, bool noche) const;

private:
    bool contiene(u32 primer, u32 n, u16 mapa, i32 x, i32 y) const;
};

}  // lin 命名空间结束
