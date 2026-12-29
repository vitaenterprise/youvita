// Tarjeta llena: guardar falla, lo que había no se pierde y no queda un archivo a medias.
#include <signal.h>
#include <sys/resource.h>

#include <cstdio>
#include <string>

#include "util.h"

int main(int, char** a) {
    const std::string r = std::string(a[1]) + "/h.json", viejo(3000, 'a'), nuevo(50000, 'b');
    std::string t;
    int mal = 0;
    auto mira = [&](bool ok, const char* q) { if (!ok) mal++, printf("FALLA: %s\n", q); };
    mira(vt::write_file_atomic(r, viejo), "guardar con sitio");
    signal(SIGXFSZ, SIG_IGN);
    rlimit l{8192, RLIM_INFINITY};  // el sistema corta de verdad la escritura a los 8 KB
    setrlimit(RLIMIT_FSIZE, &l);
    mira(!vt::write_file_atomic(r, nuevo), "sin sitio debe fallar");
    mira(vt::read_file(r, t) && t == viejo, "lo anterior sigue");
    mira(!vt::read_file(r + ".tmp", t), "no queda el temporal");
    l.rlim_cur = RLIM_INFINITY;
    setrlimit(RLIMIT_FSIZE, &l);
    vt::simulate_full_card(true);
    mira(!vt::write_file_atomic(r, nuevo) && vt::read_file(r, t) && t == viejo, "simulada");
    vt::simulate_full_card(false);
    mira(vt::write_file_atomic(r, nuevo) && vt::read_file(r, t) && t == nuevo, "vuelve a guardar");
    printf("tarjeta llena: %d fallos\n", mal);
    return mal != 0;
}
