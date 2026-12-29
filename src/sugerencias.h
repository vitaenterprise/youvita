// Sugerencias de búsqueda: lee la respuesta de YouTube y la mezcla con las búsquedas recientes.
// C++17 y solo la biblioteca estándar.
#pragma once

#include <string>
#include <vector>

namespace yv {

struct Sugerencia {
    std::string texto;
    bool reciente = false;  // viene de las búsquedas recientes
};

// Texto para comparar: minúsculas y sin tildes (á é í ó ú ü y sus mayúsculas), Ñ pasa a ñ pero la ñ
// NO se convierte en n. Quita espacios al inicio y al final, y deja uno solo entre palabras.
// El resto de caracteres UTF-8 (japonés, emojis...) se conserva intacto.
std::string pliega(const std::string& s);

// Lee la respuesta del servidor: ["consulta",["sugerencia 1","sugerencia 2"], ...lo que sea... ]
// Entiende todos los escapes de JSON, también \uXXXX y los pares sustitutos (emojis), y los pasa a UTF-8.
// Devuelve false, y deja `salida` vacía, si el texto está cortado o no tiene esa forma. Nunca lee fuera
// del texto ni lanza excepciones. Una lista vacía es válida: ["x",[]] devuelve true.
// Un sustituto suelto (sin su pareja) se convierte en U+FFFD.
bool lee_sugerencias(const std::string& json, std::vector<std::string>& salida);

// Lista final, de `maximo` elementos como mucho:
//  1. Primero las recientes que empiezan por la consulta (comparando con pliega), en su orden, 3 como mucho.
//  2. Después las de la red, en su orden.
//  3. Sin repetidos: dos textos son iguales si pliega() da lo mismo. Se queda el que salió primero.
//  4. Nunca incluye textos vacíos ni uno igual a la propia consulta.
// Con la consulta vacía: solo recientes, sin el límite de 3.
std::vector<Sugerencia> mezcla(const std::string& consulta, const std::vector<std::string>& recientes,
                               const std::vector<std::string>& red, size_t maximo);

}  // namespace yv
