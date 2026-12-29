// g++ -std=c++17 -Isrc/core tests/host/test_hls.cpp src/core/hls.cpp src/core/fmp4.cpp -o /tmp/t && /tmp/t CARPETA
// CARPETA (opcional): master.m3u8, v.m3u8, v0.ts, v1.ts, a0.aac, a1.aac reales; no se guardan en el repo.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>

#include "hls.h"
using namespace vt;
static int fallos = 0, n = 0;
#define OK(c) do { n++; if (!(c)) { fallos++; printf("FALLO linea %d: %s\n", __LINE__, #c); } } while (0)
static std::string lee(const std::string& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}
int main(int c, char** v) {
    const std::string m =
        "#EXTM3U\n"
        "#EXT-X-MEDIA:URI=\"http://a/ar\",TYPE=AUDIO,GROUP-ID=\"234\",NAME=\"X, dubbed-auto\",YT-EXT-AUDIO-CONTENT-ID=\"ar.10\",DEFAULT=YES\n"
        "#EXT-X-MEDIA:URI=\"http://a/es?x=1,2\",TYPE=AUDIO,GROUP-ID=\"234\",NAME=\"es - original\",YT-EXT-AUDIO-CONTENT-ID=\"es.4\",DEFAULT=NO\n"
        "#EXT-X-MEDIA:URI=\"http://a/bajo\",TYPE=AUDIO,GROUP-ID=\"233\",NAME=\"es - original\",DEFAULT=YES\n"
        "#EXT-X-STREAM-INF:CODECS=\"avc1.4D401F,mp4a.40.2\",RESOLUTION=854x480,FRAME-RATE=60,AUDIO=\"234\"\nhttp://v/60\n"
        "#EXT-X-STREAM-INF:CODECS=\"avc1.4D401F,mp4a.40.2\",RESOLUTION=854x480,FRAME-RATE=30,AUDIO=\"234\"\r\nhttp://v/30\r\n"
        "#EXT-X-STREAM-INF:CODECS=\"vp09.00.30.08,mp4a.40.2\",RESOLUTION=1280x720,FRAME-RATE=30,AUDIO=\"234\"\nhttp://v/vp9\n";
    HlsVariant h;
    OK(hls_pick(m, 854, 480, h) && h.videoUrl == "http://v/30" && h.audioUrl == "http://a/es?x=1,2" && !h.sbr);
    OK(!hls_pick(m, 1280, 720, h));
    OK(!hls_pick("", 854, 480, h));
    std::vector<std::string> u;
    SegmentIndex ix;
    OK(hls_parse_media("#EXTM3U\n#EXTINF:5.0,\nA\n#EXTINF:3.966666,\nB\n#EXT-X-ENDLIST\n", u, ix));
    OK(u.size() == 2 && u[1] == "B" && ix.startSeconds(1) == 5.0 && ix.find(6) == 1);
    std::vector<uint8_t> es;
    std::vector<Sample> s;
    std::string e, basura(188 * 3, 'x');
    OK(!ts_demux_h264((const uint8_t*)basura.data(), basura.size(), es, s, &e));
    OK(!adts_demux((const uint8_t*)basura.data(), basura.size(), 0, s, nullptr, &e));
    if (c > 1) {
        const std::string d = std::string(v[1]) + "/";
        OK(hls_pick(lee(d + "master.m3u8"), 854, 480, h) && !h.sbr);
        OK(h.audioUrl.find("original") != std::string::npos);
        OK(hls_parse_media(lee(d + "v.m3u8"), u, ix) && u.size() == 160);
        for (int k = 0; k < 2; k++) {
            std::string t = lee(d + "v" + std::to_string(k) + ".ts");
            OK(ts_demux_h264((const uint8_t*)t.data(), t.size(), es, s, &e) && s.size() == 150);
            OK(s[0].key && s[0].offset == 0 && s[0].dts == k * 450000 && s[1].dts == s[0].dts + 3000);
            size_t total = 0;
            bool inicio = true;
            for (auto& x : s) {
                total += x.size;
                const uint8_t* b = es.data() + x.offset;
                inicio &= !b[0] && !b[1] && !b[2] && b[3] == 1 && (b[4] & 31) == 9;
            }
            OK(total == es.size() && inicio);
            // Truncado en cualquier paquete: no debe leer fuera (se ejecuta con ASan).
            for (size_t q = 188; q < t.size(); q += 188 * 97) ts_demux_h264((const uint8_t*)t.data(), q, es, s, &e);
            std::string a = lee(d + "a" + std::to_string(k) + ".aac");
            Fmp4Init in;
            OK(adts_demux((const uint8_t*)a.data(), a.size(), 0, s, &in, &e));
            OK(in.sampleRate == 44100 && in.channels == 2 && in.audioObjectType == 2 && s.size() > 200);
            OK(llabs(s[0].pts - k * 450000) < 3000);
            for (size_t q = 1; q < a.size(); q += 997) adts_demux((const uint8_t*)a.data(), q, 0, s, nullptr, &e);
        }
        srand(1);  // bytes alterados
        std::string t = lee(d + "v0.ts");
        for (int r = 0; r < 60; r++) {
            std::string x = t.substr(0, 188 * 400);
            for (int j = 0; j < 80; j++) {
                size_t q = rand() % x.size();
                if (q % 188) x[q] = (char)rand();
            }
            ts_demux_h264((const uint8_t*)x.data(), x.size(), es, s, &e);
        }
    }
    printf("%d comprobaciones, %d fallos\n", n, fallos);
    return fallos != 0;
}
