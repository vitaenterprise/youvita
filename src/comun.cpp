#include "comun.h"
#include "tema.h"

#include <psp2/power.h>
#include <psp2/rtc.h>
#include <vita2d.h>

#include <algorithm>
#include <cmath>
#include <unordered_set>

#include "core/util.h"

namespace yv {

using vt::g_gfx;
using vt::with_alpha;

vt::ThumbCache g_minis;

namespace {
vita2d_texture *t_fondos[2], *t_iconos;
int visible = 0;
std::string ondas;
uint32_t sombra_ = 0;
constexpr float CAJA = 18;  // píxeles por unidad de escala de Gfx
float esc(float px) { return px / CAJA; }
int peso(bool f) { return f ? vt::W_MEDIUM : vt::W_REGULAR; }

struct Rotulo {
    Rect zona;
    float x;
};

const char* tecla(uint32_t b) {
    switch (b) {
        case vt::BTN_L: return "L";
        case vt::BTN_R: return "R";
        case vt::BTN_START: return "START";
        case vt::BTN_SELECT: return "SELECT";
    }
    return nullptr;
}

float ancho_boton(uint32_t b) {
    const char* t = tecla(b);
    return t ? g_gfx.width(t, esc(15), vt::W_MEDIUM) + 14 : 26;
}

void dibuja_boton(uint32_t b, float x, float cy, const Input& in) {
    if (const char* t = tecla(b)) {
        float w = ancho_boton(b);
        g_gfx.roundRect(x, cy - 12, w, 24, 5, rgba(255, 255, 255, 50));
        letra_centro(x + w / 2, cy - 9, 15, c::blanco, t, true);
        return;
    }
    if (b == vt::BTN_CONFIRM) b = in.confirmIsCircle ? vt::BTN_CIRCLE : vt::BTN_CROSS;
    if (b == vt::BTN_CANCEL) b = in.confirmIsCircle ? vt::BTN_CROSS : vt::BTN_CIRCLE;
    Icono i = I_X;
    uint32_t col = rgba(143, 180, 255);
    if (b == vt::BTN_CIRCLE) i = I_O, col = rgba(255, 138, 128);
    if (b == vt::BTN_TRIANGLE) i = I_T, col = rgba(111, 224, 176);
    if (b == vt::BTN_SQUARE) i = I_C, col = rgba(245, 163, 220);
    g_gfx.circle(x + 13, cy, 13, c::sombra(230));
    icono(i, x + 13, cy, 21, col);
}

// Sitio de cada rótulo. La zona táctil mide al menos 64×64 aunque el dibujo sea menor.
std::vector<Rotulo> coloca(const std::vector<Accion>& a) {
    std::vector<float> w;
    float total = 0;
    for (const Accion& x : a) {
        w.push_back(std::max(64.0f, ancho_boton(x.boton) + 8 + g_gfx.width(x.texto, esc(17)) + 22));
        total += w.back();
    }
    // Si no cabe (hay idiomas más largos), se aprietan los huecos entre rótulos.
    if (total > 944) {
        const float quita = std::min(14.0f, (total - 944) / a.size());
        for (float& an : w) an -= quita, total -= quita;
        static bool dicho = false;
        if (total > 952 && !dicho) VT_LOG("el pie no cabe: %.0f px, empieza por %s", total, a[0].texto.c_str()), dicho = true;
    }
    std::vector<Rotulo> r;
    float x = 952 - total;
    for (float an : w) {
        // Sin texto (L junto a R), el botón se pega a la derecha, al lado del siguiente.
        const Accion& s = a[r.size()];
        r.push_back({Rect{x, PIE_TOQUE_Y, an, 544 - PIE_TOQUE_Y}, s.texto.empty() ? x + an - ancho_boton(s.boton) : x + 11});
        x += an;
    }
    return r;
}
}  // namespace

namespace c {
uint32_t texto2, acento, brillo, barra, panel, velo, oscuro;
uint32_t sombra(uint8_t alfa) { return vt::with_alpha(sombra_, alfa); }
}  // namespace c

bool carga_recursos() {
    for (auto& t : t_fondos) t = vita2d_create_empty_texture(960, 544);
    vt::read_file("app0:assets/ondas.bin", ondas);
    t_iconos = vita2d_load_PNG_file("app0:assets/iconos.png");
    if (t_iconos) vita2d_texture_set_filters(t_iconos, SCE_GXM_TEXTURE_FILTER_LINEAR, SCE_GXM_TEXTURE_FILTER_LINEAR);
    return t_fondos[0] && t_fondos[1] && t_iconos && !ondas.empty();
}

static std::vector<Tema> temas_extra;  // se llena al arrancar, antes de que pinte nadie, y no cambia más
void pon_temas(std::vector<Tema> t) { temas_extra = std::move(t); }
int temas() { return TEMAS + (int)temas_extra.size(); }
const Tema& el_tema(int i) { return i < TEMAS ? kTemas[i] : temas_extra[i - TEMAS]; }

bool pinta_oculto(int tema) {
    vita2d_texture* t = t_fondos[!visible];
    return t && pinta_fondo(el_tema(tema), ondas, (uint32_t*)vita2d_texture_get_datap(t), vita2d_texture_get_stride(t) / 4);
}

void muestra_oculto(int tema) {
    visible = !visible;
    const Tonos s = tonos(el_tema(tema));
    sombra_ = s.sombra;
    c::texto2 = s.texto2, c::acento = s.acento, c::brillo = s.brillo, c::oscuro = s.oscuro;
    c::panel = vt::with_alpha(s.panel, 244), c::barra = c::sombra(153), c::velo = c::sombra(150);
}

void fondo() {
    if (t_fondos[visible]) vita2d_draw_texture(t_fondos[visible], 0, 0);
}

void icono(Icono i, float cx, float cy, float lado, uint32_t color) {
    if (!t_iconos) return;
    float e = lado / 64;
    vita2d_draw_texture_tint_part_scale(t_iconos, std::round(cx - lado / 2), std::round(cy - lado / 2), (i % 8) * 64.0f,
                                        (i / 8) * 64.0f, 64, 64, e, e, color);
}

void letra(float x, float y, float px, uint32_t color, const std::string& s, bool fuerte) {
    g_gfx.text(x, y, color, esc(px), s, peso(fuerte));
}
void letra_corta(float x, float y, float ancho, float px, uint32_t color, const std::string& s, bool fuerte) {
    const auto& l = g_gfx.wrap(s, ancho, esc(px), 1, peso(fuerte));  // wrap guarda el resultado
    if (!l.empty()) letra(x, y, px, color, l[0], fuerte);
}
void letra_centro(float cx, float y, float px, uint32_t color, const std::string& s, bool fuerte) {
    g_gfx.textCentered(cx, y, color, esc(px), s, peso(fuerte));
}
float parrafo(float x, float y, float ancho, float px, uint32_t color, const std::string& s, int lineas, bool fuerte) {
    return g_gfx.paragraph(x, y, ancho, color, esc(px), s, lineas, 1.0f, peso(fuerte));
}

void foco(const Rect& r, float radio) {
    float late = 0.75f + 0.25f * (float)std::sin(g_gfx.time * 3);
    for (int i = 4; i >= 1; i--)
        g_gfx.roundFrame(r.x - 3 - i * 2, r.y - 3 - i * 2, r.w + 6 + i * 4, r.h + 6 + i * 4, radio + 3 + i * 2, 2,
                         vt::with_alpha(c::brillo, (uint8_t)((5 - i) * 26 * late)));
    g_gfx.roundFrame(r.x - 3, r.y - 3, r.w + 6, r.h + 6, radio + 2, 3, c::blanco);
}

void dibuja_fallo(const Fallo& f, float cx, float cy, float ancho, bool grande) {
    const float pt = grande ? 24 : 18, pc = grande ? 18 : 15, alto = grande ? 25 : 21;
    const auto& t = g_gfx.wrap(f.titulo, ancho, esc(pt), 2, vt::W_MEDIUM);
    float y = cy - 74;
    icono(I_AVISO, cx, y + 20, 44, c::acento);
    y += 52;
    for (const std::string& l : t) letra_centro(cx, y, pt, c::blanco, l, true), y += pt * 1.35f;
    y += 6;
    for (const std::string& l : g_gfx.wrap(f.consejo, ancho, esc(pc), 4)) letra_centro(cx, y, pc, c::texto2, l), y += alto;
}

void reloj_y_bateria() {
    static int bat = 100;
    static bool carga = false;
    static std::string hora;
    static double pide = -1;
    if (g_gfx.time > pide) {
        pide = g_gfx.time + 5;
        SceDateTime t;
        if (sceRtcGetCurrentClockLocalTime(&t) >= 0) hora = vt::str_printf("%d:%02d", t.hour, t.minute);
        int b = scePowerGetBatteryLifePercent();
        if (b >= 0) bat = b;
        carga = scePowerIsBatteryCharging();
    }
    g_gfx.textRight(898, 12, c::blanco, esc(17), hora);
    g_gfx.roundFrame(908, 15, 25, 14, 3, 1.5f, c::blanco);
    g_gfx.rect(934, 19, 2, 6, c::blanco);
    g_gfx.rect(911, 18, 19 * bat / 100.0f, 8, carga ? rgba(111, 224, 176) : bat < 15 ? rgba(255, 138, 128) : c::blanco);
}

void giro(float cx, float cy) { g_gfx.spinner(cx, cy, 20, c::acento); }

void dibuja_pie(const std::vector<Accion>& a, const Input& in) {
    g_gfx.rect(0, PIE_Y, 960, 544 - PIE_Y, c::barra);
    std::vector<Rotulo> r = coloca(a);
    const float cy = PIE_Y + (544 - PIE_Y) / 2;
    for (size_t i = 0; i < a.size(); i++) {
        const Rect& z = r[i].zona;
        if (in.touching && !in.dragging && in.touchStartedIn(z.x, z.y, z.w, z.h))
            g_gfx.roundRect(z.x + 2, PIE_Y + 3, z.w - 4, 42, 6, c::elegido);
        dibuja_boton(a[i].boton, r[i].x, cy, in);
        letra(r[i].x + ancho_boton(a[i].boton) + 8, cy - 9, 17, c::blanco, a[i].texto);
    }
}

uint32_t ejecuta_pie(std::vector<Accion>& a, Input& in) {
    std::vector<Rotulo> r = coloca(a);
    for (size_t i = 0; i < a.size(); i++) {
        const Rect& z = r[i].zona;
        bool pulsa = a[i].repite ? in.repeat(a[i].boton) : in.pressed(a[i].boton);
        if (!pulsa && !in.tapIn(z.x, z.y, z.w, z.h)) continue;
        in.consume(0xFFFFFFFF);
        in.consumeTap();
        auto f = a[i].hacer;  // copia: la acción puede cerrar la pantalla dueña de la lista
        const uint32_t boton = a[i].boton;
        if (f) f();
        return boton;
    }
    return 0;
}

void miniatura(const Item& it, const Rect& r) {
    g_gfx.rect(r.x, r.y, r.w, r.h, c::velo);
    if (vita2d_texture* t = g_minis.get(it.thumbUrl())) g_gfx.imageCover(t, r.x, r.y, r.w, r.h);
    if (!it.duration.empty()) {
        float w = g_gfx.width(it.duration, esc(15), vt::W_MEDIUM) + 10;
        g_gfx.roundRect(r.x + r.w - w - 5, r.y + r.h - 27, w, 21, 3, rgba(0, 0, 0, 215));
        letra(r.x + r.w - w, r.y + r.h - 26, 15, c::blanco, it.duration, true);
    }
}

std::string datos(const Item& it) {
    std::string s = it.channel;
    for (const std::string* p : {&it.published, &it.views})
        if (!p->empty()) s += (s.empty() ? "" : " · ") + *p;
    return s;
}

Item limpia(Item it) {
    // El analizador añade " views" a lo que no reconoce, y solo reconoce el inglés. A veces YouTube manda el número solo:
    // se le pone la palabra si no trae ninguna de 4 letras o más ("59 M de vues" ya la trae; "316 mil" no).
    std::string& v = it.views;
    if (v.size() > 6 && v.compare(v.size() - 6, 6, " views") == 0) v.resize(v.size() - 6);
    int letras = 0, seguidas = 0;
    for (size_t i = 0; i < v.size(); i++) {
        const unsigned char ch = v[i];
        if (ch == 0xC2 && i + 1 < v.size() && (unsigned char)v[i + 1] == 0xA0) seguidas = 0, i++;  // espacio duro
        else seguidas = ch >= 0x80 || isalpha(ch) ? seguidas + 1 : 0;
        letras = std::max(letras, seguidas);
    }
    if (!v.empty() && letras < 4) v += std::string(" ") + tr("vistas");
    return it;
}

std::string edad(int64_t t) {
    const int64_t s = std::max<int64_t>(0, vt::unix_now() - t);
    const struct { int64_t n; const char *uno, *varios; } u[] = {
        {31536000, tr("hace %d año"), tr("hace %d años")}, {2592000, tr("hace %d mes"), tr("hace %d meses")},
        {604800, tr("hace %d semana"), tr("hace %d semanas")}, {86400, tr("hace %d día"), tr("hace %d días")},
        {3600, tr("hace %d hora"), tr("hace %d horas")}, {60, tr("hace %d minuto"), tr("hace %d minutos")}};
    for (const auto& x : u)
        if (s >= x.n) return vt::str_printf(s / x.n == 1 ? x.uno : x.varios, (int)(s / x.n));
    return tr("hace un momento");
}

std::vector<Item> limpia(const std::vector<Item>& v) {
    std::vector<Item> r;
    std::unordered_set<std::string> visto;
    for (const Item& it : v) {
        if (it.type != vt::ItemType::Video || it.shorts || it.live || it.id.empty()) continue;
        // Los directos en español no llegan marcados: su "duración" es un texto como "EN VIVO".
        if (!it.duration.empty() && vt::parse_duration(it.duration) < 0) continue;
        if (visto.insert(it.id).second) r.push_back(limpia(it));
    }
    return r;
}

// ---------------------------------------------------------------- lista

namespace {
constexpr float FILA = 64;
// Arrastre con el dedo dentro de r, sin pasarse de los extremos.
void arrastra(Input& in, const Rect& r, float& y, float alto) {
    if (in.touching && in.dragging && in.touchStartedIn(r.x, r.y, r.w, r.h)) y -= in.dy;
    y = std::max(0.0f, std::min(y, std::max(0.0f, alto - r.h)));
}
void acerca(float& y, float quiere) { y = std::fabs(quiere - y) < 1 ? quiere : y + (quiere - y) * 0.3f; }
}  // namespace

void Lista::pon(std::vector<Fila> f, int s) {
    filas = std::move(f);
    sel = std::max(0, std::min(s, (int)filas.size() - 1));
    y_ = 0;
    mueve_ = true;
}

void Lista::acepta() {
    if (sel < 0 || sel >= (int)filas.size()) return;
    auto f = filas[sel].hacer;
    if (f) f();
}

bool Lista::mueve(Input& in, const Rect& r) {
    const int n = (int)filas.size();
    if (in.repeat(vt::BTN_UP)) {
        if (sel == 0) return !in.pressed(vt::BTN_UP);
        sel--;
    }
    if (in.repeat(vt::BTN_DOWN) && sel + 1 < n) sel++;
    arrastra(in, r, y_, n * FILA);
    if (!in.touching) {
        // Con botones, la fila elegida siempre queda a la vista; con el dedo, el foco sigue a lo que se ve.
        // Se recuerda cuál manda: si dependiera de tener el botón pulsado, al soltarlo pronto el foco volvería atrás.
        if (in.held(vt::BTN_UP | vt::BTN_DOWN)) mueve_ = true;
        if (in.touchEnded) mueve_ = false;
        if (mueve_) {
            float q = std::max(std::min(y_, sel * FILA), (sel + 1) * FILA - r.h);
            acerca(y_, q);
        } else if (n > 0) {
            int a = (int)std::ceil(y_ / FILA), b = std::max(a, (int)((y_ + r.h) / FILA) - 1);
            if (sel * FILA < y_ - 1 || (sel + 1) * FILA > y_ + r.h + 1) sel = std::max(0, std::min(n - 1, sel < a ? a : b));
        }
    }
    if (in.tapIn(r.x, r.y, r.w, r.h)) {
        int i = (int)((in.tapY - r.y + y_) / FILA);
        if (i >= 0 && i < n) {
            in.consumeTap();
            sel = i;
            acepta();
        }
    }
    return true;
}

void Lista::dibuja(const Rect& r, bool con_foco) {
    g_gfx.clip(r);
    for (int i = 0; i < (int)filas.size(); i++) {
        float y = r.y + i * FILA - y_;
        if (y > r.y + r.h || y + FILA < r.y) continue;
        const Fila& f = filas[i];
        bool aqui = con_foco && i == sel;
        g_gfx.roundRect(r.x + 8, y + 4, r.w - 16, FILA - 8, 5, aqui ? c::elegido : c::boton);
        if (aqui) g_gfx.roundFrame(r.x + 8, y + 4, r.w - 16, FILA - 8, 6, 3, c::blanco);
        float der = r.x + r.w - 24;
        if (f.marcada) {
            icono(I_MARCADO, der - 12, y + FILA / 2, 28, c::acento);
            der -= 34;
        }
        float wv = f.valor.empty() ? 0 : std::min(r.w * 0.5f, (float)g_gfx.width(f.valor, esc(17)));
        if (wv > 0) letra_corta(der - wv, y + 21, wv + 2, 17, c::texto2, f.valor);
        letra_corta(r.x + 24, y + 19, der - wv - r.x - 36, 20, c::blanco, f.texto);
    }
    g_gfx.unclip();
    if (filas.size() * FILA > r.h) {
        float h = r.h * r.h / (filas.size() * FILA);
        g_gfx.roundRect(r.x + r.w - 5, r.y + y_ / (filas.size() * FILA) * r.h, 3, h, 1.5f, rgba(255, 255, 255, 90));
    }
}

// ---------------------------------------------------------------- cuadrícula

namespace {
constexpr float CX = 40, CW = 211, CH = 119, SEP = 12, ALTO = 188, MARGEN = 10;
}

bool Cuadricula::mueve(Input& in, const Rect& r) {
    const int n = (int)v.size();
    if (!n) return !in.pressed(vt::BTN_UP);
    bool sube = true;
    if (in.repeat(vt::BTN_LEFT) && sel > 0) sel--;
    if (in.repeat(vt::BTN_RIGHT) && sel + 1 < n) sel++;
    if (in.repeat(vt::BTN_DOWN)) {
        if (sel + 4 < n) sel += 4;
        else if (sel / 4 < (n - 1) / 4) sel = n - 1;
    }
    if (in.repeat(vt::BTN_UP)) {
        if (sel >= 4) sel -= 4;
        else sube = !in.pressed(vt::BTN_UP);
    }
    const float alto = (float)((n + 3) / 4) * ALTO + MARGEN;
    arrastra(in, r, y_, alto);
    if (!in.touching) {
        const float fila = (float)(sel / 4) * ALTO;
        const uint32_t cruz = vt::BTN_UP | vt::BTN_DOWN | vt::BTN_LEFT | vt::BTN_RIGHT;
        if (in.held(cruz)) mueve_ = true;
        if (in.touchEnded) mueve_ = false;
        if (mueve_) acerca(y_, std::max(std::min(y_, fila), fila + ALTO + MARGEN - r.h));
        else if (fila < y_ - ALTO / 2) sel = std::min(n - 1, (int)std::ceil(y_ / ALTO - 0.5f) * 4 + sel % 4);
        else if (fila + CH > y_ + r.h) sel = std::max(0, (int)((y_ + r.h - CH) / ALTO) * 4 + sel % 4);
    }
    if (in.tapIn(r.x, r.y, r.w, r.h)) {
        int col = (int)((in.tapX - CX) / (CW + SEP)), fil = (int)((in.tapY - r.y - MARGEN + y_) / ALTO);
        int i = fil * 4 + col;
        if (in.tapX >= CX && col < 4 && i >= 0 && i < n) {
            in.consumeTap();
            sel = i;
            if (abrir) abrir(i);
        }
    }
    return sube;
}

void Cuadricula::dibuja(const Rect& r, bool con_foco) {
    g_gfx.clip(r);
    for (int i = 0; i < (int)v.size(); i++) {
        float x = CX + (i % 4) * (CW + SEP), y = r.y + MARGEN + (i / 4) * ALTO - y_;
        if (y > r.y + r.h || y + ALTO < r.y) continue;
        miniatura(v[i], Rect{x, y, CW, CH});
        bool aqui = con_foco && i == sel;
        if (aqui) foco(Rect{x, y, CW, CH});
        parrafo(x, y + CH + 7, CW, 15, aqui ? c::blanco : c::texto2, v[i].title, 2, aqui);
        letra_corta(x, y + CH + 44, CW, 14, c::texto2, v[i].channel);
    }
    g_gfx.unclip();
}

}  // namespace yv
