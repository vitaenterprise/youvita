# YouVita

**English** · [Español](README.es.md) · [Português](README.pt-BR.md)

An unofficial YouTube client for PS Vita that looks and feels like part of the console. No Google account and no companion
server.

![YouVita on the LiveArea](docs/media/livearea.jpg)

## Features

- Video up to **720p at 60 fps**, decoded by the console's hardware.
- Home, search with suggestions, channels, comments, saved videos and history.
- Subscriptions stored on the console. Import them from Google Takeout or NewPipe.
- Subtitles, playback speed and quality. Videos resume where you left them.
- Everything works with buttons only or touch only.
- [Plugins](docs/plugins.md): colours, Home rows, languages, and small scripts such as SponsorBlock.
- English, Spanish and Portuguese.

| Home | Player |
|---|---|
| ![Home](docs/media/home.jpg) | ![Player](docs/media/player.jpg) |
| **Keyboard** | **Settings** |
| ![Keyboard](docs/media/keyboard.jpg) | ![Settings](docs/media/settings.jpg) |

## Install

You need a console with HENkaku or Ensō.

1. Download the VPK from [Releases](https://github.com/vitaenterprise/youvita/releases).
2. Copy it to the console and open it with VitaShell.

To update, install the new version over the old one. Your history, saved videos and settings are kept.

**Tested on** a PS Vita 2000 with firmware 3.60. PS TV and Japanese consoles (swapped ○ and ✕) are untested:
[reports are welcome](https://github.com/vitaenterprise/youvita/issues).

## Controls

| To | Press |
|---|---|
| Change section | L and R |
| Play a video | ✕, and ✕ again for full screen |
| Search | △ |
| Options for a video | □ |
| Skip 10 s in full screen | L and R |
| Pause | START |
| Go back | ○ |

The bottom of the screen always shows what each button does.

## Import subscriptions

1. Export them from [Google Takeout](https://takeout.google.com) (only YouTube → subscriptions, a CSV file) or NewPipe (JSON).
2. Copy the file to `ux0:data/youvita/`, with "subscriptions" in its name.
3. Open Settings → Import subscriptions.

## Limits

- No live streams, no Shorts, no Google sign-in.
- YouTube changes its internal API without notice, so playback can stop working until an update.

## Troubleshooting

| Problem | Try |
|---|---|
| "No connection" with Wi‑Fi on | Press the PS button and come back |
| Nothing loads and it mentions the date | Set the console's date and time |
| A plugin breaks the app | Hold L while opening it to start without plugins |
| It crashes | Copy `ux0:data/youvita/log.txt` before opening it again and [open an issue](https://github.com/vitaenterprise/youvita/issues) |

## Privacy

History, saved videos, subscriptions and settings stay in `ux0:data/youvita/`. There is no telemetry. The app talks to
YouTube, and to other sites only if you enable a plugin that says so. The log has no titles, channels or
searches, but it does have the IDs of the videos you opened: check it before sharing it.

## Build

```bash
git clone https://github.com/vitaenterprise/youvita.git && cd youvita
tools/setup-vitasdk.sh "$HOME/vitasdk"      # only once; Linux
export VITASDK="$HOME/vitasdk" PATH="$HOME/vitasdk/bin:$PATH"
cmake -S . -B build && make -C build        # build/youvita.vpk
sh tests/run.sh                             # tests on the PC
```

See [CONTRIBUTING.md](CONTRIBUTING.md).

## Credits and license

[MIT](LICENSE). The video and data engine comes from [VivoTube](https://github.com/hamburger101/VivoTube) (MIT). Other
components: [NOTICE](NOTICE). Not affiliated with Google, YouTube or Sony.
