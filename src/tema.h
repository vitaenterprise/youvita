// El color de la interfaz: uno por mes. Sin dependencias de la consola, para poder probarlo en el PC.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

namespace yv {

struct Tema {
    const char *nombre, *mes;
    uint8_t r, g, b;  // el tono más claro del fondo
};
constexpr int TEMAS = 12;
extern const Tema kTemas[TEMAS];  // de enero a diciembre

struct Tonos {
    uint32_t texto2, acento, brillo, panel, oscuro, sombra;  // 0xAABBGGRR
};
Tonos tonos(const Tema& t);

// Pinta el fondo de 960×544 en `dst` (RGBA, `paso` píxeles por fila). `ondas` es assets/ondas.bin.
bool pinta_fondo(const Tema& t, const std::string& ondas, uint32_t* dst, size_t paso);

}  // namespace yv
