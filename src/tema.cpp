#include "tema.h"

#include <algorithm>
#include <vector>

namespace yv {

// Todos dejan leer el texto blanco encima: lo comprueba tests/tema.cpp.
const Tema kTemas[TEMAS] = {
    {"Plata", "Enero", 74, 88, 108},      {"Oro", "Febrero", 122, 88, 14},    {"Hoja", "Marzo", 52, 102, 32},
    {"Rosa", "Abril", 152, 48, 98},       {"Esmeralda", "Mayo", 8, 104, 70},  {"Lavanda", "Junio", 100, 74, 158},
    {"Turquesa", "Julio", 4, 98, 116},    {"Azul", "Agosto", 13, 74, 154},    {"Índigo", "Septiembre", 62, 56, 160},
    {"Naranja", "Octubre", 150, 70, 12},  {"Café", "Noviembre", 108, 74, 54}, {"Rojo", "Diciembre", 150, 28, 38},
};

namespace {
struct C {
    float r, g, b;
};
C mezcla(C a, C b, float x) { return {a.r + (b.r - a.r) * x, a.g + (b.g - a.g) * x, a.b + (b.b - a.b) * x}; }
uint32_t u(C c, float k = 1) {
    auto v = [k](float x) { return (uint32_t)std::max(0.0f, std::min(255.0f, x * k + 0.5f)); };
    return v(c.r) | v(c.g) << 8 | v(c.b) << 16 | 0xFF000000u;
}
}  // namespace

Tonos tonos(const Tema& t) {
    const C base{(float)t.r, (float)t.g, (float)t.b}, blanco{255, 255, 255};
    const float m = 255.0f / std::max({t.r, t.g, t.b});
    const C vivo{t.r * m, t.g * m, t.b * m};
    return {u(mezcla(blanco, vivo, 0.22f), 0.95f), u(mezcla(vivo, blanco, 0.65f)), u(mezcla(vivo, blanco, 0.42f)),
            u(base, 0.58f), u(base, 0.55f), u(base, 0.20f)};
}

bool pinta_fondo(const Tema& t, const std::string& ondas, uint32_t* dst, size_t paso) {
    constexpr int W = 960, H = 544, N = 1024;
    // Degradado en diagonal: 0,71 en una esquina, 1 pasado el centro y 0,45 en la otra. Con 8 bits de decimales.
    static const auto claro = [](float x) { return x < 0.55f ? 0.71f + 0.29f * x / 0.55f : 1 - 0.55f * (x - 0.55f) / 0.45f; };
    std::vector<uint32_t> g(N * 3);
    for (int i = 0; i < N; i++) {
        const float k = claro(i / (N - 1.0f)) * 256;
        g[i * 3] = (uint32_t)(t.r * k), g[i * 3 + 1] = (uint32_t)(t.g * k), g[i * 3 + 2] = (uint32_t)(t.b * k);
    }
    size_t o = 0;
    unsigned quedan = 0, onda = 0;
    uint32_t azar = 1;
    std::vector<uint32_t> fila(W);  // se escribe por filas: la memoria de la GPU es lenta punto a punto
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            if (!quedan) {
                if (o + 1 >= ondas.size()) return false;
                quedan = (uint8_t)ondas[o];
                onda = (uint8_t)ondas[o + 1];
                o += 2;
                if (!quedan) return false;
            }
            quedan--;
            const uint32_t* c = &g[(size_t)(x * H + y * W) * (N - 1) / (2 * W * H) * 3];
            azar = azar * 1664525 + 1013904223;
            const uint32_t ruido = azar >> 24;  // reparte el redondeo: sin él se ven franjas
            const uint32_t a = 256 - onda;
            const uint32_t r = (c[0] * a / 256 + onda * 255 + ruido) >> 8, v = (c[1] * a / 256 + onda * 255 + ruido) >> 8,
                           b = (c[2] * a / 256 + onda * 255 + ruido) >> 8;
            fila[x] = std::min(r, 255u) | std::min(v, 255u) << 8 | std::min(b, 255u) << 16 | 0xFF000000u;
        }
        std::copy(fila.begin(), fila.end(), dst + (size_t)y * paso);
    }
    return true;
}

}  // namespace yv
