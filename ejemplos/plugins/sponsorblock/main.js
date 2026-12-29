// Salta patrocinios y similares con los datos de la comunidad de SponsorBlock (https://sponsor.ajay.app, CC BY-NC-SA 4.0).
// Al servidor solo se le mandan las 4 primeras letras de un resumen del vídeo: responde con todos los que empiezan igual
// y aquí se elige el que toca, así que no sabe cuál se está viendo.
const NOMBRES = {
  es: {sponsor: 'patrocinio', selfpromo: 'autopromoción', interaction: 'petición de suscripción'},
  en: {sponsor: 'sponsor', selfpromo: 'self-promotion', interaction: 'subscribe reminder'},
  pt: {sponsor: 'patrocínio', selfpromo: 'autopromoção', interaction: 'pedido de inscrição'},
};
const nombres = NOMBRES[youvita.idioma] || NOMBRES.en;

function alAbrirVideo(video) {
  const trozo = youvita.sha256(video.id).slice(0, 4);
  const categorias = encodeURIComponent(JSON.stringify(Object.keys(nombres)));
  const r = youvita.pide(`https://sponsor.ajay.app/api/skipSegments/${trozo}?categories=${categorias}&actionTypes=%5B%22skip%22%5D`);
  if (r.estado !== 200) return [];  // 404: nadie ha marcado nada; otro, el servidor no va
  const este = JSON.parse(r.texto).find(v => v.videoID === video.id);
  if (!este) return [];
  return este.segments.map(s => ({desde: s.segment[0], hasta: s.segment[1], nombre: nombres[s.category]}));
}
