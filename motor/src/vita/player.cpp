#include "player.h"

#include "../core/stretch.h"

#include <psp2/gxm.h>
#include <psp2/kernel/threadmgr.h>
#include <vita2d.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

#include "../core/frame_pick.h"
#include "../core/http.h"
#include "../core/util.h"
#include "media.h"

namespace vt {

namespace {

const int kSlots = 9;  // a 60 fps, 5 dejaban solo una imagen lista de margen
const double kAheadSeconds = 30.0;
const size_t kMaxQueuedBytes = 24u << 20;
const double kPrebuffer = 2.0;
const long kSegmentSeconds = 9;  // tope del primer intento de cada segmento (duran unos 5 s)
const int64_t kChunk = 4 << 20;
const double kMaxInDecoder = 0.15;  // segundos de vídeo entregados y aún sin salir; por orden de imágenes ya hay unos 0,05

int align_to(int v, int a) { return (v + a - 1) / a * a; }

void sleep_ms(int ms) { sceKernelDelayThread((SceUInt)ms * 1000); }

}  // namespace

Player::~Player() { stop(); }

bool Player::start(const Format& video, const Format& audio, const std::string& userAgent, double durationHint,
                   double startAt) {
    stop();
    video_ = Track();
    audio_ = Track();
    video_.fmt = video;
    audio_.fmt = audio;
    ua_ = userAgent;
    duration_ = durationHint;
    startAt_ = startAt;
    gen_ = 1;
    dlGen_ = 1;
    frameGen_ = 0;
    vclockAt_ = 0;
    loops_ = 0;
    dlMs_ = decodeUs_ = skipped_ = 0;
    quit_ = false;
    cancelDl_ = false;
    paused_ = false;
    ended_ = false;
    initDone_ = false;
    error_.clear();
    clockPts_ = startAt;
    clockRunning_ = false;
    waitingData_ = true;
    noAudio_ = false;
    videoEos_ = audioEos_ = false;
    frameNo_ = 0;
    shown_ = -1;
    hls_ = false;
    decoded_ = stalls_ = 0;
    bytes_ = 0;
    drawn_ = dropped_ = 0;
    worstLag_ = statsAt_ = 0;

    picW_ = video.width > 0 ? video.width : 640;
    picH_ = video.height > 0 ? video.height : 360;
    texW_ = align_to(picW_, 32);
    texH_ = align_to(picH_, 16);
    slots_.assign(kSlots, Slot());
    for (Slot& s : slots_) s.state = DECODING;  // sin memoria todavía: la reserva allocSlots() en el hilo de vídeo
    VT_LOG("player: itag %d %dx%d + itag %d, start %.1fs", video.itag, video.width, video.height, audio.itag, startAt);
    started_ = true;
    loaderDone_ = false;
    loader_.start([this] {
        loaderMain();
        loaderDone_ = true;
    }, 256 * 1024);
    mediaRunning_ = 2;
    vthread_.start([this] {
        videoMain();
        mediaRunning_--;
    }, 256 * 1024);
    athread_.start([this] {
        audioMain();
        mediaRunning_--;
    }, 128 * 1024);
    return true;
}

void Player::stop() {
    if (!started_) return;
    stopMedia();
    loader_.join();
    started_ = false;
}

namespace {
std::vector<Player*> g_retired;
// Un solo decodificador y un solo puerto de sonido a la vez: el vídeo nuevo espera, en sus hilos, a que el
// anterior los suelte.
std::mutex g_videoOut, g_audioOut;
}

void Player::retire(Player* p) {
    if (!p) return;
    if (!p->started_) {
        delete p;
        return;
    }
    p->signalQuit();
    g_retired.push_back(p);
}

// Cerrar el decodificador lleva unos 40 ms y una descarga atascada, hasta 15 s: aquí nunca se espera.
void Player::reap() {
    int frees = 2;  // texturas por fotograma: cada una tarda casi 1 ms
    for (size_t i = 0; i < g_retired.size();) {
        Player* p = g_retired[i];
        // Los primeros fotogramas la GPU aún puede estar leyendo la última imagen.
        if (++p->reaps_ > 3 && p->mediaRunning_ == 0) {
            while (frees > 0 && !p->slots_.empty()) {
                if (p->slots_.back().tex) {
                    vita2d_free_texture(p->slots_.back().tex);
                    frees--;
                }
                p->slots_.pop_back();
            }
            if (p->slots_.empty() && p->loaderDone_) {
                delete p;
                g_retired.erase(g_retired.begin() + i);
                continue;
            }
            if (!p->loaderDone_) {  // la descarga usa el objeto hasta que acabe; lo demás ya se puede soltar
                std::lock_guard<std::mutex> lock(p->m_);
                for (Track* t : {&p->video_, &p->audio_}) t->queue.clear(), t->past.clear();
            }
        }
        i++;
    }
}

void Player::signalQuit() {
    {
        std::lock_guard<std::mutex> lock(m_);
        quit_ = true;
        cancelDl_ = true;
    }
    cv_.notify_all();
    {
        std::lock_guard<std::mutex> lock(fm_);
    }
    fcv_.notify_all();
}

// Para todo menos la descarga, a la que solo avisa. Se puede llamar dos veces.
void Player::stopMedia() {
    signalQuit();
    vthread_.join();
    athread_.join();
    if (slots_.empty()) return;
    vita2d_wait_rendering_done();
    for (Slot& s : slots_)
        if (s.tex) vita2d_free_texture(s.tex);
    slots_.clear();
}

void Player::fail(const std::string& msg) {
    VT_LOG("player: error: %s", msg.c_str());
    std::lock_guard<std::mutex> lock(m_);
    if (error_.empty()) error_ = msg;
}

std::string Player::error() const {
    std::lock_guard<std::mutex> lock(m_);
    return error_;
}

double Player::positionLocked() const {
    if (!clockRunning_) return clockPts_;
    double dt = (monotonic_seconds() - clockWall_) * speed_;
    if (noAudio_) return clockPts_ + dt;
    return clockPts_ + std::min(dt, audioFrameDur_ * 1.5 * speed_);
}

void Player::setSpeed(double speed) {
    speed = std::max(0.25, std::min(2.0, speed));
    std::lock_guard<std::mutex> lock(m_);
    if (speed == speed_) return;
    clockPts_ = positionLocked();  // the clock carries on from here at the new rate
    clockWall_ = monotonic_seconds();
    speed_ = speed;
    VT_LOG("player: speed %.2fx", speed);
}

double Player::speed() const {
    std::lock_guard<std::mutex> lock(m_);
    return speed_;
}

double Player::position() const {
    std::lock_guard<std::mutex> lock(m_);
    return positionLocked();
}

double Player::duration() const {
    std::lock_guard<std::mutex> lock(m_);
    return duration_;
}

double Player::bufferedAhead() const {
    std::lock_guard<std::mutex> lock(m_);
    double ahead = video_.bufferedEnd - positionLocked();
    return ahead > 0 ? ahead : 0;
}

Player::State Player::state() const {
    std::lock_guard<std::mutex> lock(m_);
    if (!error_.empty()) return State::Error;
    if (ended_) return State::Ended;
    if (!initDone_) return State::Loading;
    if (paused_) return State::Paused;
    if (waitingData_) return State::Buffering;
    return State::Playing;
}

void Player::setPaused(bool p) {
    {
        std::lock_guard<std::mutex> lock(m_);
        if (p == paused_) return;
        if (p) {
            clockPts_ = positionLocked();
            clockRunning_ = false;
        } else if (noAudio_) {
            clockWall_ = monotonic_seconds();
            clockRunning_ = true;
        }
        paused_ = p;
    }
    cv_.notify_all();
}

// Si el instante `at` ya está en memoria, recoloca la cola ahí y conserva lo descargado. Si no, la vacía.
bool Player::reuse(Track& t, double at) {
    std::deque<std::shared_ptr<Segment>> all;
    all.swap(t.past);
    all.insert(all.end(), t.queue.begin(), t.queue.end());
    t.queue.clear();
    t.queuedBytes = 0;
    size_t i = 0;
    while (i < all.size() && !(all[i]->start <= at + 0.001 && at < all[i]->end - 0.001)) i++;
    if (i == all.size()) {
        t.eos = false;
        return false;
    }
    t.past.assign(all.begin(), all.begin() + i);
    t.queue.assign(all.begin() + i, all.end());
    for (auto& s : t.queue) {
        s->gen = gen_ + 1;  // la generación que fija applySeekLocked justo después
        t.queuedBytes += s->data.size();
    }
    return true;
}

void Player::applySeekLocked(double t) {
    double dur = duration_ > 1 ? duration_ : 1e9;
    if (t > dur - 1.0) t = dur - 1.0;
    if (t < 0) t = 0;
    size_t vi = video_.index.find(t);
    genStart_ = video_.index.startSeconds(vi);
    genTarget_ = t;
    size_t ai = audio_.index.find(genStart_);
    bool lost = false;
    if (!reuse(video_, t)) {
        lost = true;
        video_.next = vi;
        video_.bufferedEnd = genStart_;
    }
    if (!reuse(audio_, genStart_)) {
        lost = true;
        audio_.next = ai;
        audio_.bufferedEnd = audio_.index.refs.empty() ? genStart_ : audio_.index.startSeconds(ai);
    }
    VT_LOG("player: seek to %.1fs (video segment %u from %.1fs)", t, (unsigned)vi, genStart_);
    seekWall_ = monotonic_seconds();
    gen_++;
    if (lost) {
        dlGen_++;
        cancelDl_ = true;
    }
    clockPts_ = t;
    clockWall_ = monotonic_seconds();
    clockRunning_ = false;
    waitingData_ = true;
    videoEos_ = audioEos_ = false;
    ended_ = false;
}

void Player::seek(double t) {
    {
        std::lock_guard<std::mutex> lock(m_);
        if (!initDone_) {
            startAt_ = t;
            clockPts_ = t;
            return;
        }
        applySeekLocked(t);
    }
    cv_.notify_all();
    fcv_.notify_all();
}

bool Player::loadInit(Track& t) {
    std::string lastErr;
    for (int attempt = 0; attempt < 4 && !quit_; attempt++) {
        if (attempt) sleep_ms(500 << attempt);
        HttpRequest r;
        r.url = t.fmt.url;
        r.userAgent = ua_;
        r.rangeStart = 0;
        r.rangeEnd = t.fmt.indexEnd;
        r.cancel = &quit_;
        HttpResponse res = http_request(r);
        if (!res.ok()) {
            lastErr = res.describe();
            VT_LOG("player: init itag %d attempt %d: %s", t.fmt.itag, attempt, lastErr.c_str());
            if (res.status == 403 || res.status == 404) break;  // retrying will not help
            continue;
        }
        std::string err;
        if (!fmp4_parse_init((const uint8_t*)res.body.data(), res.body.size(), t.init, &t.index, &err)) {
            fail("Unsupported stream format (" + err + ")");
            return false;
        }
        return true;
    }
    if (!quit_)
        fail(lastErr == "HTTP 403" ? "YouTube refused the stream (HTTP 403). The app may need an update."
                                   : "Could not load the video stream (" + lastErr + ")");
    return false;
}

Player::Track* Player::pickTrackLocked() {
    double pos = positionLocked();
    Track* best = nullptr;
    for (Track* t : {&video_, &audio_}) {
        if (t->eos || t->index.refs.empty()) continue;
        if (t->bufferedEnd - pos >= kAheadSeconds || t->queuedBytes >= kMaxQueuedBytes) continue;
        if (!best || t->bufferedEnd < best->bufferedEnd) best = t;
    }
    return best;
}

// Descarga con reintentos. exact >= 0 exige ese tamaño. false si falla, se cancela o cambia la generación.
bool Player::fetch(HttpRequest& r, int64_t exact, uint32_t gen, std::string& body, std::string& lastErr) {
    r.userAgent = ua_;
    r.cancel = &cancelDl_;
    r.media = true;
    r.connectTimeout = 7;  // si no contesta, mejor probar otra vez que esperar
    for (int attempt = 0; attempt < 6 && !quit_ && dlGen_ == gen; attempt++) {
        if (attempt) sleep_ms(std::min(4000, 400 << attempt));
        // Una conexión que gotea no da error y vaciaría la reserva: el primer intento tiene un tope y el segundo va
        // por una conexión nueva, ya sin tope, para avanzar siempre aunque la red sea lenta de verdad.
        r.maxSeconds = attempt == 0 ? kSegmentSeconds : 0;
        r.fresh = attempt > 0;
        double t0 = monotonic_seconds();
        HttpResponse res = http_request(r);
        const double dt = monotonic_seconds() - t0;
        dlMs_ += (uint32_t)(dt * 1000);
        if (res.body.size() > 200000 || dt > 3) {
            prevRate_ = rate_.load();
            rate_ = (int)(res.body.size() * 8 / std::max(dt, 0.01));
        }
        if (res.ok() && !res.body.empty() && (exact < 0 || (int64_t)res.body.size() == exact)) {
            bytes_ += res.body.size();
            body.swap(res.body);
            return true;
        }
        lastErr = res.error == "cancelled" ? res.error : res.describe();
        if (res.error == "cancelled") return false;
        VT_LOG("player: download attempt %d: %s (%u bytes)", attempt, lastErr.c_str(), (unsigned)res.body.size());
        if (res.status == 403) return false;
    }
    return false;
}

// Prepara las dos pistas desde HLS. Si algo falla devuelve false y se usa DASH.
bool Player::loadHls() {
    auto get = [&](const std::string& url, std::string& body) {
        HttpRequest r;
        r.url = url;
        r.userAgent = ua_;
        r.cancel = &quit_;
        HttpResponse res = http_request(r);
        if (!res.ok()) VT_LOG("player: hls: %s", res.describe().c_str());
        body.swap(res.body);
        return res.ok() && !body.empty();
    };
    std::string text, err;
    HlsVariant v;
    if (!get(video_.fmt.hls, text)) return false;
    if (!hls_pick(text, picW_, picH_, v)) {
        VT_LOG("player: hls: no %dx%d variant", picW_, picH_);
        return false;
    }
    if (!get(v.videoUrl, text) || !hls_parse_media(text, video_.urls, video_.index)) return false;
    if (!get(v.audioUrl, text) || !hls_parse_media(text, audio_.urls, audio_.index)) return false;
    // La configuración del audio está en la cabecera del primer segmento; se aprovecha la descarga.
    if (!get(audio_.urls[0], audio_.first)) return false;
    std::vector<Sample> s;
    if (!adts_demux((const uint8_t*)audio_.first.data(), audio_.first.size(), 0, s, &audio_.init, &err)) {
        VT_LOG("player: hls: %s", err.c_str());
        return false;
    }
    audio_.init.sbr = v.sbr;
    video_.init.isVideo = true;
    video_.init.timescale = kHlsTimescale;
    video_.init.width = v.width;
    video_.init.height = v.height;
    return true;
}

// Reloj para elegir imágenes: avanza por refrescos de pantalla y corrige despacio hacia el audio, que
// va a saltos de un bloque (23 ms). Solo lo usa el hilo principal.
double Player::videoClock(double audio) {
    constexpr double kVsync = 1 / 59.94;
    double now = monotonic_seconds(), dt = now - vclockAt_;
    bool running;
    double speed;
    {
        std::lock_guard<std::mutex> lock(m_);
        running = clockRunning_;
        speed = speed_;
    }
    const uint32_t g = gen_;
    double next = vclock_ + std::max(1.0, std::floor(dt / kVsync + 0.5)) * kVsync * speed;
    if (!running || vclockAt_ == 0 || vclockGen_ != g || dt > 0.25 || std::fabs(next - audio) > 0.08) next = audio;
    else next += (audio - next) * 0.03;
    vclock_ = next;
    vclockAt_ = now;
    vclockGen_ = g;
    return next;
}

void Player::logStats(double pos) {
    double now = monotonic_seconds();
    if (statsAt_ == 0) statsAt_ = now;
    if (now - statsAt_ < 10) return;
    double dt = now - statsAt_;
    const uint32_t dec = decoded_.exchange(0), ms = dlMs_.exchange(0);
    const double mbit = bytes_.exchange(0) * 8 / 1e6;
    // "link" es la velocidad mientras descarga; "net", el promedio del tramo.
    VT_LOG("stats: pos %.1f buf %.1f loop %.1f/s dec %.1f/s (%.1f ms) drawn %.1f/s dropped %u skipped %u lag %.0fms stalls %u net "
           "%.2f link %.2f Mb/s",
           pos, bufferedAhead(), loops_ / dt, dec / dt, dec ? decodeUs_ / 1000.0 / dec : 0.0, drawn_ / dt, dropped_,
           (unsigned)skipped_.exchange(0), worstLag_ * 1000, (unsigned)stalls_, mbit / dt, ms ? mbit * 1000 / ms : 0.0);
    decodeUs_ = 0;
    loops_ = 0;
    drawn_ = dropped_ = 0;
    worstLag_ = 0;
    statsAt_ = now;
}

void Player::loaderMain() {
    hls_ = !video_.fmt.hls.empty() && loadHls();
    if (quit_) return;
    if (!hls_ && (!loadInit(video_) || !loadInit(audio_))) return;
    if (!video_.init.isVideo || !audio_.init.isAudio) {
        fail("Unexpected stream contents");
        return;
    }
    if (!hls_ && (contains(audio_.fmt.codecs, "40.5") || contains(audio_.fmt.codecs, "40.29"))) audio_.init.sbr = true;
    double total = 0;
    for (size_t i = 0; i < video_.index.refs.size(); i++) total += video_.index.durationSeconds(i);
    {
        std::lock_guard<std::mutex> lock(m_);
        if (total > 1) duration_ = total;
        initDone_ = true;
        applySeekLocked(startAt_);
        cancelDl_ = false;
    }
    VT_LOG("player: ready (%s), %.1fs, %u video / %u audio segments, video %dx%d", hls_ ? "HLS" : "DASH", total,
           (unsigned)video_.index.refs.size(), (unsigned)audio_.index.refs.size(), video_.init.width,
           video_.init.height);
    cv_.notify_all();

    while (!quit_) {
        Track* t = nullptr;
        SegmentRef ref;
        uint32_t gen;
        size_t idx;
        {
            std::unique_lock<std::mutex> lock(m_);
            cv_.wait_for(lock, std::chrono::milliseconds(250), [&] { return quit_ || pickTrackLocked() != nullptr; });
            if (quit_) break;
            t = pickTrackLocked();
            if (!t) continue;
            idx = t->next;
            ref = t->index.refs[idx];
            gen = dlGen_;
            cancelDl_ = false;
        }
        auto seg = std::make_shared<Segment>();
        seg->start = t->index.startSeconds(idx);
        seg->end = seg->start + t->index.durationSeconds(idx);
        bool ok = true;
        std::string lastErr, body;
        if (hls_) {
            if (idx == 0 && !t->first.empty()) {
                body.swap(t->first);
            } else {
                HttpRequest r;
                r.url = t->urls[idx];
                ok = fetch(r, -1, gen, body, lastErr);
            }
            if (ok) seg->data.assign(body.begin(), body.end());
        } else {
            seg->data.reserve(ref.size);
            for (int64_t off = 0; off < (int64_t)ref.size && ok && !quit_ && dlGen_ == gen;) {
                int64_t len = std::min<int64_t>(kChunk, (int64_t)ref.size - off);
                HttpRequest r;
                r.url = t->fmt.url;
                r.rangeStart = (int64_t)ref.offset + off;
                r.rangeEnd = (int64_t)ref.offset + off + len - 1;
                r.maxBytes = (size_t)len + 1024;
                ok = fetch(r, len, gen, body, lastErr);
                if (ok) seg->data.insert(seg->data.end(), body.begin(), body.end());
                off += len;
            }
        }
        if (quit_) break;
        if (dlGen_ != gen) continue;  // seeked while downloading
        // Un corte de red no para lo que ya está descargado: se sigue intentando mientras quede.
        if (!ok && lastErr.compare(0, 6, "HTTP 4") != 0) {
            double queda;
            {
                std::lock_guard<std::mutex> lock(m_);
                queda = t->bufferedEnd - positionLocked();
            }
            if (queda > 1) {
                VT_LOG("player: network trouble (%s), %.0fs left", lastErr.c_str(), queda);
                sleep_ms(300);
                continue;
            }
        }
        if (!ok) {
            fail(lastErr == "HTTP 403" ? "YouTube stopped serving this stream (HTTP 403)."
                                       : "Network error while streaming (" + lastErr + ")");
            break;
        }
        std::string err;
        bool parsed;
        if (!hls_) {
            parsed = fmp4_parse_fragments(seg->data.data(), seg->data.size(), t->init, seg->samples, &err);
        } else if (t == &video_) {
            std::vector<uint8_t> es;
            parsed = ts_demux_h264(seg->data.data(), seg->data.size(), es, seg->samples, &err);
            seg->data.swap(es);
        } else {
            parsed = adts_demux(seg->data.data(), seg->data.size(), (int64_t)ref.start, seg->samples, nullptr, &err);
        }
        if (parsed && !hls_ && t == &video_) {  // en HLS ya lo marca ts_demux_h264
            const size_t len = (size_t)t->init.nalLengthSize;
            for (Sample& x : seg->samples) {
                const uint8_t *b = seg->data.data() + x.offset, *e = b + x.size;
                while (b + len < e) {
                    size_t n = 0;
                    for (size_t i = 0; i < len; i++) n = n << 8 | b[i];
                    b += len;
                    if ((b[0] & 31) == 1 || (b[0] & 31) == 5) {
                        x.ref = b[0] >> 5 & 3;
                        break;
                    }
                    if (n > (size_t)(e - b)) break;
                    b += n;
                }
            }
        }
        if (!parsed || seg->samples.empty()) {
            fail("Could not read stream data (" + err + ")");
            break;
        }
        {
            std::lock_guard<std::mutex> lock(m_);
            if (dlGen_ != gen) continue;
            t->queuedBytes += seg->data.size();
            seg->gen = gen_;
            t->queue.push_back(seg);
            t->bufferedEnd = seg->end;
            t->next = idx + 1;
            if (t->next >= t->index.refs.size()) t->eos = true;
        }
        cv_.notify_all();
    }
}

int Player::acquireSlot(uint32_t gen) {
    std::unique_lock<std::mutex> lock(fm_);
    while (true) {
        if (quit_ || gen_ != gen) return -1;
        for (int i = 0; i < (int)slots_.size(); i++) {
            if (slots_[i].state == FREE) {
                slots_[i].state = DECODING;
                return i;
            }
        }
        fcv_.wait_for(lock, std::chrono::milliseconds(100));
    }
}

void Player::finishSlot(int slot, bool keep, double pts, uint32_t gen) {
    {
        std::lock_guard<std::mutex> lock(fm_);
        Slot& s = slots_[slot];
        if (keep && gen_ == gen) {
            s.state = READY;
            s.pts = pts;
            s.gen = gen;
            frameGen_ = gen;
        } else {
            s.state = FREE;
        }
    }
    fcv_.notify_all();
    cv_.notify_all();  // el audio puede estar esperando la primera imagen
}

// Hilo de vídeo. Reservar y borrar 12 MB de memoria de vídeo tarda unos 130 ms: en el hilo de dibujo era un tirón.
bool Player::allocSlots() {
    for (size_t i = 0; i < slots_.size(); i++) {
        if (quit_) return false;
        vita2d_texture* tex = vita2d_create_empty_texture_format(texW_, texH_, SCE_GXM_TEXTURE_FORMAT_YUV420P3_CSC1);
        if (!tex) {
            VT_LOG("player: cannot allocate %dx%d frame texture", texW_, texH_);
            fail("Not enough video memory for this quality");  // stopMedia() suelta las que sí hubo
            return false;
        }
        vita2d_texture_set_filters(tex, SCE_GXM_TEXTURE_FILTER_LINEAR, SCE_GXM_TEXTURE_FILTER_LINEAR);
        // Negro en YUV: Y=16, U=V=128.
        uint8_t* data = (uint8_t*)vita2d_texture_get_datap(tex);
        memset(data, 16, (size_t)texW_ * texH_);
        memset(data + (size_t)texW_ * texH_, 128, (size_t)texW_ * texH_ / 2);
        std::lock_guard<std::mutex> lock(fm_);
        slots_[i].tex = tex;
        slots_[i].data = data;
        slots_[i].state = FREE;
    }
    return true;
}

void Player::videoMain() {
    if (!allocSlots()) return;
    {
        std::unique_lock<std::mutex> lock(m_);
        cv_.wait(lock, [&] { return quit_ || initDone_ || !error_.empty(); });
        if (quit_ || !initDone_) return;
    }
    std::lock_guard<std::mutex> only(g_videoOut);
    if (quit_) return;
    AvcDecoder dec;
    if (!dec.open(texW_, texH_)) {
        fail("The video decoder could not start");
        return;
    }
    const double ts = video_.init.timescale;
    uint32_t myGen = 0;
    bool needKey = true;
    int errors = 0;
    int64_t lastOut = 0;  // última imagen que salió del decodificador
    std::vector<uint8_t> au;
    while (!quit_) {
        std::shared_ptr<Segment> seg;
        uint32_t g;
        double target;
        {
            std::unique_lock<std::mutex> lock(m_);
            cv_.wait_for(lock, std::chrono::milliseconds(250),
                         [&] { return quit_ || !video_.queue.empty() || (video_.eos && !videoEos_); });
            if (quit_) break;
            if (video_.queue.empty()) {
                if (video_.eos) videoEos_ = true;
                continue;
            }
            seg = video_.queue.front();
            video_.queue.pop_front();
            video_.past.push_back(seg);
            if (video_.past.size() > 3) video_.past.pop_front();
            video_.queuedBytes -= seg->data.size();
            g = gen_;
            target = genTarget_;
        }
        cv_.notify_all();
        if (seg->gen != g) continue;
        if (myGen != g) {
            // New playback generation (start or seek): restart the decoder so no stale
            // reference frames leak across the jump.
            if (myGen != 0) {
                dec.close();
                if (!dec.open(texW_, texH_)) {
                    fail("The video decoder could not restart");
                    return;
                }
            }
            myGen = g;
            needKey = true;
        }
        // Con el decodificador averiado se reinicia y se repite el segmento, que empieza en imagen clave: esperar a la
        // siguiente dejaba la imagen parada varios segundos. Solo una vez, por si lo malo es el propio segmento.
        bool retried = false;
        double from = target;
        for (size_t i = 0; i < seg->samples.size(); i++) {
            const Sample& s = seg->samples[i];
            if (quit_ || gen_ != g) break;
            if (needKey && !s.key) continue;
            // Camino a un salto exacto: lo que nadie usa como referencia ni se va a ver no se decodifica.
            if (!s.ref && s.pts / ts < target - 0.02) continue;
            // La imagen va por detrás del sonido: primero se saltan las imágenes que nadie necesita; si el
            // retraso es grande, se pasa al siguiente segmento, que empieza en imagen clave.
            const double lag = position() - s.pts / ts;
            if (lag > 0.12 && !s.ref) {
                skipped_++;
                continue;
            }
            if (lag > 1.0) {
                std::lock_guard<std::mutex> lock(m_);
                if (!video_.queue.empty() && video_.queue.front()->start <= positionLocked()) {
                    VT_LOG("player: video %.1fs behind, jumping to the next segment", lag);
                    break;
                }
            }
            if (s.duration) frameDur_ = (float)(s.duration / ts);
            const uint8_t* nal = seg->data.data() + s.offset;  // HLS ya viene en Annex B
            size_t nalSize = s.size;
            if (!hls_) {
                if (!avcc_to_annexb(video_.init, nal, s.size, needKey || s.key, au)) continue;
                nal = au.data();
                nalSize = au.size();
            }
            if (needKey) lastOut = s.dts;
            needKey = false;
            int slot = acquireSlot(g);
            if (slot < 0) break;
            int64_t outPts = 0;
            double t0 = monotonic_seconds();
            int rc = dec.decode(nal, nalSize, s.pts, s.dts, slots_[slot].data, &outPts);
            // decode() solo espera unos 8 ms: en escenas difíciles vuelve sin imagen aunque la esté haciendo. Si se le sigue
            // dando vídeo, lo guarda hasta reventar unos 15 s después (ES_BUFFER_FULL), y se pierde todo lo guardado.
            // Así que, si va retrasado, se le pide la imagen sin darle más vídeo.
            for (int k = 0; k < 20 && rc == 0 && (s.dts - lastOut) / ts > kMaxInDecoder && !quit_ && gen_ == g; k++) {
                const double t1 = monotonic_seconds();
                rc = dec.decode(nullptr, 0, -1, -1, slots_[slot].data, &outPts);
                if (rc == 0 && monotonic_seconds() - t1 < 0.001) sleep_ms(1);  // ya espera él; esto, por si no lo hace
            }
            if (rc == 1) lastOut = outPts;
            if (rc < 0) {
                finishSlot(slot, false, 0, g);
                VT_LOG("player: decode error 0x%08X at %.2fs, last picture %.2fs", (unsigned)rc, s.pts / ts, lastOut / ts);
                dec.close();
                if (++errors > 20 || !dec.open(texW_, texH_)) {
                    fail("The video decoder keeps failing on this stream");
                    return;
                }
                needKey = true;
                if (!retried) {
                    retried = true;
                    from = std::max(target, position());
                    i = (size_t)-1;  // el bucle lo deja en 0
                }
                continue;
            }
            double pts = rc == 1 ? outPts / ts : 0;
            decodeUs_ += (uint32_t)((monotonic_seconds() - t0) * 1e6);
            if (rc == 1) {
                decoded_++;
                if (s.key) errors = 0;
            }
            // Frames before a precise seek target are decoded (they are references) but not shown.
            finishSlot(slot, rc == 1 && pts >= from - 0.02, pts, g);
        }
    }
    dec.close();
}

void Player::audioMain() {
    {
        std::unique_lock<std::mutex> lock(m_);
        cv_.wait(lock, [&] { return quit_ || initDone_ || !error_.empty(); });
        if (quit_ || !initDone_) return;
    }
    std::lock_guard<std::mutex> only(g_audioOut);
    if (quit_) return;
    AacDecoder dec;
    AudioPort port;
    bool ok = dec.open(audio_.init) && port.open(dec.sampleRate(), dec.samplesPerFrame());
    {
        std::lock_guard<std::mutex> lock(m_);
        audioFrameDur_ = (double)dec.samplesPerFrame() / (dec.sampleRate() > 0 ? dec.sampleRate() : 44100);
        if (!ok) {
            // Keep playing video on the wall clock rather than failing outright.
            VT_LOG("player: audio unavailable, using wall clock");
            noAudio_ = true;
        }
    }
    std::vector<int16_t> pcm((size_t)dec.samplesPerFrame() * 2 * 2);
    const double ts = audio_.init.timescale;
    const double rate = dec.sampleRate() > 0 ? dec.sampleRate() : 44100;
    // At speeds other than 1 the decoded audio goes through the time stretcher, and the clock
    // follows the media time of the stretched audio being played.
    TimeStretch stretch;
    stretch.setSampleRate((int)rate);
    std::vector<int16_t> grain((size_t)std::max(port.grain(), 1) * 2);
    bool stretching = false;
    uint32_t stretchGen = 0;
    double stretchBase = 0;
    while (!quit_) {
        std::shared_ptr<Segment> seg;
        uint32_t g;
        double target;
        {
            std::unique_lock<std::mutex> lock(m_);
            auto ready = [&] {
                if (quit_) return true;
                if (paused_) return false;
                if (audio_.queue.empty()) return audio_.eos && !audioEos_;
                if (waitingData_) {
                    bool vOk = video_.eos || video_.bufferedEnd - clockPts_ >= kPrebuffer;
                    bool aOk = audio_.eos || audio_.bufferedEnd - clockPts_ >= kPrebuffer;
                    // Que el sonido no arranque sin imagen; con un tope por si el vídeo no llega.
                    bool frame = frameGen_ == gen_ || video_.eos || (seekWall_ > 0 && monotonic_seconds() - seekWall_ > 6);
                    return vOk && aOk && frame;
                }
                return true;
            };
            if (audio_.queue.empty() && !audio_.eos && !waitingData_) {
                // Underrun: freeze the clock until enough data is buffered again.
                clockPts_ = positionLocked();
                clockRunning_ = false;
                waitingData_ = true;
                stalls_++;
                VT_LOG("player: stall at %.1fs", clockPts_);
            }
            cv_.wait_for(lock, std::chrono::milliseconds(200), ready);
            if (quit_) break;
            if (!ready()) continue;
            if (audio_.queue.empty()) {
                audioEos_ = true;
                continue;
            }
            if (waitingData_) {
                waitingData_ = false;
                if (seekWall_ > 0) {
                    VT_LOG("player: playing again at %.1fs, %.2fs after the seek", clockPts_,
                           monotonic_seconds() - seekWall_);
                    seekWall_ = 0;
                }
                if (noAudio_) {
                    clockWall_ = monotonic_seconds();
                    clockRunning_ = true;
                }
            }
            seg = audio_.queue.front();
            audio_.queue.pop_front();
            audio_.past.push_back(seg);
            if (audio_.past.size() > 3) audio_.past.pop_front();
            audio_.queuedBytes -= seg->data.size();
            g = gen_;
            target = genTarget_;
        }
        cv_.notify_all();
        if (seg->gen != g || noAudio_) continue;
        for (const Sample& s : seg->samples) {
            if (quit_ || gen_ != g) break;
            double t = s.pts / ts, dur = s.duration / ts;
            if (t + dur <= target) continue;
            if (paused_) {
                std::unique_lock<std::mutex> lock(m_);
                cv_.wait(lock, [&] { return quit_ || !paused_ || gen_ != g; });
                if (quit_ || gen_ != g) break;
            }
            int n = dec.decode(seg->data.data() + s.offset, s.size, pcm.data());
            if (n <= 0) continue;
            double speed;
            {
                std::lock_guard<std::mutex> lock(m_);
                speed = speed_;
            }
            if (speed == 1.0) {
                stretching = false;
                if (n < port.grain()) memset(pcm.data() + n * 2, 0, (size_t)(port.grain() - n) * 4);
                port.output(pcm.data());
                std::lock_guard<std::mutex> lock(m_);
                if (gen_ != g) break;
                clockPts_ = t;
                clockWall_ = monotonic_seconds();
                clockRunning_ = !paused_;
                continue;
            }
            if (!stretching || stretchGen != g) {
                stretch.clear();
                stretching = true;
                stretchGen = g;
                stretchBase = t;
            }
            stretch.setSpeed(speed);
            stretch.put(pcm.data(), n);
            bool stale = false;
            while (!stale && stretch.available() >= port.grain()) {
                double media = stretchBase + stretch.position() / rate;
                stretch.take(grain.data(), port.grain());
                port.output(grain.data());
                std::lock_guard<std::mutex> lock(m_);
                stale = gen_ != g;
                if (stale) break;
                clockPts_ = media;
                clockWall_ = monotonic_seconds();
                clockRunning_ = !paused_;
            }
            if (stale) break;
        }
    }
}

void Player::draw(float x, float y, float w, float h) {
    const double audioPos = position();
    double pos = videoClock(audioPos);
    loops_++;
    if (state() == State::Playing) logStats(pos);
    vita2d_texture* tex = nullptr;
    bool anyReady = false;
    {
        std::lock_guard<std::mutex> lock(fm_);
        frameNo_++;
        uint32_t g = gen_;
        for (int i = 0; i < (int)slots_.size(); i++) {
            Slot& s = slots_[i];
            if (s.state == RETIRED && frameNo_ >= s.retiredAt + 2) s.state = FREE;
            if (s.state == READY && s.gen != g) s.state = FREE;
            if (s.state == SHOWN && s.gen != g && i != shown_) {
                s.state = RETIRED;
                s.retiredAt = frameNo_;
            }
        }
        double pts[kSlots];
        int which[kSlots], n = 0;
        for (int i = 0; i < (int)slots_.size(); i++)
            if (slots_[i].state == READY) pts[n] = slots_[i].pts, which[n++] = i;
        anyReady = n > 0;
        const int k = pick_frame(pts, n, pos, frameDur_);
        int best = k < 0 ? -1 : which[k];
        bool staleShown = shown_ >= 0 && slots_[shown_].gen != g;
        if (best < 0 && (shown_ < 0 || staleShown)) {
            // Nothing due yet after a start/seek: preview the earliest decoded frame.
            for (int i = 0; i < (int)slots_.size(); i++)
                if (slots_[i].state == READY && (best < 0 || slots_[i].pts < slots_[best].pts)) best = i;
        }
        if (best >= 0) {
            for (Slot& s : slots_)
                if (s.state == READY && s.pts < slots_[best].pts) {
                    s.state = FREE;  // late: drop
                    dropped_++;
                }
            drawn_++;
            if (clockRunning_) worstLag_ = std::max(worstLag_, pos - slots_[best].pts);
            if (shown_ >= 0 && shown_ != best) {
                slots_[shown_].state = RETIRED;
                slots_[shown_].retiredAt = frameNo_;
            }
            slots_[best].state = SHOWN;
            shown_ = best;
        }
        if (shown_ >= 0) tex = slots_[shown_].tex;
    }
    fcv_.notify_all();

    {
        std::lock_guard<std::mutex> lock(m_);
        if (audioEos_ && videoEos_ && !anyReady && video_.queue.empty() && audio_.queue.empty() && initDone_)
            ended_ = true;
    }

    vita2d_draw_rectangle(x, y, w, h, RGBA8(0, 0, 0, 255));
    if (!tex) return;
    float scale = std::min(w / picW_, h / picH_);
    float dw = picW_ * scale, dh = picH_ * scale;
    vita2d_draw_texture_part_scale(tex, x + (w - dw) / 2, y + (h - dh) / 2, 0, 0, (float)picW_, (float)picH_, scale,
                                   scale);
}

}  // namespace vt
