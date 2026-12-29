// Estructura de la app: una pantalla principal con secciones, la de "Ver" encima y un panel de opciones.
#pragma once

#include <atomic>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "comun.h"
#include "guiones.h"
#include "plugins.h"
#include "sonidos.h"
#include "core/innertube.h"
#include "core/store.h"
#include "vita/ime.h"
#include "vita/threads.h"

namespace yv {

// Base de lo que pide cosas a otros hilos.
class ConTrabajo {
public:
    virtual ~ConTrabajo() = default;

protected:
    // Trabajo en otro hilo; `listo` se ejecuta en el principal y solo si el objeto sigue vivo.
    template <class T, class W, class D>
    void aparte(W trabajo, D listo, bool sin_prisa = false);
    std::shared_ptr<bool> viva_ = std::make_shared<bool>(true);
};

class Pantalla : public ConTrabajo {
public:
    virtual void mueve(Input& in) = 0;      // cruceta, arrastres y toques propios
    virtual void dibuja(bool con_foco) = 0;
    virtual std::vector<Accion> pie() = 0;  // todo lo que hacen los botones en este momento
    virtual bool pie_visible() const { return true; }
    virtual int donde() const { return 0; }  // cambia si el foco cambia de sitio: sirve para el sonido de moverse
    virtual void vuelve_la_red() {}  // la consola se ha vuelto a conectar: repetir lo que falló
    virtual void quita_ocultos() {}  // un plugin ha escondido vídeos: ver App::oculto
    virtual void al_volver() {}  // la consola o la app vuelven de estar suspendidas
};

// Escribe archivos y el registro en su propio hilo. Si se guarda otra vez el mismo antes de escribirlo, solo va el último.
class Escritor {
public:
    void empieza();
    void escribe(const std::string& ruta, std::function<std::string()> datos);
    void anota(const std::string& ruta, std::string linea);  // añade una línea al registro
    bool fallo() const { return fallo_; }  // algo no se pudo guardar

private:
    void trabaja();
    std::mutex m_;
    std::condition_variable cv_;
    std::vector<std::pair<std::string, std::function<std::string()>>> cola_;
    std::string registro_, lineas_;
    std::atomic<bool> fallo_{false};
    vt::Thread hilo_;
};

class App : public ConTrabajo {
public:
    vt::InnerTube yt;
    vt::Store store;
    vt::JobPool jobs;
    Escritor escritor;
    Input in;

    void corre(const std::string& carpeta);

    void ver(const std::vector<Item>& lista, int i, const std::string& origen);
    void cierra_ver();
    void canal(const std::string& id, const std::string& nombre);  // cierra el vídeo
    void cierra_canal();
    void busca();  // va a Buscar con el teclado abierto
    void teclado(const std::string& titulo, const std::string& texto, std::function<void(const std::string&)> f);
    void cierra_teclado();
    void seguir();  // el último vídeo a medias
    void panel(const std::string& titulo, std::vector<Fila> filas, int sel = 0);
    void cierra_panel() { panel_abierto_ = false; }
    void elige_en_panel(int i) { panel_.sel = i; }
    void opciones_de(const Item& it, std::vector<Fila> extra = {});
    void aviso(const std::string& s);
    void niega(const std::string& s);  // aviso de que algo no se puede hacer
    bool pon_lengua();  // aplica el idioma del ajuste o el de la consola; true si ha cambiado
    // Plugins de datos: se leen una vez al arrancar y se activan o desactivan sin reiniciar.
    const std::vector<Plugin>& plugins() const { return plugins_; }
    bool activo(const Plugin& p) const;
    void alterna_plugin(const Plugin& p);
    // Pide a los plugins que filtren una lista ya puesta. Lo escondido se recuerda hasta cerrar la app.
    void filtra(const std::vector<Item>& v);
    bool oculto(const Item& it) const { return store.hidden(it) || ocultos_.count(it.id); }
    Guiones guiones;
    void color();  // aplica el del ajuste o el del mes, si ha cambiado
    void suena(Sonido s) { sonido_ = s; }  // en vez del que tocaría por el botón pulsado
    void guarda(const Item& it);
    bool hay_red() const { return red_; }
    void despierta() { despierta_ = true; }

private:
    void atiende_livearea();
    void mira_red();
    void repite_lo_fallado();
    Rect zona_panel() const { return Rect{560, 60, 400, 416}; }
    Pantalla* actual() { return teclado_ ? teclado_.get() : ver_ ? ver_.get() : canal_ ? canal_.get() : principal_.get(); }
    // De abajo arriba: principal, canal y vídeo. Las cerradas se destruyen al final del fotograma.
    std::unique_ptr<Pantalla> principal_, canal_, ver_, teclado_;
    std::vector<std::unique_ptr<Pantalla>> viejas_;
    vt::Ime ime_;
    Sonidos sonidos_;
    Sonido sonido_ = SON_NADA;
    int tema_ = -1;
    void carga_plugins(const std::string& carpeta);
    void perfiles();
    void guiones_activos();
    std::set<std::string> ocultos_, filtrados_;
    uint32_t num_panel_ = 0;  // para no añadir opciones a un panel que ya es otro
    std::vector<Plugin> plugins_;
    std::vector<std::string> claves_color_;  // "plugin/número" de cada color añadido, en el orden de pon_temas
    std::string carpeta_;
    bool red_ = true;
    bool pintando_ = false;
    std::function<void(const std::string&)> al_escribir_;
    Lista panel_;
    std::string titulo_, aviso_;
    double aviso_hasta_ = 0;
    bool panel_abierto_ = false, despierta_ = false;
};

extern App* g_app;

template <class T, class W, class D>
void ConTrabajo::aparte(W trabajo, D listo, bool sin_prisa) {
    auto r = std::make_shared<T>();
    std::weak_ptr<bool> viva = viva_;
    g_app->jobs.post([r, trabajo]() mutable { *r = trabajo(); },
                     [r, viva, listo]() mutable {
                         if (viva.lock()) listo(*r);
                     }, sin_prisa);
}

std::unique_ptr<Pantalla> crea_principal();
std::unique_ptr<Pantalla> crea_ver(const std::vector<Item>& lista, int i, const std::string& origen);
std::unique_ptr<Pantalla> crea_teclado(const std::string& titulo, const std::string& texto,
                                       std::function<void(const std::string&)> listo);
std::unique_ptr<Pantalla> crea_canal(const std::string& id, const std::string& nombre);
void principal_busca(Pantalla* p);
void principal_busca_esto(Pantalla* p, const std::string& q);
void principal_refresca(Pantalla* p);
extern const char* const VERSION;
void principal_plugins(Pantalla* p, bool panel, int sel);  // uno se ha desactivado solo
void principal_suscripciones(Pantalla* p);

}  // namespace yv
