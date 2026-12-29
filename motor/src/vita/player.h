// DASH player for one H.264 video stream + one AAC audio stream.
//
// Threads:
//   loader - fetches init+sidx for both streams, then downloads fragments by byte range,
//            keeping ~30 s buffered ahead of the playhead
//   video  - converts samples to Annex-B and decodes them into a ring of YUV textures
//   audio  - decodes AAC and feeds the audio port; its timestamps are the master clock
// The main thread calls draw() each frame, which shows the newest frame due at the clock.
#pragma once

#include <algorithm>
#include <atomic>
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "../core/fmp4.h"
#include "../core/hls.h"
#include "../core/http.h"
#include "../core/models.h"
#include "threads.h"

struct vita2d_texture;

namespace vt {

class Player {
public:
    enum class State { Loading, Buffering, Playing, Paused, Ended, Error };

    Player() = default;
    int rate() const { return rate_; }  // bits por segundo de la última descarga de peso; 0, aún no se sabe
    // La mejor de las dos últimas; 0 hasta que haya dos. La primera incluye abrir la conexión y siempre parece lenta.
    int steadyRate() const { return prevRate_ > 0 ? std::max<int>(rate_, prevRate_) : 0; }
    ~Player();
    Player(const Player&) = delete;
    Player& operator=(const Player&) = delete;

    // Main thread. durationHint is used until the segment index is loaded.
    bool start(const Format& video, const Format& audio, const std::string& userAgent, double durationHint,
               double startAt);
    void stop();  // espera a la descarga en curso: para soltarlo sin esperar, retire()
    // Hilo principal. Avisa a sus hilos y vuelve al momento: cerrar el decodificador o una descarga atascada
    // congelarían la app. reap(), una vez por fotograma, suelta las texturas y borra los que hayan acabado.
    static void retire(Player* p);
    static void reap();

    void setPaused(bool paused);
    bool paused() const { return paused_; }
    void seek(double seconds);
    // Playback speed, 0.25 to 2. Audio is time-stretched so voices keep their pitch.
    void setSpeed(double speed);
    double speed() const;
    double position() const;
    double duration() const;
    double bufferedAhead() const;  // seconds of video downloaded past the playhead
    State state() const;
    std::string error() const;
    int videoHeight() const { return video_.fmt.height; }

    // Main thread: chooses the frame for the current clock and draws it letterboxed.
    void draw(float x, float y, float w, float h);

private:
    struct Segment {
        uint32_t gen = 0;
        double start = 0, end = 0;
        std::vector<uint8_t> data;
        std::vector<Sample> samples;
    };
    struct Track {
        Format fmt;
        Fmp4Init init;
        SegmentIndex index;
        std::vector<std::string> urls;  // HLS: una por segmento de index
        std::string first;              // HLS: segmento 0 ya descargado
        std::deque<std::shared_ptr<Segment>> queue;
        std::deque<std::shared_ptr<Segment>> past;  // últimos ya usados, para saltos cortos hacia atrás
        size_t queuedBytes = 0;
        size_t next = 0;
        bool eos = false;
        double bufferedEnd = 0;
    };
    enum SlotState { FREE, DECODING, READY, SHOWN, RETIRED };
    struct Slot {
        vita2d_texture* tex = nullptr;
        void* data = nullptr;
        SlotState state = FREE;
        double pts = 0;
        uint32_t gen = 0;
        uint32_t retiredAt = 0;
    };

    void loaderMain();
    bool allocSlots();
    void videoMain();
    void audioMain();
    bool loadInit(Track& t);
    bool loadHls();
    bool reuse(Track& t, double at);
    double videoClock(double audio);
    bool fetch(HttpRequest& r, int64_t exact, uint32_t gen, std::string& body, std::string& lastErr);
    void logStats(double pos);
    Track* pickTrackLocked();
    void applySeekLocked(double t);
    double positionLocked() const;
    void fail(const std::string& msg);
    int acquireSlot(uint32_t gen);
    void finishSlot(int slot, bool keep, double pts, uint32_t gen);

    mutable std::mutex m_;
    std::condition_variable cv_;
    Track video_, audio_;
    std::string ua_;
    std::atomic<uint32_t> gen_{1};
    std::atomic<uint32_t> frameGen_{0};  // última generación con una imagen lista
    std::atomic<uint32_t> dlGen_{1};  // cambia solo cuando un salto invalida las descargas
    double genStart_ = 0, genTarget_ = 0;
    double seekWall_ = 0;  // when the last seek was applied (for the log)
    double startAt_ = 0, duration_ = 0;
    std::atomic<bool> quit_{false}, cancelDl_{false}, paused_{false}, ended_{false};
    bool initDone_ = false;
    std::string error_;

    // Clock, guarded by m_.
    double clockPts_ = 0, clockWall_ = 0, audioFrameDur_ = 1024.0 / 44100.0;
    double speed_ = 1.0;
    bool clockRunning_ = false, waitingData_ = true, noAudio_ = false;
    bool videoEos_ = false, audioEos_ = false;

    std::mutex fm_;
    std::condition_variable fcv_;
    std::vector<Slot> slots_;
    uint32_t frameNo_ = 0;
    int shown_ = -1;
    int texW_ = 0, texH_ = 0, picW_ = 0, picH_ = 0;

    Thread loader_, vthread_, athread_;
    bool started_ = false;
    std::atomic<bool> loaderDone_{false};
    std::atomic<int> mediaRunning_{0};  // hilos de vídeo y sonido sin terminar
    int reaps_ = 0;
    void signalQuit();
    void stopMedia();

    // Medidas para el registro, cada 10 s.
    bool hls_ = false;
    std::atomic<uint32_t> decoded_{0}, stalls_{0};
    std::atomic<uint64_t> bytes_{0};
    std::atomic<uint32_t> dlMs_{0}, decodeUs_{0}, skipped_{0};
    std::atomic<int> rate_{0}, prevRate_{0};
    std::atomic<float> frameDur_{1 / 30.0f};
    double vclock_ = 0, vclockAt_ = 0;  // reloj suavizado para elegir imágenes (hilo principal)
    uint32_t vclockGen_ = 0, loops_ = 0;
    uint32_t drawn_ = 0, dropped_ = 0;
    double worstLag_ = 0, statsAt_ = 0;
};

}  // namespace vt
