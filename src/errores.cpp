#include "errores.h"

#include <initializer_list>

#include "idioma.h"

namespace yv {

namespace {
// Sin distinguir mayúsculas (las de letras con tilde sí).
bool tiene(const std::string& s, std::initializer_list<const char*> palabras) {
    std::string m = s;
    for (char& ch : m)
        if (ch >= 'A' && ch <= 'Z') ch = (char)(ch + 32);
    for (const char* p : palabras)
        if (m.find(p) != std::string::npos) return true;
    return false;
}
}  // namespace

Fallo explica(const std::string& e, bool hay_red) {
    if (e.empty()) return {};
    if (!hay_red) return {tr("Sin conexión"), tr("Enciende el wifi, pulsa el botón PS y vuelve a la app: la Vita no se conecta mientras hay una abierta.")};
    // Los textos en inglés son los de libcurl y los de motor/src/core/innertube.cpp.
    if (tiene(e, {"certificate", "ssl ca cert"}))
        return {tr("No se pudo asegurar la conexión"), tr("Revisa que la fecha y la hora de la consola sean correctas. También pasa si el wifi pide entrar en una página.")};
    if (tiene(e, {"resolve"}))
        return {tr("El wifi no tiene internet"), tr("La consola está conectada al wifi, pero no llega a YouTube. Revisa el router.")};
    if (tiene(e, {"http 429"}))
        return {tr("Demasiadas peticiones"), tr("YouTube ha limitado tu conexión por un rato. Prueba en unos minutos.")};
    if (tiene(e, {"http 5"}))
        return {tr("YouTube tiene problemas"), tr("No es cosa de tu consola. Prueba en unos minutos.")};
    if (tiene(e, {"http 4", "no client profile", "rejected"}))
        return {tr("YouTube rechazó la petición"), tr("Prueba otra vez. Si pasa siempre, puede que YouVita necesite una actualización.")};
    if (tiene(e, {"network error", "timeout", "connect", "peer", "returned nothing", "transferred"}))
        return {tr("La conexión se cortó"), tr("El wifi va lento o se perdió un momento. Prueba otra vez, más cerca del router si puedes.")};
    return {tr("YouTube respondió algo inesperado"), tr("Prueba otra vez. Si pasa siempre, puede que YouVita necesite una actualización.")};
}

Fallo explica_video(const std::string& estado, const std::string& motivo, bool hay_red) {
    if (estado == "RED") return explica(motivo.empty() ? "network error" : motivo, hay_red);
    if (tiene(motivo, {"un bot", "robot", "a bot", "robô"}))
        return {tr("YouTube desconfía de esta conexión"), tr("Pide comprobar que no eres un robot. Suele pasarse solo en unos minutos.")};
    if (tiene(motivo, {"privado", "private"})) return {tr("Este vídeo es privado"), tr("Solo puede verlo quien lo subió y sus invitados."), false};
    if (estado.compare(0, 4, "AGE_") == 0 || tiene(motivo, {"tu edad", "your age", "sua idade", "inapropiad", "inappropriate"}))
        return {tr("Vídeo con límite de edad"), tr("YouTube pide una cuenta para verlo, y YouVita funciona sin cuenta."), false};
    if (tiene(motivo, {"miembros", "members", "membros"})) return {tr("Solo para miembros del canal"), tr("YouTube lo reserva a quien paga la membresía del canal."), false};
    if (tiene(motivo, {"tu país", "su país", "your country", "seu país"})) return {tr("No disponible en tu país"), tr("Quien lo subió no permite verlo desde aquí."), false};
    if (tiene(motivo, {"premium", "comprar", "alquil", "un pago", "requiere pago", "purchase", "rent ", "payment", "pagamento"}))
        return {tr("Este vídeo es de pago"), tr("Solo se puede ver con una cuenta que lo haya comprado o con Premium."), false};
    if (estado == "LIVE_STREAM_OFFLINE") return {tr("Aún no ha empezado"), motivo.empty() ? tr("Es un directo o un estreno. Vuelve más tarde.") : motivo};
    if (estado == "LOGIN_REQUIRED") return {tr("YouTube pide una cuenta para verlo"), tr("Suele ser un vídeo privado. YouVita funciona sin cuenta."), false};
    if (estado == "ERROR") return {tr("Este vídeo ya no está disponible"), motivo.empty() ? tr("Puede que lo hayan borrado.") : motivo, false};
    if (tiene(motivo, {"no está disponible", "not available", "não está disponível"}))
        return {tr("Este vídeo no está disponible"), tr("Puede que no se pueda ver en tu país o que lo hayan retirado."), false};
    return {tr("YouTube no deja ver este vídeo"), motivo.empty() ? tr("No dice por qué. Prueba otra vez o elige otro.") : motivo};
}

Fallo explica_corte(const std::string& e, bool hay_red) {
    if (!hay_red) return explica("red", false);
    if (tiene(e, {"video memory"})) return {tr("Esta calidad no cabe en la memoria"), tr("Elige una calidad más baja.")};
    if (tiene(e, {"decoder", "unsupported", "unexpected stream", "could not read stream"}))
        return {tr("La consola no pudo con este vídeo"), tr("Prueba otra vez o elige otra calidad.")};
    if (tiene(e, {"http 403", "http 404"})) return {tr("YouTube cortó el vídeo"), tr("Prueba otra vez. Si pasa siempre, puede que YouVita necesite una actualización.")};
    return explica(e.empty() ? "network error" : e, hay_red);
}

}  // namespace yv
