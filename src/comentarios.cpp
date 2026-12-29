#include "comentarios.h"

#include <algorithm>
#include <cmath>

#include "core/util.h"

namespace yv {

using vt::g_gfx;

namespace {
constexpr float PX = 15, LINEA = 20, ANCHO = 328 - 40;
constexpr int CORTE = 6;  // líneas de cada comentario antes de abrirlo
}  // namespace

Comentarios::Comentarios(const std::string& testigo) {
    Hoja h;
    h.sigue = testigo;
    h.id = ++id_;
    hojas_.push_back(std::move(h));
    pide();
}

void Comentarios::reintenta() {
    if (!fallo()) return;
    hojas_.back().error.clear();
    pide();
}

void Comentarios::pide() {
    Hoja& h = hojas_.back();
    if (h.cargando || h.sigue.empty()) return;
    h.cargando = true;
    aparte<vt::CommentsPage>([t = h.sigue] { return g_app->yt.comments(t); }, [this, id = h.id](vt::CommentsPage& p) {
        for (Hoja& x : hojas_) {
            if (x.id != id) continue;
            x.cargando = false;
            x.error = explica(p.error, g_app->hay_red());
            if (p.error.empty()) x.sigue = p.continuation;
            for (vt::Comment& c : p.comments) {
                Uno u;
                u.c = std::move(c);
                x.v.push_back(std::move(u));
            }
            VT_LOG("comentarios: %d %s", (int)x.v.size(), p.error.c_str());
        }
    });
}

void Comentarios::mide(Uno& u, bool entero) {
    u.lineas = g_gfx.wrap(u.c.text, ANCHO, PX / 18, entero ? 60 : CORTE);
    const std::string& l = u.lineas.empty() ? u.c.text : u.lineas.back();
    u.cortado = !entero && (int)u.lineas.size() == CORTE && l.size() >= 3 && l.compare(l.size() - 3, 3, "...") == 0;
    u.alto = std::max(64.0f, 30 + u.lineas.size() * LINEA + 30);
    u.medido = true;
}

float Comentarios::arriba(const Hoja& h, int i) const {
    float y = 0;
    for (int k = 0; k < i; k++) y += h.v[k].alto;
    return y;
}

bool Comentarios::se_abre() const {
    const Hoja& h = hojas_.back();
    if (dentro() || h.sel >= (int)h.v.size()) return false;
    return h.v[h.sel].cortado || !h.v[h.sel].c.repliesToken.empty();
}

void Comentarios::abre() {
    if (!se_abre()) return;
    Hoja n;
    Uno u;
    u.c = hojas_.back().v[hojas_.back().sel].c;
    n.sigue = u.c.repliesToken;
    n.id = ++id_;
    mide(u, true);
    n.v.push_back(std::move(u));
    hojas_.push_back(std::move(n));
    dedo_ = false;
    pide();
}

bool Comentarios::vuelve() {
    if (!dentro()) return false;
    hojas_.pop_back();
    dedo_ = false;
    return true;
}

void Comentarios::mueve(Input& in, const Rect& r, bool con_foco) {
    Hoja& h = hojas_.back();
    // Partir el texto en líneas cuesta: uno por fotograma, para no frenar el vídeo.
    for (Uno& u : h.v)
        if (!u.medido) {
            mide(u, dentro());
            break;
        }
    int n = 0;
    float total = 0;
    while (n < (int)h.v.size() && h.v[n].medido) total += h.v[n++].alto;
    const float tope = std::max(0.0f, total - r.h);

    if (in.touching && in.dragging && in.touchStartedIn(r.x, r.y, r.w, r.h)) {
        h.y -= in.dy;
        dedo_ = true;
    }
    if (con_foco && n) {
        const float a = arriba(h, h.sel), b = a + h.v[h.sel].alto;
        const bool baja = in.repeat(vt::BTN_DOWN), sube = in.repeat(vt::BTN_UP);
        if (baja || sube) dedo_ = false;
        // Un comentario más alto que la columna se recorre antes de pasar al siguiente.
        if (baja && b > h.y + r.h + 1 && h.v[h.sel].alto > r.h) h.y = std::min(h.y + 150, b - r.h);
        else if (sube && a < h.y - 1 && h.v[h.sel].alto > r.h) h.y = std::max(h.y - 150, a);
        else if (baja && h.sel + 1 < n) h.sel++;
        else if (sube && h.sel > 0) h.sel--;
    }
    if (!dedo_ && n) {
        const float a = arriba(h, h.sel), al = h.v[h.sel].alto;
        float q = h.y;
        if (al <= r.h) q = std::max(std::min(h.y, a), a + al - r.h);
        else if (h.y < a - r.h || h.y > a + al) q = a;
        h.y += (q - h.y) * 0.3f;
    }
    h.y = std::max(0.0f, std::min(h.y, tope));
    if (in.tapIn(r.x, r.y, r.w, r.h)) {
        float y = r.y - h.y;
        for (int i = 0; i < n; i++, y += h.v[i - 1].alto)
            if (in.tapY >= y && in.tapY < y + h.v[i].alto) {
                in.consumeTap();
                h.sel = i;
                abre();
                return;
            }
    }
    if (n == (int)h.v.size() && !h.sigue.empty() && h.error.empty() && h.y > tope - 300) pide();
}

void Comentarios::dibuja(const Rect& r, bool con_foco) {
    const Hoja& h = hojas_.back();
    g_gfx.clip(r);
    float y = r.y - h.y;
    for (int i = 0; i < (int)h.v.size() && h.v[i].medido; y += h.v[i++].alto) {
        const Uno& u = h.v[i];
        if (y > r.y + r.h || y + u.alto < r.y) continue;
        const bool aqui = con_foco && i == h.sel;
        const float x = r.x + 18;
        g_gfx.roundRect(r.x + 3, y + 3, r.w - 6, u.alto - 6, 5, aqui ? c::elegido : c::sombra(110));
        if (aqui) g_gfx.roundFrame(r.x + 3, y + 3, r.w - 6, u.alto - 6, 6, 3, c::blanco);
        letra_corta(x, y + 9, ANCHO, 14, c::acento, u.c.author + (u.c.published.empty() ? "" : " · " + u.c.published), true);
        float ly = y + 31;
        for (const std::string& l : u.lineas) {
            if (ly + LINEA > r.y && ly < r.y + r.h) letra(x, ly, PX, c::blanco, l);
            ly += LINEA;
        }
        std::string d = u.c.pinned ? tr("Fijado") : "";
        if (u.c.likes.find_first_not_of(' ') != std::string::npos) d += (d.empty() ? "" : " · ") + u.c.likes + " " + tr("me gusta");
        if (!u.c.replies.empty() && !dentro()) d += (d.empty() ? "" : " · ") + u.c.replies + " " + (u.c.replies == "1" ? tr("respuesta") : tr("respuestas"));
        letra_corta(x, ly + 3, ANCHO, 14, c::texto2, d);
    }
    g_gfx.unclip();
    if (h.cargando) giro(r.x + r.w / 2, std::min(std::max(y + 40, r.y + 60), r.y + r.h - 40));
    else if (h.v.empty()) {
        if (h.error.empty()) letra_centro(r.x + r.w / 2, r.y + 190, 17, c::texto2, tr("Sin comentarios"));
        else dibuja_fallo(h.error, r.x + r.w / 2, r.y + 190, r.w - 40, false);
    }
}

}  // namespace yv
