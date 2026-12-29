// Los textos de la app en español, inglés y portugués. Sin dependencias de la consola: se prueba en el PC.
#pragma once

#include <map>
#include <string>

namespace yv {

enum Idioma { ES, EN, PT, IDIOMAS };

void pon_idioma(Idioma i);
Idioma idioma();
const char* codigo();  // "es", "en" o "pt"

// Los textos de un plugin, por delante de los propios; nullptr los quita. No se copian: deben durar siempre.
void pon_textos(const std::map<std::string, std::string, std::less<>>* t, const char* codigo);

// El texto en el idioma actual. La clave es el propio texto en español; si falta la traducción, sale en español.
const char* tr(const char* es);

}  // namespace yv
