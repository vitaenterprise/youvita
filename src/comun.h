// Piezas comunes de la interfaz: colores, iconos, foco, fichas de vídeo, listas y pie de botones.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "core/models.h"
#include "errores.h"
#include "idioma.h"
#include "tema.h"
#include "ui/gfx.h"
#include "vita/input.h"
#include "vita/thumbs.h"

namespace yv {

using vt::Input;
using vt::Item;
using vt::Rect;
using vt::rgba;

namespace c {
constexpr uint32_t blanco = rgba(255, 255, 255), negro = rgba(0, 0, 0);
constexpr uint32_t boton = rgba(255, 255, 255, 28), elegido = rgba(255, 255, 255, 62);
// Los que dependen del color del mes. Solo los cambia pon_tonos, en el hilo principal.
extern uint32_t texto2, acento, brillo, barra, panel, velo, oscuro;
uint32_t sombra(uint8_t alfa);
}  // namespace c

// Una acción del pie: la misma función responde al botón físico y al toque sobre su rótulo.
struct Accion {
    uint32_t boton;
    std::string texto;
    std::function<void()> hacer;
    bool repite = false;
};

enum Icono { I_BUSCAR, I_INICIO, I_GUARDADO, I_HISTORIAL, I_PAUSA, I_PLAY, I_AJUSTES, I_AMPLIAR, I_ATRAS, I_ADELANTE,
             I_AVISO, I_MARCADO, I_X, I_O, I_T, I_C, I_SUSCRIPCIONES, I_CANAL, I_COMENTARIOS };

constexpr float PIE_Y = 496, PIE_TOQUE_Y = 480;  // el pie se ve desde 496, pero se puede tocar desde 480

bool carga_recursos();
// El fondo se pinta en una textura que no se está viendo; al acabar se cambia por la otra.
void pon_temas(std::vector<Tema> t);  // los de los plugins, detrás de los 12 propios; una vez, al arrancar
int temas();
const Tema& el_tema(int i);
bool pinta_oculto(int tema);  // en cualquier hilo, de uno en uno
void muestra_oculto(int tema);  // en el principal
void fondo();
void icono(Icono i, float cx, float cy, float lado, uint32_t color = c::blanco);
void letra(float x, float y, float px, uint32_t color, const std::string& s, bool fuerte = false);
void letra_corta(float x, float y, float ancho, float px, uint32_t color, const std::string& s, bool fuerte = false);
void letra_centro(float cx, float y, float px, uint32_t color, const std::string& s, bool fuerte = false);
float parrafo(float x, float y, float ancho, float px, uint32_t color, const std::string& s, int lineas, bool fuerte = false);
void foco(const Rect& r, float radio = 4);
void reloj_y_bateria();
void dibuja_fallo(const Fallo& f, float cx, float cy, float ancho, bool grande = true);  // centrado en cy
void giro(float cx, float cy);

void dibuja_pie(const std::vector<Accion>& a, const Input& in);
// Ejecuta como mucho una acción: la del botón pulsado o la del rótulo tocado.
uint32_t ejecuta_pie(std::vector<Accion>& a, Input& in);  // devuelve su botón, o 0

void miniatura(const Item& it, const Rect& r);
std::string datos(const Item& it);  // "Canal · hace 5 horas · 48 k vistas"
Item limpia(Item it);
std::string edad(int64_t unix_s);  // "hace 3 días"
std::vector<Item> limpia(const std::vector<Item>& v);  // quita directos, Shorts y repetidos

// Lista vertical de opciones con filas de 64 px.
struct Fila {
    std::string texto, valor;
    std::function<void()> hacer;
    bool marcada = false;
};
class Lista {
public:
    std::vector<Fila> filas;
    int sel = 0;
    void pon(std::vector<Fila> f, int s = 0);
    bool mueve(Input& in, const Rect& r);  // false si se quiso subir desde la primera fila
    void dibuja(const Rect& r, bool con_foco);
    void acepta();

private:
    float y_ = 0;
    bool mueve_ = true;  // la vista sigue al foco (botones) o el foco a la vista (dedo)
};

// Cuadrícula de vídeos, 4 por fila.
class Cuadricula {
public:
    std::vector<Item> v;
    int sel = 0;
    std::function<void(int)> abrir;
    bool mueve(Input& in, const Rect& r);  // false si se quiso subir desde la primera fila
    void dibuja(const Rect& r, bool con_foco);
    bool cerca_del_final() const { return (int)v.size() - sel <= 8; }
    void al_principio() { sel = 0, y_ = 0; }

private:
    float y_ = 0;
    bool mueve_ = true;  // la vista sigue al foco (botones) o el foco a la vista (dedo)
};

extern vt::ThumbCache g_minis;

}  // namespace yv
