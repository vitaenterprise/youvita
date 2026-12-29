// Los plugins con código en marcha: un hilo de prioridad mínima para todos. Aquí nadie espera su respuesta: llega en otro
// fotograma, o no llega. Todo lo público se llama desde el hilo que dibuja.
#pragma once

#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "guion.h"
#include "json_util.h"
#include "models.h"
#include "plugins.h"
#include "vita/threads.h"

namespace yv {

class Guiones {
public:
    std::function<void(const std::string& id)> al_fallar;  // tres fallos seguidos: hay que desactivarlo

    void pon(std::vector<Plugin> activos, const std::string& idioma);  // cierra los que sobran y abre los nuevos
    bool alguno(bool Permisos::*que) const;
    void abre_video(const vt::Item& it, double duracion, std::function<void(std::vector<Salto>)> listo);
    void filtra(const std::vector<vt::Item>& v, std::function<void(std::vector<std::string>)> listo);
    void opciones(const vt::Item& it, std::function<void(std::string id, std::vector<OpcionPlugin>)> listo);
    void elige(const std::string& id, const std::string& accion, const vt::Item& it, std::function<void(HechoPlugin)> listo);
    void mira();  // una vez por fotograma: entrega lo que haya

private:
    struct Abierto {
        std::unique_ptr<Guion> g;
        int fallos = 0;
    };
    void trabaja();
    void manda(std::function<void()> f);
    void entrega(std::function<void()> f);
    // En el hilo de los guiones. false si falla; el tercer fallo seguido lo cierra y avisa.
    bool llama(const std::string& id, const char* funcion, const std::string& arg, const std::function<bool(const std::string&)>& lee);

    std::vector<Plugin> activos_;
    std::string idioma_;
    std::map<std::string, Abierto> abiertos_;  // solo del hilo de los guiones
    std::mutex m_, m_hechos_;
    std::condition_variable cv_;
    std::deque<std::function<void()>> cola_;
    std::vector<std::function<void()>> hechos_;
    vt::Thread hilo_;
    bool en_marcha_ = false;
};

}  // namespace yv
