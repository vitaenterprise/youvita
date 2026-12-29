// Pruebas de src/plugins.cpp en el PC. Uso: plugins <carpeta de ejemplos>
#include <cmath>
#include <cstdio>

#include "idioma.h"
#include "plugins.h"
#include "tema.h"
using namespace yv;

static int total, fallos;
#define OK(x) (total++, (x) ? 0 : (fallos++, printf("FALLA l.%d: %s\n", __LINE__, #x)))
static Plugin P(const std::string& dentro) { return lee_plugin("prueba", "{\"api\":1,\"nombre\":\"Prueba\"," + dentro + "}"); }
static double lum(uint32_t c) {
    auto l = [](double x) { return x /= 255, x <= 0.04045 ? x / 12.92 : std::pow((x + 0.055) / 1.055, 2.4); };
    return 0.2126 * l(c & 255) + 0.7152 * l(c >> 8 & 255) + 0.0722 * l(c >> 16 & 255);
}
static double contraste(uint32_t a, uint32_t b) { return (std::max(lum(a), lum(b)) + .05) / (std::min(lum(a), lum(b)) + .05); }

int main(int n, char** a) {
    for (const char* s : {"", "{", "[]", "null", "{\"api\":1}", "{\"api\":2,\"colores\":[{\"nombre\":\"a\",\"color\":\"#112233\"}]}", "{\"api\":\"x\"}"})
        OK(!lee_plugin("x", s).fallo.empty());
    OK(!lee_plugin("x", std::string(200000, '[')).fallo.empty());
    OK(!lee_plugin("x", std::string(300000, ' ')).fallo.empty());

    OK(P("\"colores\":[{\"nombre\":\"a\",\"color\":\"#0D4A9A\"}]").colores.size() == 1);
    for (const char* c : {"0D4A9A", "#0D4A9", "#0D4A9AF", "#GG4A9A", "#-1-2-3", "", "rojo"})
        OK(!P(std::string("\"colores\":[{\"nombre\":\"a\",\"color\":\"") + c + "\"}]").fallo.empty());
    OK(!P("\"colores\":[{\"color\":\"#112233\"}]").fallo.empty());
    OK(!P("\"colores\":[7,null]").fallo.empty());
    // Cualquier color queda legible, también el blanco y el negro.
    double peor = 99, acento = 99, segundo = 99;
    for (int r = 0; r < 256; r += 51)
        for (int g = 0; g < 256; g += 51)
            for (int b = 0; b < 256; b += 51) {
                char x[8];
                snprintf(x, sizeof x, "#%02x%02x%02x", r, g, b);
                const Plugin p = P(std::string("\"colores\":[{\"nombre\":\"a\",\"color\":\"") + x + "\"}]");
                if (p.colores.size() != 1) { OK(false); continue; }
                const ColorPlugin& c = p.colores[0];
                const uint32_t f = c.r | c.g << 8 | c.b << 16;
                const Tonos t = tonos(Tema{"", "", c.r, c.g, c.b});
                peor = std::min(peor, contraste(0xFFFFFF, f)), acento = std::min(acento, contraste(t.acento & 0xFFFFFF, f));
                segundo = std::min(segundo, contraste(t.texto2 & 0xFFFFFF, f));
            }
    printf("216 colores: blanco %.2f, acento %.2f, texto secundario %.2f\n", peor, acento, segundo);
    OK(peor >= 6), OK(acento >= 4.5), OK(segundo >= 4.5);

    OK(P("\"filas\":[{\"nombre\":\"Lo-fi\",\"buscar\":\"lofi\"}]").filas.size() == 1);
    OK(P("\"filas\":[{\"nombre\":\"TED\",\"canal\":\"UCAuUUnT6oDeKwE6v1NGQxug\"}]").filas.size() == 1);
    for (const char* f : {"{\"nombre\":\"a\"}", "{\"buscar\":\"a\"}", "{\"nombre\":\"a\",\"canal\":\"UC\"}", "{\"nombre\":\"a\",\"canal\":\"UC/../../../../../../abc\"}",
                          "{\"nombre\":\"a\",\"buscar\":\"b\",\"canal\":\"UCAuUUnT6oDeKwE6v1NGQxug\"}", "3"})
        OK(!P(std::string("\"filas\":[") + f + "]").fallo.empty());

    auto idioma_ = [](const char* k, const char* v) {
        return P(std::string("\"idioma\":{\"nombre\":\"Français\",\"youtube\":\"fr\",\"textos\":{\"") + k + "\":\"" + v + "\"}}");
    };
    OK(idioma_("%d vídeos", "%d vidéos").textos.size() == 1);
    for (const char* v : {"%s vidéos", "vidéos", "%d %d", "%n", "%d vidéos %", "%dd%s", "100% %d"}) OK(!idioma_("%d vídeos", v).fallo.empty());
    OK(!idioma_("Buscar", "%s").fallo.empty());
    OK(idioma_("Buscar", "").fallo.empty());
    OK(!P("\"idioma\":{\"nombre\":\"a\",\"youtube\":\"../x\",\"textos\":{}}").fallo.empty());

    const Plugin fr = idioma_("Buscar", "Rechercher");
    pon_idioma(EN);
    pon_textos(&fr.textos, "fr");
    OK(std::string(tr("Buscar")) == "Rechercher"), OK(std::string(tr("Inicio")) == "Home"), OK(std::string(codigo()) == "fr");
    pon_textos(nullptr, "");
    OK(std::string(tr("Buscar")) == "Search"), OK(std::string(codigo()) == "en");
    pon_idioma(ES);

    OK(P("\"clientes\":{\"clients\":{}}").fallo.empty()), OK(!P("\"clientes\":[]").fallo.empty());
    const Plugin medias = P("\"colores\":[{\"nombre\":\"a\",\"color\":\"#112233\"}],\"filas\":[1]");
    OK(!medias.fallo.empty() && medias.colores.empty() && medias.nombre == "Prueba");

    OK(lee_plugins("/no/existe").empty());
    if (n > 1) {
        const auto v = lee_plugins(a[1]);
        OK(!v.empty());
        for (const Plugin& p : v) {
            total++;
            if (!p.fallo.empty()) printf("FALLA el ejemplo %s: %s\n", p.id.c_str(), p.fallo.c_str()), fallos++;
        }
    }
    printf("%d comprobaciones de plugins, %d fallos\n", total, fallos);
    return fallos != 0;
}
