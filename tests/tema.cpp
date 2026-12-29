// Pruebas de src/tema.cpp en el PC. Con un argumento, guarda ahí una lámina con los 12 fondos (PPM).
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>

#include "tema.h"
using namespace yv;

static double lin(double x) { x /= 255; return x <= 0.04045 ? x / 12.92 : std::pow((x + 0.055) / 1.055, 2.4); }
static double lum(uint32_t c) { return 0.2126 * lin(c & 255) + 0.7152 * lin(c >> 8 & 255) + 0.0722 * lin(c >> 16 & 255); }
static double contraste(uint32_t a, uint32_t b) {
    double x = lum(a), y = lum(b);
    return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}
static uint32_t con_blanco(uint32_t c, double k) {
    uint32_t r = 0;
    for (int i = 0; i < 24; i += 8) r |= (uint32_t)std::lround((c >> i & 255) * (1 - k) + 255 * k) << i;
    return r;
}

int main(int n, char** a) {
    int fallos = 0, total = 0;
    auto mira = [&](const Tema& t, const char* que, double v, double minimo) {
        total++;
        if (v < minimo) printf("FALLA %s, %s: %.2f, mínimo %.1f\n", t.nombre, que, v, minimo), fallos++;
    };
    std::ifstream f("assets/ondas.bin", std::ios::binary);
    std::string ondas((std::istreambuf_iterator<char>(f)), {});
    std::vector<uint32_t> p(1024 * 544), lamina(960 * 4 / 4 * 4 * 136 * 3);
    for (int i = 0; i < TEMAS; i++) {
        const Tema& t = kTemas[i];
        const Tonos s = tonos(t);
        const uint32_t fondo = t.r | t.g << 8 | t.b << 16, blanco = 0xFFFFFF;
        mira(t, "blanco sobre el fondo", contraste(blanco, fondo), 6);
        mira(t, "texto secundario sobre el fondo", contraste(s.texto2, fondo), 4.5);
        mira(t, "blanco sobre un botón", contraste(blanco, con_blanco(fondo, 28 / 255.)), 4.5);
        mira(t, "texto secundario sobre el panel", contraste(s.texto2, s.panel), 7);
        mira(t, "letra oscura sobre blanco", contraste(s.oscuro, blanco), 7);
        mira(t, "letra oscura sobre el acento", contraste(s.oscuro, s.acento), 4.5);
        mira(t, "acento sobre el fondo", contraste(s.acento, fondo), 4.5);
        mira(t, "acento sobre la sombra", contraste(s.acento, s.sombra), 6);
        mira(t, "pinta", pinta_fondo(t, ondas, p.data(), 1024), 1);
        for (int y = 0; y < 136; y++)
            for (int x = 0; x < 240; x++) lamina[(i / 4 * 136 + y) * 960 + i % 4 * 240 + x] = p[y * 4 * 1024 + x * 4];
    }
    mira(kTemas[0], "rechaza un archivo cortado", !pinta_fondo(kTemas[0], ondas.substr(0, 1000), p.data(), 1024), 1);
    if (n > 1) {
        std::ofstream o(a[1], std::ios::binary);
        o << "P6 960 408 255\n";
        for (int i = 0; i < 960 * 408; i++) o.put(lamina[i] & 255).put(lamina[i] >> 8 & 255).put(lamina[i] >> 16 & 255);
    }
    printf("%d comprobaciones, %d fallos\n", total, fallos);
    return fallos != 0;
}
