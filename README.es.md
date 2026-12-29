<div align="center">

<h1><img src="docs/media/logo.png" alt="YouVita" width="560"></h1>

**Tu YouTube, como en casa en la PS Vita. 720p60, botones o táctil, sin cuenta de Google.**

[![CI](https://img.shields.io/github/actions/workflow/status/vitaenterprise/youvita/ci.yml?branch=main&label=CI)](https://github.com/vitaenterprise/youvita/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/vitaenterprise/youvita?include_prereleases)](https://github.com/vitaenterprise/youvita/releases)
[![Downloads](https://img.shields.io/github/downloads/vitaenterprise/youvita/total)](https://github.com/vitaenterprise/youvita/releases)
[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![PS Vita](https://img.shields.io/badge/PS%20Vita-HENkaku%20%7C%20Ens%C5%8D-1159B8)](#instalar)

[English](README.md) · Español · [Português](README.pt-BR.md)

<img src="docs/media/hero.jpg" alt="YouVita en una consola portátil, con su pantalla de Inicio" width="800">

[**Descargar el VPK**](https://github.com/vitaenterprise/youvita/releases/latest) · [Instalar](#instalar) · [Controles](#controles) · [Plugins](docs/plugins.es.md) · [Colaborar](CONTRIBUTING.es.md)

</div>

Un cliente no oficial de YouTube hecho para la consola: parece parte del sistema, aprovecha todos sus botones y decodifica
el vídeo con su propio hardware. Habla con YouTube directamente, sin servidor intermedio.

> **Estado:** estable en una **PS Vita 2000 con firmware 3.60**. Falta probarla en PS TV y otros modelos:
> [cuéntanos qué tal](https://github.com/vitaenterprise/youvita/issues).

## Qué hace

- **720p a 60 imágenes por segundo**, decodificado por el hardware de la consola.
- **Botones o táctil**: todo funciona solo con uno de los dos.
- **La lista sigue contigo**: mira un vídeo junto a la lista de la que salió, o a pantalla completa.
- **Búsqueda** con teclado propio y sugerencias mientras escribes.
- **Suscripciones sin cuenta**, guardadas en la consola. Se importan de Google Takeout o NewPipe.
- **Sigue donde lo dejaste**: historial, guardados y continuar, también desde el LiveArea.
- **Subtítulos, velocidad, calidad y comentarios.**
- **[Plugins](docs/plugins.es.md)**: colores, filas de Inicio, idiomas y pequeños programas como SponsorBlock.
- **Privada**: sin telemetría; tus datos se quedan en la tarjeta.
- **Español, inglés y portugués.**

| Vídeo | LiveArea |
|---|---|
| ![Vídeo](docs/media/player.jpg) | ![LiveArea](docs/media/livearea.jpg) |
| **Teclado** | **Ajustes** |
| ![Teclado](docs/media/keyboard.jpg) | ![Ajustes](docs/media/settings.jpg) |

## Instalar

Hace falta una consola con HENkaku o Ensō y tener activado **Enable Unsafe Homebrew** en HENkaku Settings.

1. Descarga el VPK de [Releases](https://github.com/vitaenterprise/youvita/releases).
2. Cópialo a la consola y ábrelo con VitaShell.

Para actualizar, instala la versión nueva encima. El historial, los guardados y los ajustes se conservan.

**Probada en** una PS Vita 2000 con firmware 3.60. Sin probar en PS TV ni en consolas japonesas (○ y ✕ al revés):
[cuéntanos si la pruebas](https://github.com/vitaenterprise/youvita/issues).

## Controles

| Para | Pulsa |
|---|---|
| Cambiar de sección | L y R |
| Ver un vídeo | ✕, y otra vez ✕ para pantalla completa |
| Buscar | △ |
| Opciones de un vídeo | □ |
| Saltar 10 s en pantalla completa | L y R |
| Pausa | START |
| Volver | ○ |

El pie de la pantalla dice siempre qué hace cada botón.

## Importar suscripciones

1. Expórtalas de [Google Takeout](https://takeout.google.com) (solo YouTube → suscripciones, un CSV) o de NewPipe (JSON).
2. Copia el archivo a `ux0:data/youvita/`, con «suscripciones» en el nombre.
3. Abre Ajustes → Importar suscripciones.

## Límites

- Sin directos, sin Shorts y sin inicio de sesión en Google.
- YouTube cambia su API interna sin avisar: los vídeos pueden dejar de verse hasta que salga una actualización.

## Si algo va mal

| Pasa esto | Prueba |
|---|---|
| «Sin conexión» con el wifi encendido | Pulsa el botón PS y vuelve |
| Nada carga y habla de la fecha | Pon bien la fecha y la hora de la consola |
| Un plugin estropea la app | Mantén L al abrirla para arrancar sin plugins |
| Se cierra | Copia `ux0:data/youvita/log.txt` antes de volver a abrirla y [avisa aquí](https://github.com/vitaenterprise/youvita/issues) |

## Privacidad

El historial, los guardados, las suscripciones y los ajustes se quedan en `ux0:data/youvita/`. No hay telemetría. La app
habla con YouTube, y con otros sitios solo si activas un plugin que lo diga. El registro no guarda títulos, canales
ni búsquedas, pero sí los identificadores de los vídeos abiertos: revísalo antes de compartirlo.

## Compilar

```bash
git clone https://github.com/vitaenterprise/youvita.git && cd youvita
tools/setup-vitasdk.sh "$HOME/vitasdk"      # solo una vez; Linux
export VITASDK="$HOME/vitasdk" PATH="$HOME/vitasdk/bin:$PATH"
cmake -S . -B build && make -C build        # build/youvita.vpk
sh tests/run.sh                             # pruebas en el PC
```

Para colaborar: [CONTRIBUTING.es.md](CONTRIBUTING.es.md).

## Créditos y licencia

[MIT](LICENSE). El motor de vídeo y datos viene de [VivoTube](https://github.com/hamburger101/VivoTube) (MIT). Otros componentes:
[NOTICE](NOTICE). Sin relación con Google, YouTube ni Sony.
