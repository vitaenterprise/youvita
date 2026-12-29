<div align="center">

<h1><img src="docs/media/logo.png" alt="YouVita" width="560"></h1>

**Your YouTube, at home on the PS Vita. 720p60, buttons or touch, no Google account.**

[![CI](https://img.shields.io/github/actions/workflow/status/vitaenterprise/youvita/ci.yml?branch=main&label=CI)](https://github.com/vitaenterprise/youvita/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/vitaenterprise/youvita?include_prereleases)](https://github.com/vitaenterprise/youvita/releases)
[![Downloads](https://img.shields.io/github/downloads/vitaenterprise/youvita/total)](https://github.com/vitaenterprise/youvita/releases)
[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![PS Vita](https://img.shields.io/badge/PS%20Vita-HENkaku%20%7C%20Ens%C5%8D-1159B8)](#install)

English · [Español](README.es.md) · [Português](README.pt-BR.md)

<img src="docs/media/hero.jpg" alt="YouVita running on a handheld console, showing its Home screen" width="800">

[**Download the VPK**](https://github.com/vitaenterprise/youvita/releases/latest) · [Install](#install) · [Controls](#controls) · [Plugins](docs/plugins.md) · [Contribute](CONTRIBUTING.md)

</div>

An unofficial YouTube client built for the console: it looks like part of the system, uses all of its buttons and
decodes video with its own hardware. It talks to YouTube directly, without a companion server.

> **Status:** stable on a **PS Vita 2000 with firmware 3.60**. PS TV and other models need testing:
> [tell us how it goes](https://github.com/vitaenterprise/youvita/issues).

## Features

- **720p at 60 fps**, decoded by the console's hardware.
- **Buttons or touch**: everything works with either one alone.
- **The list stays with you**: watch a video next to the list it came from, or in full screen.
- **Search** with its own keyboard and suggestions as you type.
- **Subscriptions without an account**, stored on the console. Import them from Google Takeout or NewPipe.
- **Pick up where you left off**: history, saved videos and resume, also from the LiveArea.
- **Subtitles, speed, quality and comments.**
- **[Plugins](docs/plugins.md)**: colours, Home rows, languages, and small scripts such as SponsorBlock.
- **Private**: no telemetry; your data stays on the memory card.
- **English, Spanish and Portuguese.**

| Player | LiveArea |
|---|---|
| ![Player](docs/media/player.jpg) | ![LiveArea](docs/media/livearea.jpg) |
| **Keyboard** | **Settings** |
| ![Keyboard](docs/media/keyboard.jpg) | ![Settings](docs/media/settings.jpg) |

## Install

You need a console with HENkaku or Ensō and **Enable Unsafe Homebrew** turned on in HENkaku Settings.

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
