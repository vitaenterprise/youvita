// Pruebas de src/errores.cpp en el PC: cada error del motor debe dar la explicación correcta.
#include <cstdio>

#include "errores.h"
#include "idioma.h"
using namespace yv;

int fallos = 0, total = 0;
void mira(const Fallo& f, const char* titulo, bool reintentar = true) {
    total++;
    if (f.titulo == titulo && f.reintentar == reintentar && !f.consejo.empty()) return;
    printf("FALLA: se esperaba \"%s\" y salió \"%s\" (%s)\n", titulo, f.titulo.c_str(), f.consejo.c_str());
    fallos++;
}

int main() {
    total++;
    if (!explica("", true).empty() || !explica("", false).empty()) printf("FALLA: sin error no hay explicación\n"), fallos++;
    mira(explica("network error: Could not resolve hostname", false), "Sin conexión");
    mira(explica("network error: Could not resolve hostname", true), "El wifi no tiene internet");
    mira(explica("network error: SSL peer certificate or SSH remote key was not OK", true), "No se pudo asegurar la conexión");
    mira(explica("network error: Problem with the SSL CA cert (path? access rights?)", true), "No se pudo asegurar la conexión");
    for (const char* e : {"Timeout was reached", "Could not connect to server", "Failure when receiving data from the peer", "SSL connect error",
                          "Server returned nothing (no headers, no data)", "Transferred a partial file"})
        mira(explica(std::string("network error: ") + e, true), "La conexión se cortó");
    mira(explica("YouTube rejected the request (HTTP 429)", true), "Demasiadas peticiones");
    mira(explica("YouTube rejected the request (HTTP 503)", true), "YouTube tiene problemas");
    mira(explica("YouTube rejected the request (HTTP 400: Precondition check failed.)", true), "YouTube rechazó la petición");
    mira(explica("no client profile for player", true), "YouTube rechazó la petición");
    mira(explica("JSON parse error at 0", true), "YouTube respondió algo inesperado");

    mira(explica_video("RED", "network error: Timeout was reached", true), "La conexión se cortó");
    mira(explica_video("RED", "", false), "Sin conexión");
    mira(explica_video("LOGIN_REQUIRED", "Accede para confirmar que no eres un bot", true), "YouTube desconfía de esta conexión");
    mira(explica_video("LOGIN_REQUIRED", "Este video es privado", true), "Este vídeo es privado", false);
    mira(explica_video("LOGIN_REQUIRED", "Accede para confirmar tu edad", true), "Vídeo con límite de edad", false);
    mira(explica_video("AGE_VERIFICATION_REQUIRED", "", true), "Vídeo con límite de edad", false);
    mira(explica_video("UNPLAYABLE", "El usuario que subió este video no permite que se vea en tu país.", true), "No disponible en tu país", false);
    mira(explica_video("UNPLAYABLE", "Este video es solo para miembros del canal", true), "Solo para miembros del canal", false);
    mira(explica_video("UNPLAYABLE", "This video is not available", true), "Este vídeo no está disponible", false);
    mira(explica_video("UNPLAYABLE", "Este video no está disponible", true), "Este vídeo no está disponible", false);
    mira(explica_video("UNPLAYABLE", "Este video requiere pago", true), "Este vídeo es de pago", false);
    // Motivos reales recibidos el 2026-12-27.
    mira(explica_video("LOGIN_REQUIRED", "Accede a tu cuenta", true), "YouTube pide una cuenta para verlo", false);
    mira(explica_video("UNPLAYABLE", "Quien subió este video no permitió que estuviera disponible en tu país.", true), "No disponible en tu país", false);
    mira(explica_video("UNPLAYABLE", "Debes realizar un pago para mirar este video", true), "Este vídeo es de pago", false);
    mira(explica_video("UNPLAYABLE", "Video no disponible", true), "YouTube no deja ver este vídeo");
    mira(explica_video("ERROR", "Este video no está disponible", true), "Este vídeo ya no está disponible", false);
    mira(explica_video("LIVE_STREAM_OFFLINE", "Este evento en vivo comenzará en 3 horas.", true), "Aún no ha empezado");
    mira(explica_video("", "", true), "YouTube no deja ver este vídeo");

    mira(explica_corte("Not enough video memory for this quality", true), "Esta calidad no cabe en la memoria");
    mira(explica_corte("The video decoder keeps failing on this stream", true), "La consola no pudo con este vídeo");
    mira(explica_corte("YouTube stopped serving this stream (HTTP 403).", true), "YouTube cortó el vídeo");
    mira(explica_corte("Network error while streaming (Timeout was reached)", true), "La conexión se cortó");
    mira(explica_corte("Network error while streaming (HTTP 503)", true), "YouTube tiene problemas");
    mira(explica_corte("Network error while streaming (Timeout was reached)", false), "Sin conexión");
    // Los mismos vídeos en los otros idiomas: cambian el motivo que da YouTube y nuestro texto.
    pon_idioma(EN);
    mira(explica_video("LOGIN_REQUIRED", "Sign in to confirm your age", true), "Age-restricted video", false);
    mira(explica_video("LOGIN_REQUIRED", "Please sign in", true), "YouTube requires an account to watch it", false);
    mira(explica_video("LOGIN_REQUIRED", "Sign in to confirm you’re not a bot", true), "YouTube doesn't trust this connection");
    mira(explica_video("UNPLAYABLE", "The uploader has not made this video available in your country", true), "Not available in your country", false);
    mira(explica_video("UNPLAYABLE", "This video requires payment to watch", true), "This is a paid video", false);
    mira(explica("network error: Timeout was reached", false), "No connection");
    pon_idioma(PT);
    mira(explica_video("LOGIN_REQUIRED", "Faça login para confirmar sua idade", true), "Vídeo com restrição de idade", false);
    mira(explica_video("LOGIN_REQUIRED", "Faça login", true), "O YouTube pede uma conta para assistir", false);
    mira(explica_video("UNPLAYABLE", "O vídeo não foi disponibilizado em seu país pelo usuário que fez o envio.", true), "Indisponível no seu país", false);
    mira(explica_video("UNPLAYABLE", "Para assistir este vídeo, é preciso efetuar o pagamento", true), "Este vídeo é pago", false);
    printf("%d comprobaciones, %d fallos\n", total, fallos);
    return fallos != 0;
}
