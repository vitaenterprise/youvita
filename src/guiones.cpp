#include "guiones.h"

#include <psp2/kernel/threadmgr.h>

#include "http.h"
#include "util.h"

namespace yv {

namespace {
int segundos(const std::string& d) {  // "1:02:03"
    int s = 0, n = 0;
    for (char c : d) {
        if (c == ':') s = (s + n) * 60, n = 0;
        else if (c >= '0' && c <= '9') n = n * 10 + c - '0';
        else return 0;
    }
    return s + n;
}
std::string en_json(const vt::Item& i, double duracion = 0) {
    return "{\"id\":" + vt::json_string(i.id) + ",\"titulo\":" + vt::json_string(i.title) + ",\"canal\":" + vt::json_string(i.channel) +
           ",\"canalId\":" + vt::json_string(i.channelId) + ",\"duracion\":" + std::to_string(duracion > 0 ? (int)duracion : segundos(i.duration)) + "}";
}
RespuestaRed pide(const std::string& url) {
    vt::HttpRequest r;
    r.url = url;
    r.redirects = false;  // llevaría a un sitio que no se ha aceptado
    r.connectTimeout = 6;
    r.maxSeconds = 10;
    r.maxBytes = 512 * 1024;
    vt::HttpResponse h = vt::http_request(r);
    if (!h.error.empty()) return {};
    return {(int)h.status, std::move(h.body)};
}
}  // namespace

void Guiones::trabaja() {
    sceKernelChangeThreadPriority(0, 191);  // la más baja: el vídeo y la interfaz van siempre primero
    while (true) {
        std::function<void()> f;
        {
            std::unique_lock<std::mutex> l(m_);
            cv_.wait(l, [this] { return !cola_.empty(); });
            f = std::move(cola_.front());
            cola_.pop_front();
        }
        f();
    }
}

void Guiones::manda(std::function<void()> f) {
    if (!en_marcha_) {  // sin plugins con código no hay ni hilo
        en_marcha_ = true;
        hilo_.start([this] { trabaja(); }, 256 * 1024);
    }
    std::lock_guard<std::mutex> l(m_);
    if (cola_.size() < 64) cola_.push_back(std::move(f));
    cv_.notify_one();
}

void Guiones::entrega(std::function<void()> f) {
    std::lock_guard<std::mutex> l(m_hechos_);
    hechos_.push_back(std::move(f));
}

void Guiones::mira() {
    if (!en_marcha_) return;
    std::vector<std::function<void()>> v;
    {
        std::lock_guard<std::mutex> l(m_hechos_);
        v.swap(hechos_);
    }
    for (auto& f : v) f();
}

void Guiones::pon(std::vector<Plugin> activos, const std::string& idioma) {
    if (activos.empty() && activos_.empty()) return;
    const bool otro_idioma = idioma != idioma_;
    activos_ = activos, idioma_ = idioma;
    manda([this, activos = std::move(activos), idioma, otro_idioma] {
        for (auto it = abiertos_.begin(); it != abiertos_.end();) {
            bool sigue = false;
            for (const Plugin& p : activos) sigue |= p.id == it->first && !otro_idioma;
            it = sigue ? std::next(it) : abiertos_.erase(it);
        }
        for (const Plugin& p : activos) {
            if (abiertos_.count(p.id)) continue;
            const double t0 = vt::monotonic_seconds();
            Abierto a;
            a.g = std::make_unique<Guion>(p.id, p.permisos, idioma, pide);
            std::string e;
            if (!a.g->carga(p.codigo, &e)) {
                VT_LOG("plugin %s: no abre: %s", p.id.c_str(), e.c_str());
                entrega([this, id = p.id] { al_fallar(id); });
                continue;
            }
            VT_LOG("plugin %s: abierto en %.0f ms, %d KB", p.id.c_str(), (vt::monotonic_seconds() - t0) * 1000, (int)(a.g->memoria() / 1024));
            abiertos_[p.id] = std::move(a);
        }
    });
}

bool Guiones::alguno(bool Permisos::*que) const {
    for (const Plugin& p : activos_)
        if (p.permisos.*que) return true;
    return false;
}

bool Guiones::llama(const std::string& id, const char* funcion, const std::string& arg, const std::function<bool(const std::string&)>& lee) {
    const auto it = abiertos_.find(id);
    if (it == abiertos_.end() || !it->second.g->tiene(funcion)) return false;
    Abierto& a = it->second;
    std::string r, e;
    const double t0 = vt::monotonic_seconds();
    bool bien = a.g->llama(funcion, arg, r, &e);
    if (bien && !lee(r)) bien = false, e = "resultado con otra forma";
    VT_LOG("plugin %s: %s en %.0f ms, %d KB%s%s", id.c_str(), funcion, (vt::monotonic_seconds() - t0) * 1000, (int)(a.g->memoria() / 1024), bien ? "" : ": ", e.c_str());
    if (bien) return a.fallos = 0, true;
    if (++a.fallos >= 3) {
        abiertos_.erase(it);
        entrega([this, id] { al_fallar(id); });
    }
    return false;
}

void Guiones::abre_video(const vt::Item& it, double duracion, std::function<void(std::vector<Salto>)> listo) {
    for (const Plugin& p : activos_)
        if (p.permisos.saltar)
            manda([this, id = p.id, arg = "[" + en_json(it, duracion) + "]", duracion, listo] {
                std::vector<Salto> v;
                if (llama(id, "alAbrirVideo", arg, [&](const std::string& r) { return lee_saltos(r, duracion, v); }) && !v.empty())
                    entrega([v, listo] { listo(v); });
            });
}

void Guiones::filtra(const std::vector<vt::Item>& v, std::function<void(std::vector<std::string>)> listo) {
    if (v.empty() || !alguno(&Permisos::filtrar)) return;
    std::string arg = "[[";
    for (size_t i = 0; i < v.size() && i < 200; i++) arg += (i ? "," : "") + en_json(v[i]);
    arg += "]]";
    for (const Plugin& p : activos_)
        if (p.permisos.filtrar)
            manda([this, id = p.id, arg, listo] {
                std::vector<std::string> fuera;
                if (llama(id, "filtrarLista", arg, [&](const std::string& r) { return lee_ids(r, fuera); }) && !fuera.empty())
                    entrega([fuera, listo] { listo(fuera); });
            });
}

void Guiones::opciones(const vt::Item& it, std::function<void(std::string, std::vector<OpcionPlugin>)> listo) {
    for (const Plugin& p : activos_)
        if (p.permisos.menu)
            manda([this, id = p.id, arg = "[" + en_json(it) + "]", listo] {
                std::vector<OpcionPlugin> v;
                if (llama(id, "menuOpciones", arg, [&](const std::string& r) { return lee_opciones(r, v); }) && !v.empty())
                    entrega([id, v, listo] { listo(id, v); });
            });
}

void Guiones::elige(const std::string& id, const std::string& accion, const vt::Item& it, std::function<void(HechoPlugin)> listo) {
    manda([this, id, arg = "[" + vt::json_string(accion) + "," + en_json(it) + "]", listo] {
        HechoPlugin h;
        if (llama(id, "alElegir", arg, [&](const std::string& r) { return lee_hecho(r, h); })) entrega([h, listo] { listo(h); });
    });
}

}  // namespace yv
