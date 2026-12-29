// Reparto de imágenes entre refrescos de pantalla: cuántas se pierden y cuántas de golpe.
#include <cmath>
#include <cstdio>
#include <random>
#include <vector>

#include "frame_pick.h"

struct R { int perdidas = 0, seguidas = 0, repetidas = 0; double atraso = 0; };  // atraso en segundos reales

// `parón`: a los 5 s la pantalla se queda parada ese tiempo.
static R pasa(double fps, double seg, double vel = 1, double paron = 0) {
    const double dur = 1 / fps, vs = 1 / 59.94;
    std::mt19937 az(1);
    std::uniform_real_distribution<double> vaiven(-0.003, 0.003);
    long ultima = -1;
    R r;
    double extra = 0;
    for (long k = 0; k * vs < seg; k++) {
        if (paron > 0 && k == 300) extra = paron;
        const double real = (k * vs + extra) * vel, pos = real + vaiven(az);
        std::vector<double> listas;
        for (int i = 1; i <= 7; i++) listas.push_back((ultima + i) * dur);  // siete ya descodificadas
        const int e = vt::pick_frame(listas.data(), 7, pos, dur);
        if (e < 0) { r.repetidas++; continue; }
        r.perdidas += e, r.seguidas = std::max(r.seguidas, e);
        ultima += e + 1;
        if (k > 400) r.atraso = std::max(r.atraso, (real - ultima * dur) / vel);
    }
    return r;
}

int main() {
    int mal = 0;
    auto mira = [&](bool ok, const char* q, const R& r) {
        printf("%s %s: %d perdidas, %d de golpe, %d repetidas, atraso %.0f ms\n", ok ? "bien " : "FALLA", q, r.perdidas, r.seguidas, r.repetidas, r.atraso * 1000);
        mal += !ok;
    };
    R r = pasa(60, 600);  // sobran 0,06 por segundo: 36
    mira(r.perdidas >= 34 && r.perdidas <= 38 && r.seguidas == 1 && r.repetidas <= 3 && r.atraso < 0.045, "60,00 en 59,94", r);
    r = pasa(59.94, 600);
    mira(r.perdidas <= 1 && r.repetidas <= 3 && r.atraso < 0.045, "59,94 en 59,94", r);
    r = pasa(30, 600);
    mira(r.perdidas == 0 && r.atraso < 0.045, "30 en 59,94", r);
    r = pasa(24, 600);
    mira(r.perdidas == 0 && r.atraso < 0.05, "24 en 59,94", r);
    r = pasa(60, 60, 1.5);
    mira(r.seguidas <= 1 && r.atraso < 0.06, "60 a velocidad 1,5", r);
    r = pasa(30, 60, 2);  // a velocidad 2 la app no deja pasar de 30: ver elige_formato()
    mira(r.seguidas <= 1 && r.atraso < 0.045, "30 a velocidad 2", r);
    r = pasa(60, 60, 1, 0.1);
    mira(r.seguidas >= 3 && r.atraso < 0.045, "tras un parón de 100 ms se pone al día", r);
    printf("imágenes: %d fallos\n", mal);
    return mal != 0;
}
