// Pantalla "Ver": la lista a la izquierda y el vídeo a la derecha, o el vídeo a pantalla completa.
#include <algorithm>
#include <cmath>
#include <set>

#include "app.h"
#include "comentarios.h"
#include "core/captions.h"
#include "core/parse.h"
#include "core/util.h"
#include "vita/player.h"

namespace yv {

using vt::BTN_CANCEL;
using vt::BTN_CONFIRM;
using vt::g_gfx;
using vt::Player;

namespace {

constexpr Rect VIDEO{360, 40, 560, 315}, TODO{0, 0, 960, 544}, LISTA{16, 40, 328, 436}, LINEA{0, 400, 960, 80};
constexpr float FILA = 72, X0 = 96, X1 = 864;  // extremos de la línea de tiempo
constexpr int BOTONES = 6;
constexpr Rect boton(int i) { return Rect{360 + i * 94.0f, 410, 90, 64}; }

double g_velocidad = 1;

// Calidad con su nombre habitual: un vídeo panorámico de 854×450 es "480p".
int calidad(const vt::Format& f) {
    const int lado = std::max(std::min(f.width, f.height), std::max(f.width, f.height) * 9 / 16);
    for (int n : {144, 240, 360, 480})
        if (lado <= n + 8) return n;
    return 720;
}

class Ver : public Pantalla {
public:
    Ver(const std::vector<Item>& l, int i, const std::string& origen) : lista_(l), origen_(origen) { abre(i); }
    ~Ver() override { para(); }

    // ------------------------------------------------ entradas

    std::vector<Accion> pie() override {
        std::vector<Accion> a;
        if (sigue_en_ > 0) {
            a.push_back({BTN_CONFIRM, tr("Ver ya"), [this] { abre(i_ + 1); }});
            a.push_back({BTN_CANCEL, tr("Cancelar"), [this] { sigue_en_ = 0; }});
            return a;
        }
        const bool en_comentarios = !completa_ && coment_ && zona_ == Z_LISTA;
        if (!error_.empty() && !en_comentarios) {
            // Sin vídeo, la lista y los botones siguen sirviendo.
            if (!completa_ && zona_ == Z_LISTA) a.push_back({BTN_CONFIRM, tr("Ver este"), [this] { elige(cursor_); }});
            else if (!completa_ && zona_ == Z_BOTONES) a.push_back({BTN_CONFIRM, tr("Elegir"), [this] { acciona(boton_); }});
            else if (error_.reintentar) a.push_back({vt::BTN_CONFIRM, tr("Reintentar"), [this] { pide(donde_); }});
            if (error_.reintentar && !info_.formats.empty()) a.push_back({vt::BTN_SQUARE, tr("Otra calidad"), [this] { calidades(); }});
            if (i_ + 1 < (int)lista_.size()) a.push_back({vt::BTN_R, tr("Siguiente"), [this] { abre(i_ + 1); }});
            a.push_back({BTN_CANCEL, tr("Volver"), [] { g_app->cierra_ver(); }});
            return a;
        }
        const char* pausa = fin() ? tr("Repetir") : jug_ && jug_->paused() ? tr("Seguir") : tr("Pausa");
        if (completa_) {
            a.push_back({BTN_CONFIRM, pausa, [this] { pausa_(); }});
            a.push_back({vt::BTN_L, "−10 s", [this] { salta(-10); }, true});
            a.push_back({vt::BTN_R, "+10 s", [this] { salta(10); }, true});
            a.push_back({vt::BTN_SQUARE, tr("Opciones"), [this] { opciones(); }});
            a.push_back({BTN_CANCEL, tr("Salir de pantalla completa"), [this] { completa_ = false; }});
            return a;
        }
        if (en_comentarios) {
            if (coment_->fallo()) a.push_back({vt::BTN_CONFIRM, tr("Reintentar"), [this] { coment_->reintenta(); }});
            else if (coment_->se_abre()) a.push_back({BTN_CONFIRM, tr("Abrir"), [this] { coment_->abre(); }});
            if (error_.empty()) a.push_back({vt::BTN_START, pausa, [this] { pausa_(); }});
            a.push_back({vt::BTN_SQUARE, tr("Opciones"), [this] { opciones(); }});
            a.push_back({BTN_CANCEL, coment_->dentro() ? tr("Volver a comentarios") : tr("Cerrar comentarios"), [this] {
                             if (!coment_->vuelve()) alterna_comentarios();
                         }});
            return a;
        }
        if (zona_ == Z_LISTA) a.push_back({BTN_CONFIRM, tr("Ver este"), [this] { elige(cursor_); }});
        else if (zona_ == Z_BOTONES) a.push_back({BTN_CONFIRM, tr("Elegir"), [this] { acciona(boton_); }});
        else a.push_back({BTN_CONFIRM, tr("Pantalla completa"), [this] { amplia(); }});
        a.push_back({vt::BTN_START, pausa, [this] { pausa_(); }});
        a.push_back({vt::BTN_SQUARE, tr("Opciones"), [this] { opciones(); }});
        a.push_back({vt::BTN_TRIANGLE, tr("Buscar"), [] { g_app->busca(); }});
        a.push_back({vt::BTN_L, "", [this] { abre(i_ - 1); }});
        a.push_back({vt::BTN_R, tr("Vídeo"), [this] { abre(i_ + 1); }});
        a.push_back({BTN_CANCEL, tr("Volver"), [] { g_app->cierra_ver(); }});
        return a;
    }

    // Al volver, la red y el decodificador pueden haberse perdido: se permite otro rescate automático.
    void al_volver() override {
        rescate_ = false;
        visto_ = g_gfx.time;
    }

    void vuelve_la_red() override {
        rescate_ = false;
        if (!error_.empty() && error_.reintentar) pide(donde_);
        if (coment_) coment_->reintenta();
        else if (!sabe_coment_ && !pidiendo_coment_) pide_comentarios();
    }

    bool pie_visible() const override { return !completa_ || controles(); }

    void mueve(Input& in) override {
        if (sigue_en_ > 0) return;
        if (completa_) return mueve_completa(in);

        const int n = (int)lista_.size();
        if (coment_) {
            if (in.touchStartedIn(LISTA.x, LISTA.y, LISTA.w, LISTA.h) && in.tapped) zona_ = Z_LISTA;
            coment_->mueve(in, LISTA, zona_ == Z_LISTA);
        } else if (in.touching && in.dragging && in.touchStartedIn(LISTA.x, LISTA.y, LISTA.w, LISTA.h)) {
            y_ -= in.dy;
            suelta_ = true;
        }
        if (!coment_ && in.tapIn(LISTA.x, LISTA.y, LISTA.w, LISTA.h)) {
            int k = (int)((in.tapY - LISTA.y + y_) / FILA);
            if (k >= 0 && k < n) elige(k);
            return;
        }
        if (in.tapIn(VIDEO.x, VIDEO.y, VIDEO.w, VIDEO.h) && error_.empty()) return amplia();
        for (int b = 0; b < BOTONES; b++)
            if (in.tapIn(boton(b).x, boton(b).y, boton(b).w, boton(b).h)) {
                zona_ = Z_BOTONES;
                boton_ = b;
                return acciona(b);
            }

        const bool izq = in.repeat(vt::BTN_LEFT), der = in.repeat(vt::BTN_RIGHT), sube = in.repeat(vt::BTN_UP), baja = in.repeat(vt::BTN_DOWN);
        if (izq || der || sube || baja) suelta_ = false;
        if (zona_ == Z_LISTA) {
            if (!coment_ && sube && cursor_ > 0) cursor_--;
            if (!coment_ && baja && cursor_ + 1 < n) cursor_++;
            if (der) zona_ = Z_VIDEO;
        } else if (zona_ == Z_VIDEO) {
            if (izq) a_lista();
            if (baja) zona_ = Z_BOTONES;
        } else {
            if (sube) zona_ = Z_VIDEO;
            if (der && boton_ < BOTONES - 1) boton_++;
            if (izq && boton_ == 0) a_lista();
            else if (izq) boton_--;
        }
    }

    // ------------------------------------------------ dibujo

    void dibuja(bool con_foco) override {
        avanza();
        const double ahora = g_gfx.time;
        if (completa_) {
            if (jug_) jug_->draw(TODO.x, TODO.y, TODO.w, TODO.h);
            subtitulos(TODO, controles() ? 392 : 520, 25);
            if (controles()) {
                g_gfx.vgradient(0, 0, 960, 100, c::sombra(210), c::sombra(0));
                g_gfx.vgradient(0, 380, 960, PIE_Y - 380, c::sombra(0), c::sombra(200));
                letra_corta(24, 14, 760, 21, c::blanco, item().title, true);
                letra_corta(24, 42, 760, 16, c::texto2, datos(item()));
                reloj_y_bateria();
                linea_de_tiempo();
            }
            estado(TODO);
        } else {
            fondo();
            letra_corta(24, 12, 320, 17, c::blanco, coment_ ? coment_->titulo() : origen_, true);
            reloj_y_bateria();
            if (coment_) coment_->dibuja(LISTA, con_foco && zona_ == Z_LISTA);
            else dibuja_lista(con_foco && zona_ == Z_LISTA);
            g_gfx.rect(VIDEO.x, VIDEO.y, VIDEO.w, VIDEO.h, c::negro);
            if (jug_) jug_->draw(VIDEO.x, VIDEO.y, VIDEO.w, VIDEO.h);
            subtitulos(VIDEO, VIDEO.y + VIDEO.h - 14, 16);
            estado(VIDEO);
            if (duracion() > 0) {
                g_gfx.rect(VIDEO.x, VIDEO.y + VIDEO.h - 5, VIDEO.w, 5, rgba(255, 255, 255, 70));
                g_gfx.rect(VIDEO.x, VIDEO.y + VIDEO.h - 5, VIDEO.w * (float)std::min(1.0, posicion() / duracion()), 5, c::acento);
            }
            if (con_foco && zona_ == Z_VIDEO) foco(VIDEO);
            letra_corta(VIDEO.x, 364, VIDEO.w, 18, c::blanco, item().title, true);
            letra_corta(VIDEO.x, 387, VIDEO.w - 130, 15, c::texto2, datos(item()));
            if (duracion() > 0) g_gfx.textRight(VIDEO.x + VIDEO.w, 387, c::texto2, 15 / 18.0f, tiempo(posicion()) + " / " + tiempo(duracion()));
            const bool guardado = g_app->store.inWatchLater(item().id), parado = !jug_ || jug_->paused();
            const Icono ic[BOTONES] = {I_AMPLIAR, parado ? I_PLAY : I_PAUSA, guardado ? I_MARCADO : I_GUARDADO, I_COMENTARIOS, I_CANAL, I_AJUSTES};
            const char* tx[BOTONES] = {tr("Ampliar"), parado ? tr("Seguir") : tr("Pausa"), guardado ? tr("Guardado") : tr("Guardar"),
                                       coment_ ? tr("Ver lista") : tr("Comentarios"), tr("Canal"), tr("Opciones")};
            for (int b = 0; b < BOTONES; b++) {
                Rect r = boton(b);
                g_gfx.roundRect(r.x, r.y, r.w, r.h, 5, c::boton);
                icono(ic[b], r.x + r.w / 2, r.y + 23, 28);
                letra_centro(r.x + r.w / 2, r.y + 40, 14, c::blanco, tx[b]);
                if (con_foco && zona_ == Z_BOTONES && b == boton_) foco(r, 5);
            }
        }
        if (sigue_en_ > 0) {
            g_gfx.roundRect(230, 190, 500, 130, 8, c::sombra(235));
            letra_centro(480, 208, 17, c::texto2, vt::str_printf(tr("Siguiente en %d"), (int)std::ceil(sigue_en_ - ahora)));
            parrafo(254, 240, 452, 20, c::blanco, lista_[i_ + 1].title, 2, true);
        }
    }

private:
    enum Zona { Z_LISTA, Z_VIDEO, Z_BOTONES };
    std::vector<Item> lista_;
    int propios_ = 0;  // los de la lista de origen; detrás van los recomendados, que son los que se filtran
    std::string origen_;
    int i_ = 0, cursor_ = 0, boton_ = 0;
    Zona zona_ = Z_VIDEO;
    float y_ = 0;
    bool suelta_ = false, completa_ = false, relacionados_ = false;

    vt::PlayerInfo info_;
    vt::Format vf_, af_;
    struct Retira {
        void operator()(Player* p) const { Player::retire(p); }  // sin esperar a la red
    };
    std::unique_ptr<Player, Retira> jug_;
    Fallo error_;
    uint32_t gen_ = 0;
    bool cargando_ = false, rescate_ = false, bucle_ = false, parado_ = false;
    double donde_ = 0;                      // dónde empezar o reanudar
    double salto_ = -1, salto_en_ = 0;      // salto pendiente: espera un poco por si se pulsa más veces
    double visto_ = 0, apunta_ = 0, sigue_en_ = 0;
    bool arrastra_ = false;
    std::vector<std::pair<Salto, bool>> saltos_;  // de los plugins; true, ya saltado: si se vuelve atrás, se deja ver
    bool pedidos_saltos_ = false;
    std::shared_ptr<bool> vivo_ = std::make_shared<bool>(true);
    int tope_ = 0;           // calidad máxima en este vídeo porque la red no da para más; 0, sin tope
    double parado_en_ = 0;   // desde cuándo espera datos

    vt::Captions subs_;
    int pista_ = -1;
    bool sin_subs_ = false;  // quitados a mano en este vídeo: que no vuelvan al cambiar de calidad
    uint32_t gen_subs_ = 0;

    std::unique_ptr<Comentarios> coment_;  // si existe, ocupa el sitio de la lista
    std::string testigo_;                  // para pedir los comentarios de este vídeo
    bool sabe_coment_ = false, pidiendo_coment_ = false;

    const Item& item() const { return lista_[i_]; }
    static std::string tiempo(double s) { return vt::format_duration((int)std::max(0.0, s)); }
    double duracion() const {
        double d = jug_ ? jug_->duration() : 0;
        return d > 0 ? d : info_.lengthSeconds;
    }
    double posicion() const { return salto_ >= 0 ? salto_ : jug_ ? jug_->position() : donde_; }
    bool fin() const { return jug_ && jug_->state() == Player::State::Ended; }
    bool controles() const {
        return arrastra_ || !error_.empty() || sigue_en_ > 0 || !jug_ || jug_->paused() || fin() || g_gfx.time - visto_ < 4;
    }

    // ------------------------------------------------ abrir y cerrar

    void abre(int i) {
        if (i < 0 || i >= (int)lista_.size()) {
            if (jug_ || cargando_) g_app->niega(i < 0 ? tr("Es el primero de la lista") : tr("Es el último de la lista"));
            return;
        }
        para();
        i_ = cursor_ = i;
        suelta_ = rescate_ = parado_ = false;
        tope_ = 0;
        saltos_.clear();
        pedidos_saltos_ = false;
        sigue_en_ = 0;
        subs_ = vt::Captions();
        pista_ = -1;
        sin_subs_ = false;
        gen_subs_++;
        info_ = vt::PlayerInfo();
        visto_ = vt::monotonic_seconds();
        pide(g_app->store.settings.rememberPosition ? g_app->store.resumePosition(item().id) : 0);
        coment_.reset();
        testigo_.clear();
        sabe_coment_ = false;
        pide_comentarios();
    }

    // De paso trae los relacionados, que siguen a la lista.
    void quita_ocultos() override {
        if (!relacionados_) return;
        const auto desde = lista_.begin() + std::max(propios_, i_ + 1);  // nunca el que se está viendo
        lista_.erase(std::remove_if(desde, lista_.end(), [](const Item& i) { return g_app->oculto(i); }), lista_.end());
        cursor_ = std::min(cursor_, (int)lista_.size() - 1);
    }

    void pide_comentarios() {
        pidiendo_coment_ = true;
        aparte<vt::WatchInfo>([id = item().id] { return g_app->yt.next(id); }, [this, id = item().id](vt::WatchInfo& w) {
            if (id == item().id) pidiendo_coment_ = false;
            if (!w.error.empty()) return;  // se vuelve a pedir al abrirlos o al volver la red
            if (id == item().id) {
                testigo_ = w.commentsContinuation;
                sabe_coment_ = true;
                if (item().channelId.empty()) lista_[i_].channelId = w.channelId;
            }
            if (relacionados_) return;
            relacionados_ = true;
            propios_ = (int)lista_.size();
            std::set<std::string> ya;
            for (const Item& x : lista_) ya.insert(x.id);
            for (const Item& x : limpia(w.related))
                if (ya.insert(x.id).second && !g_app->oculto(x)) lista_.push_back(x);
            g_app->filtra(std::vector<Item>(lista_.begin() + propios_, lista_.end()));
        });
    }

    void pide(double desde) {
        para();
        error_.clear();
        donde_ = desde;
        cargando_ = true;
        const uint32_t g = ++gen_;
        aparte<vt::PlayerInfo>([id = item().id] { return g_app->yt.player(id); }, [this, g](vt::PlayerInfo& p) {
            if (g != gen_) return;
            cargando_ = false;
            info_ = p;
            if (pista_ >= (int)info_.captions.size()) {  // la respuesta nueva puede no traerlos
                pista_ = -1;
                subs_ = vt::Captions();
                gen_subs_++;
            }
            if (!p.ok()) {
                error_ = explica_video(p.status, p.reason, g_app->hay_red());
                // Un plugin puede cambiar cómo se piden los vídeos: si YouTube no lo acepta, es lo primero que mirar.
                if (error_.titulo == tr("YouTube rechazó la petición"))
                    for (const Plugin& x : g_app->plugins())
                        if (!x.clientes.empty() && g_app->activo(x))
                            error_.consejo = vt::str_printf(tr("Puede ser por el plugin %s. Desactívalo en Ajustes y prueba otra vez."), x.nombre.c_str());
            }
            else if (p.live) error_ = {tr("Es un directo"), tr("YouVita aún no puede ver directos."), false};
            else arranca();
            if (error_.empty() && !pedidos_saltos_) {
                pedidos_saltos_ = true;
                Item it = item();
                if (it.title.empty()) it.title = info_.title;
                std::weak_ptr<bool> vivo = vivo_;
                g_app->guiones.abre_video(it, duracion(), [this, vivo, id = it.id](const std::vector<Salto>& v) {
                    if (!vivo.lock() || id != item().id) return;
                    for (const Salto& s : v) saltos_.push_back({s, false});
                });
            }
            if (!error_.empty()) VT_LOG("ver: %s (%s: %s)", error_.titulo.c_str(), p.status.c_str(), p.reason.c_str());
        });
    }

    // La Vita descodifica unas 70 imágenes por segundo a 720p: 720p60 acelerado se quedaría atrás del sonido.
    // En ese caso se baja a la mejor calidad que aguanta, y al volver a velocidad normal se recupera.
    int calidad_menor(const vt::Format& v) const {
        int menor = 0;
        for (const vt::Format& f : info_.formats)
            if (f.isVideo() && f.isAvc() && calidad(f) < calidad(v)) menor = std::max(menor, calidad(f));
        return menor;
    }
    // La mejor calidad, por debajo de la actual, que se descarga a `bits` por segundo con algo de margen.
    int calidad_que_cabe(int bits) const {
        int mejor = 0, minima = calidad(vf_);
        for (const vt::Format& f : info_.formats) {
            if (!f.isVideo() || !f.isAvc() || calidad(f) >= calidad(vf_)) continue;
            minima = std::min(minima, calidad(f));
            if (bits <= 0 || (f.bitrate + 130000) * 1.2 < bits) mejor = std::max(mejor, calidad(f));
        }
        return mejor > 0 ? mejor : minima;
    }
    bool elige_formato(vt::Format& v, vt::Format& a, bool* rebajada = nullptr) const {
        auto& yt = g_app->yt;
        int alto = g_app->store.settings.maxHeight;
        if (tope_ > 0) alto = std::min(alto, tope_);
        if (!pick_streams(info_, alto, yt.videoItags(), yt.audioItags(), v, a)) return false;
        while (std::max(v.fps, 24) * g_velocidad > 62) {
            const int menor = calidad_menor(v);
            vt::Format v2, a2;
            if (menor <= 0 || !pick_streams(info_, menor, yt.videoItags(), yt.audioItags(), v2, a2) || calidad(v2) >= calidad(v)) break;
            v = v2, a = a2;
            if (rebajada) *rebajada = true;
        }
        return true;
    }

    void arranca() {
        const bool parado = parado_ || (jug_ && jug_->paused());  // cambiar de calidad en pausa no la quita
        parado_ = false;
        para();
        error_.clear();
        auto& yt = g_app->yt;
        bool rebajada = false;
        parado_en_ = 0;
        if (!elige_formato(vf_, af_, &rebajada)) {
            error_ = {tr("La consola no puede con este vídeo"), tr("No tiene ningún formato que la Vita sepa reproducir."), false};
            return;
        }
        jug_.reset(new Player);
        if (!jug_->start(vf_, af_, yt.playerUserAgent(), info_.lengthSeconds, donde_)) {
            VT_LOG("ver: no empieza: %s", jug_->error().c_str());
            error_ = explica_corte(jug_->error(), g_app->hay_red());
            jug_.reset();
            return;
        }
        jug_->setSpeed(g_velocidad);
        if (parado) jug_->setPaused(true);
        if (rebajada) g_app->aviso(vt::str_printf(tr("A esta velocidad se ve en %dp"), calidad(vf_)));
        if (pista_ < 0 && !sin_subs_ && g_app->store.settings.captions)
            for (int k = 0; k < (int)info_.captions.size() && pista_ < 0; k++)
                if (info_.captions[k].lang.compare(0, 2, codigo()) == 0) pon_subtitulos(k);
    }

    void anota() {
        if (!jug_ || !info_.ok()) return;
        double p = fin() ? duracion() : jug_->position();
        if (p > 0) donde_ = p;
        Item it = item();
        if (it.title.empty()) it.title = info_.title;
        const double t0 = vt::monotonic_seconds();
        g_app->store.recordWatch(it, (int)donde_, info_.lengthSeconds);
        g_app->store.saveHistory();
        VT_LOG("historial: %d vídeos, guardado en %.1f ms", (int)g_app->store.history.size(), (vt::monotonic_seconds() - t0) * 1000);
    }

    void para() {
        salto_ = -1;
        if (!jug_) return;
        anota();
        jug_.reset();
    }

    // Una vez por fotograma: saltos pendientes, historial, errores y final.
    void avanza() {
        const double t = g_gfx.time;
        if (!jug_) return;
        const Player::State st = jug_->state();
        if (st == Player::State::Playing || st == Player::State::Buffering || st == Player::State::Loading) g_app->despierta();
        if (salto_ >= 0 && !arrastra_ && t >= salto_en_) {
            jug_->seek(salto_);
            donde_ = salto_;
            salto_ = -1;
        }
        if (st == Player::State::Playing && salto_ < 0 && !arrastra_) {
            const double p = jug_->position();
            for (auto& [s, hecho] : saltos_) {
                if (hecho || p < s.desde || p > s.hasta - 0.5) continue;
                hecho = true;
                donde_ = std::min(s.hasta, duracion() - 1);
                jug_->seek(donde_);
                VT_LOG("ver: salta de %.1f a %.1f", p, donde_);
                g_app->aviso(s.nombre.empty() ? tr("Parte saltada") : vt::str_printf(tr("Saltado: %s"), s.nombre.c_str()));
                break;
            }
        }
        if (st == Player::State::Playing && t - apunta_ > 10) {
            apunta_ = t;
            anota();
        }
        // La red no da para esta calidad: mejor verlo peor que no verlo. Se cambia cuando la reserva está a punto de
        // acabarse y las dos últimas descargas fueron más lentas que el vídeo, o si lleva 6 s parado.
        if (st != Player::State::Buffering) parado_en_ = 0;
        else if (parado_en_ == 0) parado_en_ = t;
        const bool sin_reserva = st == Player::State::Playing && salto_ < 0 && jug_->steadyRate() > 0 && jug_->steadyRate() < vf_.bitrate &&
                                 jug_->bufferedAhead() < 3 && jug_->position() + 10 < duracion();
        // Si no llega nada, no es que la red sea lenta: bajar la calidad no ayuda y el reproductor ya lo sigue intentando.
        const bool llega = jug_->rate() > 50000;
        if (llega && (sin_reserva || (parado_en_ > 0 && t - parado_en_ > 6)) && calidad_menor(vf_) > 0) {
            tope_ = calidad_que_cabe(jug_->rate());
            VT_LOG("ver: red lenta (%d kb/s), se baja a %dp", jug_->rate() / 1000, tope_);
            donde_ = jug_->position();
            arranca();
            g_app->aviso(vt::str_printf(tr("Red lenta: se ve en %dp"), tope_));
            return;
        }
        if (st == Player::State::Error) {
            const std::string e = jug_->error();
            VT_LOG("ver: error del reproductor: %s", e.c_str());
            const double aqui = std::max(donde_, jug_->position());
            parado_ = jug_->paused();  // tras el rescate sigue en pausa
            jug_.reset();
            // Un corte suelto se arregla pidiendo el vídeo otra vez; si se repite, se explica.
            if (!rescate_) {
                rescate_ = true;
                pide(aqui);
            } else {
                donde_ = aqui;
                error_ = explica_corte(e, g_app->hay_red());
            }
            return;
        }
        if (st == Player::State::Ended && sigue_en_ == 0) {
            if (bucle_) {
                jug_->seek(0);
            } else if (!acabado_) {
                acabado_ = true;
                anota();
                if (g_app->store.settings.autoplay && i_ + 1 < (int)lista_.size()) sigue_en_ = t + 6;
            }
        } else if (st == Player::State::Playing) {
            acabado_ = false;
        }
        if (sigue_en_ > 0 && t >= sigue_en_) abre(i_ + 1);
    }
    bool acabado_ = false;

    // ------------------------------------------------ acciones

    void amplia() {
        completa_ = true;
        visto_ = g_gfx.time;
    }
    void a_lista() {
        zona_ = Z_LISTA;
        cursor_ = i_;
    }
    void elige(int k) {
        if (k == i_ && error_.empty()) return amplia();
        abre(k);
    }
    void pausa_() {
        visto_ = g_gfx.time;
        if (!jug_) return;
        if (fin()) {
            jug_->seek(0);
            jug_->setPaused(false);
        } else {
            jug_->setPaused(!jug_->paused());
        }
    }
    void salta(double d) {
        visto_ = g_gfx.time;
        if (!jug_ || duracion() <= 0) return;
        salto_ = std::max(0.0, std::min(posicion() + d, duracion() - 1));
        salto_en_ = g_gfx.time + 0.35;
    }
    void alterna_comentarios() {
        if (coment_) {
            coment_.reset();
            if (zona_ == Z_LISTA) a_lista();
            return;
        }
        if (!sabe_coment_) {
            if (!pidiendo_coment_) pide_comentarios();
            return g_app->niega(g_app->hay_red() ? tr("Los comentarios aún se están cargando") : tr("Sin conexión"));
        }
        if (testigo_.empty()) return g_app->niega(tr("Este vídeo no tiene comentarios"));
        coment_ = std::make_unique<Comentarios>(testigo_);
        zona_ = Z_LISTA;
    }
    void acciona(int b) {
        if (!error_.empty() && b <= 1) {  // ampliar y seguir no tienen vídeo sobre el que actuar
            if (error_.reintentar) pide(donde_);
            else g_app->niega(error_.titulo);
            return;
        }
        if (b == 0) amplia();
        else if (b == 1) pausa_();
        else if (b == 2) g_app->guarda(item());
        else if (b == 3) alterna_comentarios();
        else if (b == 4) g_app->canal(item().channelId.empty() ? info_.channelId : item().channelId, item().channel);
        else opciones();
    }

    void mueve_completa(Input& in) {
        if (in.repeat(vt::BTN_LEFT)) salta(-10);
        if (in.repeat(vt::BTN_RIGHT)) salta(10);
        if (in.pressed(vt::BTN_START)) pausa_();
        if (in.pressed(vt::BTN_UP | vt::BTN_DOWN)) visto_ = controles() ? -9 : g_gfx.time;
        const bool en_linea = controles() && jug_ && duracion() > 0 && in.touchStartedIn(LINEA.x, LINEA.y, LINEA.w, LINEA.h);
        auto lugar = [&](float x) { return std::max(0.0, std::min(1.0, (double)(x - X0) / (X1 - X0))) * (duracion() - 1); };
        if (en_linea && in.touching && in.dragging) {
            arrastra_ = true;
            salto_ = lugar(in.tx);
        }
        if (arrastra_ && !in.touching) {
            arrastra_ = false;
            salto_en_ = 0;
            visto_ = g_gfx.time;
        }
        if (in.tapped) {
            if (en_linea) {
                salto_ = lugar(in.tapX);
                salto_en_ = 0;
                visto_ = g_gfx.time;
            } else {
                visto_ = controles() ? -9 : g_gfx.time;
            }
        }
    }

    // ------------------------------------------------ opciones

    static std::string x_veces(double v) { return vt::replace_all(vt::str_printf("%g×", v), ".", idioma() == EN ? "." : ","); }

    void opciones(int sel = 0) {
        visto_ = g_gfx.time;
        std::vector<Fila> f;
        f.push_back({tr("Calidad"), vf_.height ? vt::str_printf("%dp%s", calidad(vf_), vf_.fps > 30 ? " 60" : "") : "", [this] { calidades(); }});
        f.push_back({tr("Velocidad"), x_veces(g_velocidad), [this] { velocidades(); }});
        f.push_back({tr("Subtítulos"), pista_ >= 0 ? info_.captions[pista_].name : info_.captions.empty() ? tr("No tiene") : tr("No"),
                     [this] { menu_subtitulos(); }});
        f.push_back({tr("Repetir este vídeo"), bucle_ ? tr("Sí") : tr("No"), [this] {
                         bucle_ = !bucle_;
                         opciones(3);
                     }});
        auto& a = g_app->store.settings;
        f.push_back({tr("Al terminar"), a.autoplay ? tr("Ver el siguiente") : tr("Parar"), [this, &a] {
                         a.autoplay = !a.autoplay;
                         g_app->store.saveSettings();
                         opciones(4);
                     }});
        f.push_back({tr("Volver al principio"), "", [this] {
                         salto_ = 0;
                         salto_en_ = 0;
                         g_app->cierra_panel();
                     }});
        g_app->opciones_de(item(), std::move(f));
        if (sel) g_app->elige_en_panel(sel);
    }

    void calidades() {
        std::set<int> hay;
        for (const vt::Format& f : info_.formats)
            if (f.isVideo() && f.isAvc() && f.width * f.height <= 1280 * 720 && quality_of(f) > 0) hay.insert(calidad(f));
        std::vector<Fila> q;
        int s = 0;
        for (auto h = hay.rbegin(); h != hay.rend(); ++h) {
            const bool es = *h == calidad(vf_);
            if (es) s = (int)q.size();
            q.push_back({vt::str_printf("%dp", *h), "", [this, h = *h] {
                             g_app->cierra_panel();
                             g_app->store.settings.maxHeight = h;
                             tope_ = 0;
                             g_app->store.saveSettings();
                             if (jug_) donde_ = jug_->position();
                             arranca();
                         }, es});
        }
        if (q.empty()) g_app->niega(tr("Aún no se sabe qué calidades hay"));
        else g_app->panel(tr("Calidad"), std::move(q), s);
    }

    void velocidades() {
        std::vector<Fila> q;
        int s = 0;
        for (double v : {0.5, 0.75, 1.0, 1.25, 1.5, 1.75, 2.0}) {
            if (v == g_velocidad) s = (int)q.size();
            q.push_back({v == 1 ? tr("Normal") : x_veces(v), "", [this, v] {
                             g_velocidad = v;
                             vt::Format v2, a2;
                             if (jug_ && elige_formato(v2, a2) && v2.itag != vf_.itag) arranca();
                             else if (jug_) jug_->setSpeed(v);
                             g_app->cierra_panel();
                         }, v == g_velocidad});
        }
        g_app->panel(tr("Velocidad"), std::move(q), s);
    }

    void menu_subtitulos() {
        if (info_.captions.empty()) return g_app->niega(tr("Este vídeo no tiene subtítulos"));
        std::vector<Fila> q;
        q.push_back({tr("No"), "", [this] {
                         sin_subs_ = true;
                         pon_subtitulos(-1);
                         g_app->cierra_panel();
                     }, pista_ < 0});
        for (int k = 0; k < (int)info_.captions.size(); k++) {
            const auto& t = info_.captions[k];
            q.push_back({t.name.empty() ? t.lang : t.name, "", [this, k] {
                             pon_subtitulos(k);
                             g_app->cierra_panel();
                         }, k == pista_});
        }
        g_app->panel(tr("Subtítulos"), std::move(q), pista_ + 1);
    }

    void pon_subtitulos(int k) {
        pista_ = k;
        subs_ = vt::Captions();
        const uint32_t g = ++gen_subs_;
        if (k < 0) return;
        struct R {
            bool ok = false;
            vt::Captions s;
            std::string e;
        };
        aparte<R>([url = info_.captions[k].url] {
            R r;
            std::string t;
            if (g_app->yt.captions(url, t, &r.e)) r.ok = r.s.parse(t, &r.e);
            return r;
        }, [this, g](R& r) {
            if (g != gen_subs_) return;
            VT_LOG("ver: subtítulos %d, %d textos %s", r.ok, (int)r.s.size(), r.e.c_str());
            if (r.ok) subs_ = std::move(r.s);
            else {
                pista_ = -1;
                g_app->aviso(tr("No se pudieron cargar los subtítulos"));
            }
        });
    }

    // ------------------------------------------------ partes del dibujo

    void subtitulos(const Rect& v, float abajo, float px) {
        if (pista_ < 0 || !jug_ || !subs_.size()) return;
        const std::string t = subs_.at(jug_->position());
        if (t.empty()) return;
        const auto lineas = g_gfx.wrap(t, v.w - 80, px / 18, 3);
        const float al = px * 1.35f;
        float y = abajo - al * lineas.size();
        for (const std::string& l : lineas) {
            float w = g_gfx.width(l, px / 18) + 16;
            g_gfx.rect(v.x + v.w / 2 - w / 2, y, w, al, rgba(0, 0, 0, 185));
            letra_centro(v.x + v.w / 2, y + px * 0.08f, px, c::blanco, l);
            y += al;
        }
    }

    void estado(const Rect& v) {
        const float cx = v.x + v.w / 2, cy = v.y + v.h / 2;
        if (!error_.empty()) {
            return dibuja_fallo(error_, cx, cy, 480);
        }
        const Player::State st = jug_ ? jug_->state() : Player::State::Loading;
        if (cargando_ || st == Player::State::Loading || st == Player::State::Buffering) giro(cx, cy);
        else if (st == Player::State::Paused && !arrastra_) {
            g_gfx.circle(cx, cy, 38, c::sombra(170));
            icono(I_PAUSA, cx, cy, 44);
        }
    }

    void linea_de_tiempo() {
        const float y = 448, w = X1 - X0;
        const double d = duracion(), p = posicion();
        letra_centro(X0 / 2, y - 10, 17, c::blanco, tiempo(p), true);
        letra_centro((X1 + 960) / 2, y - 10, 17, c::blanco, tiempo(d));
        g_gfx.roundRect(X0, y - 4, w, 8, 4, rgba(255, 255, 255, 70));
        if (d <= 0) return;
        const float a = (float)std::min(1.0, p / d), b = jug_ ? (float)std::min(1.0, (jug_->position() + jug_->bufferedAhead()) / d) : 0;
        if (b > 0) g_gfx.roundRect(X0, y - 4, w * b, 8, 4, rgba(255, 255, 255, 90));
        if (a > 0.01f) g_gfx.roundRect(X0, y - 4, w * a, 8, 4, c::acento);
        for (const auto& s : saltos_)
            g_gfx.rect(X0 + w * (float)(s.first.desde / d), y - 4, std::max(3.0f, w * (float)((s.first.hasta - s.first.desde) / d)), 8, rgba(255, 205, 60, 230));
        g_gfx.circle(X0 + w * a, y, arrastra_ ? 16 : 11, c::blanco);
        if (salto_ >= 0) {
            g_gfx.roundRect(X0 + w * a - 44, y - 58, 88, 34, 5, c::sombra(230));
            letra_centro(X0 + w * a, y - 53, 20, c::blanco, tiempo(salto_), true);
        }
    }

    void dibuja_lista(bool con_foco) {
        const int n = (int)lista_.size();
        const float tope = std::max(0.0f, n * FILA - LISTA.h);
        if (!suelta_) {
            float q = (zona_ == Z_LISTA ? cursor_ : i_) * FILA - 2 * FILA;
            q = std::max(0.0f, std::min(q, tope));
            y_ += (q - y_) * 0.25f;
        }
        y_ = std::max(0.0f, std::min(y_, tope));
        g_gfx.clip(LISTA);
        for (int k = 0; k < n; k++) {
            const float y = LISTA.y + k * FILA - y_;
            if (y > LISTA.y + LISTA.h || y + FILA < LISTA.y) continue;
            const bool aqui = con_foco && k == cursor_;
            if (k == i_ || aqui) g_gfx.roundRect(LISTA.x + 3, y + 3, LISTA.w - 6, FILA - 6, 5, k == i_ ? c::elegido : c::boton);
            miniatura(Item(sin_duracion(lista_[k])), Rect{LISTA.x + 10, y + 9, 96, 54});
            parrafo(LISTA.x + 116, y + 8, LISTA.w - 128, 15, k == i_ || aqui ? c::blanco : c::texto2, lista_[k].title, 2, k == i_);
            letra_corta(LISTA.x + 116, y + 47, LISTA.w - 128, 14, c::texto2, lista_[k].channel);
            if (aqui) g_gfx.roundFrame(LISTA.x + 3, y + 3, LISTA.w - 6, FILA - 6, 6, 3, c::blanco);
        }
        g_gfx.unclip();
    }
    static Item sin_duracion(Item it) {
        it.duration.clear();
        return it;
    }
};

}  // namespace

std::unique_ptr<Pantalla> crea_ver(const std::vector<Item>& lista, int i, const std::string& origen) {
    return std::make_unique<Ver>(lista, i, origen);
}

}  // namespace yv
