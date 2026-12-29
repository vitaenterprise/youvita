// Lee las suscripciones exportadas de YouTube (Google Takeout, CSV) o de NewPipe (JSON). Con pruebas en tests/importa.cpp.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace yv {

// Pares {id del canal, nombre}, sin repetir y como mucho 1000. Vacío si no se reconoce nada.
std::vector<std::pair<std::string, std::string>> lee_suscripciones(const std::string& texto);

}  // namespace yv
