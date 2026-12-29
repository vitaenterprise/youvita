// Explica los fallos con palabras y diciendo qué hacer. Sin dependencias de la consola: se prueba en el PC.
#pragma once

#include <string>

namespace yv {

struct Fallo {
    std::string titulo, consejo;
    bool reintentar = true;  // false: volver a pedirlo no cambiará nada
    bool empty() const { return titulo.empty(); }
    void clear() { *this = Fallo(); }
};

// `e` es el error técnico del motor; vacío da un Fallo vacío. `hay_red` dice si la consola está conectada ahora.
Fallo explica(const std::string& e, bool hay_red);
// Por qué YouTube no deja ver un vídeo: su estado y su motivo, ya escrito en el idioma de la app.
Fallo explica_video(const std::string& estado, const std::string& motivo, bool hay_red);
// Un vídeo que se cortó o no pudo empezar.
Fallo explica_corte(const std::string& e, bool hay_red);

}  // namespace yv
