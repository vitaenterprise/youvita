#include "sonidos.h"

#include <psp2/audioout.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>

#include "core/util.h"

namespace yv {

namespace {
constexpr int GRANO = 256;  // 5,3 ms a 48 kHz
const char* const NOMBRES[SON_TOTAL] = {"mover", "tecla", "aceptar", "volver", "negar"};

// Un sonido en el formato de PlayStation (VAG): bloques de 16 bytes con 28 muestras cada uno.
std::vector<int16_t> lee_vag(const unsigned char* p, size_t n, float volumen) {
    static const int F[5][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};
    std::vector<int16_t> v;
    v.reserve(n / 16 * 28);
    int a = 0, b = 0;
    for (; n >= 16; p += 16, n -= 16) {
        const int baja = p[0] & 15, f = std::min(p[0] >> 4, 4);
        if (p[1] == 7) break;  // fin
        for (int i = 0; i < 28; i++) {
            int x = (p[2 + i / 2] >> (i % 2 * 4)) & 15;
            if (x > 7) x -= 16;
            x = (x * 4096 >> baja) + (a * F[f][0] + b * F[f][1]) / 64;
            x = std::max(-32768, std::min(32767, x));
            b = a;
            a = x;
            v.push_back((int16_t)(x * volumen));
        }
        if (p[1] == 1) break;  // último bloque
    }
    return v;
}
}  // namespace

// Los sonidos de los botones de la propia consola, leídos de su sistema: no se incluyen en el paquete.
// En common_resource.rco van seguidos; su índice dice que el 1.º es el de botones, casillas y enlaces, y el 3.º el
// de los botones de esquina. El 4.º es el más corto. Lo que no se encuentre usa el sonido propio.
void Sonidos::lee_consola() {
    std::string d;
    const double t0 = vt::monotonic_seconds();
    const char* const ruta = "vs0:data/external/common/common_resource.rco";
    // En el firmware 3.60 están en 0x7A330 y bastan 11 KB. En otro se busca en el archivo entero (1 MB, 0,4 s).
    if (FILE* f = fopen(ruta, "rb")) {
        d.resize(11 * 1024);
        if (fseek(f, 0x7A330, SEEK_SET) != 0 || fread(&d[0], 1, d.size(), f) != d.size() || d.compare(0, 4, "VAGp") != 0) d.clear();
        fclose(f);
    }
    if (!d.empty() || vt::read_file(ruta, d)) {
        const auto* p = (const unsigned char*)d.data();
        auto num = [p](size_t i) { return (size_t)p[i] << 24 | p[i + 1] << 16 | p[i + 2] << 8 | p[i + 3]; };
        size_t i = 0;
        for (int k = 0; k < 4 && (i = d.find("VAGp", i)) != std::string::npos && i + 48 < d.size(); k++) {
            const size_t n = num(i + 12);
            if (n > 16 * 1024 || i + 48 + n > d.size() || num(i + 16) != 48000) break;
            if (k == 0) muestras_[1][SON_ACEPTAR] = lee_vag(p + i + 48, n, 0.50f);
            if (k == 2) muestras_[1][SON_VOLVER] = lee_vag(p + i + 48, n, 0.50f);
            if (k == 3) {
                muestras_[1][SON_MOVER] = lee_vag(p + i + 48, n, 0.25f);
                muestras_[1][SON_TECLA] = lee_vag(p + i + 48, n, 0.40f);
            }
            i += 48 + n;
        }
    }
    int hay = 0;
    for (int k = 0; k < SON_TOTAL; k++) {
        hay += !muestras_[1][k].empty();
        if (muestras_[1][k].empty()) muestras_[1][k] = muestras_[0][k];
    }
    VT_LOG("sonidos de la consola: %d de 4, en %.0f ms", hay, (vt::monotonic_seconds() - t0) * 1000);
}

void Sonidos::empieza() {
    hilo_.start([this] { trabaja(); }, 64 * 1024);
}

void Sonidos::toca(Sonido s, bool de_consola) {
    if (s <= SON_NADA || s >= SON_TOTAL) return;
    std::lock_guard<std::mutex> l(m_);
    pide_ = s;
    de_consola_ = de_consola;
    pedido_ = vt::monotonic_seconds();
    cv_.notify_one();
}

int Sonidos::tocados(double& peor_ms) {
    std::lock_guard<std::mutex> l(m_);
    const int n = cuantos_;
    peor_ms = peor_ * 1000;
    cuantos_ = 0;
    peor_ = 0;
    return n;
}

void Sonidos::trabaja() {
    for (int i = 0; i < SON_TOTAL; i++) {
        std::string d;
        // Son nuestros (docs/sonidos/genera.py): WAV con cabecera de 44 bytes, mono, 16 bits, 48 kHz.
        if (!vt::read_file(std::string("app0:assets/sonidos/") + NOMBRES[i] + ".wav", d) || d.size() <= 44) {
            VT_LOG("falta el sonido %s", NOMBRES[i]);
            continue;
        }
        auto& v = muestras_[0][i];
        v.resize((d.size() - 44) / 2);
        memcpy(v.data(), d.data() + 44, v.size() * 2);
    }
    lee_consola();
    int puerto = -1, fallos = 0;
    // La consola lee el trozo mientras se prepara el siguiente: hacen falta dos.
    static int16_t trozo[2][GRANO];
    int cual = 0;
    // El sonido nuevo empieza sin cortar el anterior: se suman los dos últimos.
    struct Voz {
        const std::vector<int16_t>* v = nullptr;
        size_t i = 0;
    } voces[2];
    while (fallos < 5) {
        double pedido = 0;
        {
            std::unique_lock<std::mutex> l(m_);
            if (!voces[0].v && !voces[1].v) cv_.wait(l, [this] { return pide_ != SON_NADA; });
            if (pide_ != SON_NADA) {
                voces[1] = voces[0];
                voces[0] = {&muestras_[de_consola_][pide_], 0};
                pide_ = SON_NADA;
                pedido = pedido_;
            }
        }
        if (puerto < 0) {
            puerto = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_MAIN, GRANO, 48000, SCE_AUDIO_OUT_MODE_MONO);
            if (puerto < 0) {
                VT_LOG("sonidos: no se abre la salida, 0x%08X", (unsigned)puerto);
                fallos++;
                voces[0] = voces[1] = {};
                continue;
            }
        }
        int16_t* t = trozo[cual ^= 1];
        for (int k = 0; k < GRANO; k++) {
            int x = 0;
            for (Voz& z : voces)
                if (z.v && z.i < z.v->size()) x += (*z.v)[z.i++];
            t[k] = (int16_t)std::max(-32768, std::min(32767, x));
        }
        for (Voz& z : voces)
            if (z.v && z.i >= z.v->size()) z = {};
        const int r = sceAudioOutOutput(puerto, t);
        if (r < 0) {
            VT_LOG("sonidos: 0x%08X", (unsigned)r);
            sceAudioOutReleasePort(puerto);
            puerto = -1;
            fallos++;
        } else if (pedido > 0) {
            fallos = 0;
            std::lock_guard<std::mutex> l(m_);
            cuantos_++;
            peor_ = std::max(peor_, vt::monotonic_seconds() - pedido);
        }
    }
    VT_LOG("sonidos: desactivados por fallos repetidos");
}

}  // namespace yv
