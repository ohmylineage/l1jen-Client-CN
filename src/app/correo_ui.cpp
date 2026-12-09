// 邮件（`C_Mail` / `S_Mail`）。"/mail" 打开信箱（0 普通、1 血盟、2 已存）；点一封信就读（服务器里也标记已读）。从信里：删除或保存。"Write" 给一个角色写（50 adena）或给全血盟（每成
// 员 1000 adena）。主题与正文是 UTF-16LE；客户端只写与显示 ASCII（其他变 '?'）。新信以 `S_Mail` 0x50 到：聊天里提示（它的信箱开着就加进去）。窗口用原版邮件的图（`Sprite.pak
// `）：纸（656；577 带印好的标签，被字段盖住）、已读标记（657）、关闭（658）、Write（662）、Delete（664）、Cancel（578）与 Send（582），每个按钮的高亮图是 N + 1。原版没有"新
// 邮件"图标：左上那个信封（未读的信；点它开邮件）是自家画的。简单界面不用纸：一个深框、浅色字与文本按钮。
#include <algorithm>
#include <cstdio>
#include <ctime>
#include "app/app.h"

namespace lin {

int texto_ajustado(Graficos& g, std::string_view t, int x, int y, int ancho, u64 clave, u32 color, int max_lineas);
std::string_view sin_espacios(std::string_view s);

namespace {

constexpr int ANCHO = 238, ALTO = 350, FILA = 26;
constexpr u32 IMG_PAPEL = 656, IMG_LEIDA = 657, IMG_CERRAR = 658, IMG_WRITE = 662,
              IMG_DELETE = 664, IMG_CANCEL = 578, IMG_SEND_OLD = 582;
// 原版布局（S3EP1U.bin，邮件列表窗口 ctor 0x417a90，绘制 0x417d50；写信 ctor 0x455800）：列表是纸 656（238x350），8 行 30 px 从 y=50 起，按钮在窗口坐标。
constexpr u32 IMG_READ = 660, IMG_PAGE_UP = 666, IMG_PAGE_DOWN = 668;
// 写信窗口（ctor 0x453120）：纸、标签页（静止；hover 框是 +1）、模式按钮（+ 它们的选中框）、按钮。
constexpr u32 IMG_PAPER_COMPOSE = 1545, IMG_TAB_INBOX = 1564, IMG_TAB_KEEP = 1561, IMG_TAB_WRITE_SEL = 1573,
              IMG_MODE_PRIVATE = 1549, IMG_MODE_PRIVATE_SEL = 1551, IMG_MODE_CLAN = 1552, IMG_MODE_CLAN_SEL = 1554,
              IMG_SEND = 1580, IMG_CANCEL_COMPOSE = 1546, IMG_CLOSE_COMPOSE = 1583,
              IMG_READ_REPLY = 1574, IMG_READ_DELETE = 1558, IMG_READ_KEEP = 1577, IMG_READ_BACK = 1568;
constexpr int ROWS = 8, ROW_H = 30, ROW_Y = 50;
int selected_row = -1, page = 0;  // 原版窗口的列表状态（每次打开信箱时重置）
// 文本颜色：纸上的墨色，或简单界面的（每帧选）。
u32 TINTA, TINTA_SUAVE, TINTA_VIVA;
constexpr const char* BANDEJAS[3] = {"Inbox", "Clan", "Saved"};

// 原版的列表 / 读信 / 写信窗口在 640×480 块的原点打开（0x417d50）；简单界面居中。
int x0(const App& a) { return a.cfg.ui_simple ? (a.gpu.ancho() - ANCHO) / 2 : (a.gpu.ancho() - 640) / 2; }
// 窗口上边距。
int y0(const App& a) { return a.cfg.ui_simple ? 50 : 0; }

// 可点的文本（在纸上）：点一下为 true。
bool vinculo(Graficos& g, const EntradaFrame& e, std::string_view t, int x, int y, u64 clave, bool activo) {
    const int w = ancho_texto(t.data(), t.size());
    const bool encima = ui::sobre(e, x, y - 2, w, ALTO_GLIFO + 4);
    g.texto(t, static_cast<float>(x), static_cast<float>(y), clave, activo || encima ? TINTA_VIVA : TINTA_SUAVE);
    if (activo) g.gpu().rectangulo(x, y + ALTO_GLIFO + 1, w, 1, clave, TINTA_VIVA);
    return encima && e.clic;
}

// 未读邮件数。
int sin_leer(const Correo& c) {
    return static_cast<int>(std::count_if(c.cartas.begin(), c.cartas.end(), [](const Carta& x) { return !x.leida && !x.enviada; }));
}

// 打开某个信箱（收件/发件/收藏）。
void abrir_bandeja(App& a, u8 b) {
    Correo& c = a.correo;
    c.abierto = true;
    c.bandeja = b;
    c.cartas.clear();  // 空的时候服务端什么都不发
    c.leyendo = 0;
    selected_row = -1;
    page = 0;
    enviar(a, cmd::correo(a.op, b));
}

// 把 s 拷到已按像素宽度截断的版本（不分配内存：调用方给缓冲）。
std::string_view clip(std::string_view s, int w, char* buf, size_t cap) {
    size_t n = std::min(s.size(), cap - 1);
    while (n > 0 && ancho_texto(s.data(), n) > w) --n;
    std::copy_n(s.data(), n, buf);
    buf[n] = 0;
    return {buf, n};
}

// 原版邮件窗口（`ui_simple == 0`）：纸 656 是带 8 行的列表，671 是读信，577 是写信。
void draw_original_mail(App& a) {
    Correo& c = a.correo;
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    const int x = x0(a), y = y0(a);
    const u64 kt = clave_orden(CAPA_UI_TEXTO, 72), kf = clave_orden(CAPA_UI, 0);
    // 墨色 0x500510 = RGB555 的 0x2108
    TINTA = rgba(65, 65, 65), TINTA_SUAVE = rgba(105, 98, 88), TINTA_VIVA = rgba(150, 40, 20);
    char buf[96];
    char txt[200];
    auto text = [&](std::string_view t, int tx, int ty, u32 col) {
        g.texto(t, static_cast<float>(x + tx), static_cast<float>(y + ty), kt, col);
    };

    if (c.escribiendo) {
        // 写信窗口（S3EP1U ctor 0x453120，绘制 0x453750，发送 0x453c60）：纸 1545（252x370），标签页 Bandeja (55,31) / Escribir (118,31
        // ，选中) / Guardar (174,31)，字段 Para (100,70) 116x16、Asunto (100,90) 116x16、正文 (50,112) 170x192，模式按钮私聊 (24,340
        // ) / 血盟 (53,340)，费用文本在 (50,310)，Send（127,308）、Cancel（163,308）与关闭 (230,5)。(100,55) 的字段（De）显示自己角色的名字（`RE_ROU
        // ND7`）。
        g.gpu().dibujar(g.img(IMG_PAPER_COMPOSE), x, y, kf);
        const std::string_view propio = a.pj_sel >= 0 && a.pj_sel < static_cast<int>(a.pjs.size())
                                            ? std::string_view(a.pjs[static_cast<size_t>(a.pj_sel)].nombre) : std::string_view{};
        const std::string_view clan = a.pj_sel >= 0 && a.pj_sel < static_cast<int>(a.pjs.size())
                                          ? std::string_view(a.pjs[static_cast<size_t>(a.pj_sel)].clan) : std::string_view{};
        auto aviso = [&](size_t idx) { a.chat.agregar(a.mensajes.linea(idx), rgba(255, 255, 255), CHAT_SISTEMA); };
        // 标签页：Bandeja / Guardar 关这个窗口并开那个信箱（0x454060 / 0x454090）；Escribir 是当前的。
        if (ui::boton(g, e, IMG_TAB_INBOX, x + 55, y + 31)) {
            c.escribiendo = false;
            abrir_bandeja(a, c.al_clan ? 1 : 0);
            return;
        }
        ui::imagen(g, IMG_TAB_WRITE_SEL, x + 118, y + 31, CAPA_UI);
        if (ui::boton(g, e, IMG_TAB_KEEP, x + 174, y + 31)) {
            c.escribiendo = false;
            abrir_bandeja(a, 2);
            return;
        }
        // 模式按钮（0x4540c0 私聊，0x454100 血盟：要血盟，文本 1262；血盟名填进锁住的 Para）。
        if (ui::boton(g, e, IMG_MODE_PRIVATE, x + 24, y + 340) && c.al_clan) {
            c.al_clan = false;
            c.destino.clear();
        }
        if (ui::boton(g, e, IMG_MODE_CLAN, x + 53, y + 340) && !c.al_clan) {
            if (clan.empty()) aviso(0x4ee);
            else {
                c.al_clan = true;
                c.destino.assign(clan);
            }
        }
        ui::imagen(g, c.al_clan ? IMG_MODE_CLAN_SEL : IMG_MODE_PRIVATE_SEL, x + (c.al_clan ? 53 : 24), y + 340);
        char fee[64];
        std::snprintf(fee, sizeof fee, "%d %.*s", c.al_clan ? 1000 : 50, static_cast<int>(a.desc.linea(4).size()), a.desc.linea(4).data());
        g.texto(fee, static_cast<float>(x + 50), static_cast<float>(y + 310), kt, rgba(0, 0, 0));
        // De 字段 (100,55)：打开处理 0x453a00 每次打开都填自己角色的名字（`RE_ROUND7` 第 2 节）；血盟模式里 Para 是血盟名、锁住（标记 2）。
        text(clip(propio, 116, buf, sizeof buf), 100, 55, TINTA);
        if (c.al_clan && !clan.empty()) c.destino.assign(clan);
        // 字段：Para（有血盟名时锁住）、Asunto（20）、正文（256）。
        std::string* campos[3] = {&c.destino, &c.asunto, &c.cuerpo};
        const size_t maximos[3] = {16, 20, 256};
        const int fy[3] = {70, 90, 112}, fx[3] = {100, 100, 50}, fw[3] = {116, 116, 170}, fh[3] = {16, 16, 192};
        for (int i = 0; i < 3; ++i)
            if (e.clic && ui::sobre(e, x + fx[i], y + fy[i], fw[i], fh[i]) && !(i == 0 && c.al_clan)) c.foco = i;
        if (c.al_clan && c.foco == 0) c.foco = 1;
        if (e.tab) c.foco = (c.foco + 1) % 3;
        if (c.foco < 2 && !(c.foco == 0 && c.al_clan)) {
            std::string& v = *campos[c.foco];
            for (int i = 0; i < e.ntexto; ++i)
                if (e.texto[i] >= 0x20 && e.texto[i] < 0x7F && v.size() < maximos[c.foco]) v.push_back(e.texto[i]);
            if (e.retroceso && !v.empty()) v.pop_back();
        } else if (c.foco == 2) {  // 正文是多行区域：ASCII 与退格
            for (int i = 0; i < e.ntexto; ++i)
                if (e.texto[i] >= 0x20 && e.texto[i] < 0x7F && c.cuerpo.size() < maximos[2]) c.cuerpo.push_back(e.texto[i]);
            if (e.retroceso && !c.cuerpo.empty()) c.cuerpo.pop_back();
        }
        for (int i = 0; i < 2; ++i) {
            const int w = g.texto(*campos[i], static_cast<float>(x + fx[i]), static_cast<float>(y + fy[i]), kt, TINTA);
            if (c.foco == i && (e.ahora_ms / 500) % 2 == 0)
                g.gpu().rectangulo(x + fx[i] + w + 1, y + fy[i], 1, ALTO_GLIFO, kt, TINTA);
        }
        texto_ajustado(g, c.cuerpo, x + 50, y + 112, 170, kt, TINTA, 15);
        auto cerrar = [&] {
            c.escribiendo = c.abierto = false;
            c.asunto.clear();
            c.cuerpo.clear();
            e.escape = false;
        };
        if (ui::boton(g, e, IMG_SEND, x + 127, y + 308)) {
            // 0x453c60：没名字（434）、名字超 16（435）、空主题或正文（1251）、给自己（1252）。
            const std::string_view dest = sin_espacios(c.destino);
            if (dest.empty()) aviso(0x1b2);
            else if (dest.size() > 16) aviso(0x1b3);
            else if (c.asunto.empty() || c.cuerpo.empty()) aviso(0x4e3);
            else if (!c.al_clan && dest == propio) aviso(0x4e4);
            else {
                enviar(a, cmd::escribir_correo(a.op, c.al_clan, dest, sin_espacios(c.asunto), sin_espacios(c.cuerpo)));
                cerrar();
            }
        }
        if (ui::boton(g, e, IMG_CANCEL_COMPOSE, x + 163, y + 308) || ui::boton(g, e, IMG_CLOSE_COMPOSE, x + 230, y + 5) || e.escape)
            cerrar();
        e.ntexto = 0;
        e.enter = false;
        return;
    }

    if (c.leyendo) {
        // 读信窗口（S3EP1U 类 0x4541b0，全局 [0x7026f8]，由 `S_Mail` 的处理者 0x492bb4 填）：写信的纸 1545 带四个只读字段，De = 信的 name 列 (100,55
        // )，Para = 自己的名字 (100,70)，Asunto (100,90) 116 px，正文 (50,112) 170x192；同样的标签页与模式按钮（关这个窗口并开信箱 / 写信 / 已存 / 私人列表
        //  / 血盟列表）、关闭 X (230,5)，y 308 处四个按钮：Reply (56) 1574、Delete (96) 1558、Save (138) 1577、Back to list (174) 156
        // 8（回调 0x4555b0、0x455610、0x455660、0x455680）。
        g.gpu().dibujar(g.img(IMG_PAPER_COMPOSE), x, y, kf);
        const std::string_view propio = a.pj_sel >= 0 && a.pj_sel < static_cast<int>(a.pjs.size())
                                            ? std::string_view(a.pjs[static_cast<size_t>(a.pj_sel)].nombre) : std::string_view{};
        const auto it = std::find_if(c.cartas.begin(), c.cartas.end(), [&](const Carta& m) { return m.id == c.leyendo; });
        if (it != c.cartas.end()) {
            text(clip(it->otro, 116, buf, sizeof buf), 100, 55, TINTA);
            text(clip(propio, 116, buf, sizeof buf), 100, 70, TINTA);
            text(clip(it->asunto, 116, buf, sizeof buf), 100, 90, TINTA);
        }
        texto_ajustado(g, c.texto, x + 50, y + 112, 170, kt, TINTA, 15);
        // 标签页与模式按钮：0x455450 信箱、0x455480 写信、0x4554b0 已存、0x4554e0 私人列表、0x455510 血盟列表。
        if (ui::boton(g, e, IMG_TAB_INBOX, x + 55, y + 31) || ui::boton(g, e, IMG_MODE_PRIVATE, x + 24, y + 340)) {
            abrir_bandeja(a, 0);
            return;
        }
        if (ui::boton(g, e, IMG_TAB_WRITE_SEL - 2, x + 118, y + 31)) {
            c.leyendo = 0;
            c.escribiendo = true;
            c.al_clan = false;
            c.destino.clear();
            c.foco = 0;
            return;
        }
        if (ui::boton(g, e, IMG_TAB_KEEP, x + 174, y + 31)) {
            abrir_bandeja(a, 2);
            return;
        }
        if (ui::boton(g, e, IMG_MODE_CLAN, x + 53, y + 340)) {
            abrir_bandeja(a, 1);
            return;
        }
        // Reply（0x4555b0）：写信窗口在私聊模式，Para = 信的 name 列。
        if (ui::boton(g, e, IMG_READ_REPLY, x + 56, y + 308) && it != c.cartas.end()) {
            c.escribiendo = true;
            c.al_clan = false;
            c.destino = it->otro;
            c.asunto.clear();
            c.cuerpo.clear();
            c.foco = 1;
            c.leyendo = 0;
            return;
        }
        if (ui::boton(g, e, IMG_READ_DELETE, x + 96, y + 308)) enviar(a, cmd::correo(a.op, static_cast<u8>(0x30 + c.bandeja), c.leyendo));
        if (ui::boton(g, e, IMG_READ_KEEP, x + 138, y + 308)) enviar(a, cmd::correo(a.op, 0x40, c.leyendo));
        if (ui::boton(g, e, IMG_READ_BACK, x + 174, y + 308)) {
            c.leyendo = 0;  // 回到列表，列表保留页与行（0x455680 重新打开它）
            return;
        }
        if (ui::boton(g, e, IMG_CLOSE_COMPOSE, x + 230, y + 5) || e.escape) {  // 0x455270：只关这一个窗口
            c.leyendo = 0;
            c.abierto = false;
            e.escape = false;
        }
        return;
    }

    g.gpu().dibujar(g.img(IMG_PAPEL), x, y, kf);
    // 原版每个窗口一个信箱：标题（y 15）显示它，点一下就换下一个。
    const int pages = std::max(1, (static_cast<int>(c.cartas.size()) + ROWS - 1) / ROWS);
    page = std::clamp(page, 0, pages - 1);
    std::snprintf(txt, sizeof txt, "%s  %d/%d", BANDEJAS[c.bandeja], page + 1, pages);
    text(txt, 30, 15, TINTA);
    if (e.clic && ui::sobre(e, x + 30, y + 13, 150, 14)) abrir_bandeja(a, static_cast<u8>((c.bandeja + 1) % 3));
    if (c.cartas.empty()) text("No mail.", 30, ROW_Y, TINTA_SUAVE);
    const int n = static_cast<int>(c.cartas.size());
    for (int r = 0; r < ROWS && page * ROWS + r < n; ++r) {
        const int i = page * ROWS + r, fy = ROW_Y + r * ROW_H;
        const Carta& m = c.cartas[static_cast<size_t>(i)];
        const bool over = ui::sobre(e, x + 16, y + fy - 2, 200, ROW_H - 2);
        if (over && e.clic) selected_row = i;
        const u32 col = m.leida ? TINTA_SUAVE : TINTA;
        if (selected_row == i) g.gpu().dibujar(g.img(IMG_LEIDA), x + 18, y + fy, kf + 2);
        std::snprintf(txt, sizeof txt, "%04d", static_cast<int>(m.id % 10000));  // 0x500308 "%04d"
        text(clip(txt, 24, buf, sizeof buf), 30, fy, col);
        text(clip(m.otro, 72, buf, sizeof buf), 60, fy, col);
        const std::time_t f = static_cast<std::time_t>(m.fecha);
        char fecha[32] = "";
        if (const std::tm* tm = std::localtime(&f)) std::strftime(fecha, sizeof fecha, "%y/%m/%d", tm);
        text(clip(fecha, 48, buf, sizeof buf), 135, fy, TINTA_SUAVE);  // 原版在这里存 8 个字符的 aa/mm/dd 文本
        text(clip(m.asunto, 160, buf, sizeof buf), 30, fy + 12, col);
    }
    if (ui::sobre(e, x, y, ANCHO, ALTO) && e.rueda) page = std::clamp(page - (e.rueda > 0 ? 1 : -1), 0, pages - 1);
    // 按钮（窗口坐标，来自构造函数）：关闭、Read、Write、Delete、上一页 / 下一页。
    if (ui::boton(g, e, IMG_CERRAR, x + 209, y + 305) || e.escape) {
        c.abierto = false;
        e.escape = false;
        return;
    }
    const bool has_sel = selected_row >= 0 && selected_row < n;
    if (ui::boton(g, e, IMG_READ, x + 34, y + 332) && has_sel)
        enviar(a, cmd::correo(a.op, static_cast<u8>(0x10 + c.bandeja), c.cartas[static_cast<size_t>(selected_row)].id));
    if (ui::boton(g, e, IMG_WRITE, x + 139, y + 304)) {
        c.escribiendo = true;
        c.al_clan = c.bandeja == 1;  // 血盟列表走血盟模式（0x480e0b），其余走私聊模式（0x480e14）
        c.destino.clear();
        if (c.al_clan && a.pj_sel >= 0 && a.pj_sel < static_cast<int>(a.pjs.size())) c.destino = a.pjs[static_cast<size_t>(a.pj_sel)].clan;
        c.foco = c.al_clan ? 1 : 0;
    }
    if (ui::boton(g, e, IMG_DELETE, x + 171, y + 304) && has_sel)
        enviar(a, cmd::correo(a.op, static_cast<u8>(0x30 + c.bandeja), c.cartas[static_cast<size_t>(selected_row)].id));
    if (ui::boton(g, e, IMG_PAGE_UP, x + 64, y + 311) && page > 0) --page;
    if (ui::boton(g, e, IMG_PAGE_DOWN, x + 99, y + 311) && page + 1 < pages) ++page;
}

}  // 匿名命名空间结束

// 处理 /mail 一类命令。
bool comando_correo(App& a, std::string_view orden) {
    if (orden != "mail" && orden != "Mail") return false;
    abrir_bandeja(a, 0);
    return true;
}

// 处理邮件窗口的输入。
void eventos_correo(App& a, const Evento& e) {
    if (e.tipo != Ev::CORREO) return;
    Correo& c = a.correo;
    const int t = e.v[CO_TIPO];
    if (t <= 2) {
        if (!e.v[CO_LISTA]) {
            c.bandeja = static_cast<u8>(t);
            c.cartas.clear();
            return;
        }
        c.cartas.push_back({e.id, static_cast<u32>(e.v[CO_FECHA]), e.v[CO_LEIDA] != 0, e.v[CO_ENVIADA] != 0,
                            std::string(e.s[0]), std::string(e.s[1])});
        if (t == 0) c.nuevas = sin_leer(c);  // 进游戏时服务端就发信箱：信封图标
    } else if (t >= 0x10 && t <= 0x12) {
        c.leyendo = e.id;
        c.texto.assign(e.s[1]);
        for (Carta& x : c.cartas)
            if (x.id == e.id) x.leida = true;
        if (c.bandeja == 0) c.nuevas = sin_leer(c);
    } else if (t == 0x20 || t == 0x21) {
        a.chat.agregar(e.v[CO_OK] ? "The mail was sent." : "The mail could not be sent (the mailbox is full).",
                       rgba(255, 230, 120), CHAT_SISTEMA);
    } else if ((t >= 0x30 && t <= 0x32) || t == 0x40 || t == 0x41) {
        std::erase_if(c.cartas, [&](const Carta& x) { return x.id == e.id; });  // 已删除或已转到收藏
        if (c.leyendo == e.id) c.leyendo = 0;
    } else if (t == 0x50 && !e.v[CO_ENVIADA]) {
        char aviso[160];
        std::snprintf(aviso, sizeof aviso, "New mail from %.*s: %.*s (/mail)", static_cast<int>(e.s[0].size()), e.s[0].data(),
                      static_cast<int>(e.s[1].size()), e.s[1].data());
        a.chat.agregar(aviso, rgba(255, 230, 120), CHAT_SISTEMA);
        ++c.nuevas;
        if (c.abierto && c.bandeja == 0) c.cartas.push_back({e.id, static_cast<u32>(std::time(nullptr)), false, false,
                                                               std::string(e.s[0]), std::string(e.s[1])});
    }
}

// 指针是否在邮件窗口上。
bool sobre_correo(const App& a) {
    const Correo& c = a.correo;
    return (c.abierto && ui::sobre(a.entrada, x0(a), y0(a), c.escribiendo && !a.cfg.ui_simple ? 252 : ANCHO, c.escribiendo && !a.cfg.ui_simple ? 370 : ALTO)) || (c.nuevas > 0 && !c.abierto && ui::sobre(a.entrada, 8, 8, 56, 20));
}

// 新邮件提示：左上角一个信封带数量；点它开邮件。
void dibujar_sobre(App& a) {
    Correo& c = a.correo;
    if (c.nuevas <= 0 || c.abierto) return;
    Graficos& g = *a.g;
    const EntradaFrame& e = a.entrada;
    constexpr int X = 10, Y = 10, W = 24, H = 16;
    const u64 k = clave_orden(CAPA_UI, 40), kl = clave_orden(CAPA_UI, 41);
    const bool encima = ui::sobre(e, X - 2, Y - 2, W + 30, H + 4);
    // 要显眼：最开始看到的那几次轻轻闪（每半秒）。
    const bool fuerte = encima || (e.ahora_ms / 500) % 2 == 0;
    g.gpu().rectangulo(X - 1, Y - 1, W + 2, H + 2, k, rgba(70, 45, 20, 255));
    g.gpu().rectangulo(X, Y, W, H, k + 1, fuerte ? rgba(250, 240, 210) : rgba(225, 210, 175));
    for (int i = 0; i <= W / 2; ++i) {  // 信封口：从上角到中间一个 V
        const int dy = i * (H - 6) / (W / 2);
        g.gpu().rectangulo(X + i, Y + dy, 1, 1, kl, rgba(120, 85, 50));
        g.gpu().rectangulo(X + W - 1 - i, Y + dy, 1, 1, kl, rgba(120, 85, 50));
    }
    g.gpu().rectangulo(X + W / 2 - 2, Y + H - 7, 4, 4, kl, rgba(180, 40, 30));  // 邮戳
    char t[16];
    std::snprintf(t, sizeof t, "%d", c.nuevas);
    g.texto_sombra(t, static_cast<float>(X + W + 5), static_cast<float>(Y + 2), clave_orden(CAPA_UI_TEXTO, 41), rgba(255, 230, 120));
    if (encima) g.texto_sombra("New mail", static_cast<float>(X), static_cast<float>(Y + H + 4), clave_orden(CAPA_UI_TEXTO, 41),
                               ui::COLOR_TEXTO);
    if (encima && e.clic) abrir_bandeja(a, 0);
}

// 绘制邮件窗口。
void dibujar_correo(App& a) {
    dibujar_sobre(a);
    Correo& c = a.correo;
    if (!c.abierto) return;
    if (!a.cfg.ui_simple && a.g->img(IMG_PAPEL).valida()) return draw_original_mail(a);
    Graficos& g = *a.g;
    EntradaFrame& e = a.entrada;
    const int x = x0(a), y = y0(a);
    // 原版纸（或一个框，简单界面或没有纸时）。
    const RegionAtlas& papel = g.img(IMG_PAPEL);
    const bool simple = a.cfg.ui_simple || !papel.valida();
    const u64 kt = clave_orden(CAPA_UI_TEXTO, 72), kf = clave_orden(CAPA_UI, simple ? 3 : 0);  // 在方框上（2）
    if (simple) {
        ui::recuadro(g, x, y, ANCHO, ALTO, 235);
        TINTA = ui::COLOR_TEXTO, TINTA_SUAVE = rgba(170, 160, 140), TINTA_VIVA = rgba(255, 220, 130);
    } else {
        g.gpu().dibujar(papel, x, y, kf);
        TINTA = rgba(60, 38, 20), TINTA_SUAVE = rgba(120, 95, 65), TINTA_VIVA = rgba(150, 40, 20);
    }
    // 按钮：原版图或文本按钮。
    auto boton = [&](u32 img, std::string_view t, int bx, int by) {
        return simple ? ui::boton_texto(g, e, t, bx, by, 64, 20) : ui::boton(g, e, img, bx, by);
    };
    g.texto("Mail", static_cast<float>(x + 20), static_cast<float>(y + 22), kt, TINTA);
    char txt[200];

    if (c.escribiendo) {
        g.texto(c.al_clan ? "To the pledge: 1000 adena each" : "To a character: 50 adena", static_cast<float>(x + 20),
                static_cast<float>(y + 40), kt, TINTA_SUAVE);
        const char* rotulos[3] = {c.al_clan ? "Pledge" : "To", "Subject", "Text"};
        std::string* campos[3] = {&c.destino, &c.asunto, &c.cuerpo};
        const size_t maximos[3] = {16, 40, 400};
        for (int i = 0; i < 3; ++i) {
            const int fy = y + 62 + i * 26;
            g.texto(rotulos[i], static_cast<float>(x + 20), static_cast<float>(fy + 3), kt, TINTA);
            if (e.clic && ui::sobre(e, x + 72, fy, ANCHO - 92, 18)) c.foco = i;
            g.gpu().rectangulo(x + 72, fy, ANCHO - 92, 18, kf + 1, simple ? rgba(40, 32, 25, 255) : rgba(70, 50, 30, 210));
            ui::caja_texto(g, e, *campos[i], x + 75, fy + 2, ANCHO - 98, c.foco == i, false, maximos[i]);
        }
        if (e.tab) c.foco = (c.foco + 1) % 3;
        texto_ajustado(g, c.cuerpo, x + 20, y + 144, ANCHO - 40, kt, TINTA, 9);
        if (vinculo(g, e, c.al_clan ? "To a character instead" : "To the pledge instead", x + 20, y + ALTO - 70, kt, false))
            c.al_clan = !c.al_clan;
        const int by = y + ALTO - 50;
        if (!c.destino.empty() && !c.asunto.empty() && boton(IMG_SEND_OLD, "Send", x + 30, by)) {
            enviar(a, cmd::escribir_correo(a.op, c.al_clan, sin_espacios(c.destino), sin_espacios(c.asunto), sin_espacios(c.cuerpo)));
            c.escribiendo = false;
            c.asunto.clear();
            c.cuerpo.clear();
        }
        if (boton(IMG_CANCEL, "Cancel", x + ANCHO - 94, by) || e.escape) {
            c.escribiendo = false;
            e.escape = false;
        }
        e.ntexto = 0;
        e.enter = false;
        return;
    }

    // 关闭（读信时是回到列表）与各信箱。
    if (simple) g.texto("[x]", static_cast<float>(x + ANCHO - 26), static_cast<float>(y + 6), kt, TINTA);
    if ((simple ? e.clic && ui::sobre(e, x + ANCHO - 28, y + 2, 26, 20) : ui::boton(g, e, IMG_CERRAR, x + ANCHO - 34, y + 16)) ||
        e.escape) {
        if (c.leyendo) c.leyendo = 0;
        else c.abierto = false;
        e.escape = false;
        return;
    }
    for (u8 b = 0; b < 3; ++b)
        if (vinculo(g, e, BANDEJAS[b], x + 70 + b * 50, y + 22, kt, c.bandeja == b)) abrir_bandeja(a, b);

    if (c.leyendo) {
        const auto it = std::find_if(c.cartas.begin(), c.cartas.end(), [&](const Carta& m) { return m.id == c.leyendo; });
        if (it != c.cartas.end()) {
            std::snprintf(txt, sizeof txt, "%s %s", it->enviada ? "To" : "From", it->otro.c_str());
            g.texto(txt, static_cast<float>(x + 20), static_cast<float>(y + 48), kt, TINTA_SUAVE);
            texto_ajustado(g, it->asunto, x + 20, y + 64, ANCHO - 40, kt, TINTA, 2);
        }
        texto_ajustado(g, c.texto, x + 20, y + 98, ANCHO - 40, kt, TINTA, 12);
        if (boton(IMG_DELETE, "Delete", x + 22, y + ALTO - 48)) enviar(a, cmd::correo(a.op, static_cast<u8>(0x30 + c.bandeja), c.leyendo));
        if (c.bandeja == 0 && vinculo(g, e, "Keep", x + ANCHO - 70, y + ALTO - 42, kt, false))
            enviar(a, cmd::correo(a.op, 0x40, c.leyendo));
        return;
    }

    if (c.cartas.empty()) g.texto("No mail.", static_cast<float>(x + 20), static_cast<float>(y + 50), kt, TINTA_SUAVE);
    for (size_t i = 0; i < c.cartas.size() && i < 10; ++i) {
        const Carta& m = c.cartas[i];
        const int fy = y + 46 + static_cast<int>(i) * FILA;
        const bool encima = ui::sobre(e, x + 16, fy, ANCHO - 32, FILA - 2);
        if (encima) g.gpu().rectangulo(x + 16, fy, ANCHO - 32, FILA - 2, kf + 1, simple ? rgba(60, 50, 35, 230) : rgba(150, 110, 60, 90));
        if (m.leida && !simple) g.gpu().dibujar(g.img(IMG_LEIDA), x + ANCHO - 30, fy + 2, kf + 2);
        g.texto(m.asunto, static_cast<float>(x + 20), static_cast<float>(fy + 2), kt, m.leida ? TINTA_SUAVE : TINTA);
        const std::time_t f = static_cast<std::time_t>(m.fecha);
        char fecha[32] = "";
        if (const std::tm* tm = std::localtime(&f)) std::strftime(fecha, sizeof fecha, "%m-%d %H:%M", tm);
        std::snprintf(txt, sizeof txt, "%s %s  %s", m.enviada ? "to" : "from", m.otro.c_str(), fecha);
        g.texto(txt, static_cast<float>(x + 20), static_cast<float>(fy + 13), kt, TINTA_SUAVE);
        if (encima && e.clic) enviar(a, cmd::correo(a.op, static_cast<u8>(0x10 + c.bandeja), m.id));
    }
    if (boton(IMG_WRITE, "Write", x + 22, y + ALTO - 46)) {
        c.escribiendo = true;
        c.foco = c.destino.empty() ? 0 : 1;
    }
}

}  // lin 命名空间结束
