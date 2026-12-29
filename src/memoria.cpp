// Cerrojo de malloc, en lugar del de newlib. Es uno para todos los hilos y el de newlib duerme al que lo encuentra ocupado:
// mientras se leía una respuesta de YouTube, el hilo que dibuja chocaba en sus 445 peticiones por fotograma y perdía 19 ms.
// Como solo está ocupado unos microsegundos, aquí se insiste un poco y, si no, se duerme un momento y se vuelve a probar.
// Nunca se hace cola (sceKernelLockLwMutex): al soltarlo, el sistema se lo daría al primero de la cola, que aún está
// despertando; el siguiente lo encontraría ocupado, haría cola también, y así en cada petición. Con esa caravana, 452 de
// 452 peticiones del hilo que dibuja acababan dormidas, y la app arrancaba a veces a 25 fps durante un segundo.
#include <psp2/kernel/threadmgr.h>

struct _reent;

namespace {

SceKernelLwMutexWork cerrojo __attribute__((aligned(8)));
volatile bool vivo = false;  // sin esto, pedir memoria mientras la app se cierra no acabaría nunca

}  // namespace

// Las cuatro van juntas: si faltara una, se enlazaría también el objeto de newlib y chocarían.
extern "C" {

void _init_vita_malloc() {
    sceKernelCreateLwMutex(&cerrojo, "malloc", SCE_KERNEL_MUTEX_ATTR_RECURSIVE, 0, nullptr);
    vivo = true;
}

void _free_vita_malloc() {
    vivo = false;
    sceKernelDeleteLwMutex(&cerrojo);
}

void __malloc_lock(_reent*) {
    while (vivo) {
        for (int i = 0; i < 40; i++) {
            if (sceKernelTryLockLwMutex(&cerrojo, 1) >= 0) return;
            for (int k = 0; k < 60; k++) __asm__ volatile("yield");
        }
        sceKernelDelayThread(50);  // el dueño puede estar parado: seguir insistiendo no lo dejaría acabar
    }
}

void __malloc_unlock(_reent*) { sceKernelUnlockLwMutex(&cerrojo, 1); }

}  // extern "C"
