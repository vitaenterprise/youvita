// Plugins de datos: colores, filas de Inicio, idiomas y perfiles de cliente, en JSON y sin código (docs/plugins.md).
// No se fía de lo que lee: un plugin mal hecho se rechaza entero y dice por qué. Se prueba en el PC.
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "guion.h"

namespace yv {

struct ColorPlugin {
    std::string nombre;
    uint8_t r = 0, g = 0, b = 0;
};
struct FilaPlugin {
    std::string nombre, buscar, canal;  // una búsqueda o un canal
};
using Textos = std::map<std::string, std::string, std::less<>>;  // del español al otro idioma

struct Plugin {
    std::string id, nombre, version, autor;
    std::string fallo;  // si no está vacío, el plugin no se usa
    std::vector<ColorPlugin> colores;
    std::vector<FilaPlugin> filas;
    std::string idioma, hl;  // nombre del idioma y código para YouTube
    Textos textos;
    std::string clientes;  // con la forma de clients.json
    std::string codigo;    // main.js; vacío si es solo de datos
    Permisos permisos;
};

bool muy_hondo(const std::string& json);  // demasiados niveles para el analizador, que es recursivo
Plugin lee_plugin(const std::string& id, const std::string& json, const std::string& codigo = "");
// Una carpeta por plugin con su plugin.json, por orden alfabético. Como mucho 32.
std::vector<Plugin> lee_plugins(const std::string& carpeta);

}  // namespace yv
