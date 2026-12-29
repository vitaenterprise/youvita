// Un plugin con código: su propio motor de JavaScript, encerrado (docs/plugins.md). Se usa siempre desde un solo hilo, que
// nunca es el que dibuja. Sin dependencias de la consola: tests/guion.cpp lo prueba en el PC.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace yv {

struct Permisos {
    bool red = false, saltar = false, filtrar = false, menu = false;
    std::vector<std::string> dominios;
    std::string firma() const;  // cambia si pide algo distinto: entonces hay que volver a aceptarlo
};

bool dominio_valido(const std::string& d);  // un nombre público; ni IP ni la red de casa
bool url_permitida(const std::string& url, const std::vector<std::string>& dominios);
std::string sha256(const std::string& s);  // en hexadecimal

struct RespuestaRed {
    int estado = 0;  // 0 si no hubo respuesta
    std::string texto;
};
using PideRed = std::function<RespuestaRed(const std::string& url)>;

class Guion {
public:
    static constexpr size_t MEMORIA = 8 << 20, RESULTADO = 256 * 1024;
    static constexpr double TIEMPO = 0.5;  // de cálculo por llamada, sin contar la espera de la red

    Guion(const std::string& id, const Permisos& p, const std::string& idioma, PideRed red);
    ~Guion();
    Guion(const Guion&) = delete;
    Guion& operator=(const Guion&) = delete;

    bool carga(const std::string& js, std::string* error);
    bool tiene(const char* funcion);
    // Argumentos (una lista) y resultado en JSON. false si falla, tarda o gasta de más.
    bool llama(const char* funcion, const std::string& argumentos, std::string& resultado, std::string* error);
    size_t memoria() const;

private:
    struct Dentro;
    std::unique_ptr<Dentro> d_;
};

// Lo que devuelve un plugin, ya comprobado. false si no tiene la forma esperada.
struct Salto {
    double desde = 0, hasta = 0;
    std::string nombre;
};
struct OpcionPlugin {
    std::string nombre, accion;
};
struct HechoPlugin {
    std::string aviso, buscar;
};
bool lee_saltos(const std::string& json, double duracion, std::vector<Salto>& v);  // en orden y sin solaparse
bool lee_ids(const std::string& json, std::vector<std::string>& v);
bool lee_opciones(const std::string& json, std::vector<OpcionPlugin>& v);
bool lee_hecho(const std::string& json, HechoPlugin& h);

}  // namespace yv
