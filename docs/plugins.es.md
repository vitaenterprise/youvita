# Plugins

[English](plugins.md) · **Español** · [Português](plugins.pt-BR.md)

Un plugin es una carpeta, `ux0:data/youvita/plugins/<id>/`, con un `plugin.json` y, si lleva código, un `main.js`. El `id` es el
nombre de la carpeta: letras, números, `-` y `_`. Cópiala, abre la app y actívalo en Ajustes → Plugins. Si uno estropea la app,
mantén **L** al abrirla para arrancar sin plugins. Ejemplos: [`ejemplos/plugins`](../ejemplos/plugins).

## `plugin.json`

| Campo | Contenido |
|---|---|
| `api` | `1`. Obligatorio |
| `nombre`, `version`, `autor` | Textos cortos |
| `colores` | `[{"nombre", "color": "#RRGGBB"}]`, hasta 24. Se oscurecen hasta que el texto se lea |
| `filas` | Filas de Inicio: `[{"nombre", "buscar"}]` o `[{"nombre", "canal": "UC…"}]`, hasta 4 |
| `idioma` | Un idioma: `{"nombre", "youtube": "fr", "textos": {"Buscar": "Rechercher"}}`. Lo que falte sale en inglés |
| `clientes` | Perfiles de cliente de YouTube, con la forma de `motor/assets/clients.json`. Si está mal, no hay vídeo |
| `permisos` | Solo con `main.js`: lista de `red`, `saltar`, `filtrar`, `menu` |
| `dominios` | Solo con `red`: hasta 5 nombres exactos de servidor |

Para traducir la app, esto crea una plantilla con todos los textos:

```bash
python3 tools/plantilla_idioma.py "Français" fr > plugin.json
```

Cada archivo puede ocupar 256 KB y se leen hasta 32 plugins. Uno mal escrito se rechaza entero, y Ajustes dice por qué.

## `main.js` (API 1, puede cambiar)

La app llama a estas funciones si existen y tienen permiso. `video` es `{id, titulo, canal, canalId, duracion}`.

| Función | Permiso | Devuelve |
|---|---|---|
| `alAbrirVideo(video)` | `saltar` | `[{desde, hasta, nombre}]`: segundos que se saltan, una vez cada uno |
| `filtrarLista(videos)` | `filtrar` | Los `id` que hay que quitar de la lista |
| `menuOpciones(video)` | `menu` | `[{nombre, accion}]`, hasta 4 opciones |
| `alElegir(accion, video)` | `menu` | `{aviso, buscar}`: mostrar un aviso o lanzar una búsqueda |

El objeto global `youvita` tiene `api`, `idioma`, `pide(url)` → `{estado, texto}` (`estado` es 0 sin respuesta), `sha256(texto)` y
`anota(texto)`, que escribe en el registro. Todo es síncrono: no hay `fetch`, archivos, temporizadores ni promesas.

## Límites

- 8 MB de memoria, 0,5 s de cálculo por llamada y 256 KB por resultado.
- 4 peticiones por llamada, de 10 s y 512 KB cada una. Solo HTTPS a los servidores declarados, sin redirecciones ni cookies.
- El código corre en su propio hilo y la app nunca lo espera.
- Los permisos se enseñan antes de activarlo, y otra vez si una versión nueva pide otros.
- Tres fallos seguidos lo desactivan.

El ejemplo de SponsorBlock solo envía los 4 primeros caracteres del SHA-256 del vídeo. Sus datos son de
[sponsor.ajay.app](https://sponsor.ajay.app), CC BY-NC-SA 4.0: hay que citarlos y no valen para uso comercial.
