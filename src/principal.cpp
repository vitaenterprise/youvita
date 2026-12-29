// Pantalla principal: Buscar, Inicio, Guardado, Historial y Ajustes.
#include <dirent.h>

#include <algorithm>
#include <cmath>

#include "app.h"
#include "importa.h"
#include "tema.h"
#include "core/foryou.h"
#include "core/util.h"

namespace yv {

using vt::g_gfx;

namespace {

enum Seccion { S_BUSCAR, S_INICIO, S_SUSCRIPCIONES, S_GUARDADO, S_HISTORIAL, S_AJUSTES, S_TOTAL };
const char* const NOMBRE[S_TOTAL] = {"Buscar", "Inicio", "Suscripciones", "Guardados", "Historial", "Ajustes"};
const Icono DIBUJO[S_TOTAL] = {I_BUSCAR, I_INICIO, I_SUSCRIPCIONES, I_GUARDADO, I_HISTORIAL, I_AJUSTES};
constexpr float COL = 118;  // ancho de cada icono de sección, también al tocar
const Rect CUERPO{0, 96, 960, 384};

struct Hilera {
    std::string titulo;
    std::vector<Item> v;
    int sel = 0;
    bool cargando = false;
};

class Principal : public Pantalla {
public:
    Principal() {
        cuad_.abrir = [this](int i) { abre(i); };
        carga_inicio();
        ajustes();
    }

    // ------------------------------------------------ entradas

    std::vector<Accion> pie() override {
        std::vector<Accion> a;
        const Item* it = elegido();
        if (iconos_) a.push_back({vt::BTN_CONFIRM, tr("Entrar"), [this] { baja(); }});
        else if (s_ == S_AJUSTES) a.push_back({vt::BTN_CONFIRM, tr("Cambiar"), [this] { lista_.acepta(); }});
        else if (s_ == S_BUSCAR && campo_) a.push_back({vt::BTN_CONFIRM, tr("Escribir"), [this] { escribe(); }});
        else if (s_ == S_BUSCAR && !buscado()) a.push_back({vt::BTN_CONFIRM, tr("Buscar"), [this] { lista_.acepta(); }});
        else if (it) a.push_back({vt::BTN_CONFIRM, tr("Ver"), [this] { abre(indice()); }});
        else if (s_ == S_INICIO && fallo()) a.push_back({vt::BTN_CONFIRM, tr("Reintentar"), [this] { carga_inicio(); }});
        if (s_ == S_BUSCAR && buscado() && !iconos_ && !error_.empty()) {
            if (it) a.push_back({vt::BTN_START, tr("Cargar más"), [this] { pide_resultados(); }});
            else if (!campo_) a.push_back({vt::BTN_CONFIRM, tr("Reintentar"), [this] { pide_resultados(); }});
        }
        if (s_ == S_SUSCRIPCIONES && !iconos_ && !it && !error_subs_.empty() && !faltan_subs_)
            a.push_back({vt::BTN_CONFIRM, tr("Reintentar"), [this] { carga_subs(); }});
        if (s_ == S_BUSCAR && buscado() && !iconos_)
            a.push_back({vt::BTN_CANCEL, tr("Borrar búsqueda"), [this] { limpia_busqueda(); }});
        if (s_ != S_BUSCAR || !campo_ || iconos_) a.push_back({vt::BTN_TRIANGLE, tr("Buscar"), [this] { busca(); }});
        if (it && !iconos_) a.push_back({vt::BTN_SQUARE, tr("Opciones"), [this] { opciones(); }});
        if (s_ == S_INICIO && !fallo() && !iconos_) a.push_back({vt::BTN_START, tr("Actualizar"), [this] { carga_inicio(); }});
        if (s_ == S_SUSCRIPCIONES && !iconos_ && !g_app->store.subs.empty())
            a.push_back({vt::BTN_START, tr("Canales"), [this] { canales(); }});
        a.push_back({vt::BTN_L, "", [this] { cambia(s_ - 1); }});
        a.push_back({vt::BTN_R, tr("Sección"), [this] { cambia(s_ + 1); }});
        return a;
    }

    // Se repite al verse esta pantalla: hacerlo mientras arranca un vídeo le daba tirones.
    void vuelve_la_red() override { repetir_ = true; }

    void repite() {
        repetir_ = false;
        // Con historial, Inicio puede enseñar solo "Seguir viendo": también cuenta como fallo.
        if (!error_inicio_.empty()) carga_inicio(true);
        if (buscado() && !error_.empty()) pide_resultados();
        if (!error_subs_.empty() && !faltan_subs_) carga_subs();
    }

    int donde() const override {
        int d = s_ == S_AJUSTES || (s_ == S_BUSCAR && !buscado()) ? lista_.sel : s_ == S_INICIO ? hil_ * 1000 : cuad_.sel;
        if (s_ == S_INICIO && hil_ < (int)hileras_.size()) d += hileras_[hil_].sel;
        return iconos_ ? -1 - s_ : d * 2 + (s_ == S_BUSCAR && campo_);
    }

    void mueve(Input& in) override {
        for (int i = 0; i < S_TOTAL; i++)
            if (in.tapIn(24 + i * COL, 0, COL, 92)) {
                in.consumeTap();
                if (i == s_ && i == S_BUSCAR) escribe();
                else cambia(i);
                return;
            }
        if (iconos_) {
            if (in.repeat(vt::BTN_LEFT)) cambia(s_ - 1);
            if (in.repeat(vt::BTN_RIGHT)) cambia(s_ + 1);
            if (in.pressed(vt::BTN_DOWN)) {
                baja();
                return;
            }
            in.consume(0xFFFFFFFF);  // los toques y arrastres del contenido siguen valiendo
        }
        if (in.tapped && in.tapY > 92) iconos_ = false;
        bool ok = true;
        if (s_ == S_INICIO) ok = mueve_inicio(in);
        else if (s_ == S_AJUSTES) ok = lista_.mueve(in, CUERPO);
        else if (s_ == S_BUSCAR) ok = mueve_buscar(in);
        else ok = cuad_.mueve(in, CUERPO);
        if (!ok) iconos_ = true;
    }

    // ------------------------------------------------ dibujo

    void dibuja(bool con_foco) override {
        if (repetir_) repite();
        fondo();
        for (int i = 0; i < S_TOTAL; i++) {
            float x = 24 + i * COL + COL / 2;
            bool e = i == s_;
            icono(DIBUJO[i], x, e ? 38 : 46, e ? 46 : 32, e ? c::blanco : c::texto2);
            if (e) letra_centro(x, 64, 17, c::blanco, tr(NOMBRE[i]), true);
            if (e && iconos_ && con_foco) {
                const float w = std::max(COL - 16, g_gfx.width(tr(NOMBRE[i]), 17 / 18.0f, vt::W_MEDIUM) + 24.0f);
                foco(Rect{x - w / 2, 10, w, 80}, 8);
            }
        }
        reloj_y_bateria();
        const bool f = con_foco && !iconos_;
        if (s_ == S_INICIO) dibuja_inicio(f);
        else if (s_ == S_AJUSTES) lista_.dibuja(CUERPO, f);
        else if (s_ == S_BUSCAR) dibuja_buscar(f);
        else {
            if (cuad_.v.empty() && s_ == S_SUSCRIPCIONES) {
                if (faltan_subs_ > 0) giro(480, 280);
                else if (g_app->store.subs.empty())
                    vacio(tr("Aún no sigues ningún canal"), tr("Pulsa □ sobre un vídeo, elige Ir al canal y suscríbete. No hace falta cuenta."));
                else if (error_subs_.empty()) vacio(tr("Tus canales no tienen vídeos"), tr("Cuando publiquen algo, saldrá aquí."));
                else dibuja_fallo(error_subs_, 480, 280, 640);
            } else if (cuad_.v.empty())
                vacio(s_ == S_GUARDADO ? tr("Aún no guardas ningún vídeo") : tr("Aún no ves ningún vídeo"),
                      s_ == S_GUARDADO ? tr("Pulsa □ sobre un vídeo y elige Guardar para después.") : tr("Aquí aparecerá lo que veas en esta consola."));
            cuad_.dibuja(CUERPO, f);
        }
    }

    // ------------------------------------------------ desde fuera

    void suscripciones() {
        cambia(S_SUSCRIPCIONES);
        baja();
    }

    void busca() {
        cambia(S_BUSCAR);
        campo_ = true;
        iconos_ = false;
        escribe();
    }

    void plugins_cambian(bool panel, int sel) {
        if (s_ == S_AJUSTES) ajustes();
        if (panel) panel_plugins(sel);
    }

    void busca_esto(const std::string& q) {
        cambia(S_BUSCAR);
        lanza(q);
    }

    // Lo guardado y el historial no se filtran: lo eligió la persona.
    void quita_ocultos() override {
        if (s_ == S_BUSCAR || s_ == S_SUSCRIPCIONES) quita_de_cuadricula();
        refresca();
    }

    void refresca() {
        for (Hilera& h : hileras_) {
            h.v.erase(std::remove_if(h.v.begin(), h.v.end(), [](const Item& i) { return g_app->oculto(i); }), h.v.end());
            h.sel = std::max(0, std::min(h.sel, (int)h.v.size() - 1));
        }
        seguir_viendo();
        if (s_ == S_GUARDADO || s_ == S_HISTORIAL) llena_cuadricula(false);
        if (s_ == S_SUSCRIPCIONES && clave_subs() != clave_subs_) carga_subs();
    }

private:
    int s_ = S_INICIO;
    bool iconos_ = false;
    std::vector<Hilera> hileras_;
    int hil_ = 0;
    bool tocado_ = false, repetir_ = false;
    double pedido_ = 0;
    uint32_t gen_ = 0;
    Cuadricula cuad_;
    Lista lista_;
    std::string consulta_, continua_;
    Fallo error_, error_inicio_, error_subs_;  // de la búsqueda, de Inicio y de los canales
    bool campo_ = true, buscando_ = false;
    uint32_t gen_busca_ = 0;

    bool buscado() const { return !consulta_.empty(); }

    void cambia(int n) {
        n = (n + S_TOTAL) % S_TOTAL;
        if (n == s_) return;
        s_ = n;
        if (s_ == S_BUSCAR) limpia_busqueda();
        else if (s_ == S_AJUSTES) ajustes();
        else if (s_ != S_INICIO) llena_cuadricula(true);
    }

    void baja() {
        iconos_ = false;
        if (s_ == S_BUSCAR) campo_ = true;
    }

    void pon_subs() {
        cuad_.v = de_subs_;
        quita_de_cuadricula();
        g_app->filtra(cuad_.v);
    }

    void quita_de_cuadricula() {
        cuad_.v.erase(std::remove_if(cuad_.v.begin(), cuad_.v.end(), [](const Item& i) { return g_app->oculto(i); }), cuad_.v.end());
        cuad_.sel = std::max(0, std::min(cuad_.sel, (int)cuad_.v.size() - 1));
    }

    void llena_cuadricula(bool arriba) {
        cuad_.v.clear();
        if (s_ == S_SUSCRIPCIONES) {
            if (clave_subs() != clave_subs_ || g_gfx.time - hora_subs_ > 600) carga_subs();
            else pon_subs();
        } else if (s_ == S_GUARDADO) cuad_.v = g_app->store.watchLater;
        else
            for (const auto& h : g_app->store.history) cuad_.v.push_back(h.item);
        if (arriba) cuad_.al_principio();
        cuad_.sel = std::max(0, std::min(cuad_.sel, (int)cuad_.v.size() - 1));
    }

    int indice() const { return s_ == S_INICIO ? (hil_ < (int)hileras_.size() ? hileras_[hil_].sel : 0) : cuad_.sel; }
    const std::vector<Item>* videos() const {
        if (s_ == S_INICIO) return hil_ < (int)hileras_.size() ? &hileras_[hil_].v : nullptr;
        if (s_ == S_AJUSTES || (s_ == S_BUSCAR && (campo_ || !buscado()))) return nullptr;
        return &cuad_.v;
    }
    const Item* elegido() const {
        const auto* v = videos();
        int i = indice();
        return v && i >= 0 && i < (int)v->size() ? &(*v)[i] : nullptr;
    }
    void abre(int i) {
        const std::vector<Item>* v = s_ == S_INICIO ? videos() : &cuad_.v;
        if (!v || i < 0 || i >= (int)v->size()) return;
        g_app->ver(*v, i, s_ == S_INICIO ? hileras_[hil_].titulo : tr(NOMBRE[s_]));
    }

    void opciones() {
        const Item* it = elegido();
        if (!it) return;
        std::vector<Fila> f;
        if (s_ == S_HISTORIAL)
            f.push_back({tr("Quitar del historial"), "", [this, id = it->id] {
                             g_app->store.removeHistory(id);
                             g_app->store.saveHistory();
                             refresca();
                             g_app->cierra_panel();
                         }});
        g_app->opciones_de(*it, std::move(f));
    }

    // ------------------------------------------------ suscripciones (guardadas en la consola, sin cuenta)

    std::vector<Item> de_subs_;
    std::string clave_subs_;
    double hora_subs_ = -1e9;
    double puesta_subs_ = 0;
    int faltan_subs_ = 0;
    uint32_t gen_subs_ = 0;

    static std::string clave_subs() {
        std::string k = "#";
        for (const auto& s : g_app->store.subs) k += s.id;
        return k;
    }

    struct Feed {
        std::vector<Item> v;
        std::string error;
    };

    void carga_subs() {
        clave_subs_ = clave_subs();
        hora_subs_ = puesta_subs_ = g_gfx.time;
        de_subs_.clear();
        error_subs_.clear();
        cuad_.v.clear();
        cuad_.al_principio();
        const uint32_t g = ++gen_subs_;
        faltan_subs_ = (int)g_app->store.subs.size();
        for (const auto& s : g_app->store.subs)
            aparte<Feed>([id = s.id, nombre = s.name] {
                Feed r;
                std::string& e = r.error;
                std::vector<Item> v = g_app->yt.channelRss(id, &e);
                for (Item& i : v) {
                    if (i.shorts || vt::contains(i.title, "#shorts")) continue;
                    i.published = edad(i.time);
                    i.views.clear();
                    if (i.channel.empty()) i.channel = nombre;
                    r.v.push_back(std::move(i));
                }
                VT_LOG("suscripciones: %d vídeos de un canal %s", (int)r.v.size(), e.c_str());
                return r;
            }, [this, g](Feed& r) {
                if (g != gen_subs_) return;
                // Los 120 más nuevos, siempre en orden: ordenar todo de golpe aquí se notaba en el dibujo.
                const auto nuevo = [](const Item& a, const Item& b) { return a.time > b.time; };
                for (Item& i : r.v) {
                    if (de_subs_.size() >= 120) {
                        if (i.time <= de_subs_.back().time) continue;
                        de_subs_.pop_back();
                    }
                    de_subs_.insert(std::upper_bound(de_subs_.begin(), de_subs_.end(), i, nuevo), std::move(i));
                }
                if (!r.error.empty()) error_subs_ = explica(r.error, g_app->hay_red());
                // Con muchos canales se va llenando cada 2 s, pero solo mientras no se haya movido nadie por la lista.
                const bool fin = !--faltan_subs_, toca = fin || g_gfx.time - puesta_subs_ > 2;
                if (!toca || s_ != S_SUSCRIPCIONES || cuad_.sel) return;
                puesta_subs_ = g_gfx.time;
                pon_subs();
            }, true);
    }

    void canales() {
        std::vector<Fila> f;
        for (const auto& s : g_app->store.subs)
            f.push_back({s.name, "", [s] {
                             g_app->cierra_panel();
                             g_app->canal(s.id, s.name);
                         }});
        g_app->panel(tr("Tus canales"), std::move(f));
    }

    static void vacio(const std::string& t, const std::string& d) {
        letra_centro(480, 236, 24, c::blanco, t, true);
        letra_centro(480, 272, 18, c::texto2, d);
    }

    // ------------------------------------------------ inicio

    bool fallo() const {
        for (const Hilera& h : hileras_)
            if (h.cargando || !h.v.empty()) return false;
        return true;
    }

    int vecina(int d) const {
        for (int i = hil_ + d; i >= 0 && i < (int)hileras_.size(); i += d)
            if (!hileras_[i].v.empty()) return i;
        return -1;
    }

    bool mueve_inicio(Input& in) {
        if (!tocado_) {
            // Hasta que se toque algo, la primera fila con vídeos. Se espera un poco a las de arriba.
            hil_ = 0;
            while (hil_ + 1 < (int)hileras_.size() && hileras_[hil_].v.empty() &&
                   !(hileras_[hil_].cargando && g_gfx.time - pedido_ < 4))
                hil_++;
        } else if (hileras_[hil_].v.empty()) {
            int n = vecina(1) >= 0 ? vecina(1) : vecina(-1);
            if (n >= 0) hil_ = n;
        }
        if (in.pressed(0xFFFFFFFF) || in.touchBegan) tocado_ = true;
        if (hil_ >= (int)hileras_.size()) return !in.pressed(vt::BTN_UP);
        Hilera& h = hileras_[hil_];
        int dx = 0, dy = 0;
        if (in.repeat(vt::BTN_LEFT)) dx = -1;
        if (in.repeat(vt::BTN_RIGHT)) dx = 1;
        if (in.repeat(vt::BTN_UP)) dy = -1;
        if (in.repeat(vt::BTN_DOWN)) dy = 1;
        if (in.touchEnded && in.dragging && in.startY > 92 && in.startY < PIE_TOQUE_Y) {
            float x = in.tx - in.startX, y = in.ty - in.startY;
            if (std::fabs(x) > std::fabs(y)) dx = (x < 0 ? 1 : -1) * (1 + (int)(std::fabs(x) / 250));
            else dy = y < 0 ? 1 : -1;
            if (dy < 0 && vecina(-1) < 0) dy = 0;
        }
        if (!h.v.empty()) h.sel = std::max(0, std::min(h.sel + dx, (int)h.v.size() - 1));
        if (dy) {
            int n = vecina(dy);
            if (n >= 0) hil_ = n;
            else if (dy < 0) return !in.pressed(vt::BTN_UP);
            return true;
        }
        if (!in.tapped) return true;
        if (in.tapIn(GRANDE.x, GRANDE.y, GRANDE.w, GRANDE.h)) toca(in, hil_, h.sel);
        for (int k = 0; k < 3; k++)
            if (in.tapIn(424 + k * 168, 104, 160, 90)) toca(in, hil_, h.sel + 1 + k);
        int n = vecina(1);
        for (int k = 0; k < 4 && n >= 0; k++)
            if (in.tapIn(40 + k * 223, 346, 211, 130)) toca(in, n, primera(n) + k);
        return true;
    }

    // La segunda fila enseña 4 vídeos a partir del elegido en ella.
    int primera(int n) const { return std::max(0, std::min(hileras_[n].sel, (int)hileras_[n].v.size() - 4)); }

    void toca(Input& in, int fila, int i) {
        in.consumeTap();
        if (i >= (int)hileras_[fila].v.size()) return;
        hil_ = fila;
        hileras_[fila].sel = i;
        abre(i);
    }

    static constexpr Rect GRANDE{40, 104, 368, 207};

    void dibuja_inicio(bool f) {
        if (fallo()) {
            return dibuja_fallo(error_inicio_.empty() ? explica("vacio", g_app->hay_red()) : error_inicio_, 480, 280, 640);
        }
        const Hilera& h = hileras_[hil_];
        if (h.v.empty()) {
            giro(480, 270);
            letra_centro(480, 306, 18, c::texto2, tr("Buscando vídeos…"));
            return;
        }
        const Item& it = h.v[h.sel];
        for (int k = 0; k < 3 && h.sel + 1 + k < (int)h.v.size(); k++) ficha(h.v[h.sel + 1 + k], Rect{424 + k * 168.0f, 104, 160, 90});
        ficha(it, GRANDE);
        if (f) foco(GRANDE);
        letra(424, 204, 16, c::acento, h.titulo, true);
        float y = 226 + parrafo(424, 226, 500, 23, c::blanco, it.title, 2, true);
        letra_corta(424, y + 4, 500, 16, c::texto2, datos(it));
        int n = vecina(1);
        if (n >= 0) {
            const Hilera& g = hileras_[n];
            letra(40, 321, 16, c::blanco, g.titulo, true);
            for (int k = 0, a = primera(n); k < 4 && a + k < (int)g.v.size(); k++) {
                Rect r{40 + k * 223.0f, 346, 211, 119};
                ficha(g.v[a + k], r);
                letra_corta(r.x, 472, r.w, 15, c::texto2, g.v[a + k].title);
            }
        }
        // Puntos: cuántas filas hay y en cuál estás.
        int total = 0;
        for (const Hilera& x : hileras_) total += !x.v.empty();
        float py = 290 - total * 8.0f;
        for (int i = 0; i < (int)hileras_.size(); i++) {
            if (hileras_[i].v.empty()) continue;
            g_gfx.circle(945, py, i == hil_ ? 4.5f : 3, i == hil_ ? c::blanco : rgba(255, 255, 255, 110));
            py += 16;
        }
    }

    static void ficha(const Item& it, const Rect& r) {
        miniatura(it, r);
        float v = g_app->store.watchedFraction(it.id);
        if (v > 0) {
            g_gfx.rect(r.x, r.y + r.h - 4, r.w, 4, rgba(0, 0, 0, 160));
            g_gfx.rect(r.x, r.y + r.h - 4, r.w * std::min(1.0f, v), 4, c::acento);
        }
    }

    void seguir_viendo() {
        if (hileras_.empty()) return;
        std::vector<Item> v;
        for (const auto& h : g_app->store.history) {
            float x = g_app->store.watchedFraction(h.item.id);
            if (x > 0.02f && x < 0.92f && v.size() < 20) v.push_back(h.item);
        }
        hileras_[0].v = v;
        hileras_[0].sel = std::max(0, std::min(hileras_[0].sel, (int)v.size() - 1));
    }

    // `solo_faltan`: pide las filas vacías y deja las demás, y dónde estás, como están.
    void carga_inicio(bool solo_faltan = false) {
        std::vector<FilaPlugin> mas;
        for (const Plugin& p : g_app->plugins())
            for (const FilaPlugin& f : p.filas)
                if (g_app->activo(p) && mas.size() < 6) mas.push_back(f);  // cada una es una petición al abrir
        if (hileras_.size() != 6 + mas.size()) solo_faltan = false;
        const uint32_t g = solo_faltan ? gen_ : ++gen_;
        if (!solo_faltan) hileras_.assign(6 + mas.size(), Hilera());
        error_inicio_.clear();
        const char* t[6] = {tr("Seguir viendo"), tr("Para ti"), tr("Videojuegos"), tr("Música"), tr("Noticias"), tr("Deportes")};
        for (int i = 0; i < 6; i++) hileras_[i].titulo = t[i];
        if (!solo_faltan) hil_ = 0, tocado_ = false;
        pedido_ = vt::monotonic_seconds();
        seguir_viendo();
        if (hileras_[1].v.empty() && !hileras_[1].cargando) para_ti(g);
        const char* tema[3] = {"UC-9-kyTW8ZkZNDHQJ6FgpwQ", "UCYfdidRxbB8Qhf0Nx7ioOYw", "UCEgdi0XIXXZ-qJOFPf4JSKw"};
        pide(2, g, [] { return busca_videos(tr("videojuegos"), ""); });
        for (int i = 0; i < 3; i++) pide(3 + i, g, [id = std::string(tema[i])] { return g_app->yt.topicFeed(id); });
        for (size_t i = 0; i < mas.size(); i++) {
            hileras_[6 + i].titulo = mas[i].nombre;
            pide(6 + (int)i, g, [f = mas[i]] {
                if (f.canal.empty()) return busca_videos(f.buscar, "");
                vt::ChannelPage c = g_app->yt.channel(f.canal, vt::ChannelTab::Videos, "");
                vt::Page p;
                p.error = c.error;
                for (Item& it : c.items) {
                    it.channel = c.title, it.channelId = f.canal;
                    p.items.push_back(std::move(it));
                }
                return p;
            });
        }
    }

    static vt::Page busca_videos(const std::string& q, const std::string& cont) {
        vt::SearchFilters sf;
        sf.type = 1;
        return g_app->yt.search(q, cont, cont.empty() ? vt::search_params(sf) : "");
    }

    template <class W>
    void pide(int i, uint32_t g, W w) {
        if (hileras_[i].cargando || !hileras_[i].v.empty()) return;
        hileras_[i].cargando = true;
        aparte<vt::Page>(w, [this, i, g](vt::Page& p) {
            if (g != gen_) return;
            VT_LOG("inicio: fila %d, %d vídeos %s", i, (int)p.items.size(), p.error.c_str());
            hileras_[i].cargando = false;
            hileras_[i].v = visibles(p.items);
            if (!p.error.empty()) error_inicio_ = explica(p.error, g_app->hay_red());
        });
    }

    static std::vector<Item> visibles(const std::vector<Item>& v) {
        std::vector<Item> r = limpia(v);
        r.erase(std::remove_if(r.begin(), r.end(), [](const Item& i) { return g_app->oculto(i); }), r.end());
        g_app->filtra(r);
        return r;
    }

    // Sin cuenta no hay recomendaciones: se mezclan los relacionados de lo último que se vio aquí.
    void para_ti(uint32_t g) {
        std::vector<Item> semillas = vt::for_you_seeds(g_app->store.history, g_app->store.watchLater, 0, 4);
        if (semillas.empty()) return;
        hileras_[1].cargando = true;
        auto rel = std::make_shared<std::vector<std::vector<Item>>>(semillas.size());
        auto faltan = std::make_shared<size_t>(semillas.size());
        for (size_t i = 0; i < semillas.size(); i++)
            aparte<vt::WatchInfo>([id = semillas[i].id] { return g_app->yt.next(id); }, [=, this](vt::WatchInfo& w) {
                (*rel)[i] = visibles(w.related);
                if (--*faltan || g != gen_) return;
                vt::ForYouMix m;
                m.related = std::move(*rel);
                m.exclude = vt::for_you_exclusions(g_app->store.history, g_app->store.disliked);
                hileras_[1].v = vt::blend_for_you(m, 36);
                hileras_[1].cargando = false;
            });
    }

    // ------------------------------------------------ buscar

    static constexpr Rect CAMPO{40, 100, 880, 60};
    static constexpr Rect RESULTADOS{0, 168, 960, 312}, RECIENTES{32, 168, 896, 312};

    void escribe() {
        g_app->teclado(tr("Buscar en YouTube"), consulta_, [this](const std::string& t) {
            std::string q = vt::trim(t);
            if (!q.empty()) lanza(q);
        });
    }

    void limpia_busqueda() {
        consulta_.clear();
        error_.clear();
        buscando_ = false;
        gen_busca_++;
        cuad_.v.clear();
        campo_ = true;
        std::vector<Fila> f;
        for (const std::string& q : g_app->store.searches) f.push_back({q, "", [this, q] { lanza(q); }});
        lista_.pon(std::move(f));
    }

    void lanza(const std::string& q) {
        g_app->store.addSearch(q);
        g_app->store.saveSearches();
        consulta_ = q;
        continua_.clear();
        cuad_.v.clear();
        cuad_.al_principio();
        campo_ = iconos_ = false;
        pide_resultados();
    }

    void pide_resultados() {
        buscando_ = true;
        error_.clear();
        const uint32_t g = ++gen_busca_;
        aparte<vt::Page>([q = consulta_, k = continua_] { return busca_videos(q, k); }, [this, g](vt::Page& p) {
            if (g != gen_busca_) return;
            buscando_ = false;
            error_ = explica(p.error, g_app->hay_red());
            if (p.error.empty()) continua_ = p.continuation;
            std::vector<Item> todo = cuad_.v;
            todo.insert(todo.end(), p.items.begin(), p.items.end());
            cuad_.v = limpia(todo);
            quita_ocultos();
            g_app->filtra(cuad_.v);
            VT_LOG("buscar: %d vídeos %s", (int)cuad_.v.size(), p.error.c_str());
        });
    }

    bool mueve_buscar(Input& in) {
        if (in.tapIn(CAMPO.x, CAMPO.y - 4, CAMPO.w, 68)) {
            in.consumeTap();
            campo_ = true;
            escribe();
            return true;
        }
        const bool hay = buscado() ? !cuad_.v.empty() : !lista_.filas.empty();
        if (campo_) {
            if (in.pressed(vt::BTN_UP)) return false;
            if (in.pressed(vt::BTN_DOWN) && hay) campo_ = false;
            in.consume(0xFFFFFFFF);
        }
        if (in.tapIn(RESULTADOS.x, RESULTADOS.y, RESULTADOS.w, RESULTADOS.h) && hay) campo_ = false;
        bool ok = buscado() ? cuad_.mueve(in, RESULTADOS) : lista_.mueve(in, RECIENTES);
        if (!ok) campo_ = true;
        if (buscado() && !buscando_ && error_.empty() && !continua_.empty() && !cuad_.v.empty() && cuad_.cerca_del_final())
            pide_resultados();
        return true;
    }

    void dibuja_buscar(bool f) {
        g_gfx.roundRect(CAMPO.x, CAMPO.y, CAMPO.w, CAMPO.h, 8, c::boton);
        if (f && campo_) foco(CAMPO, 8);
        icono(I_BUSCAR, CAMPO.x + 32, CAMPO.y + 30, 30, c::texto2);
        letra_corta(CAMPO.x + 62, CAMPO.y + 16, CAMPO.w - 90, 23, buscado() ? c::blanco : c::texto2,
                    buscado() ? consulta_ : tr("Escribe qué quieres ver"));
        if (!buscado()) {
            lista_.dibuja(RECIENTES, f && !campo_);
        } else if (cuad_.v.empty()) {
            if (buscando_) giro(480, 300);
            else if (error_.empty()) vacio(tr("Sin resultados"), tr("Prueba con otras palabras."));
            else dibuja_fallo(error_, 480, 320, 640);
        } else {
            cuad_.dibuja(RESULTADOS, f && !campo_);
        }
    }

    // ------------------------------------------------ ajustes

    // Lo que ya vino de YouTube está en el idioma anterior: se vuelve a pedir.
    void cambia_lengua() {
        consulta_.clear();
        error_.clear();
        buscando_ = false;
        gen_busca_++;
        carga_inicio();
        clave_subs_.clear();
    }

    void guarda_ajustes() {
        g_app->store.saveSettings();
        ajustes();
    }

    void ajustes() {
        auto& a = g_app->store.settings;
        const int sel = lista_.sel;
        const bool ya = s_ == S_AJUSTES && lista_.filas.size() == 11;
        std::vector<Fila> f;
        f.push_back({tr("Calidad"), vt::str_printf("%dp", a.maxHeight), [this, &a] {
                         std::vector<Fila> q;
                         int s = 0;
                         for (int h : {720, 480, 360, 240}) {
                             if (h == a.maxHeight) s = (int)q.size();
                             q.push_back({vt::str_printf("%dp", h), h == 720 ? tr("60 fps, más datos") : h == 480 ? tr("Recomendada") : "",
                                          [this, h] {
                                              g_app->store.settings.maxHeight = h;
                                              guarda_ajustes();
                                              g_app->cierra_panel();
                                          },
                                          h == a.maxHeight});
                         }
                         g_app->panel(tr("Calidad"), std::move(q), s);
                     }});
        f.push_back({tr("Al terminar un vídeo"), a.autoplay ? tr("Ver el siguiente") : tr("Parar"), [this, &a] {
                         a.autoplay = !a.autoplay;
                         guarda_ajustes();
                     }});
        f.push_back({tr("Seguir donde lo dejaste"), a.rememberPosition ? tr("Sí") : tr("No"), [this, &a] {
                         a.rememberPosition = !a.rememberPosition;
                         guarda_ajustes();
                     }});
        f.push_back({tr("Subtítulos en tu idioma si los hay"), a.captions ? tr("Sí") : tr("No"), [this, &a] {
                         a.captions = !a.captions;
                         guarda_ajustes();
                     }});
        const bool fijo = a.color >= 1 && a.color <= TEMAS;
        std::string color_plugin, idioma_plugin;  // el elegido, si su plugin sigue activo
        int activos = 0;
        for (const Plugin& p : g_app->plugins()) {
            if (!g_app->activo(p)) continue;
            activos++;
            for (size_t k = 0; k < p.colores.size(); k++)
                if (a.colorPlugin == p.id + "/" + std::to_string(k)) color_plugin = p.colores[k].nombre;
            if (!p.idioma.empty() && a.languagePlugin == p.id) idioma_plugin = p.idioma;
        }
        f.push_back({tr("Color"), !color_plugin.empty() ? color_plugin : fijo ? tr(kTemas[a.color - 1].nombre) : tr("Según el mes"), [this, &a, de_plugin = !color_plugin.empty()] {
                         auto pon = [this](int n, std::string clave = "") {
                             return [this, n, clave] {
                                 g_app->store.settings.color = n;
                                 g_app->store.settings.colorPlugin = clave;
                                 guarda_ajustes();
                                 g_app->color();
                                 g_app->cierra_panel();
                             };
                         };
                         std::vector<Fila> q = {{tr("Según el mes"), "", pon(0), !de_plugin && a.color == 0}};
                         for (int i = 0; i < TEMAS; i++) q.push_back({tr(kTemas[i].nombre), tr(kTemas[i].mes), pon(i + 1), !de_plugin && a.color == i + 1});
                         int sel = a.color;
                         for (const Plugin& p : g_app->plugins())
                             for (size_t k = 0; g_app->activo(p) && k < p.colores.size(); k++) {
                                 const std::string clave = p.id + "/" + std::to_string(k);
                                 if (de_plugin && a.colorPlugin == clave) sel = (int)q.size();
                                 q.push_back({p.colores[k].nombre, p.nombre, pon(0, clave), de_plugin && a.colorPlugin == clave});
                             }
                         g_app->panel(tr("Color"), std::move(q), sel);
                     }});
        const char* const lenguas[] = {tr("Según la consola"), "Español", "English", "Português"};  // cada uno en el suyo
        const int cual = a.language >= 0 && a.language <= IDIOMAS ? a.language : 0;
        f.push_back({tr("Idioma"), idioma_plugin.empty() ? lenguas[cual] : idioma_plugin, [this, lenguas, cual, propio = idioma_plugin.empty()] {
                         auto pon = [this](int i, std::string plugin) {
                             return [this, i, plugin] {
                                 g_app->store.settings.language = i;
                                 g_app->store.settings.languagePlugin = plugin;
                                 g_app->cierra_panel();
                                 if (g_app->pon_lengua()) cambia_lengua();
                                 guarda_ajustes();
                             };
                         };
                         std::vector<Fila> q;
                         int sel = cual;
                         for (int i = 0; i <= IDIOMAS; i++) q.push_back({lenguas[i], "", pon(i, ""), propio && i == cual});
                         for (const Plugin& p : g_app->plugins()) {
                             if (p.idioma.empty() || !g_app->activo(p)) continue;
                             const bool es = !propio && g_app->store.settings.languagePlugin == p.id;
                             if (es) sel = (int)q.size();
                             q.push_back({p.idioma, p.nombre, pon(0, p.id), es});
                         }
                         g_app->panel(tr("Idioma"), std::move(q), sel);
                     }});
        f.push_back({tr("Sonidos"), a.soundSet == 1 ? "PS Vita" : a.soundSet == 2 ? "YouVita" : tr("No"), [this, &a] {
                         a.soundSet = (a.soundSet + 1) % 3;
                         guarda_ajustes();
                     }});
        f.push_back({tr("Teclado"), a.nativeKeyboard ? tr("El de la consola") : tr("YouVita, con sugerencias"), [this, &a] {
                         a.nativeKeyboard = !a.nativeKeyboard;
                         guarda_ajustes();
                     }});
        const int hay = (int)g_app->plugins().size();
        f.push_back({tr("Plugins"), hay ? vt::str_printf(tr("%d de %d activos"), activos, hay) : tr("Ninguno"), [this] { panel_plugins(0); }});
        f.push_back({tr("Importar suscripciones"), vt::str_printf("%d", (int)g_app->store.subs.size()), [this] { importa(); }});
        f.push_back({tr("Borrar historial"), g_app->store.history.size() == 1 ? tr("1 vídeo") : vt::str_printf(tr("%d vídeos"), (int)g_app->store.history.size()), [this] {
                         confirma(tr("¿Borrar todo el historial?"), [this] {
                             g_app->store.clearHistory();
                             g_app->store.saveHistory();
                             refresca();
                         });
                     }});
        f.push_back({tr("Borrar búsquedas recientes"), vt::str_printf("%d", (int)g_app->store.searches.size()), [this] {
                         confirma(tr("¿Borrar las búsquedas?"), [] {
                             g_app->store.clearSearches();
                             g_app->store.saveSearches();
                         });
                     }});
        f.push_back({tr("Acerca de YouVita"), VERSION, [] {
                         std::vector<Fila> q;
                         auto dice = [&q](const std::string& a, const std::string& b) { q.push_back({a, b, [] {}}); };
                         dice(tr("Versión"), VERSION);
                         dice(tr("Motor de vídeo"), "VivoTube (MIT)");
                         dice(tr("Motor de plugins"), "QuickJS-ng (MIT)");
                         dice("SponsorBlock", "sponsor.ajay.app");
                         dice(tr("Letras y emojis"), "Roboto, Noto, Twemoji");
                         dice(tr("Todas las licencias"), "assets/licencias.txt");
                         dice(tr("Sin relación con"), "Google, Sony");
                         g_app->panel(tr("Acerca de YouVita"), std::move(q));
                     }});
        if (ya) lista_.filas = std::move(f), lista_.sel = sel;
        else lista_.pon(std::move(f));
    }

    // Busca el archivo exportado en la carpeta de la app y pregunta antes de añadir nada.
    void importa() {
        using Canales = std::vector<std::pair<std::string, std::string>>;
        aparte<Canales>([] {
            Canales v;
            const std::string carpeta = "ux0:data/youvita/";
            if (DIR* d = opendir(carpeta.c_str())) {
                while (dirent* e = readdir(d)) {
                    std::string n = e->d_name;
                    for (char& c : n) c = (char)tolower((unsigned char)c);
                    if (n == "subscriptions.json" || (n.find("subscri") == std::string::npos && n.find("suscri") == std::string::npos && n.find("inscri") == std::string::npos)) continue;
                    std::string t;
                    if (vt::read_file(carpeta + e->d_name, t) && t.size() < (2 << 20))
                        for (auto& c : lee_suscripciones(t)) v.push_back(std::move(c));
                }
                closedir(d);
            }
            return v;
        }, [this](Canales& v) {
            Canales nuevos;
            for (auto& c : v)
                if (!g_app->store.isSubscribed(c.first)) nuevos.push_back(std::move(c));
            std::vector<Fila> q;
            if (nuevos.empty()) {
                if (v.empty()) {
                    q.push_back({tr("Copia aquí el archivo"), "ux0:data/youvita", [] {}});
                    q.push_back({"YouTube", "subscriptions.csv", [] {}});
                    q.push_back({"NewPipe", "*subscriptions*.json", [] {}});
                } else q.push_back({tr("Ya sigues todos esos canales"), "", [] {}});
                q.push_back({tr("Cerrar"), "", [] { g_app->cierra_panel(); }});
                const int cerrar = (int)q.size() - 1;
                return g_app->panel(tr("Importar suscripciones"), std::move(q), cerrar);
            }
            const std::string titulo = vt::str_printf(tr("¿Seguir estos %d canales?"), (int)nuevos.size());
            q.push_back({tr("No, volver"), "", [] { g_app->cierra_panel(); }});
            q.push_back({tr("Sí, seguirlos"), "", [this, nuevos] {
                             auto& s = g_app->store.subs;
                             for (const auto& c : nuevos) s.push_back({c.first, c.second, ""});
                             std::sort(s.begin(), s.end(), [](const vt::Subscription& a, const vt::Subscription& b) { return a.name < b.name; });
                             g_app->store.saveSubs();
                             g_app->cierra_panel();
                             g_app->aviso(vt::str_printf(tr("Ahora sigues %d canales"), (int)s.size()));
                             if (s_ == S_AJUSTES) ajustes();
                         }});
            for (const auto& c : nuevos) q.push_back({c.second, "", [] {}});
            g_app->panel(titulo, std::move(q));
        });
    }

    // Antes de activar un plugin con código se enseña lo que podrá hacer.
    void pide_permiso(int i) {
        const Plugin& p = g_app->plugins()[i];
        std::vector<Fila> q;
        auto dice = [&q](const std::string& a, const std::string& b) { q.push_back({a, b, [] {}}); };
        for (const std::string& d : p.permisos.dominios) dice(tr("Se conecta a"), d);
        if (p.permisos.saltar) dice(tr("Vídeo que abres"), tr("Lo ve y salta partes"));
        if (p.permisos.filtrar) dice(tr("Listas de vídeos"), tr("Las ve y quita vídeos"));
        if (p.permisos.menu) dice(tr("Menú □"), tr("Añade opciones"));
        const int no = (int)q.size();
        q.push_back({tr("No, volver"), "", [this, i] { panel_plugins(i); }});
        q.push_back({tr("Sí, activar"), "", [this, i] {
                         const Plugin& p = g_app->plugins()[i];
                         g_app->alterna_plugin(p);
                         if (!p.filas.empty() || p.permisos.filtrar) carga_inicio();
                         ajustes();
                         panel_plugins(i);
                     }});
        g_app->panel(vt::str_printf(tr("¿Activar %s?"), p.nombre.c_str()), std::move(q), no);
    }

    void panel_plugins(int sel) {
        const auto& v = g_app->plugins();
        if (v.empty()) return g_app->aviso(tr("Copia plugins en ux0:data/youvita/plugins y abre YouVita otra vez"));
        std::vector<Fila> q;
        for (int i = 0; i < (int)v.size(); i++)
            q.push_back({v[i].nombre, !v[i].fallo.empty() ? tr("Con fallos") : g_app->activo(v[i]) ? tr("Sí") : tr("No"), [this, i] {
                             const Plugin& p = g_app->plugins()[i];
                             if (!p.codigo.empty() && !g_app->activo(p)) return pide_permiso(i);
                             g_app->alterna_plugin(p);
                             if (!p.fallo.empty()) return;
                             if (!p.idioma.empty() && g_app->pon_lengua()) cambia_lengua();
                             else if (!p.filas.empty() || p.permisos.filtrar) carga_inicio();
                             ajustes();
                             panel_plugins(i);
                         }});
        g_app->panel(tr("Plugins"), std::move(q), sel);
    }

    void confirma(const std::string& t, std::function<void()> si) {
        g_app->panel(t, {{tr("No, volver"), "", [] { g_app->cierra_panel(); }}, {tr("Sí, borrar"), "", [this, si] {
                                                                                si();
                                                                                ajustes();
                                                                                g_app->cierra_panel();
                                                                                g_app->aviso(tr("Borrado"));
                                                                            }}});
    }
};

constexpr Rect Principal::GRANDE, Principal::CAMPO, Principal::RESULTADOS, Principal::RECIENTES;

}  // namespace

std::unique_ptr<Pantalla> crea_principal() { return std::make_unique<Principal>(); }
void principal_busca(Pantalla* p) { static_cast<Principal*>(p)->busca(); }
void principal_busca_esto(Pantalla* p, const std::string& q) { static_cast<Principal*>(p)->busca_esto(q); }
void principal_suscripciones(Pantalla* p) { static_cast<Principal*>(p)->suscripciones(); }
void principal_plugins(Pantalla* p, bool panel, int sel) { static_cast<Principal*>(p)->plugins_cambian(panel, sel); }
void principal_refresca(Pantalla* p) { static_cast<Principal*>(p)->refresca(); }

}  // namespace yv
