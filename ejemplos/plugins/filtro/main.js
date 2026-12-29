// Quita de las listas los títulos escritos casi enteros en mayúsculas y añade una opción al menú □.
function grita(titulo) {
  const letras = titulo.replace(/[^\p{L}]/gu, '');
  if (letras.length < 12) return false;
  let grandes = 0;
  for (const l of letras) if (l !== l.toLowerCase()) grandes++;
  return grandes / letras.length > 0.8;
}

function filtrarLista(videos) {
  return videos.filter(v => grita(v.titulo)).map(v => v.id);
}

function menuOpciones(video) {
  return [{nombre: youvita.idioma === 'es' ? 'Buscar parecidos' : youvita.idioma === 'pt' ? 'Buscar parecidos' : 'Find similar', accion: 'parecidos'}];
}

function alElegir(accion, video) {
  return {buscar: video.titulo.split(/\s+/).slice(0, 6).join(' ')};
}
