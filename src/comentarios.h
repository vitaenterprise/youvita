// Comentarios de un vídeo y sus respuestas, en una columna.
#pragma once

#include "app.h"

namespace yv {

class Comentarios : public ConTrabajo {
public:
    explicit Comentarios(const std::string& testigo);
    void mueve(Input& in, const Rect& r, bool con_foco);
    void dibuja(const Rect& r, bool con_foco);
    std::string titulo() const { return dentro() ? tr("Respuestas") : tr("Comentarios"); }
    bool se_abre() const;
    bool fallo() const { return !hojas_.back().error.empty(); }
    void reintenta();  // el elegido tiene respuestas o texto cortado
    void abre();
    bool dentro() const { return hojas_.size() > 1; }
    bool vuelve();  // de las respuestas a los comentarios; false si ya estaba en ellos

private:
    struct Uno {
        vt::Comment c;
        std::vector<std::string> lineas;
        bool medido = false, cortado = false;
        float alto = 0;
    };
    struct Hoja {
        std::vector<Uno> v;
        std::string sigue;
        Fallo error;
        bool cargando = false;
        int sel = 0;
        float y = 0;
        uint32_t id = 0;
    };
    void pide();
    void mide(Uno& u, bool entero);
    float arriba(const Hoja& h, int i) const;
    std::vector<Hoja> hojas_;
    uint32_t id_ = 0;
    bool dedo_ = false;
    float meta_ = 0;
};

}  // namespace yv
