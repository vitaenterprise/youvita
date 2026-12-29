# Cómo colaborar

[English](CONTRIBUTING.md) · **Español** · [Português](CONTRIBUTING.pt-BR.md)

Puedes probar en otras consolas (PS TV, modelos japoneses, PS Vita 1000), [avisar de problemas](https://github.com/vitaentrerprise/youvita/issues), escribir o traducir
[plugins](docs/plugins.es.md), o enviar código. Para cambios grandes, abre antes un issue.

## Dónde está cada cosa

| Ruta | Qué es |
|---|---|
| `src/` | La app. `app.*`: bucle principal; `principal.cpp`: casi todas las pantallas; `ver.cpp`: reproductor; `idioma.cpp`: textos |
| `src/plugins.*`, `src/guion.*`, `src/guiones.*` | Plugins y su JavaScript aislado |
| `motor/` | Motor de vídeo y datos, basado en VivoTube. `core/` también corre en un PC; `vita/` necesita la consola |
| `tests/`, `motor/tests/` | Pruebas en el PC: `sh tests/run.sh` |
| `ejemplos/plugins/` | Plugins de ejemplo |

Si al enlazar sale «segment 1 overlaps», cambia `YV_RELLENO` como explica `CMakeLists.txt`.

## Reglas

1. **Nunca bloquees el hilo principal**, el que dibuja. Red, archivos, JSON e imágenes van a `aparte()` o `jobs`.
2. **720p60 tiene que ir fluido:** 59,8 imágenes por segundo o más y como mucho 1 perdida cada 10 s (líneas `stats:` de `log.txt`).
3. **Prueba el vídeo en una consola real.** Que compile no basta.
4. **Todo funciona solo con botones y solo con el dedo.**
5. **Todo texto visible usa `tr("…")`** y tiene su fila en `src/idioma.cpp`, en los tres idiomas.
6. **Nada de archivos de Sony, claves ni datos personales.** El código copiado debe ser compatible con MIT y constar en `assets/licencias.txt`.

Un pull request aceptado puede entrar como un commit nuevo que te cita. Lo que aportes usa la [licencia MIT](LICENSE).
