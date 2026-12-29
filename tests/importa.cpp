// Pruebas de src/importa.cpp en el PC.
#include <cstdio>

#include "importa.h"
using namespace yv;

static int total, fallos;
#define OK(x) (total++, (x) ? 0 : (fallos++, printf("FALLA l.%d: %s\n", __LINE__, #x)))

int main() {
    const std::string A = "UC" + std::string(22, 'a'), B = "UC" + std::string(22, 'b');
    const std::string cab = "Channel Id,Channel Url,Channel Title\n";
    auto v = lee_suscripciones(cab + A + ",http://www.youtube.com/channel/" + A + ",Canal uno\r\n" + B + ",x,\"Uno, dos \"\"tres\"\"\"\n\n");
    OK(v.size() == 2 && v[0].first == A && v[0].second == "Canal uno" && v[1].second == "Uno, dos \"tres\"");
    v = lee_suscripciones("\xEF\xBB\xBFID del canal,URL del canal,Título del canal\n" + A + ",u,Ñandú 日本");
    OK(v.size() == 1 && v[0].second == "Ñandú 日本");
    OK(lee_suscripciones(cab + A + ",u,a\n" + A + ",u,b\n").size() == 1);
    OK(lee_suscripciones(cab + A + "\n")[0].second == A);
    v = lee_suscripciones("{\"app_version\":\"1\",\"subscriptions\":[{\"service_id\":0,\"url\":\"https://www.youtube.com/channel/" + A +
                          "\",\"name\":\"Uno\"},{\"service_id\":1,\"url\":\"https://soundcloud.com/x\",\"name\":\"No\"},{\"url\":3}]}");
    OK(v.size() == 1 && v[0].first == A && v[0].second == "Uno");
    for (const char* t : {"", " ", "\n\n", "{", "{}", "{\"subscriptions\":3}", "[]", "hola,que,tal", "\"", "UC,UC,UC", "<html>UCaaaaaaaaaaaaaaaaaaaaaaaa</html"}) OK(lee_suscripciones(t).size() <= 1);
    OK(lee_suscripciones("hola,que,tal").empty() && lee_suscripciones(A + "a,x,y").empty());
    OK(lee_suscripciones(std::string(100000, '[')).empty() && lee_suscripciones("{" + std::string(100000, '[')).empty());
    std::string muchos;
    for (int i = 0; i < 1500; i++) {
        char id[32];
        snprintf(id, sizeof id, "UC%022d", i);
        muchos += std::string(id) + ",u,n\n";
    }
    OK(lee_suscripciones(muchos).size() == 1000);
    v = lee_suscripciones(A + ",u," + std::string(199, 'a') + "ñ" + "\n");
    OK(v.size() == 1 && v[0].second.size() == 199);
    printf("%d comprobaciones de importar, %d fallos\n", total, fallos);
    return fallos != 0;
}
