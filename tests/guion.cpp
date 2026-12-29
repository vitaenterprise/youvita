// Pruebas de src/guion.cpp en el PC: que un plugin funcione y, sobre todo, que uno malo no pueda hacer daño.
#include <cstdio>

#include "guion.h"
#include "plugins.h"
#include "util.h"
using namespace yv;

static int total, fallos;
#define OK(x) (total++, (x) ? 0 : (fallos++, printf("FALLA l.%d: %s\n", __LINE__, #x)))

static Permisos todo() {
    Permisos p;
    p.red = p.saltar = p.filtrar = p.menu = true;
    p.dominios = {"sponsor.ajay.app"};
    return p;
}
static std::string pedida;
static RespuestaRed red(const std::string& u) {
    pedida = u;
    return {200, "[{\"videoID\":\"otro\",\"segments\":[]},{\"videoID\":\"dQw4w9WgXcQ\",\"segments\":[{\"category\":\"sponsor\",\"segment\":[10.5,20]}]}]"};
}
// Carga `js`, llama a f(argumentos) y devuelve el resultado o "!" y el error.
static std::string prueba(const std::string& js, const std::string& arg = "[]") {
    Guion g("prueba", todo(), "es", red);
    std::string e, r;
    if (!g.carga(js, &e)) return "!!" + e;
    if (!g.llama("f", arg, r, &e)) {
        // Después de un fallo, el motor tiene que seguir sirviendo.
        std::string r2;
        if (g.carga("function despues() { return 7 }", nullptr) && !(g.llama("despues", "[]", r2, nullptr) && r2 == "7")) return "ROTO tras " + e;
        return "!" + e;
    }
    return r;
}
static bool falla(const std::string& r) { return !r.empty() && r[0] == '!'; }

int main(int n, char** a) {
    OK(sha256("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    OK(sha256("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    OK(sha256(std::string(1000, 'a')) == "41edece42d63e8d9bf515a9ba6932e1c20cbc9f5a5d134645adb5db1b9737ea3");

    for (const char* d : {"sponsor.ajay.app", "a.co", "x-y.example.com"}) OK(dominio_valido(d));
    for (const char* d : {"", "localhost", "192.168.0.1", "1.2.3.4", "router.lan", "nas.local", "a..com", ".com", "a.com.", "EJEMPLO.com", "a.com:80",
                          "a.com/x", "u@a.com", "*.com", "0x7f.1", "[::1]", "x.internal"})
        OK(!dominio_valido(d));
    const std::vector<std::string> d1 = {"a.com"};
    for (const char* u : {"https://a.com", "https://a.com/x?y=1#z", "https://a.com?x"}) OK(url_permitida(u, d1));
    for (const char* u : {"http://a.com", "https://b.com", "https://a.com.b.com", "https://a.com@b.com/", "https://b.com/a.com", "https://a.com:8080/", "https://u:p@a.com/",
                          "https://a.com\\@b.com", "https://A.com", "https://a.com/ x", "https://a.com/\r\nHost: b", "file:///ux0:", "HTTPS://a.com", "https://", "",
                          "https://b.com#a.com", "https://sub.a.com"})
        OK(!url_permitida(u, d1));

    OK(prueba("function f(x) { return x.a + 1 }", "[{\"a\":2}]") == "3");
    OK(prueba("function f() {}") == "null");
    OK(prueba("function f() { return youvita.sha256('abc').slice(0, 4) + youvita.idioma + youvita.api }") == "\"ba78es1\"");
    OK(prueba("function f(a, b) { return [b, a] }", "[1,2]") == "[2,1]");
    OK(prueba("function f() { return youvita.pide('https://sponsor.ajay.app/x').estado }") == "200" && pedida == "https://sponsor.ajay.app/x");
    pedida.clear();
    OK(falla(prueba("function f() { return youvita.pide('https://otro.com/') }")) && pedida.empty());
    OK(falla(prueba("function f() { return youvita.pide() }")) && pedida.empty());
    OK(falla(prueba("function f() { return youvita.pide({toString() { throw 1 }}) }")));
    OK(falla(prueba("function f() { for (;;) youvita.pide('https://sponsor.ajay.app/') }")));
    // Nada del sistema a su alcance.
    OK(prueba("function f() { return [typeof require, typeof process, typeof std, typeof os, typeof fetch, typeof setTimeout, typeof Worker].join() }") ==
       "\"undefined,undefined,undefined,undefined,undefined,undefined,undefined\"");
    OK(falla(prueba("import * as os from 'os'; function f() {}")));
    OK(falla(prueba("function f() { return import('os').then(x => x) } function g( {")));

    // Abusos: todos deben cortarse, y pronto.
    const char* malos[] = {
        "function f() { for (;;); }",
        "function f() { try { for (;;); } catch (e) { for (;;); } finally { for (;;); } }",
        "function f() { const a = []; for (;;) a.push(new Array(1000).fill('x')) }",
        "function f() { let s = 'x'; for (;;) s += s }",
        "function f() { return 'x'.repeat(1e9) }",
        "function f() { return new ArrayBuffer(1e9) }",
        "function f() { return f() + 1 }",
        "function f() { return {toJSON() { for (;;); }} }",
        "function f() { const o = {}; o.o = o; return o }",
        "function f() { return 'x'.repeat(300000) }",
        "function f() { return /(a+)+$/.test('a'.repeat(40) + 'b') }",
        "function f() { throw {toString() { for (;;); }} }",
        "function f() { throw null }",
        "function f() { return 10n ** 10000000n }",
        "function f() { return JSON.parse('['.repeat(100000)) }",
        "function f() { const p = new Proxy([], {get() { for (;;); }}); return p }",
        "function f() { return [3, 1, 2].sort(() => { for (;;); }) }",
        "function f() { Object.defineProperty(Object.prototype, 'x', {get() { for (;;); }, enumerable: true}); return {}.x }",
    };
    double peor = 0;
    for (const char* js : malos) {
        const double t = vt::monotonic_seconds();
        const std::string r = prueba(js);
        const double s = vt::monotonic_seconds() - t;
        peor = std::max(peor, s);
        total++;
        if (!falla(r) || s > 2) printf("FALLA (%.1f s) %s -> %s\n", s, js, r.substr(0, 100).c_str()), fallos++;
    }
    printf("%d guiones hostiles cortados; el que más, en %.2f s\n", (int)(sizeof malos / sizeof *malos), peor);
    OK(falla(prueba("for (;;);")));
    OK(falla(prueba("function f( {")));
    OK(falla(prueba("var f = 3")));
    {
        Guion g("m", todo(), "es", red);
        std::string r, e;
        OK(g.carga("globalThis.a = []; function f() { for (;;) a.push('x'.repeat(1000) + a.length) } function h() { return a.length > 100 }", &e));
        OK(!g.llama("f", "[]", r, &e) && g.memoria() <= Guion::MEMORIA && g.memoria() > Guion::MEMORIA / 2);
        g.llama("h", "[]", r, &e);  // sin memoria libre puede fallar, pero no romperse
        OK(!g.tiene("nada") && !g.llama("f", "{mal", r, &e));
    }

    std::vector<Salto> s;
    OK(lee_saltos("[{\"desde\":30,\"hasta\":40,\"nombre\":\"b\"},{\"desde\":10,\"hasta\":20},{\"desde\":15,\"hasta\":25}]", 100, s) && s.size() == 2 && s[0].hasta == 25 && s[1].nombre == "b");
    OK(lee_saltos("null", 100, s) && s.empty());
    OK(lee_saltos("[{\"desde\":-5,\"hasta\":999}]", 100, s) && s.size() == 1 && s[0].desde == 0 && s[0].hasta == 100);
    OK(lee_saltos("[{\"desde\":20,\"hasta\":10},{\"desde\":5,\"hasta\":5.1}]", 100, s) && s.empty());
    for (const char* j : {"", "{}", "3", "[1]", "[{\"desde\":\"a\",\"hasta\":3}]", "[{\"desde\":1}]"}) OK(!lee_saltos(j, 100, s));
    std::vector<std::string> ids;
    OK(lee_ids("[\"a\",\"b\"]", ids) && ids.size() == 2);
    OK(!lee_ids("[1]", ids) && !lee_ids("\"a\"", ids));
    std::vector<OpcionPlugin> o;
    OK(lee_opciones("[{\"nombre\":\"Hola\\nadios\",\"accion\":\"x\"}]", o) && o[0].nombre == "Hola adios");
    OK(!lee_opciones("[{\"nombre\":\"a\"}]", o));
    HechoPlugin h;
    OK(lee_hecho("{\"aviso\":\"" + std::string(159, 'a') + "ñ\"}", h) && h.aviso.size() == 159);
    OK(lee_hecho("null", h) && !lee_hecho("[]", h));

    const std::string j = "{\"api\":1,\"nombre\":\"x\",\"permisos\":[\"red\"],\"dominios\":[\"a.com\"]}";
    OK(lee_plugin("x", j, "1").fallo.empty() && !lee_plugin("x", j, "").fallo.empty());
    OK(!lee_plugin("x", "{\"api\":1,\"nombre\":\"x\",\"colores\":[{\"nombre\":\"a\",\"color\":\"#112233\"}]}", "1").fallo.empty());
    for (const char* p : {"\"permisos\":[\"todo\"]", "\"permisos\":[\"red\"]", "\"permisos\":[\"red\"],\"dominios\":[\"192.168.0.1\"]", "\"permisos\":[\"menu\"],\"dominios\":[\"a.com\"]"})
        OK(!lee_plugin("x", std::string("{\"api\":1,\"nombre\":\"x\",") + p + "}", "1").fallo.empty());
    Permisos p1 = todo(), p2 = todo();
    p2.dominios.push_back("b.com");
    OK(p1.firma() == todo().firma() && p1.firma() != p2.firma());

    // SponsorBlock, con una respuesta fingida.
    if (n > 1) {
        std::string js, r, e;
        OK(vt::read_file(std::string(a[1]) + "/sponsorblock/main.js", js));
        Guion g("sb", todo(), "es", red);
        OK(g.carga(js, &e) && g.llama("alAbrirVideo", "[{\"id\":\"dQw4w9WgXcQ\",\"titulo\":\"secreto\",\"duracion\":100}]", r, &e));
        OK(lee_saltos(r, 100, s) && s.size() == 1 && s[0].desde == 10.5 && s[0].hasta == 20);
        OK(pedida.find("/" + sha256("dQw4w9WgXcQ").substr(0, 4) + "?") != std::string::npos && pedida.find("dQw4") == std::string::npos && pedida.find("secreto") == std::string::npos);
        for (RespuestaRed x : {RespuestaRed{404, "Not Found"}, RespuestaRed{0, ""}, RespuestaRed{500, "<html>"}}) {
            Guion g2("sb", todo(), "es", [x](const std::string&) { return x; });
            OK(g2.carga(js, &e) && g2.llama("alAbrirVideo", "[{\"id\":\"dQw4w9WgXcQ\"}]", r, &e) && lee_saltos(r, 100, s) && s.empty());
        }
        OK(vt::read_file(std::string(a[1]) + "/filtro/main.js", js));
        Guion g3("fi", todo(), "es", red);
        std::vector<std::string> fuera;
        OK(g3.carga(js, &e) && g3.llama("filtrarLista", "[[{\"id\":\"1\",\"titulo\":\"TÍTULO GRITADO SIN PARAR\"},{\"id\":\"2\",\"titulo\":\"Uno normal\"}]]", r, &e) &&
           lee_ids(r, fuera) && fuera.size() == 1 && fuera[0] == "1");
        OK(g3.llama("menuOpciones", "[{\"id\":\"1\",\"canal\":\"TED\"}]", r, &e) && lee_opciones(r, o) && !o.empty());
        OK(g3.llama("alElegir", "[\"" + o[0].accion + "\",{\"id\":\"1\",\"titulo\":\"a b c d e f g h\",\"canal\":\"TED\"}]", r, &e) && lee_hecho(r, h) && !h.buscar.empty());
    }
    printf("%d comprobaciones de guiones, %d fallos\n", total, fallos);
    return fallos != 0;
}
