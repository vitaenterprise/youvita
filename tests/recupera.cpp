#include <cstdio>

#include "recovery.h"

int main() {
    vt::Recovery r;
    int mal = 0;
    auto mira = [&](unsigned n, const char* q) { if (r.times() != n) mal++, printf("FALLA: %s\n", q); };
    r.note(true); mira(0, "todo bien no es una vuelta");
    for (int i = 0; i < 20; i++) r.note(false), r.note(true), r.note(false), r.note(false), r.note(true);
    mira(0, "fallos sueltos no cuentan");
    for (int i = 0; i < 9; i++) r.note(false);
    mira(0, "aún caído");
    r.note(true); r.note(true); mira(1, "vuelve una sola vez");
    for (int i = 0; i < 3; i++) r.note(false);
    r.note(true); mira(2, "y otra");
    printf("vuelta de la red: %d fallos\n", mal);
    return mal != 0;
}
