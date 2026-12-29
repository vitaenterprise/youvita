# Contributing

**English** · [Español](CONTRIBUTING.es.md) · [Português](CONTRIBUTING.pt-BR.md)

You can test on other consoles (PS TV, Japanese models, PS Vita 1000), [report problems](https://github.com/vitaentrerprise/youvita/issues), write or translate
[plugins](docs/plugins.md), or send code. For large changes, open an issue first.

## Where things are

| Path | What |
|---|---|
| `src/` | The app. `app.*`: main loop; `principal.cpp`: most screens; `ver.cpp`: player; `idioma.cpp`: texts |
| `src/plugins.*`, `src/guion.*`, `src/guiones.*` | Plugins and their JavaScript sandbox |
| `motor/` | Video and data engine, based on VivoTube. `core/` also runs on a PC; `vita/` needs the console |
| `tests/`, `motor/tests/` | Tests for the PC: `sh tests/run.sh` |
| `ejemplos/plugins/` | Example plugins |

If linking fails with "segment 1 overlaps", change `YV_RELLENO` as `CMakeLists.txt` explains.

## Rules

1. **Never block the main thread**, the one that draws. Network, files, JSON and images go to `aparte()` or `jobs`.
2. **Keep 720p60 smooth:** 59.8 fps or more and at most 1 lost picture every 10 s (`stats:` lines in `log.txt`).
3. **Test video on a real console.** Compiling is not enough.
4. **Everything works with buttons only and with touch only.**
5. **Every visible text uses `tr("…")`** and has its row in `src/idioma.cpp`, in the three languages.
6. **No Sony files, keys or personal data.** Copied code must be compatible with MIT and listed in `assets/licencias.txt`.

An accepted pull request may land as a new commit that credits you. Contributions use the [MIT license](LICENSE).
