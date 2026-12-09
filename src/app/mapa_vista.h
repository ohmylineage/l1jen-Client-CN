// 地图窗口（`map_ui.cpp`）的纯函数：整幅图按等比例装进视野的整数倍率。放在头里方便单测，不依赖 App。
namespace lin {

// 图 `ancho_pic` × `alto_pic` 在 `ancho` × `alto` 的视野里最多放大到宽、高的 90%，整倍数，至少 1。
constexpr int escala_mapa(int ancho, int alto, int ancho_pic, int alto_pic) {
    if (ancho_pic <= 0 || alto_pic <= 0) return 1;
    const int fx = ancho * 90 / 100 / ancho_pic, fy = alto * 90 / 100 / alto_pic;
    const int f = fx < fy ? fx : fy;
    return f < 1 ? 1 : f;
}

}  // lin 命名空间结束
