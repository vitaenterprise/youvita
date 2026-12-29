#include "guion.h"

#include <quickjs.h>
#ifdef VT_VITA
#include <psp2/kernel/rng.h>
#endif

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "json_util.h"
#include "plugins.h"
#include "util.h"

namespace yv {

std::string Permisos::firma() const {
    std::string f;
    if (red) f += "red,";
    if (saltar) f += "saltar,";
    if (filtrar) f += "filtrar,";
    if (menu) f += "menu,";
    std::vector<std::string> d = dominios;
    std::sort(d.begin(), d.end());
    for (const std::string& x : d) f += x + ",";
    return f;
}

bool dominio_valido(const std::string& d) {
    if (d.size() < 4 || d.size() > 100 || d[0] == '.' || d[0] == '-' || d.back() == '.' || d.find("..") != std::string::npos) return false;
    for (char c : d)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '-')) return false;
    const size_t p = d.rfind('.');
    if (p == std::string::npos) return false;
    const std::string fin = d.substr(p + 1);
    if (fin.size() < 2 || fin.find_first_of("0123456789") != std::string::npos) return false;  // deja fuera las IP
    for (const char* casa : {"local", "lan", "home", "internal", "localhost", "localdomain", "arpa"})
        if (fin == casa) return false;
    return true;
}

bool url_permitida(const std::string& u, const std::vector<std::string>& dominios) {
    if (u.size() > 2000 || u.compare(0, 8, "https://") != 0) return false;
    for (unsigned char c : u)
        if (c <= ' ' || c >= 0x7F || c == '\\' || c == '"' || c == '<' || c == '>') return false;
    const std::string sitio = u.substr(8, u.find_first_of("/?#", 8) - 8);  // con ':' o '@' ya no coincide con ninguno
    return std::find(dominios.begin(), dominios.end(), sitio) != dominios.end();
}

std::string sha256(const std::string& s) {
    static const uint32_t K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
        0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
        0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
        0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
        0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
        0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::string m = s + '\x80';
    while (m.size() % 64 != 56) m += '\0';
    for (int i = 7; i >= 0; i--) m += (char)((uint64_t)s.size() * 8 >> (8 * i));
    auto gira = [](uint32_t x, int n) { return x >> n | x << (32 - n); };
    for (size_t o = 0; o < m.size(); o += 64) {
        uint32_t w[64], a[8];
        for (int i = 0; i < 16; i++) {
            const unsigned char* p = (const unsigned char*)m.data() + o + i * 4;
            w[i] = (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
        }
        for (int i = 16; i < 64; i++)
            w[i] = w[i - 16] + (gira(w[i - 15], 7) ^ gira(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] + (gira(w[i - 2], 17) ^ gira(w[i - 2], 19) ^ w[i - 2] >> 10);
        std::copy(h, h + 8, a);
        for (int i = 0; i < 64; i++) {
            const uint32_t t = a[7] + (gira(a[4], 6) ^ gira(a[4], 11) ^ gira(a[4], 25)) + ((a[4] & a[5]) ^ (~a[4] & a[6])) + K[i] + w[i];
            const uint32_t t2 = (gira(a[0], 2) ^ gira(a[0], 13) ^ gira(a[0], 22)) + ((a[0] & a[1]) ^ (a[0] & a[2]) ^ (a[1] & a[2]));
            for (int k = 7; k > 0; k--) a[k] = a[k - 1];
            a[4] += t;
            a[0] = t + t2;
        }
        for (int i = 0; i < 8; i++) h[i] += a[i];
    }
    std::string r;
    for (uint32_t x : h) r += vt::str_printf("%08x", (unsigned)x);
    return r;
}

// ------------------------------------------------ el motor

namespace {
// En la Vita no se puede preguntar cuánto ocupa un bloque, así que el límite de memoria de QuickJS no funciona. Cada bloque
// lleva aquí delante su tamaño y a sus vecinos: así se pone el tope y, al cerrar, se suelta todo de golpe sin fiarse de
// que el motor lo haga bien después de haberse quedado sin memoria.
struct Bloque {
    Bloque *antes, *luego;
    size_t n, relleno;
};
struct Memoria {
    Bloque raiz{&raiz, &raiz, 0, 0};
    size_t usada = 0;
};
Bloque* bloque(const void* p) { return (Bloque*)p - 1; }

void* m_nuevo(void* o, size_t n) {
    Memoria& m = *(Memoria*)o;
    if (n > Guion::MEMORIA || m.usada + n + sizeof(Bloque) > Guion::MEMORIA) return nullptr;
    Bloque* b = (Bloque*)malloc(n + sizeof(Bloque));
    if (!b) return nullptr;
    *b = {&m.raiz, m.raiz.luego, n, 0};
    b->luego->antes = b, m.raiz.luego = b;
    m.usada += n + sizeof(Bloque);
    return b + 1;
}
void* m_ceros(void* o, size_t c, size_t n) {
    if (n && c > Guion::MEMORIA / n) return nullptr;
    void* p = m_nuevo(o, c * n);
    return p ? memset(p, 0, c * n) : nullptr;
}
void m_suelta(void* o, void* p) {
    if (!p) return;
    Bloque* b = bloque(p);
    b->antes->luego = b->luego, b->luego->antes = b->antes;
    ((Memoria*)o)->usada -= b->n + sizeof(Bloque);
    free(b);
}
void* m_cambia(void* o, void* p, size_t n) {
    if (!p) return n ? m_nuevo(o, n) : nullptr;
    if (!n) return m_suelta(o, p), nullptr;
    Memoria& m = *(Memoria*)o;
    const size_t antes = bloque(p)->n;
    if (n > Guion::MEMORIA || (n > antes && m.usada + n - antes > Guion::MEMORIA)) return nullptr;
    Bloque* b = (Bloque*)realloc(bloque(p), n + sizeof(Bloque));
    if (!b) return nullptr;
    b->antes->luego = b, b->luego->antes = b;
    m.usada += n - antes;
    b->n = n;
    return b + 1;
}
size_t m_cuanto(const void* p) { return p ? bloque(p)->n : 0; }
#ifdef VT_VITA
// QuickJS no sabe pedir números aleatorios a la Vita y sin ellos no abre. La consola da 64 bytes como mucho cada vez.
int azar(void*, uint8_t* p, size_t n) {
    for (size_t i = 0; i < n; i += 64)
        if (sceKernelGetRandomNumber(p + i, std::min<size_t>(64, n - i)) < 0) return -1;
    return 0;
}
#else
constexpr JSRandomBytesFunc* azar = nullptr;
#endif
const JSMallocFunctions MEMO{m_ceros, m_nuevo, m_suelta, m_cambia, m_cuanto};
}  // namespace

struct Guion::Dentro {
    std::string id;
    Permisos permisos;
    PideRed red;
    Memoria memoria;
    JSRuntime* rt = nullptr;
    JSContext* cx = nullptr;
    double limite = 0;
    int peticiones = 0, notas = 0;

    static Dentro& de(JSContext* cx) { return *(Dentro*)JS_GetContextOpaque(cx); }
    static int corta(JSContext*, void* o) { return vt::monotonic_seconds() > ((Dentro*)o)->limite; }

    static std::string texto(JSContext* cx, JSValueConst v) {
        size_t n = 0;
        const char* s = JS_ToCStringLen(cx, &n, v);
        std::string r = s ? std::string(s, n) : "";
        if (s) JS_FreeCString(cx, s);
        else JS_FreeValue(cx, JS_GetException(cx));
        return r;
    }

    static JSValue pide(JSContext* cx, JSValueConst, int n, JSValueConst* a) {
        Dentro& d = de(cx);
        const std::string url = n > 0 ? texto(cx, a[0]) : "";
        if (!d.permisos.red || !url_permitida(url, d.permisos.dominios)) return JS_ThrowTypeError(cx, "dirección no permitida");
        if (++d.peticiones > 4) return JS_ThrowRangeError(cx, "demasiadas peticiones");
        const double t0 = vt::monotonic_seconds();
        const RespuestaRed r = d.red ? d.red(url) : RespuestaRed{};
        d.limite += vt::monotonic_seconds() - t0;  // esperar a la red no cuenta como cálculo
        JSValue o = JS_NewObject(cx);
        JS_SetPropertyStr(cx, o, "estado", JS_NewInt32(cx, r.estado));
        JS_SetPropertyStr(cx, o, "texto", JS_NewStringLen(cx, r.texto.data(), r.texto.size()));
        return o;
    }
    static JSValue resume(JSContext* cx, JSValueConst, int n, JSValueConst* a) {
        return JS_NewString(cx, sha256(n > 0 ? texto(cx, a[0]) : "").c_str());
    }
    static JSValue anota(JSContext* cx, JSValueConst, int n, JSValueConst* a) {
        Dentro& d = de(cx);
        if (n > 0 && ++d.notas <= 20) {
            std::string t = texto(cx, a[0]).substr(0, 200);
            for (char& c : t)
                if ((unsigned char)c < ' ') c = ' ';
            VT_LOG("plugin %s: %s", d.id.c_str(), t.c_str());
        }
        return JS_UNDEFINED;
    }

    void empieza() {
        limite = vt::monotonic_seconds() + TIEMPO;
        peticiones = 0;
        JS_UpdateStackTop(rt);
    }
    bool falla(std::string* e) {
        JSValue x = JS_GetException(cx);
        limite = vt::monotonic_seconds() + 0.05;  // escribir el error también puede ejecutar código del plugin
        std::string t = texto(cx, x);
        JS_FreeValue(cx, x);
        if (e) *e = t.empty() || t == "null" ? "sin memoria" : t.substr(0, 200);
        return false;
    }
};

Guion::Guion(const std::string& id, const Permisos& p, const std::string& idioma, PideRed red) : d_(new Dentro) {
    Dentro& d = *d_;
    d.id = id, d.permisos = p, d.red = std::move(red);
    JSRuntimeOptions o{};
    o.version = JS_RUNTIME_OPTIONS_VERSION;
    o.malloc_functions = &MEMO, o.malloc_opaque = &d.memoria;
    o.random_bytes = azar;
    d.rt = JS_NewRuntime3(&o);
    if (!d.rt) return;
    JS_SetMaxStackSize(d.rt, 128 * 1024);
    JS_SetInterruptHandler(d.rt, Dentro::corta, &d);
    d.empieza();
    d.cx = JS_NewContext(d.rt);
    if (!d.cx) return;
    JS_SetContextOpaque(d.cx, &d);
    JSValue g = JS_GetGlobalObject(d.cx), y = JS_NewObject(d.cx);
    JS_SetPropertyStr(d.cx, y, "api", JS_NewInt32(d.cx, 1));
    JS_SetPropertyStr(d.cx, y, "idioma", JS_NewString(d.cx, idioma.c_str()));
    JS_SetPropertyStr(d.cx, y, "pide", JS_NewCFunction(d.cx, Dentro::pide, "pide", 1));
    JS_SetPropertyStr(d.cx, y, "sha256", JS_NewCFunction(d.cx, Dentro::resume, "sha256", 1));
    JS_SetPropertyStr(d.cx, y, "anota", JS_NewCFunction(d.cx, Dentro::anota, "anota", 1));
    JS_SetPropertyStr(d.cx, g, "youvita", y);
    JS_FreeValue(d.cx, g);
}

Guion::~Guion() {
    // Sin JS_FreeRuntime: se detiene si queda algo sin soltar, y tras un corte por memoria puede quedar.
    Memoria& m = d_->memoria;
    for (Bloque* b = m.raiz.luego; b != &m.raiz;) {
        Bloque* sig = b->luego;
        free(b);
        b = sig;
    }
}

size_t Guion::memoria() const { return d_->memoria.usada; }

bool Guion::carga(const std::string& js, std::string* error) {
    Dentro& d = *d_;
    if (!d.cx) return error ? *error = d.rt ? "sin memoria" : "el motor no arranca", false : false;
    d.empieza();
    JSValue r = JS_Eval(d.cx, js.c_str(), js.size(), "main.js", JS_EVAL_TYPE_GLOBAL | JS_EVAL_FLAG_STRICT);
    if (JS_IsException(r)) return d.falla(error);
    JS_FreeValue(d.cx, r);
    return true;
}

bool Guion::tiene(const char* funcion) {
    Dentro& d = *d_;
    if (!d.cx) return false;
    d.empieza();
    JSValue g = JS_GetGlobalObject(d.cx), f = JS_GetPropertyStr(d.cx, g, funcion);
    const bool si = JS_IsFunction(d.cx, f);
    if (JS_IsException(f)) d.falla(nullptr);
    JS_FreeValue(d.cx, f), JS_FreeValue(d.cx, g);
    return si;
}

bool Guion::llama(const char* funcion, const std::string& argumentos, std::string& resultado, std::string* error) {
    Dentro& d = *d_;
    if (!d.cx) return error ? *error = d.rt ? "sin memoria" : "el motor no arranca", false : false;
    d.empieza();
    JSValue lista = JS_ParseJSON(d.cx, argumentos.c_str(), argumentos.size(), "argumentos");
    if (JS_IsException(lista)) return d.falla(error);
    JSValue a[2] = {JS_GetPropertyUint32(d.cx, lista, 0), JS_GetPropertyUint32(d.cx, lista, 1)};
    JSValue g = JS_GetGlobalObject(d.cx), f = JS_GetPropertyStr(d.cx, g, funcion);
    JSValue r = JS_Call(d.cx, f, JS_UNDEFINED, 2, a);
    bool bien = !JS_IsException(r);
    if (bien) {
        JSValue t = JS_JSONStringify(d.cx, r, JS_UNDEFINED, JS_UNDEFINED);
        bien = !JS_IsException(t);
        if (bien) {
            resultado = JS_IsUndefined(t) ? "null" : Dentro::texto(d.cx, t);
            if (resultado.size() > RESULTADO) {
                resultado.clear();
                JS_FreeValue(d.cx, JS_ThrowRangeError(d.cx, "resultado demasiado grande"));
                bien = false;
            }
        }
        JS_FreeValue(d.cx, t);
    }
    if (!bien) d.falla(error);
    for (JSValue v : {r, f, g, a[0], a[1], lista}) JS_FreeValue(d.cx, v);
    return bien;
}

// ------------------------------------------------ resultados

namespace {
vt::JDocPtr documento(const std::string& json) {
    std::string e;
    return muy_hondo(json) ? nullptr : vt::jparse(json, &e);
}
std::string campo(const vt::JVal& v, const char* k, size_t tope) {
    const vt::JVal* x = vt::jget(v, k);
    if (!x || !x->IsString()) return "";
    std::string s = vt::jstr(x);
    if (s.size() > tope) {
        while (tope > 0 && ((unsigned char)s[tope] & 0xC0) == 0x80) tope--;  // sin partir una letra
        s.resize(tope);
    }
    for (char& c : s)
        if ((unsigned char)c < ' ') c = ' ';
    return s;
}
}  // namespace

bool lee_saltos(const std::string& json, double duracion, std::vector<Salto>& v) {
    v.clear();
    const vt::JDocPtr d = documento(json);
    if (!d || !(d->IsArray() || d->IsNull())) return false;
    if (d->IsNull()) return true;
    for (const vt::JVal& x : d->GetArray()) {
        const vt::JVal *a = vt::jget(x, "desde"), *b = vt::jget(x, "hasta");
        if (!a || !b || !a->IsNumber() || !b->IsNumber()) return false;
        Salto s{std::max(0.0, a->GetDouble()), b->GetDouble(), campo(x, "nombre", 60)};
        if (duracion > 0) s.hasta = std::min(s.hasta, duracion);
        if (std::isfinite(s.desde) && std::isfinite(s.hasta) && s.hasta - s.desde >= 0.5 && v.size() < 100) v.push_back(s);
    }
    std::sort(v.begin(), v.end(), [](const Salto& a, const Salto& b) { return a.desde < b.desde; });
    std::vector<Salto> r;
    for (const Salto& s : v) {
        if (!r.empty() && s.desde <= r.back().hasta) r.back().hasta = std::max(r.back().hasta, s.hasta);
        else r.push_back(s);
    }
    v = r;
    return true;
}

bool lee_ids(const std::string& json, std::vector<std::string>& v) {
    v.clear();
    const vt::JDocPtr d = documento(json);
    if (!d || !(d->IsArray() || d->IsNull())) return false;
    if (d->IsNull()) return true;
    for (const vt::JVal& x : d->GetArray()) {
        if (!x.IsString()) return false;
        if (v.size() < 500) v.push_back(vt::jstr(&x));
    }
    return true;
}

bool lee_opciones(const std::string& json, std::vector<OpcionPlugin>& v) {
    v.clear();
    const vt::JDocPtr d = documento(json);
    if (!d || !(d->IsArray() || d->IsNull())) return false;
    if (d->IsNull()) return true;
    for (const vt::JVal& x : d->GetArray()) {
        OpcionPlugin o{campo(x, "nombre", 80), campo(x, "accion", 200)};
        if (o.nombre.empty() || o.accion.empty()) return false;
        if (v.size() < 4) v.push_back(o);
    }
    return true;
}

bool lee_hecho(const std::string& json, HechoPlugin& h) {
    h = {};
    const vt::JDocPtr d = documento(json);
    if (!d || !(d->IsObject() || d->IsNull())) return false;
    if (d->IsObject()) h = {campo(*d, "aviso", 160), campo(*d, "buscar", 200)};
    return true;
}

}  // namespace yv
