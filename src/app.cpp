#include "app.h"
#include "vita/player.h"

#include <malloc.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/apputil.h>
#include <psp2/appmgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/net/netctl.h>
#include <psp2/rtc.h>
#include <psp2/system_param.h>
#include <vita2d.h>

#include <algorithm>
#include <cstring>
#include <cstdio>

#include "core/http.h"
#include "core/util.h"
#include "tema.h"

namespace yv {

using vt::g_gfx;

App* g_app = nullptr;

void Escritor::empieza() {
    hilo_.start([this] { trabaja(); }, 64 * 1024);
}

void Escritor::escribe(const std::string& ruta, std::function<std::string()> datos) {
    std::lock_guard<std::mutex> l(m_);
    for (auto& c : cola_)
        if (c.first == ruta) {
            c.second = std::move(datos);
            return;
        }
    cola_.emplace_back(ruta, std::move(datos));
    cv_.notify_one();
}

void Escritor::anota(const std::string& ruta, std::string linea) {
    std::lock_guard<std::mutex> l(m_);
    registro_ = ruta;
    lineas_ += linea;
    cv_.notify_one();
}

void Escritor::trabaja() {
    while (true) {
        std::pair<std::string, std::function<std::string()>> c;
        std::string ruta, lineas;
        {
            std::unique_lock<std::mutex> l(m_);
            cv_.wait(l, [this] { return !cola_.empty() || !lineas_.empty(); });
            lineas.swap(lineas_);
            ruta = registro_;
            if (!cola_.empty()) {
                c = std::move(cola_.front());
                cola_.erase(cola_.begin());
            }
        }
        if (!lineas.empty())
            if (FILE* f = fopen(ruta.c_str(), "a")) {
                fwrite(lineas.data(), 1, lineas.size(), f);
                fclose(f);
            }
        if (c.second && !vt::write_file_atomic(c.first, c.second())) {  // el archivo anterior queda intacto
            VT_LOG("no se pudo guardar %s", c.first.c_str());
            fallo_ = true;
        }
    }
}

void App::ver(const std::vector<Item>& lista, int i, const std::string& origen) {
    if (ver_) viejas_.push_back(std::move(ver_));
    ver_ = crea_ver(lista, i, origen);
}

void App::cierra_ver() {
    viejas_.push_back(std::move(ver_));
    principal_refresca(principal_.get());
}

void App::canal(const std::string& id, const std::string& nombre) {
    if (id.empty()) return niega(tr("No se sabe de qué canal es"));
    if (ver_) cierra_ver();
    if (canal_) viejas_.push_back(std::move(canal_));
    canal_ = crea_canal(id, nombre);
}

void App::cierra_canal() {
    viejas_.push_back(std::move(canal_));
    principal_refresca(principal_.get());
}

void App::busca() {
    if (ver_) cierra_ver();
    if (canal_) cierra_canal();
    principal_busca(principal_.get());
}

void App::teclado(const std::string& titulo, const std::string& texto, std::function<void(const std::string&)> f) {
    if (!store.settings.nativeKeyboard) {
        teclado_ = crea_teclado(titulo, texto, std::move(f));
        return;
    }
    if (ime_.open(titulo, texto)) al_escribir_ = std::move(f);
    else niega(tr("No se pudo abrir el teclado"));
}

void App::seguir() {
    for (const auto& h : store.history) {
        const float x = store.watchedFraction(h.item.id);
        if (x > 0.02f && x < 0.92f) return ver({h.item}, 0, tr("Seguir viendo"));
    }
    niega(tr("No hay ningún vídeo a medias"));
}

// Los accesos de la LiveArea (sce_sys/livearea/contents/template.xml), con la app cerrada o ya abierta.
void App::atiende_livearea() {
    SceAppUtilAppEventParam ev{};
    if (sceAppUtilReceiveAppEvent(&ev) < 0 || ev.type != 5) return;  // 5: LiveArea
    static char texto[2048];
    texto[0] = 0;
    if (sceAppUtilAppEventParseLiveArea(&ev, texto) < 0) return;
    const std::string s(texto, strnlen(texto, sizeof texto));
    VT_LOG("livearea: %s", s.c_str());
    if (ime_.active()) return;
    const bool a_seguir = s.find("-seguir") != std::string::npos;
    if (a_seguir && ver_ && !teclado_) return;  // ya se está viendo
    cierra_panel();
    if (teclado_) cierra_teclado();
    if (a_seguir) {
        if (!ver_) seguir();
    } else if (s.find("-suscripciones") != std::string::npos) {
        if (ver_) cierra_ver();
        if (canal_) cierra_canal();
        principal_suscripciones(principal_.get());
    } else if (s.find("-buscar") != std::string::npos) {
        busca();
    }
}

void App::cierra_teclado() { viejas_.push_back(std::move(teclado_)); }

void App::panel(const std::string& titulo, std::vector<Fila> filas, int sel) {
    titulo_ = titulo;
    num_panel_++;
    panel_.pon(std::move(filas), sel);
    panel_abierto_ = true;
}

void App::aviso(const std::string& s) {
    aviso_ = s;
    aviso_hasta_ = vt::monotonic_seconds() + 3;
}

void App::mira_red() {
    int estado = 0;
    bool r = sceNetCtlInetGetState(&estado) < 0 || estado == SCE_NETCTL_STATE_CONNECTED;
    if (r && vt::http_fault() == "red") r = false;
    if (r == red_) return;
    red_ = r;
    VT_LOG("red: %s", r ? "conectada" : "desconectada");
    if (r) repite_lo_fallado();
}

void App::repite_lo_fallado() {
    g_minis.retry();
    for (Pantalla* p : {principal_.get(), canal_.get(), ver_.get()})
        if (p) p->vuelve_la_red();
}

void App::carga_plugins(const std::string& carpeta) {
    const double t0 = vt::monotonic_seconds();
    plugins_ = lee_plugins(carpeta);
    std::vector<Tema> t;
    for (const Plugin& p : plugins_) {
        if (!p.fallo.empty()) VT_LOG("plugin %s: %s", p.id.c_str(), p.fallo.c_str());
        for (size_t k = 0; k < p.colores.size(); k++) {
            t.push_back({p.colores[k].nombre.c_str(), p.nombre.c_str(), p.colores[k].r, p.colores[k].g, p.colores[k].b});
            claves_color_.push_back(p.id + "/" + std::to_string(k));
        }
    }
    pon_temas(std::move(t));
    VT_LOG("plugins: %d, en %.0f ms", (int)plugins_.size(), (vt::monotonic_seconds() - t0) * 1000);
}

bool App::activo(const Plugin& p) const {
    // Uno con código se activa para unos permisos concretos: si una versión nueva pide otros, hay que aceptarlos.
    const auto& a = store.settings.plugins;
    return p.fallo.empty() && std::find(a.begin(), a.end(), p.codigo.empty() ? p.id : p.id + ":" + p.permisos.firma()) != a.end();
}

// Los perfiles de cliente: los de la app, los del archivo suelto y los de cada plugin activo, en ese orden.
void App::perfiles() {
    std::string err;
    if (!yt.loadProfiles("app0:assets/clients.json", carpeta_ + "/clients.json", &err)) VT_LOG("perfiles: %s", err.c_str());
    for (const Plugin& p : plugins_)
        if (!p.clientes.empty() && activo(p)) {
            yt.addProfiles(p.clientes);
            VT_LOG("perfiles del plugin %s", p.id.c_str());
        }
}

void App::guiones_activos() {
    std::vector<Plugin> v;
    for (const Plugin& p : plugins_)
        if (!p.codigo.empty() && activo(p)) v.push_back(p);
    ocultos_.clear();
    filtrados_.clear();
    guiones.pon(std::move(v), codigo());
}

void App::filtra(const std::vector<Item>& v) {
    if (!guiones.alguno(&Permisos::filtrar)) return;
    std::vector<Item> nuevos;
    for (const Item& i : v)
        if (filtrados_.insert(i.id).second) nuevos.push_back(i);
    guiones.filtra(nuevos, [this](const std::vector<std::string>& ids) {
        ocultos_.insert(ids.begin(), ids.end());
        VT_LOG("plugins: %d vídeos escondidos", (int)ids.size());
        for (Pantalla* p : {principal_.get(), canal_.get(), ver_.get()})
            if (p) p->quita_ocultos();
    });
}

void App::alterna_plugin(const Plugin& p) {
    if (!p.fallo.empty()) return niega(p.nombre + ": " + tr(p.fallo.c_str()));
    auto& a = store.settings.plugins;
    const bool estaba = activo(p);
    a.erase(std::remove_if(a.begin(), a.end(), [&](const std::string& x) { return x == p.id || x.compare(0, p.id.size() + 1, p.id + ":") == 0; }), a.end());
    if (!estaba) a.push_back(p.codigo.empty() ? p.id : p.id + ":" + p.permisos.firma());
    store.saveSettings();
    if (!p.codigo.empty()) guiones_activos();
    if (!p.clientes.empty()) perfiles();
    if (!p.colores.empty()) color();
}

bool App::pon_lengua() {
    int i = store.settings.language - 1;
    if (i < 0 || i >= IDIOMAS) {
        int c = SCE_SYSTEM_PARAM_LANG_SPANISH;
        sceAppUtilSystemParamGetInt(SCE_SYSTEM_PARAM_ID_LANG, &c);
        i = c == SCE_SYSTEM_PARAM_LANG_SPANISH ? ES : c == SCE_SYSTEM_PARAM_LANG_PORTUGUESE_PT || c == SCE_SYSTEM_PARAM_LANG_PORTUGUESE_BR ? PT : EN;
    }
    const std::string antes = store.settings.hl;
    const Plugin* de = nullptr;
    for (const Plugin& p : plugins_)
        if (!p.idioma.empty() && p.id == store.settings.languagePlugin && activo(p)) de = &p;
    if (de) i = EN;  // lo que el plugin no traduzca sale en inglés
    pon_idioma((Idioma)i);
    pon_textos(de ? &de->textos : nullptr, de ? de->hl.c_str() : "");
    store.settings.hl = de ? de->hl : i == ES ? "es-419" : codigo();
    store.settings.captionLang = codigo();
    yt.setLocale(store.settings.hl, store.settings.gl);
    VT_LOG("idioma: %s", store.settings.hl.c_str());
    guiones_activos();  // reciben el idioma al abrirse
    return antes != store.settings.hl;
}

void App::color() {
    int q = store.settings.color - 1;
    for (size_t k = 0; k < claves_color_.size(); k++)
        if (claves_color_[k] == store.settings.colorPlugin)
            for (const Plugin& p : plugins_)
                if (activo(p) && claves_color_[k].compare(0, p.id.size() + 1, p.id + "/") == 0) q = TEMAS + (int)k;
    if (q < 0 || q >= temas()) {
        SceDateTime t{};
        q = sceRtcGetCurrentClockLocalTime(&t) >= 0 && t.month >= 1 && t.month <= 12 ? t.month - 1 : 7;
    }
    if (q == tema_ || pintando_) return;  // si está pintando, se vuelve a mirar al acabar
    if (tema_ < 0) {  // al arrancar no hay nada que mostrar hasta tenerlo
        const double t0 = vt::monotonic_seconds();
        if (!pinta_oculto(q)) VT_LOG("no se pudo pintar el fondo");
        muestra_oculto(tema_ = q);
        VT_LOG("color: %s, en %.0f ms", el_tema(q).nombre, (vt::monotonic_seconds() - t0) * 1000);
        return;
    }
    pintando_ = true;
    aparte<bool>([q] { return pinta_oculto(q); }, [this, q](bool& ok) {
        pintando_ = false;
        if (!ok) return;
        muestra_oculto(tema_ = q);
        color();
    });
}

void App::niega(const std::string& s) {
    aviso(s);
    suena(SON_NEGAR);
}

void App::guarda(const Item& it) {
    store.toggleWatchLater(it);
    store.saveWatchLater();
    aviso(store.inWatchLater(it.id) ? tr("Guardado") : tr("Quitado de Guardados"));
    principal_refresca(principal_.get());
}

void App::opciones_de(const Item& it, std::vector<Fila> extra) {
    std::vector<Fila> f = std::move(extra);
    if (!it.channelId.empty())
        f.push_back({tr("Ir al canal"), it.channel, [this, it] {
                         cierra_panel();
                         canal(it.channelId, it.channel);
                     }});
    f.push_back({store.inWatchLater(it.id) ? tr("Quitar de Guardados") : tr("Guardar para después"), "", [this, it] {
                     guarda(it);
                     cierra_panel();
                 }});
    f.push_back({tr("No me interesa"), "", [this, it] {
                     store.markNotInterested(it.id);
                     store.saveHidden();
                     aviso(tr("No volverá a salir en Inicio"));
                     principal_refresca(principal_.get());
                     cierra_panel();
                 }});
    panel(it.title, std::move(f));
    // Las de los plugins llegan un momento después y van al final: no mueven nada de sitio.
    guiones.opciones(it, [this, it, n = num_panel_](const std::string& id, const std::vector<OpcionPlugin>& v) {
        if (!panel_abierto_ || n != num_panel_) return;
        for (const OpcionPlugin& o : v)
            panel_.filas.push_back({o.nombre, "", [this, it, id, accion = o.accion] {
                                        cierra_panel();
                                        guiones.elige(id, accion, it, [this](const HechoPlugin& h) {
                                            if (!h.aviso.empty()) aviso(h.aviso);
                                            if (h.buscar.empty()) return;
                                            if (ver_) cierra_ver();
                                            if (canal_) cierra_canal();
                                            principal_busca_esto(principal_.get(), h.buscar);
                                        });
                                    }});
    });
}

void App::corre(const std::string& carpeta) {
    store.setDir(carpeta);
    store.settings.gl = "PE";
    store.load();
    escritor.empieza();
    vt::g_store_writer = [](const std::string& r, std::function<std::string()> d) { g_app->escritor.escribe(r, std::move(d)); };
    vt::g_log_sink = [](const std::string& r, std::string t) { g_app->escritor.anota(r, std::move(t)); };
    carpeta_ = carpeta;
    in.init();
    in.poll();
    if (in.held(vt::BTN_L)) aviso(tr("Arrancó sin plugins porque mantenías L"));
    else carga_plugins(carpeta + "/plugins");
    perfiles();
    guiones.al_fallar = [this](const std::string& id) {
        for (const Plugin& p : plugins_)
            if (p.id == id && activo(p)) {
                alterna_plugin(p);
                aviso(vt::str_printf(tr("%s fallaba y se ha desactivado"), p.nombre.c_str()));
                principal_plugins(principal_.get(), panel_abierto_ && titulo_ == tr("Plugins"), panel_.sel);
            }
    };
    pon_lengua();
    jobs.start(3, 512 * 1024);
    g_minis.start();
    sonidos_.empieza();
    color();
    principal_ = crea_principal();
    vita2d_set_clear_color(c::negro);

    while (true) {
        in.poll();
        g_gfx.time = vt::monotonic_seconds();
        g_gfx.frameNo++;
        jobs.poll();
        guiones.mira();
        g_minis.update();
        despierta_ = false;

        SceAppMgrSystemEvent ev;
        if (sceAppMgrReceiveSystemEvent(&ev) >= 0 && ev.systemEvent == SCE_APPMGR_SYSTEMEVENT_ON_RESUME) {
            VT_LOG("vuelve de la suspensión");
            actual()->al_volver();
        }

        if (g_gfx.frameNo % 15 == 0) atiende_livearea();
        if (g_gfx.frameNo % 60 == 1) mira_red();
        static unsigned vueltas = 0;  // con el wifi puesto también se corta: fecha mal, router sin internet, YouTube caído
        if (g_gfx.frameNo % 60 == 31 && vueltas != vt::http_recoveries()) {
            vueltas = vt::http_recoveries();
            VT_LOG("red: vuelve a responder");
            repite_lo_fallado();
        }
        static bool avisado = false;  // una vez basta: el historial se guarda cada 10 s
        if (!avisado && escritor.fallo()) avisado = true, aviso(tr("No se pudo guardar. ¿Está llena la tarjeta?"));
        vt::Player::reap();

        Pantalla* p = actual();
        std::vector<Accion> pie;
        const bool habia_video = ver_ != nullptr, tocado = in.tapped;
        const bool cruceta = in.repeat(vt::BTN_UP | vt::BTN_DOWN | vt::BTN_LEFT | vt::BTN_RIGHT);
        const int antes = panel_abierto_ ? panel_.sel : p->donde();
        uint32_t boton = 0;
        bool movido = false;
        if (ime_.active()) {
            std::string t;
            int r = ime_.poll(t);
            if (r != 0) {
                in.settle(6);
                auto f = std::move(al_escribir_);
                al_escribir_ = nullptr;
                if (r > 0 && f) f(t);
            }
        } else if (panel_abierto_) {
            pie = {{vt::BTN_CONFIRM, tr("Elegir"), [this] { panel_.acepta(); }},
                   {vt::BTN_CANCEL, tr("Cerrar"), [this] { cierra_panel(); }}};
            if (!(boton = ejecuta_pie(pie, in))) {
                Rect z = zona_panel();
                if (in.tapped && in.tapX < z.x) cierra_panel();
                else panel_.mueve(in, z);
                movido = panel_abierto_ && panel_.sel != antes;
            }
        } else {
            pie = p->pie();
            // Con el pie oculto, un toque abajo no debe activar rótulos que no se ven.
            bool toque = in.tapped;
            if (!p->pie_visible()) in.tapped = false;
            boton = ejecuta_pie(pie, in);
            if (!boton) {
                in.tapped = toque;
                p->mueve(in);
                movido = p == actual() && !panel_abierto_ && p->donde() != antes;
            }
        }

        // Un solo sonido por vuelta, y ninguno con un vídeo abierto.
        if (sonido_ == SON_NADA) {
            if (boton) sonido_ = boton & vt::BTN_CANCEL ? SON_VOLVER : boton & (vt::BTN_L | vt::BTN_R) ? SON_MOVER : SON_ACEPTAR;
            else if (tocado && !in.tapped) sonido_ = SON_ACEPTAR;
            else if (cruceta && movido) sonido_ = SON_MOVER;
        }
        if (store.settings.soundSet && !(habia_video && ver_)) sonidos_.toca(sonido_, store.settings.soundSet == 1);
        sonido_ = SON_NADA;

        p = actual();  // pudo cambiar
        if (!panel_abierto_) {
            pie = p->pie();
        } else {
            pie.clear();
            pie.push_back({vt::BTN_CONFIRM, tr("Elegir"), nullptr});
            pie.push_back({vt::BTN_CANCEL, tr("Cerrar"), nullptr});
        }
        g_gfx.beginFrame();
        vita2d_start_drawing();
        vita2d_clear_screen();
        p->dibuja(!panel_abierto_);
        if (panel_abierto_) {
            Rect z = zona_panel();
            g_gfx.rect(z.x, 0, z.w, PIE_Y, c::panel);
            letra_corta(z.x + 24, 20, z.w - 40, 19, c::texto2, titulo_, true);
            panel_.dibuja(z, true);
        }
        if (panel_abierto_ || p->pie_visible()) dibuja_pie(pie, in);
        if (g_gfx.time < aviso_hasta_) {
            float w = g_gfx.width(aviso_, 1.0f) + 44;
            g_gfx.roundRect(480 - w / 2, 424, w, 44, 6, c::sombra(235));
            letra_centro(480, 435, 18, c::blanco, aviso_);
        }
        // Lo que tarda cada vuelta sin contar la espera de pantalla. A 60 fps no puede pasar de 16,7 ms.
        static double peor = 0, desde = 0;
        static int largas = 0;
        const double ms = (vt::monotonic_seconds() - g_gfx.time) * 1000;
        peor = std::max(peor, ms);
        largas += ms > 16.6;
        if (g_gfx.time - desde > 10) {
            VT_LOG("bucle: vuelta más lenta %.1f ms, %d de más de 16,6 ms", peor, largas);
            jobs.post([] {  // fuera de este hilo: recorre toda la memoria libre
                const struct mallinfo m = mallinfo();
                SceKernelFreeMemorySizeInfo k{};
                k.size = sizeof k;
                sceKernelGetFreeMemorySize(&k);
                VT_LOG("memoria: %d KB en uso, %d KB pedidos; libres %d KB y %d KB de vídeo", (int)(m.uordblks / 1024), (int)(m.arena / 1024), (int)(k.size_user / 1024), (int)(k.size_cdram / 1024));
            }, nullptr, true);
            double espera;
            if (int n = sonidos_.tocados(espera)) VT_LOG("sonidos: %d, el más lento salió en %.1f ms", n, espera);
            if (!store.settings.color) color();  // pudo cambiar el mes
            peor = largas = 0;
            desde = g_gfx.time;
        }
        vita2d_end_drawing();
        vita2d_common_dialog_update();
        vita2d_swap_buffers();
        viejas_.clear();
        if (despierta_) sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
    }
}

}  // namespace yv
