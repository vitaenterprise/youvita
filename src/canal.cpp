// Un canal: nombre, suscripción (guardada en la consola) y sus vídeos.
#include <vita2d.h>

#include <algorithm>

#include "app.h"
#include "core/util.h"

namespace yv {

using vt::g_gfx;

namespace {

constexpr Rect BOTON{700, 58, 220, 64}, VIDEOS{0, 136, 960, 344};

class Canal : public Pantalla {
public:
    Canal(const std::string& id, const std::string& nombre) : id_(id), nombre_(nombre) {
        cuad_.abrir = [this](int i) { g_app->ver(cuad_.v, i, nombre_); };
        pide();
    }

    void quita_ocultos() override {
        cuad_.v.erase(std::remove_if(cuad_.v.begin(), cuad_.v.end(), [](const Item& i) { return g_app->oculto(i); }), cuad_.v.end());
        cuad_.sel = std::max(0, std::min(cuad_.sel, (int)cuad_.v.size() - 1));
    }

    std::vector<Accion> pie() override {
        std::vector<Accion> a;
        const bool hay = cuad_.sel < (int)cuad_.v.size();
        if (en_boton_) a.push_back({vt::BTN_CONFIRM, sigue() ? tr("Dejar de seguir") : tr("Suscribirse"), [this] { alterna(); }});
        else if (hay) a.push_back({vt::BTN_CONFIRM, tr("Ver"), [this] { cuad_.abrir(cuad_.sel); }});
        if (!error_.empty()) {
            if (hay) a.push_back({vt::BTN_START, tr("Cargar más"), [this] { pide(); }});
            else a.push_back({vt::BTN_START, tr("Reintentar"), [this] { pide(); }});
        }
        if (!en_boton_ && hay) a.push_back({vt::BTN_SQUARE, tr("Opciones"), [this] { g_app->opciones_de(cuad_.v[cuad_.sel]); }});
        a.push_back({vt::BTN_TRIANGLE, tr("Buscar"), [] { g_app->busca(); }});
        a.push_back({vt::BTN_CANCEL, tr("Volver"), [] { g_app->cierra_canal(); }});
        return a;
    }

    void vuelve_la_red() override {
        if (!error_.empty()) pide();
    }

    int donde() const override { return en_boton_ ? -1 : cuad_.sel; }

    void mueve(Input& in) override {
        if (in.tapIn(BOTON.x, BOTON.y, BOTON.w, BOTON.h)) {
            in.consumeTap();
            return alterna();
        }
        if (en_boton_) {
            if (in.pressed(vt::BTN_DOWN) && !cuad_.v.empty()) en_boton_ = false;
            in.consume(0xFFFFFFFF);
        }
        if (in.tapIn(VIDEOS.x, VIDEOS.y, VIDEOS.w, VIDEOS.h)) en_boton_ = false;
        if (!cuad_.mueve(in, VIDEOS)) en_boton_ = true;
        if (!cargando_ && error_.empty() && !sigue_pagina_.empty() && !cuad_.v.empty() && cuad_.cerca_del_final()) pide();
    }

    void dibuja(bool con_foco) override {
        fondo();
        reloj_y_bateria();
        float x = 40;
        if (!foto_.empty()) {
            if (vita2d_texture* t = g_minis.get(foto_)) g_gfx.imageCover(t, 40, 30, 88, 88);
            else g_gfx.rect(40, 30, 88, 88, c::velo);
            x = 148;
        }
        letra_corta(x, 42, 680 - x, 26, c::blanco, nombre_, true);
        letra_corta(x, 80, 680 - x, 17, c::texto2, seguidores_);
        g_gfx.roundRect(BOTON.x, BOTON.y, BOTON.w, BOTON.h, 5, sigue() ? c::boton : rgba(255, 255, 255, 235));
        letra_centro(BOTON.x + BOTON.w / 2, BOTON.y + 21, 19, sigue() ? c::blanco : c::oscuro, sigue() ? tr("Suscrito") : tr("Suscribirse"), true);
        if (con_foco && en_boton_) foco(BOTON, 5);
        cuad_.dibuja(VIDEOS, con_foco && !en_boton_);
        if (cuad_.v.empty()) {
            if (cargando_) giro(480, 300);
            else if (error_.empty()) letra_centro(480, 290, 20, c::blanco, tr("Este canal no tiene vídeos"), true);
            else dibuja_fallo(error_, 480, 300, 640);
        }
    }

private:
    std::string id_, nombre_, foto_, seguidores_, sigue_pagina_;
    Fallo error_;
    Cuadricula cuad_;
    bool en_boton_ = false, cargando_ = false;

    bool sigue() const { return g_app->store.isSubscribed(id_); }

    void alterna() {
        auto& s = g_app->store;
        if (sigue()) s.unsubscribe(id_);
        else s.subscribe(id_, nombre_, foto_);
        s.saveSubs();
        g_app->aviso(sigue() ? tr("Suscrito en esta consola") : tr("Ya no lo sigues"));
    }

    void pide() {
        cargando_ = true;
        error_.clear();
        aparte<vt::ChannelPage>([id = id_, k = sigue_pagina_] { return g_app->yt.channel(id, vt::ChannelTab::Videos, k); },
                                [this](vt::ChannelPage& p) {
            cargando_ = false;
            error_ = explica(p.error, g_app->hay_red());
            if (p.error.empty()) sigue_pagina_ = p.continuation;
            if (!p.title.empty()) nombre_ = p.title;
            if (!p.avatar.empty()) foto_ = p.avatar;
            if (!p.subscribers.empty()) seguidores_ = p.subscribers;
            std::vector<Item> v = cuad_.v;
            for (Item& i : p.items) {
                i.channel = nombre_;
                i.channelId = id_;
                v.push_back(std::move(i));
            }
            cuad_.v = limpia(v);
            quita_ocultos();
            g_app->filtra(cuad_.v);
            VT_LOG("canal: %d vídeos %s", (int)cuad_.v.size(), p.error.c_str());
        });
    }
};

}  // namespace

std::unique_ptr<Pantalla> crea_canal(const std::string& id, const std::string& nombre) { return std::make_unique<Canal>(id, nombre); }

}  // namespace yv
