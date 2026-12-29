# Plugins

**English** · [Español](plugins.es.md) · [Português](plugins.pt-BR.md)

A plugin is a folder, `ux0:data/youvita/plugins/<id>/`, with a `plugin.json` and, if it runs code, a `main.js`. The `id` is the
folder name: letters, numbers, `-` and `_`. Copy it, open the app and turn it on in Settings → Plugins. If one breaks the app,
hold **L** while opening it to start without plugins. Examples: [`ejemplos/plugins`](../ejemplos/plugins).

## `plugin.json`

| Field | Content |
|---|---|
| `api` | `1`. Required |
| `nombre`, `version`, `autor` | Short texts: name, version, author |
| `colores` | `[{"nombre", "color": "#RRGGBB"}]`, up to 24. They are darkened until text is readable |
| `filas` | Home rows: `[{"nombre", "buscar"}]` (a search) or `[{"nombre", "canal": "UC…"}]`, up to 4 |
| `idioma` | A language: `{"nombre", "youtube": "fr", "textos": {"Buscar": "Rechercher"}}`. Untranslated texts appear in English |
| `clientes` | YouTube client profiles, shaped like `motor/assets/clients.json`. A wrong one stops playback |
| `permisos` | Only with `main.js`: list of `red`, `saltar`, `filtrar`, `menu` |
| `dominios` | Only with `red`: up to 5 exact host names |

To translate the app, this writes a template with every text:

```bash
python3 tools/plantilla_idioma.py "Français" fr > plugin.json
```

A file can be up to 256 KB, and up to 32 plugins are read. A badly written plugin is rejected whole, and Settings says why.

## `main.js` (API 1, may change)

The app calls these functions if they exist and the permission was granted. `video` is `{id, titulo, canal, canalId, duracion}`.

| Function | Permission | Returns |
|---|---|---|
| `alAbrirVideo(video)` | `saltar` | `[{desde, hasta, nombre}]`: seconds to skip, once each |
| `filtrarLista(videos)` | `filtrar` | The `id`s to remove from a list |
| `menuOpciones(video)` | `menu` | `[{nombre, accion}]`, up to 4 options |
| `alElegir(accion, video)` | `menu` | `{aviso, buscar}`: show a message or start a search |

The global `youvita` has `api`, `idioma`, `pide(url)` → `{estado, texto}` (`estado` is 0 without an answer), `sha256(text)` and
`anota(text)`, which writes to the log. Everything is synchronous: no `fetch`, files, timers or promises.

## Limits

- 8 MB of memory, 0.5 s of computing per call and 256 KB per result.
- 4 requests per call, 10 s and 512 KB each. HTTPS only, to the declared hosts, without redirects or cookies.
- Code runs on its own thread and the app never waits for it.
- Permissions are shown before turning a plugin on, and again if a new version asks for others.
- Three failures in a row turn it off.

The SponsorBlock example sends only the first 4 characters of the video's SHA-256. Its data is from
[sponsor.ajay.app](https://sponsor.ajay.app), CC BY-NC-SA 4.0: credit it, and no commercial use.
