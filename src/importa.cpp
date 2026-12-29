#include "importa.h"

#include <set>

#include "json_util.h"
#include "plugins.h"

namespace yv {

namespace {
constexpr size_t TOPE = 1000;

// El id que haya en el texto: suelto o dentro de una dirección. "" si no hay ninguno entero.
std::string id_de(const std::string& s) {
    auto vale = [](char c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '-' || c == '_'; };
    for (size_t p = s.find("UC"); p != std::string::npos; p = s.find("UC", p + 1)) {
        size_t n = p;
        while (n < s.size() && vale(s[n])) n++;
        if (n - p == 24 && (p == 0 || !vale(s[p - 1]))) return s.substr(p, 24);
    }
    return "";
}

// Las casillas de una fila de CSV a partir de i, que queda en la fila siguiente. Entre comillas valen comas y saltos.
std::vector<std::string> fila(const std::string& t, size_t& i) {
    std::vector<std::string> v(1);
    bool dentro = false;
    for (; i < t.size(); i++) {
        const char c = t[i];
        if (c == '"') {
            if (dentro && i + 1 < t.size() && t[i + 1] == '"') v.back() += '"', i++;
            else dentro = !dentro;
        } else if (dentro) v.back() += c;
        else if (c == ',') v.emplace_back();
        else if (c == '\n') {
            i++;
            break;
        } else if (c != '\r') v.back() += c;
    }
    return v;
}

std::string limpio(std::string s) {
    for (char& c : s)
        if ((unsigned char)c < ' ') c = ' ';
    const size_t a = s.find_first_not_of(' '), b = s.find_last_not_of(' ');
    s = a == std::string::npos ? "" : s.substr(a, b - a + 1);
    if (s.size() > 200) {
        size_t n = 200;
        while (n && ((unsigned char)s[n] & 0xC0) == 0x80) n--;
        s.resize(n);
    }
    return s;
}
}  // namespace

std::vector<std::pair<std::string, std::string>> lee_suscripciones(const std::string& t) {
    std::vector<std::pair<std::string, std::string>> r;
    std::set<std::string> ya;
    auto pon = [&](const std::string& id, const std::string& nombre) {
        if (!id.empty() && r.size() < TOPE && ya.insert(id).second) r.emplace_back(id, limpio(nombre).empty() ? id : limpio(nombre));
    };
    const size_t primero = t.find_first_not_of(" \t\r\n\xEF\xBB\xBF");
    if (primero == std::string::npos) return r;
    if (t[primero] == '{') {
        std::string e;
        const vt::JDocPtr d = muy_hondo(t) ? nullptr : vt::jparse(t.substr(primero), &e);
        const vt::JVal* l = d ? vt::jget(*d, "subscriptions") : nullptr;
        if (l && l->IsArray())
            for (const vt::JVal& x : l->GetArray()) pon(id_de(vt::jstr(vt::jget(x, "url"))), vt::jstr(vt::jget(x, "name")));
        return r;
    }
    // Takeout: id, dirección, nombre. Los títulos de las columnas cambian con el idioma, así que no se miran.
    for (size_t i = primero; i < t.size();) {
        const std::vector<std::string> c = fila(t, i);
        std::string id;
        for (size_t k = 0; k < c.size() && k < 2 && id.empty(); k++) id = id_de(c[k]);
        pon(id, c.size() > 2 ? c[2] : "");
    }
    return r;
}

}  // namespace yv
