// Lector de HLS para YouTube: listas .m3u8, vídeo H.264 en MPEG-TS y audio AAC en ADTS.
// Cada pista llega en su propia lista. Los tiempos son absolutos, en unidades de 1/90000 s.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "fmp4.h"

namespace vt {

constexpr uint32_t kHlsTimescale = 90000;

struct HlsVariant {
    std::string videoUrl, audioUrl;
    int width = 0, height = 0;
    double fps = 0;
    bool sbr = false;  // HE-AAC
};

// Variante H.264 de width x height con el audio original (no los doblajes automáticos).
// Entre varias iguales prefiere 30 fps y AAC-LC.
bool hls_pick(const std::string& master, int width, int height, HlsVariant& out);

// Lista de segmentos: llena urls e index (misma longitud).
bool hls_parse_media(const std::string& text, std::vector<std::string>& urls, SegmentIndex& index);

// Un segmento MPEG-TS -> H.264 Annex B contiguo y una muestra por imagen, en orden de decodificación.
bool ts_demux_h264(const uint8_t* data, size_t size, std::vector<uint8_t>& es, std::vector<Sample>& out,
                   std::string* err = nullptr);

// Un segmento ADTS (con su etiqueta ID3 de tiempo) -> muestras AAC sin cabecera, con offset en `data`.
// Si init no es nullptr, copia ahí la configuración de audio. fallbackStart se usa si falta la etiqueta.
bool adts_demux(const uint8_t* data, size_t size, int64_t fallbackStart, std::vector<Sample>& out, Fmp4Init* init,
                std::string* err = nullptr);

}  // namespace vt
