// Teclado propio: sugerencias de YouTube mientras se escribe. Con botones o con los dos pulgares.
#include <psp2/touch.h>

#include <algorithm>
#include <cmath>

#include "app.h"
#include "core/http.h"
#include "core/util.h"
#include "sugerencias.h"

namespace yv {

using vt::g_gfx;

namespace {

constexpr int COLS = 10, FILAS = 4;
constexpr float TX = 96, TY = 64, Y0 = 220;  // cada tecla ocupa 96×64 al tocar
constexpr Rect CAMPO{12, 8, 936, 56};
constexpr size_t MAXIMO = 100;

const char* const LETRAS[FILAS][COLS] = {{"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
                                         {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p"},
                                         {"a", "s", "d", "f", "g", "h", "j", "k", "l", "ñ"},
                                         {"z", "x", "c", "v", "b", "n", "m", ",", ".", "-"}};
const char* const MAYUS[FILAS][COLS] = {{"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"},
                                        {"Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P"},
                                        {"A", "S", "D", "F", "G", "H", "J", "K", "L", "Ñ"},
                                        {"Z", "X", "C", "V", "B", "N", "M", ",", ".", "-"}};
const char* const SIGNOS[FILAS][COLS] = {{"á", "é", "í", "ó", "ú", "ü", "ç", "¿", "?", "!"},
                                         {"@", "#", "&", "%", "+", "=", "*", "/", "\\", "|"},
                                         {"(", ")", "[", "]", "\"", "'", ":", ";", "_", "~"},
                                         {"$", "€", "<", ">", "^", "¡", "·", ",", ".", "-"}};

// En portugués: ç en vez de ñ, y sus vocales con tilde, circunflejo y til a la vista.
const char* tecla(int f, int k, bool signos, bool mayus) {
    static const char* const VOCALES[COLS] = {"á", "é", "í", "ó", "ú", "ã", "õ", "â", "ê", "ô"};
    if (idioma() == PT) {
        if (signos && f == 0) return VOCALES[k];
        if (signos && f == 1 && k >= 8) return k == 8 ? "?" : "!";
        if (signos && f == 3 && k == 5) return "à";
        if (!signos && f == 2 && k == 9) return mayus ? "Ç" : "ç";
    }
    return (signos ? SIGNOS : mayus ? MAYUS : LETRAS)[f][k];
}

class Teclado : public Pantalla {
public:
    Teclado(const std::string& titulo, const std::string& texto, std::function<void(const std::string&)> listo)
        : titulo_(titulo), texto_(texto), listo_(std::move(listo)) {
        mezcla_sugerencias();
        cambio_ = texto_.empty() ? 0 : vt::monotonic_seconds();
        // Los dedos que ya estaban puestos al abrir no escriben.
        SceTouchData t{};
        sceTouchPeek(SCE_TOUCH_PORT_FRONT, &t, 1);
        for (unsigned i = 0; i < t.reportNum && i < 8; i++) dedos_.push_back(t.report[i].id);
    }

    std::vector<Accion> pie() override {
        std::vector<Accion> a;
        a.push_back({vt::BTN_CONFIRM, en_sug_ ? tr("Buscar esto") : tr("Escribir"), [this] {
                         if (en_sug_) elige(sug_);
                         else pulsa(fila_, col_);
                     }});
        a.push_back({vt::BTN_SQUARE, tr("Borrar"), [this] { borra(); }, true});
        a.push_back({vt::BTN_R, tr("Espacio"), [this] { escribe(" "); }});
        a.push_back({vt::BTN_L, tr("Mayús."), [this] {
                         mayus_ = !mayus_;
                         signos_ = false;
                     }});
        a.push_back({vt::BTN_TRIANGLE, signos_ ? tr("Letras") : tr("Signos"), [this] { signos_ = !signos_; }});
        a.push_back({vt::BTN_START, tr("Buscar"), [this] { termina(texto_); }});
        a.push_back({vt::BTN_CANCEL, tr("Cancelar"), [] { g_app->cierra_teclado(); }});
        return a;
    }

    int donde() const override { return en_sug_ ? 1000 + sug_ : fila_ * COLS + col_; }

    void mueve(Input& in) override {
        pide_si_toca();
        dedos();
        if (in.tapped)
            for (int i = 0; i < (int)sugs_.size(); i++) {
                Rect r = sitio(i);
                if (in.tapIn(r.x - 4, r.y - 4, r.w + 8, r.h + 8)) return elige(i);
            }
        const bool izq = in.repeat(vt::BTN_LEFT), der = in.repeat(vt::BTN_RIGHT), sube = in.repeat(vt::BTN_UP), baja = in.repeat(vt::BTN_DOWN);
        const int n = (int)sugs_.size();
        if (en_sug_) {
            if (izq && sug_ % 2) sug_--;
            if (der && sug_ % 2 == 0 && sug_ + 1 < n) sug_++;
            if (sube && sug_ >= 2) sug_ -= 2;
            if (baja) {
                if (sug_ + 2 < n) sug_ += 2;
                else en_sug_ = false;
            }
            return;
        }
        if (izq) col_ = (col_ + COLS - 1) % COLS;
        if (der) col_ = (col_ + 1) % COLS;
        if (baja) fila_ = std::min(fila_ + 1, FILAS - 1);
        if (sube) {
            if (fila_ > 0) fila_--;
            else if (n) {
                en_sug_ = true;
                sug_ = std::min(n - 1, (n > 2 ? 2 : 0) + (col_ >= COLS / 2));
            }
        }
    }

    void dibuja(bool con_foco) override {
        fondo();
        g_gfx.roundRect(CAMPO.x, CAMPO.y, CAMPO.w, CAMPO.h, 8, c::sombra(150));
        g_gfx.roundFrame(CAMPO.x, CAMPO.y, CAMPO.w, CAMPO.h, 8, 2, rgba(255, 255, 255, 130));
        icono(I_BUSCAR, CAMPO.x + 30, CAMPO.y + 28, 28, c::texto2);
        if (texto_.empty()) letra(CAMPO.x + 64, CAMPO.y + 17, 21, c::texto2, titulo_);
        // Si no cabe, se ve el final, que es donde se escribe.
        const float ancho = (float)g_gfx.width(texto_, 23 / 18.0f), hueco = CAMPO.w - 90;
        const float x = CAMPO.x + 60 - std::max(0.0f, ancho - hueco);
        g_gfx.clip(Rect{CAMPO.x + 56, CAMPO.y, hueco + 8, CAMPO.h});
        letra(x, CAMPO.y + 14, 23, c::blanco, texto_);
        if (std::fmod(g_gfx.time - tecleo_, 1.0) < 0.6) g_gfx.rect(x + ancho + 2, CAMPO.y + 13, 2, 30, c::acento);
        g_gfx.unclip();

        for (int i = 0; i < (int)sugs_.size(); i++) {
            const Rect r = sitio(i);
            const bool aqui = con_foco && en_sug_ && i == sug_;
            g_gfx.roundRect(r.x, r.y, r.w, r.h, 6, aqui ? c::elegido : c::sombra(130));
            if (aqui) g_gfx.roundFrame(r.x, r.y, r.w, r.h, 6, 3, c::blanco);
            icono(sugs_[i].reciente ? I_HISTORIAL : I_BUSCAR, r.x + 28, r.y + r.h / 2, 24, c::texto2);
            letra_corta(r.x + 54, r.y + 20, r.w - 68, 19, c::blanco, sugs_[i].texto);
        }

        for (int f = 0; f < FILAS; f++)
            for (int k = 0; k < COLS; k++) {
                const Rect r{k * TX + 3, Y0 + f * TY + 3, TX - 6, TY - 6};
                const bool foco_aqui = con_foco && !en_sug_ && f == fila_ && k == col_;
                const bool recien = f == ult_f_ && k == ult_k_ && g_gfx.time - tecleo_ < 0.12;
                g_gfx.roundRect(r.x, r.y, r.w, r.h, 6, foco_aqui ? c::blanco : recien ? c::acento : c::boton);
                letra_centro(r.x + r.w / 2, r.y + 14, 24, foco_aqui || recien ? c::oscuro : c::blanco, tecla(f, k, signos_, mayus_));
            }
    }

private:
    std::string titulo_, texto_;
    std::function<void(const std::string&)> listo_;
    int fila_ = 1, col_ = 4, sug_ = 0, ult_f_ = -1, ult_k_ = -1;
    bool en_sug_ = false, mayus_ = false, signos_ = false;
    double tecleo_ = 0, cambio_ = 0;  // última pulsación; último cambio sin pedir sugerencias (0: nada pendiente)
    uint32_t gen_ = 0;
    std::vector<std::string> red_;
    std::vector<Sugerencia> sugs_;
    std::vector<int> dedos_;

    static Rect sitio(int i) { return Rect{12 + (i % 2) * 472.0f, 72 + (i / 2) * 72.0f, 464, 64}; }

    void pulsa(int f, int k) {
        fila_ = f;
        col_ = k;
        en_sug_ = false;
        ult_f_ = f;
        ult_k_ = k;
        escribe(tecla(f, k, signos_, mayus_));
        if (!signos_) mayus_ = false;  // vale para una letra
    }

    void escribe(const std::string& s) {
        g_app->suena(SON_TECLA);
        tecleo_ = vt::monotonic_seconds();
        if (texto_.size() + s.size() > MAXIMO || (s == " " && (texto_.empty() || texto_.back() == ' '))) return;
        texto_ += s;
        cambia();
    }

    void borra() {
        g_app->suena(texto_.empty() ? SON_SILENCIO : SON_TECLA);
        tecleo_ = vt::monotonic_seconds();
        if (texto_.empty()) return;
        size_t n = texto_.size() - 1;
        while (n > 0 && ((unsigned char)texto_[n] & 0xC0) == 0x80) n--;  // una letra puede ser de varios bytes
        texto_.resize(n);
        cambia();
    }

    void cambia() {
        cambio_ = vt::monotonic_seconds();
        gen_++;
        if (texto_.empty()) red_.clear();
        mezcla_sugerencias();
    }

    // Mientras llega la respuesta nueva se quedan las anteriores que aún encajan con lo escrito.
    void mezcla_sugerencias() {
        const std::string q = pliega(texto_);
        std::vector<std::string> v;
        for (const std::string& s : red_)
            if (pliega(s).compare(0, q.size(), q) == 0) v.push_back(s);
        sugs_ = mezcla(texto_, g_app->store.searches, v, 4);
        if (sugs_.empty()) en_sug_ = false;
        sug_ = std::max(0, std::min(sug_, (int)sugs_.size() - 1));
    }

    void pide_si_toca() {
        if (cambio_ == 0 || g_gfx.time - cambio_ < 0.25) return;
        cambio_ = 0;
        const std::string q = vt::trim(texto_);
        if (q.empty()) return;
        struct R {
            bool ok = false;
            std::vector<std::string> v;
        };
        aparte<R>([q] {
            R r;
            const double t0 = vt::monotonic_seconds();
            vt::HttpResponse h = vt::http_get(std::string("https://suggestqueries.google.com/complete/search?client=firefox&ds=yt&oe=utf-8&hl=") + codigo() + "&q=" + vt::url_encode(q));
            r.ok = h.ok() && lee_sugerencias(h.body, r.v);
            VT_LOG("sugerencias: %d en %.0f ms%s", (int)r.v.size(), (vt::monotonic_seconds() - t0) * 1000, r.ok ? "" : ", fallo");
            return r;
        }, [this, g = gen_](R& r) {
            if (g != gen_ || !r.ok) return;
            red_ = std::move(r.v);
            sugs_ = mezcla(texto_, g_app->store.searches, red_, 4);
            if (sugs_.empty()) en_sug_ = false;
            sug_ = std::max(0, std::min(sug_, (int)sugs_.size() - 1));
        });
    }

    void elige(int i) {
        if (i >= 0 && i < (int)sugs_.size()) termina(std::string(sugs_[i].texto));
    }

    void termina(const std::string& s) {
        const std::string t = vt::trim(s);
        if (t.empty()) return g_app->niega(tr("Escribe algo para buscar"));
        g_app->suena(SON_ACEPTAR);
        auto f = listo_;
        g_app->cierra_teclado();
        if (f) f(t);
    }

    // Cada dedo escribe al apoyarse, aunque el otro aún no se haya levantado.
    void dedos() {
        SceTouchData t{};
        sceTouchPeek(SCE_TOUCH_PORT_FRONT, &t, 1);
        std::vector<int> ahora;
        for (unsigned i = 0; i < t.reportNum && i < 8; i++) {
            const int id = t.report[i].id;
            ahora.push_back(id);
            if (std::find(dedos_.begin(), dedos_.end(), id) != dedos_.end()) continue;
            const float x = t.report[i].x / 2.0f, y = t.report[i].y / 2.0f;
            const int f = (int)std::floor((y - Y0) / TY), k = (int)(x / TX);
            if (y >= Y0 && f >= 0 && f < FILAS && k >= 0 && k < COLS) pulsa(f, k);
        }
        dedos_ = ahora;
    }
};

}  // namespace

std::unique_ptr<Pantalla> crea_teclado(const std::string& titulo, const std::string& texto, std::function<void(const std::string&)> listo) {
    return std::make_unique<Teclado>(titulo, texto, std::move(listo));
}

}  // namespace yv
