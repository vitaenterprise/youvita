// Entrada de YouVita: módulos del sistema y red (tomado de motor/src/main.cpp), y luego la app.
#include <psp2/ctrl.h>
#include <psp2/apputil.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/rng.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/sysmodule.h>
#include <vita2d.h>

#include <cerrno>
#include <cstdlib>
#include <string>

#include "core/http.h"
#include "core/util.h"
#include "app.h"

extern "C" {
// newlib heap for malloc/new: JSON documents, segment buffers, decoded thumbnails.
int _newlib_heap_size_user = 128 * 1024 * 1024;
unsigned int sceUserMainThreadStackSize = 1024 * 1024;

// newlib's generic getentropy() (pulled in by mbedTLS) expects this hook; back it with the
// kernel's random number generator, which returns at most 64 bytes per call.
struct _reent;
int _getentropy_r(struct _reent*, void* buf, size_t len) {
    uint8_t* p = static_cast<uint8_t*>(buf);
    while (len > 0) {
        size_t n = len > 64 ? 64 : len;
        if (sceKernelGetRandomNumber(p, n) < 0) {
            errno = EIO;
            return -1;
        }
        p += n;
        len -= n;
    }
    return 0;
}
}

#if YV_RELLENO
extern const char yv_relleno[YV_RELLENO] __attribute__((used)) = {1};  // ver CMakeLists.txt
#endif

namespace yv {
extern const char* const VERSION;
const char* const VERSION = YV_VERSION;  // aquí, para que cambiarla solo recompile este archivo
}

static const char* kDataDir = "ux0:data/youvita";

static void net_init() {
    int r = sceSysmoduleLoadModule(SCE_SYSMODULE_NET);
    if (r < 0) VT_LOG("load NET module: 0x%08X", (unsigned)r);
    static const int kNetMem = 4 * 1024 * 1024;
    SceNetInitParam p;
    p.memory = malloc(kNetMem);
    p.size = kNetMem;
    p.flags = 0;
    r = sceNetInit(&p);
    if (r < 0) VT_LOG("sceNetInit: 0x%08X", (unsigned)r);
    r = sceNetCtlInit();
    if (r < 0) VT_LOG("sceNetCtlInit: 0x%08X", (unsigned)r);
}

int main() {
    using namespace vt;
    make_dirs(kDataDir);
    log_open(std::string(kDataDir) + "/log.txt");
    VT_LOG("YouVita %s", YV_VERSION);

    SceAppUtilInitParam initParam{};
    SceAppUtilBootParam bootParam{};
    sceAppUtilInit(&initParam, &bootParam);
    sceSysmoduleLoadModule(SCE_SYSMODULE_PGF);
    int r = sceSysmoduleLoadModule(SCE_SYSMODULE_AVCDEC);
    if (r < 0) VT_LOG("load AVCDEC module: 0x%08X", (unsigned)r);
    net_init();

    // A larger temporary pool than the 1 MB default: every text glyph and rectangle drawn in a
    // frame takes vertex memory from it.
    vita2d_init_advanced(8 * 1024 * 1024);
    vita2d_set_vblank_wait(1);
    // Las letras de la propia consola, leídas de su sistema: no se incluyen en el paquete.
    g_fontPaths[0] = "sa0:data/font/pvf/ltn0.pvf";
    g_fontPaths[1] = g_fontPaths[2] = "sa0:data/font/pvf/ltn4.pvf";
    if (!g_gfx.init()) VT_LOG("could not load the system font");

    if (!http_init("app0:assets/cacert.pem")) VT_LOG("http init failed");
    {
        std::string flag;
        if (read_file(std::string(kDataDir) + "/debug_http", flag)) {
            http_set_debug(true);
            VT_LOG("http debug logging on");
        }
        if (read_file(std::string(kDataDir) + "/fallo.txt", flag)) {
            if (flag.compare(0, 5, "lleno") == 0) simulate_full_card(true);
            else http_set_fault(std::string(kDataDir) + "/fallo.txt");
            VT_LOG("fallos simulados: %s", flag.c_str());
        }
    }

    // Los botones tardan un poco en dar datos: se encienden ya para saber luego si se mantiene L (App::corre).
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    SceCtrlData mando;
    sceCtrlPeekBufferPositive(0, &mando, 1);

    g_gfx.preloadFonts();
    if (!yv::carga_recursos()) VT_LOG("faltan imágenes de assets/");
    yv::g_app = new yv::App();
    yv::g_app->corre(kDataDir);  // no vuelve: la app se cierra desde el sistema
    return 0;
}
