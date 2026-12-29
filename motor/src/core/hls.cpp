#include "hls.h"

#include <cstdlib>
#include <cstring>

namespace vt {

namespace {

// Valor de un atributo de una etiqueta #EXT-X-...: respeta las comillas.
std::string attr(const std::string& line, const char* name) {
    size_t p = line.find(':');
    if (p == std::string::npos) return "";
    p++;
    const std::string key = name;
    while (p < line.size()) {
        size_t eq = line.find('=', p);
        if (eq == std::string::npos) break;
        std::string k = line.substr(p, eq - p), v;
        size_t e;
        if (eq + 1 < line.size() && line[eq + 1] == '"') {
            e = line.find('"', eq + 2);
            if (e == std::string::npos) break;
            v = line.substr(eq + 2, e - eq - 2);
            e = line.find(',', e);
        } else {
            e = line.find(',', eq);
            v = line.substr(eq + 1, e == std::string::npos ? std::string::npos : e - eq - 1);
        }
        if (k == key) return v;
        if (e == std::string::npos) break;
        p = e + 1;
    }
    return "";
}

template <class F>
void each_line(const std::string& t, F f) {
    for (size_t p = 0; p < t.size();) {
        size_t e = t.find('\n', p);
        if (e == std::string::npos) e = t.size();
        size_t n = e - p;
        if (n && t[p + n - 1] == '\r') n--;
        if (n) f(t.substr(p, n));
        p = e + 1;
    }
}

bool starts(const std::string& s, const char* p) { return s.compare(0, strlen(p), p) == 0; }

int64_t pes_time(const uint8_t* p) {
    return ((int64_t)(p[0] >> 1 & 7) << 30) | (p[1] << 22) | ((p[2] >> 1) << 15) | (p[3] << 7) | (p[4] >> 1);
}

const int kRates[] = {96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000, 7350};

}  // namespace

bool hls_pick(const std::string& master, int width, int height, HlsVariant& out) {
    struct Audio {
        std::string group, url;
        int score;
    };
    std::vector<Audio> audios;
    std::string pending, group;
    HlsVariant best;
    std::string bestGroup;
    int bestScore = -1;
    each_line(master, [&](const std::string& l) {
        if (starts(l, "#EXT-X-MEDIA:")) {
            if (attr(l, "TYPE") != "AUDIO") return;
            // YouTube marca el original con ".4" al final del id y los doblajes automáticos con ".10".
            std::string id = attr(l, "YT-EXT-AUDIO-CONTENT-ID"), name = attr(l, "NAME");
            int score = attr(l, "DEFAULT") == "YES" ? 1 : 0;
            if ((id.size() > 2 && id.compare(id.size() - 2, 2, ".4") == 0) || name.find("original") != std::string::npos)
                score += 2;
            if (name.find("dubbed") != std::string::npos) score -= 4;
            audios.push_back({attr(l, "GROUP-ID"), attr(l, "URI"), score});
        } else if (starts(l, "#EXT-X-STREAM-INF:")) {
            pending = l;
        } else if (l[0] != '#' && !pending.empty()) {
            std::string codecs = attr(pending, "CODECS"), res = attr(pending, "RESOLUTION");
            size_t x = res.find('x');
            int w = atoi(res.c_str()), h = x == std::string::npos ? 0 : atoi(res.c_str() + x + 1);
            if (codecs.find("avc1") != std::string::npos && w == width && h == height) {
                HlsVariant v;
                v.videoUrl = l;
                v.width = w;
                v.height = h;
                v.fps = atof(attr(pending, "FRAME-RATE").c_str());
                v.sbr = codecs.find("mp4a.40.5") != std::string::npos;
                int score = (v.fps <= 31 ? 2 : 0) + (v.sbr ? 0 : 1);
                if (score > bestScore) {
                    bestScore = score;
                    best = v;
                    bestGroup = attr(pending, "AUDIO");
                }
            }
            pending.clear();
        }
    });
    if (bestScore < 0) return false;
    const Audio* a = nullptr;
    for (const Audio& c : audios)
        if (c.group == bestGroup && !c.url.empty() && (!a || c.score > a->score)) a = &c;
    if (!a) return false;
    best.audioUrl = a->url;
    out = best;
    return true;
}

bool hls_parse_media(const std::string& text, std::vector<std::string>& urls, SegmentIndex& index) {
    urls.clear();
    index = SegmentIndex();
    index.timescale = kHlsTimescale;
    double at = 0, dur = -1;
    each_line(text, [&](const std::string& l) {
        if (starts(l, "#EXTINF:")) {
            dur = atof(l.c_str() + 8);
        } else if (l[0] != '#' && dur >= 0) {
            SegmentRef r;
            r.start = (uint64_t)(at * kHlsTimescale + 0.5);
            r.duration = (uint32_t)(dur * kHlsTimescale + 0.5);
            index.refs.push_back(r);
            urls.push_back(l);
            at += dur;
            dur = -1;
        }
    });
    return !urls.empty();
}

bool ts_demux_h264(const uint8_t* d, size_t size, std::vector<uint8_t>& es, std::vector<Sample>& out,
                   std::string* err) {
    auto bad = [&](const char* m) {
        if (err) *err = m;
        return false;
    };
    es.clear();
    out.clear();
    if (size < 188 || size % 188) return bad("ts size");
    es.reserve(size);
    int pmt = -1, video = -1;
    for (size_t p = 0; p < size; p += 188) {
        const uint8_t* k = d + p;
        if (k[0] != 0x47) return bad("ts sync");
        const int pid = (k[1] & 0x1F) << 8 | k[2];
        const bool start = k[1] & 0x40;
        size_t q = 4;
        if (k[3] & 0x20) q += 1 + k[4];
        if (!(k[3] & 0x10) || q >= 188) continue;
        const uint8_t* b = k + q;
        size_t n = 188 - q;
        if (pid == 0 || pid == pmt) {  // PAT / PMT: caben siempre en un paquete
            if (!start || (size_t)b[0] + 1 >= n) continue;
            n -= b[0] + 1;
            b += b[0] + 1;
            if (n < 12) continue;
            size_t end = 3 + ((b[1] & 0xF) << 8 | b[2]);
            if (end > n || end < 4) continue;
            end -= 4;  // CRC
            if (pid == 0) {
                for (size_t i = 8; i + 4 <= end; i += 4)
                    if (b[i] << 8 | b[i + 1]) {
                        pmt = (b[i + 2] & 0x1F) << 8 | b[i + 3];
                        break;
                    }
            } else {
                for (size_t i = 12 + ((b[10] & 0xF) << 8 | b[11]); i + 5 <= end; i += 5 + ((b[i + 3] & 0xF) << 8 | b[i + 4]))
                    if (b[i] == 0x1B) {
                        video = (b[i + 1] & 0x1F) << 8 | b[i + 2];
                        break;
                    }
            }
            continue;
        }
        if (pid != video) continue;
        if (start) {
            if (n < 14 || b[0] || b[1] || b[2] != 1 || !(b[7] & 0x80)) return bad("pes header");
            size_t h = 9 + (size_t)b[8];
            if (h > n) return bad("pes length");
            Sample s;
            s.pts = pes_time(b + 9);
            s.dts = (b[7] & 0x40) && n >= 19 ? pes_time(b + 14) : s.pts;
            s.offset = (uint32_t)es.size();
            out.push_back(s);
            b += h;
            n -= h;
        }
        if (out.empty()) continue;
        es.insert(es.end(), b, b + n);
    }
    for (size_t i = 0; i < out.size(); i++) {
        Sample& s = out[i];
        s.size = (uint32_t)((i + 1 < out.size() ? out[i + 1].offset : es.size()) - s.offset);
        s.duration = i + 1 < out.size() ? (uint32_t)(out[i + 1].dts - s.dts) : i ? out[i - 1].duration : 3000;
        const uint8_t* b = es.data() + s.offset;
        for (size_t j = 0; j + 3 < s.size; j++) {  // imagen clave: IDR (5)
            if (b[j] || b[j + 1] || b[j + 2] != 1) continue;
            const int t = b[j + 3] & 0x1F;
            if (t == 5) s.key = true;
            if (t == 5 || t == 1) {
                s.ref = b[j + 3] >> 5 & 3;
                break;
            }
            j += 3;
        }
    }
    return out.empty() ? bad("no video") : true;
}

bool adts_demux(const uint8_t* d, size_t size, int64_t at, std::vector<Sample>& out, Fmp4Init* init, std::string* err) {
    out.clear();
    size_t p = 0;
    while (p + 10 <= size && !memcmp(d + p, "ID3", 3)) {
        size_t n = 10 + ((size_t)(d[p + 6] & 0x7F) << 21 | (d[p + 7] & 0x7F) << 14 | (d[p + 8] & 0x7F) << 7 | (d[p + 9] & 0x7F));
        if (p + n > size) break;
        static const char kTag[] = "com.apple.streaming.transportStreamTimestamp";  // con su cero final
        for (size_t i = p + 10; i + sizeof kTag + 8 <= p + n; i++)
            if (!memcmp(d + i, kTag, sizeof kTag)) {
                uint64_t t = 0;
                for (int j = 0; j < 8; j++) t = t << 8 | d[i + sizeof kTag + j];
                at = (int64_t)(t & 0x1FFFFFFFFull);
                break;
            }
        p += n;
    }
    int64_t samples = 0;
    while (p + 7 <= size) {
        const uint8_t* h = d + p;
        const size_t len = (size_t)(h[3] & 3) << 11 | h[4] << 3 | h[5] >> 5, head = h[1] & 1 ? 7 : 9;
        const int fi = h[2] >> 2 & 0xF;
        if (h[0] != 0xFF || (h[1] & 0xF6) != 0xF0 || len <= head || p + len > size || fi > 12) {
            if (err) *err = "adts frame";
            return false;
        }
        const int rate = kRates[fi];
        if (init && out.empty()) {
            init->isAudio = true;
            init->timescale = kHlsTimescale;
            init->audioObjectType = (h[2] >> 6) + 1;
            init->freqIndex = fi;
            init->sampleRate = rate;
            init->channels = (h[2] & 1) << 2 | h[3] >> 6;
        }
        Sample s;
        s.pts = s.dts = at + samples * kHlsTimescale / rate;
        s.duration = 1024 * kHlsTimescale / rate;
        s.offset = (uint32_t)(p + head);
        s.size = (uint32_t)(len - head);
        s.key = true;
        out.push_back(s);
        samples += 1024;
        p += len;
    }
    if (out.empty() && err) *err = "no audio";
    return !out.empty();
}

}  // namespace vt
