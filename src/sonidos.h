// Sonidos de la interfaz: un hilo propio que duerme mientras no hay nada que tocar.
#pragma once

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <vector>

#include "vita/threads.h"

namespace yv {

enum Sonido { SON_NADA = -1, SON_MOVER, SON_TECLA, SON_ACEPTAR, SON_VOLVER, SON_NEGAR, SON_TOTAL, SON_SILENCIO = SON_TOTAL };

class Sonidos {
public:
    void empieza();          // carga los archivos en su hilo
    void toca(Sonido s, bool de_consola);  // no espera nunca
    int tocados(double& peor_ms);  // cuántos desde la última vez y el que más tardó en salir

private:
    void trabaja();
    void lee_consola();
    std::vector<int16_t> muestras_[2][SON_TOTAL];  // 0: propios, 1: de la consola
    std::mutex m_;
    std::condition_variable cv_;
    Sonido pide_ = SON_NADA;
    bool de_consola_ = false;
    double pedido_ = 0, peor_ = 0;
    int cuantos_ = 0;
    vt::Thread hilo_;
};

}  // namespace yv
