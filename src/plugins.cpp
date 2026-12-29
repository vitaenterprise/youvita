#include "plugins.h"

#include <dirent.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "idioma.h"
#include "json_util.h"
#include "util.h"

namespace yv {

// El analizador es recursivo: mil corchetes seguidos agotarían la pila.
bool muy_hondo(const std::string& s) {
    int n = 0;
    bool texto = false;
    for (size_t i = 0; i < s.size(); i++) {
        if (texto) {
            if (s[i] == '\\') i++;
            else if (s[i] == '"') texto = false;
        } else if (s[i] == '"') texto = true;
        else if (s[i] == '{' || s[i] == '[') {
            if (++n > 16) return true;
        } else if (s[i] == '}' || s[i] == ']') n--;
    }
    return false;
}

namespace {
constexpr size_t TAMANO = 256 * 1024, CUANTOS = 32, NOMBRE = 40;

bool solo(const std::string& s, const char* mas) {
    return !s.empty() && std::all_of(s.begin(), s.end(), [mas](char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || strchr(mas, c);
    });
}

std::string corto(const vt::JVal* v, size_t tope = NOMBRE) {
    const std::string s = v && v->IsString() ? vt::jstr(v) : "";
    return s.size() > tope * 4 ? "" : s;  // hasta 4 bytes por letra
}

// Los huecos de printf. Si la traducción no tiene los mismos, usarla cerraría la app.
std::string huecos(const std::string& s) {
    std::string h;
    for (size_t i = 0; i < s.size(); i++)
        if (s[i] == '%') h += i + 1 < s.size() ? s.substr(i++, 2) : "%";
    return h;
}

// Oscurece hasta que el texto blanco se lea bien encima, y evita el negro, que no tiene tono.
ColorPlugin legible(ColorPlugin c) {
    float r = c.r, g = c.g, b = c.b;
    const float suma = 48 - std::max({r, g, b});
    if (suma > 0) r += suma, g += suma, b += suma;
    auto lin = [](float x) { return x /= 255, x <= 0.04045f ? x / 12.92f : std::pow((x + 0.055f) / 1.055f, 2.4f); };
    while (0.2126f * lin(r) + 0.7152f * lin(g) + 0.0722f * lin(b) > 0.055f) r *= 0.97f, g *= 0.97f, b *= 0.97f;
    c.r = (uint8_t)r, c.g = (uint8_t)g, c.b = (uint8_t)b;
    return c;
}

const vt::JVal* lista(const vt::JVal& v, const char* k) {
    const vt::JVal* l = vt::jget(v, k);
    return l && l->IsArray() ? l : nullptr;
}

std::string lee(Plugin& p, const std::string& json, const std::string& codigo) {
    if (json.size() > TAMANO) return tr("El archivo es demasiado grande");
    if (muy_hondo(json)) return tr("El archivo está mal escrito");
    std::string err;
    vt::JDocPtr d = vt::jparse(json, &err);
    if (!d || !d->IsObject()) return tr("El archivo está mal escrito");
    if (!corto(vt::jget(*d, "nombre")).empty()) p.nombre = corto(vt::jget(*d, "nombre"));
    p.version = corto(vt::jget(*d, "version"));
    p.autor = corto(vt::jget(*d, "autor"));
    if (vt::jint(vt::jget(*d, "api"), 0) != 1) return tr("Es para otra versión de YouVita");

    if (const vt::JVal* l = lista(*d, "colores"))
        for (const vt::JVal& v : l->GetArray()) {
            ColorPlugin c;
            c.nombre = corto(vt::jget(v, "nombre"));
            const std::string x = corto(vt::jget(v, "color"));
            if (c.nombre.empty() || x.size() != 7 || x[0] != '#' || x.find_first_not_of("0123456789abcdefABCDEF", 1) != std::string::npos)
                return tr("Tiene un color mal escrito");
            const long n = strtol(x.c_str() + 1, nullptr, 16);
            c.r = n >> 16, c.g = n >> 8 & 255, c.b = n & 255;
            if (p.colores.size() < 24) p.colores.push_back(legible(c));
        }
    if (const vt::JVal* l = lista(*d, "filas"))
        for (const vt::JVal& v : l->GetArray()) {
            FilaPlugin f{corto(vt::jget(v, "nombre")), corto(vt::jget(v, "buscar"), 100), corto(vt::jget(v, "canal"))};
            const bool canal = f.canal.size() == 24 && f.canal.compare(0, 2, "UC") == 0 && solo(f.canal, "-_");
            if (f.nombre.empty() || f.buscar.empty() == f.canal.empty() || (!f.canal.empty() && !canal)) return tr("Tiene una fila mal escrita");
            if (p.filas.size() < 4) p.filas.push_back(f);
        }
    if (const vt::JVal* i = vt::jget(*d, "idioma")) {
        p.idioma = corto(vt::jget(*i, "nombre"));
        p.hl = corto(vt::jget(*i, "youtube"));
        const vt::JVal* t = vt::jget(*i, "textos");
        if (p.idioma.empty() || !solo(p.hl, "-") || p.hl.size() < 2 || p.hl.size() > 10 || !t || !t->IsObject()) return tr("Tiene un idioma mal escrito");
        for (const auto& m : t->GetObject()) {
            const std::string k = m.name.GetString(), v = corto(&m.value, 300);
            if (v.empty()) continue;  // sin traducir: sale en inglés
            if (huecos(k) != huecos(v)) return tr("Tiene un idioma mal escrito");
            p.textos[k] = v;
        }
    }
    if (const vt::JVal* c = vt::jget(*d, "clientes")) {
        if (!c->IsObject()) return tr("El archivo está mal escrito");
        p.clientes = vt::jserialize(*c);
    }
    const vt::JVal *permisos = lista(*d, "permisos"), *dominios = lista(*d, "dominios");
    if (codigo.size() > TAMANO) return tr("El archivo es demasiado grande");
    if (codigo.empty() != !permisos) return tr("Le falta main.js o sus permisos");
    if (permisos) {
        for (const vt::JVal& v : permisos->GetArray()) {
            const std::string x = corto(&v);
            bool* si = x == "red" ? &p.permisos.red : x == "saltar" ? &p.permisos.saltar : x == "filtrar" ? &p.permisos.filtrar : x == "menu" ? &p.permisos.menu : nullptr;
            if (!si) return tr("Pide un permiso que no existe");
            *si = true;
        }
        if (dominios)
            for (const vt::JVal& v : dominios->GetArray()) {
                const std::string x = corto(&v);
                if (!dominio_valido(x) || p.permisos.dominios.size() >= 5) return tr("Pide un dominio no permitido");
                p.permisos.dominios.push_back(x);
            }
        if (p.permisos.red == p.permisos.dominios.empty()) return tr("Pide un dominio no permitido");
        p.codigo = codigo;
    }
    if (p.colores.empty() && p.filas.empty() && p.idioma.empty() && p.clientes.empty() && p.codigo.empty()) return tr("No añade nada");
    return "";
}
}  // namespace

Plugin lee_plugin(const std::string& id, const std::string& json, const std::string& codigo) {
    Plugin p;
    p.id = p.nombre = id;
    const std::string fallo = lee(p, json, codigo);
    if (fallo.empty()) return p;
    Plugin malo;  // no queda nada a medias
    malo.id = id, malo.nombre = p.nombre, malo.version = p.version, malo.autor = p.autor, malo.fallo = fallo;
    return malo;
}

std::vector<Plugin> lee_plugins(const std::string& carpeta) {
    std::vector<std::string> ids;
    if (DIR* d = opendir(carpeta.c_str())) {
        while (dirent* e = readdir(d))
            if (solo(e->d_name, "-_") && strlen(e->d_name) <= NOMBRE) ids.push_back(e->d_name);
        closedir(d);
    }
    std::sort(ids.begin(), ids.end());
    if (ids.size() > CUANTOS) ids.resize(CUANTOS);
    std::vector<Plugin> v;
    std::string t, js;
    for (const std::string& id : ids)
        if (vt::read_file(carpeta + "/" + id + "/plugin.json", t)) {
            if (!vt::read_file(carpeta + "/" + id + "/main.js", js)) js.clear();
            v.push_back(lee_plugin(id, t, js));
        }
    return v;
}

}  // namespace yv
