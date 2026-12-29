// Acepta los datos que YouTube añade al final de la respuesta.
#include "sugerencias.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace yv {

namespace {

// Caracteres con tilde y su versión sin tilde. Son dos bytes UTF-8 cada uno,
// así que en los emparejamientos usamos dos caracteres 'char'.
struct ParTilde {
    const char* con;
    const char* sin;
};
const ParTilde kTildes[] = {
    {"\xc3\xa1", "a"},  // á -> a
    {"\xc3\x81", "a"},  // Á -> a
    {"\xc3\xa9", "e"},  // é -> e
    {"\xc3\x89", "e"},  // É -> e
    {"\xc3\xad", "i"},  // í -> i
    {"\xc3\x8d", "i"},  // Í -> i
    {"\xc3\xb3", "o"},  // ó -> o
    {"\xc3\x93", "o"},  // Ó -> o
    {"\xc3\xba", "u"},  // ú -> u
    {"\xc3\x9a", "u"},  // Ú -> u
    {"\xc3\xbc", "u"},  // ü -> u
    {"\xc3\x9c", "u"},  // Ü -> u
    {"\xc3\xa3", "a"},  // ã -> a
    {"\xc3\x83", "a"},  // Ã -> a
    {"\xc3\xa2", "a"},  // â -> a
    {"\xc3\x82", "a"},  // Â -> a
    {"\xc3\xa0", "a"},  // à -> a
    {"\xc3\x80", "a"},  // À -> a
    {"\xc3\xaa", "e"},  // ê -> e
    {"\xc3\x8a", "e"},  // Ê -> e
    {"\xc3\xb5", "o"},  // õ -> o
    {"\xc3\x95", "o"},  // Õ -> o
    {"\xc3\xb4", "o"},  // ô -> o
    {"\xc3\x94", "o"},  // Ô -> o
    {"\xc3\xa7", "c"},  // ç -> c
    {"\xc3\x87", "c"},  // Ç -> c
    {"\xc3\xb1", "\xc3\xb1"},  // ñ -> ñ  (la ñ NO pasa a n)
    {"\xc3\x91", "\xc3\xb1"},  // Ñ -> ñ
};

// Añade un codepoint como UTF-8 a `s`.
void agrega_cp(std::string& s, uint32_t cp) {
    if (cp < 0x80) {
        s += (char)cp;
    } else if (cp < 0x800) {
        s += (char)(0xC0 | (cp >> 6));
        s += (char)(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        s += (char)(0xE0 | (cp >> 12));
        s += (char)(0x80 | ((cp >> 6) & 0x3F));
        s += (char)(0x80 | (cp & 0x3F));
    } else {
        s += (char)(0xF0 | (cp >> 18));
        s += (char)(0x80 | ((cp >> 12) & 0x3F));
        s += (char)(0x80 | ((cp >> 6) & 0x3F));
        s += (char)(0x80 | (cp & 0x3F));
    }
}

}  // namespace

std::string pliega(const std::string& s) {
    std::string r;
    r.reserve(s.size());
    bool ultimo_espacio = false;  // hay un espacio pendiente de poner
    const unsigned char* p = (const unsigned char*)s.data();
    size_t n = s.size();
    size_t i = 0;
    while (i < n) {
        unsigned char c = p[i];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0B || c == 0x0C) {
            // Los espacios no se ponen aún: se posponen para poder recortar
            // los del inicio y final y dejar solo uno entre palabras.
            if (!r.empty()) ultimo_espacio = true;
            ++i;
            continue;
        }
        if (ultimo_espacio) {
            r += ' ';
            ultimo_espacio = false;
        }
        // Dos bytes: ¿es una letra con tilde (o Ñ/ñ)? Se sustituye.
        if (i + 1 < n) {
            bool sust = false;
            for (const ParTilde& pt : kTildes) {
                if (p[i] == (unsigned char)pt.con[0] && p[i + 1] == (unsigned char)pt.con[1]) {
                    r += pt.sin;
                    sust = true;
                    i += 2;
                    break;
                }
            }
            if (sust) continue;
        }
        // Un byte: minúscula ASCII sin tilde (A-Z a-z).
        if (c >= 'A' && c <= 'Z') {
            r += (char)(c - 'A' + 'a');
            ++i;
            continue;
        }
        // El resto (acentos sueltos, ñ, japonés, emojis...) se copia intacto.
        r += (char)c;
        ++i;
    }
    return r;
}

namespace {

// Convierte un dígito hexadecimal a su valor; -1 si no es dígito.
int valor_hex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// Decodifica \uXXXX en `json` empezando en `pos` (justo después de la 'u'),
// escribiendo el codepoint (o U+FFFD si es sustituto suelto) en `cp`.
// Devuelve false si hay algún byte fuera del texto o no son 4 hex.
bool lee_hex4(const std::string& json, size_t pos, uint32_t& cp) {
    if (pos + 4 > json.size()) return false;
    uint32_t v = 0;
    for (int k = 0; k < 4; ++k) {
        int d = valor_hex(json[pos + (size_t)k]);
        if (d < 0) return false;
        v = (v << 4) | (uint32_t)d;
    }
    cp = v;
    return true;
}

// Escanea la cadena que empieza en json[pos] (la " inicial). Escribe el texto
// decodificado en `salida`. Devuelve false si el texto está cortado, hay un
// escape inválido o falta la comilla final. Si va bien, deja `pos` justo detrás de la cadena.
bool escanea_cadena(const std::string& json, size_t& pos, std::string& salida) {
    std::string t;
    size_t i = pos + 1;  // salta la comilla inicial
    while (i < json.size()) {
        unsigned char c = (unsigned char)json[i];
        if (c == '"') {
            salida.swap(t);  // cadena completa: ok
            pos = i + 1;
            return true;
        }
        if (c == '\\') {
            if (i + 1 >= json.size()) return false;  // cortado tras la barra
            char e = json[++i];
            switch (e) {
                case '"':  t += '"';  ++i; break;
                case '\\': t += '\\'; ++i; break;
                case '/':  t += '/';  ++i; break;
                case 'b':  t += '\b'; ++i; break;
                case 'f':  t += '\f'; ++i; break;
                case 'n':  t += '\n'; ++i; break;
                case 'r':  t += '\r'; ++i; break;
                case 't':  t += '\t'; ++i; break;
                case 'u': {
                    if (i + 5 >= json.size()) return false;  // sin 4 hex
                    uint32_t cp = 0;
                    if (!lee_hex4(json, i + 1, cp)) return false;
                    i += 4;  // salta los 4 hex (i apunta al último hex)
                    if (cp >= 0xD800 && cp <= 0xDBFF) {
                        // Sustituto alto: ¿viene pareja baja \uDCxx-\uDFxx?
                        // Después de i += 4, i apunta al 4º hex; el \ viene en i+1.
                        if (i + 5 < json.size() && json[i + 1] == '\\' && json[i + 2] == 'u') {
                            uint32_t cp2 = 0;
                            if (lee_hex4(json, i + 3, cp2) && cp2 >= 0xDC00 && cp2 <= 0xDFFF) {
                                cp = 0x10000 + ((cp - 0xD800) << 10) + (cp2 - 0xDC00);
                                i += 6;  // salta "\uXXXX" de la pareja
                            }
                        }
                        // Sin pareja: sustituto solitario -> U+FFFD.
                        if (cp >= 0xD800 && cp <= 0xDBFF) cp = 0xFFFD;
                    } else if (cp >= 0xDC00 && cp <= 0xDFFF) {
                        cp = 0xFFFD;  // sustituto bajo suelto
                    }
                    agrega_cp(t, cp);
                    ++i;  // apunta al carácter tras los hex/pareja
                    break;
                }
                default:
                    return false;  // escape desconocido
            }
        } else {
            t += (char)c;  // carácter normal (UTF-8 o ASCII)
            ++i;
        }
    }
    return false;  // llegó al fin sin cerrar la cadena
}

}  // namespace

bool lee_sugerencias(const std::string& json, std::vector<std::string>& salida) {
    salida.clear();
    std::vector<std::string> tmp;
    size_t i = 0;
    size_t n = json.size();
    auto saltar = [&]() {
        while (i < n && (json[i] == ' ' || json[i] == '\t' || json[i] == '\n' || json[i] == '\r'))
            ++i;
    };
    saltar();
    // Debe empezar por '['.
    if (i >= n || json[i] != '[') return false;
    ++i;
    saltar();
    // Primer elemento: la consulta (cadena, la ignoramos).
    if (i >= n || json[i] != '"') return false;
    std::string consulta;
    if (!escanea_cadena(json, i, consulta)) return false;
    saltar();
    if (i >= n || json[i] != ',') return false;
    ++i;
    saltar();
    // Segundo elemento: la lista de sugerencias.
    if (i >= n || json[i] != '[') return false;
    ++i;
    saltar();
    if (i < n && json[i] == ']') {
        ++i;  // lista vacía
    } else {
        while (true) {
            saltar();
            if (i >= n || json[i] != '"') return false;
            std::string elemento;
            if (!escanea_cadena(json, i, elemento)) return false;
            tmp.push_back(std::move(elemento));
            saltar();
            if (i >= n) return false;
            const char c = json[i++];
            if (c == ']') break;
            if (c != ',') return false;
        }
    }
    // YouTube añade más datos detrás de la lista. No interesan, pero deben estar completos: se avanza hasta
    // cerrar el primer corchete, contando niveles y sin mirar dentro de las cadenas.
    saltar();
    if (i >= n || (json[i] != ',' && json[i] != ']')) return false;
    for (size_t nivel = 1; nivel > 0;) {
        if (i >= n) return false;
        const char c = json[i];
        if (c == '"') {
            std::string nada;
            if (!escanea_cadena(json, i, nada)) return false;
            continue;
        }
        if (c == '[' || c == '{') ++nivel;
        if (c == ']' || c == '}') --nivel;
        ++i;
    }
    saltar();
    if (i != n) return false;
    salida.swap(tmp);
    return true;
}

std::vector<Sugerencia> mezcla(const std::string& consulta, const std::vector<std::string>& recientes,
                               const std::vector<std::string>& red, size_t maximo) {
    std::vector<Sugerencia> r;
    if (maximo == 0) return r;

    std::string q = pliega(consulta);
    bool consulta_vacia = q.empty();

    // Regla 3: sin repetidos. Clave: pliega() del texto. Se queda el primero.
    std::vector<std::string> vistos;
    auto ya_visto = [&](const std::string& texto) {
        for (const std::string& v : vistos)
            if (v == texto) return true;
        return false;
    };

    // 1. Recientes que empiezan por la consulta (comparando con pliega), 3 como
    //    mucho. Con consulta vacía: solo recientes, sin límite de 3.
    size_t puestas = 0;
    for (const std::string& rec : recientes) {
        if (r.size() >= maximo) break;
        std::string p = pliega(rec);
        if (p.empty() || p == q) continue;  // regla 4: vacíos y la propia consulta
        if (!consulta_vacia) {
            // ¿Empieza por la consulta? (comparación con pliega)
            if (p.size() < q.size() || p.compare(0, q.size(), q) != 0) continue;
            if (puestas >= 3) break;  // límite de 3 recientes
        }
        if (ya_visto(p)) continue;  // regla 3
        vistos.push_back(p);
        Sugerencia s;
        s.texto = rec;
        s.reciente = true;
        r.push_back(s);
        ++puestas;
    }

    // 2. Las de la red, en su orden, hasta completar `maximo`.
    //    Con consulta vacía: solo recientes, no se agregan las de la red.
    if (!consulta_vacia) {
        for (const std::string& texto : red) {
            if (r.size() >= maximo) break;
            std::string p = pliega(texto);
            if (p.empty() || p == q) continue;  // regla 4
            if (ya_visto(p)) continue;          // regla 3
            vistos.push_back(p);
            Sugerencia s;
            s.texto = texto;
            s.reciente = false;
            r.push_back(s);
        }
    }

    return r;
}

}  // namespace yv
