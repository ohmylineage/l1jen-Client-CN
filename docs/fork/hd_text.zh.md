# HD 文字（`texto_hd`）

原始的位图字体是画进 640x480 帧再跟着游戏一起缩放的，所以 anime4k 之类的滤镜会把它们糊掉。
开启 `texto_hd=1`（默认）后，UI 文字保留原有字形、字宽、位置和颜色，但在缩放滤镜**之后**用单独的一遍
按真实输出分辨率绘制。

## 管线

1. `Graficos::texto` / `texto_html` 检查 `Gpu::texto_hd()` 且绘制键在 `CAPA_EFECTOS` 及以上（>=
   `CAPA_EFECTOS`：角色头顶的名字、伤害数字、聊天气泡、UI；这些图层在光照之后绘制，所以永远不会被照亮，
   也不会被波浪扭曲；低于它的文字仍是像素文字）。它们用 `Mezcla::TEXTO_HD`（实例模式位 6）把每个字形
   连同 *field*（场）区域而不是像素字形入队。字宽推进仍来自像素度量，因此排版逐字节一致。
2. `sprite.vert` 在常规遍（模式 0/1）中跳过 TEXTO_HD 实例。
3. `Gpu::pase_texto` 在缩放滤镜之后运行：输出到交换链（固定视图，视口 = 信箱矩形）、
   `captura-final` 的离屏窗口图像，或最终纹理（宽视图）。它分两遍。第 1 遍从第一个文字实例开始，
   把排好序的列表一次绘制到两个图层目标（RGBA8 = 预乘的文字颜色，R8 = 文字覆盖率）：文字实例向它们做加法，
   其他所有非加法的实例（窗口、面板、图标）只按自身 alpha *衰减*它们（`texto.frag` 输出该 alpha 的黑色，
   "over" 混合后留下 `dst * (1 - alpha)`）。第 2 遍（`mundo.vert` 四边形上的 `texto_comp.frag`）
   把图层叠到目标上：`out = colour + dst * (1 - coverage)`。因此不透明窗口下的文字会消失，
   半透明窗口下的文字按窗口 alpha 变暗，多个窗口叠加则相乘。
   近似之处：窗口自身的颜色没有再叠到文字之上（误差 `(1-a)*c*a*(bg - window)`，深色窗口下可忽略）。
4. `texto.frag` 用屏幕空间 smoothstep（`fwidth`）在场值 0.5 处做阈值判定，从而在任意缩放下得到一像素宽的边。

## 场（`recursos/fuente_hd.*`）

一个场是每个逻辑像素 `HD_ESCALA`（8）个 texel，描边处值为 0.5，带 1 px 外边距。它在运行时由用户自己的
游戏文件生成，并像普通字形一样缓存在图集里（绝不提交）。

- **位图字体**（eng.fnt、kor.fnt、Departure Mono 的 UI 字面）：1 位掩膜先上采样再高斯平滑（sigma 0.42 px）；
  0.44 等值线即字形轮廓。这是隐式曲线矢量化（平滑场的等值线，由 GPU 在任意缩放下解析），
  不是 Bezier 拟合。`NIVEL` 是拐角旋钮：值越低，拐角和笔画末端越方。测试：`tests/test_fuente_hd.cpp`。
- **HTML 对话框字面**：真正的无 hinting Liberation Sans 轮廓（Regular，`<b>` 用 Bold；SIL OFL，
  `licencias/LiberationSans-OFL.txt`）由 stb_truetype 以 11 ppem 的 8 倍尺寸栅格化，
  放在与带 hinting 的像素字形相同的笔位/基线上。内嵌子集：`fuente_html_hd_datos.inc` 与
  `fuente_html_negrita_hd_datos.inc`，由 `tools/generar_fuente_html_hd.py` 生成。

## 限制

- 着色器存在两份：`texto.frag`（SPIR-V）与 `gpu.cpp` MSL 源码里的 `fs_texto`（macOS/Metal）。要保持同步。
- `captura`（逻辑、滤镜前）会强制该帧使用像素文字；想看 HD 文字请用 `captura-final`。
- 位于文字之上的加法 / 滤色混合实例会被该图层忽略（它们不会让 HD 文字变亮）。
- HUD 的 4x6 数字字体（pantalla_juego.cpp）走 `Graficos::glifo_hd_mascara`，包含描边那一遍。
