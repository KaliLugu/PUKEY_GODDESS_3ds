<div align="center">

<h1><img src="cia/banner.svg" width="512" alt="Pukey 3DS"></h1>

[![Latest release](https://img.shields.io/github/v/release/KaliLugu/PUKEY_GODDESS_3ds?include_prereleases&label=release)](https://github.com/KaliLugu/PUKEY_GODDESS_3ds/releases)
[![Downloads](https://img.shields.io/github/downloads/KaliLugu/PUKEY_GODDESS_3ds/total?label=downloads)](https://github.com/KaliLugu/PUKEY_GODDESS_3ds/releases)
[![CI](https://github.com/KaliLugu/PUKEY_GODDESS_3ds/actions/workflows/ci.yml/badge.svg?branch=master)](https://github.com/KaliLugu/PUKEY_GODDESS_3ds/actions/workflows/ci.yml)
[![License: GPL v3 or later](https://img.shields.io/badge/license-GPLv3%2B-blue)](LICENSE)
![Console: New 3DS](https://img.shields.io/badge/console-New%203DS-d93a80)

</div>

Unofficial New 3DS port of *PUKEY GODDESS SHOT TRICK*, in English, French and Spanish. Fan project, not affiliated with the game's studio.

> [!IMPORTANT]
> **You need your own copy of the game.** No game asset is provided, except the icon: each player converts their own copy.

## Play

1. Get the port from the GitHub releases:
   - `pukey-3ds.3dsx`, for the Homebrew Launcher: copy it to `3ds/pukey-3ds/` on the SD card;
   - or `pukey-3ds.cia`, for the HOME Menu: install it with a tool such as FBI, on a console with custom firmware.
2. Make the `assets` folder from your copy of the game, with the [conversion site](https://kalilugu.github.io/PUKEY_GODDESS_3ds/) (in your browser, nothing is uploaded) or with `make convert GAME=/path/to/the/game` (result in `build/game-assets/`).
3. Put it on the SD card, as `3ds/pukey-3ds/assets/`.
4. Start **Pukey 3DS**.

Both versions share the same assets and the same save.

> [!WARNING]
> **Sound does not work yet.** The game currently plays without music or sound effects, even with the DSP firmware installed.

The game follows the console's language, and uses English for any language it does not have.

## Develop

| Command | Effect |
|---|---|
| `make 3ds` | builds `build/pukey-3ds.3dsx` |
| `make cia` | builds `build/pukey-3ds.cia` |
| `make test` | runs the tests on PC |
| `make play` | starts a battle in the terminal |
| `make azahar` | installs the port in Azahar and starts it |
| `make site` | makes the conversion site, which only makes the `assets` folder |

The other commands are listed at the top of the `Makefile`. Needed: devkitPro (devkitARM, libctru, citro2d), `g++`, Python 3, `ffmpeg` and Rust nightly. `make cia` also uses `git` and `cmake`, and downloads the source of makerom and bannertool the first time. The site has its own list in [site/README.md](site/README.md).

## Releases

Pull request titles follow [Conventional Commits](https://www.conventionalcommits.org/) (`feat: ...`, `fix: ...`, `docs: ...`), checked by CI, and pull requests are squash merged. On `master`, release-please keeps a release pull request up to date: it raises `version.txt` and writes `CHANGELOG.md`. Merging it creates the `vX.Y.Z` tag and the GitHub release, with the `.3dsx` and the `.cia` attached.

Before 1.0, `feat` raises the middle number and `fix` the last one. The releases are betas for now (`0.5.0-beta.1`, `0.5.0-beta.2`...), marked as pre-releases on GitHub.

## Folders

| Folder | Content |
|---|---|
| `src/` | the game: `core/` (rules), `platform/` (3DS), `ui/` (screens), `shaders/` |
| `converter/` | converts a copy of the game for the SD card |
| `site/` | the same conversion, in a browser |
| `tools/` | PC tools used by the build and the converter |
| `data/` | placeholder tables for development |
| `icon/` | icon of the port |
| `cia/` | description, banner and jingle of the `.cia` (all original) |
| `tests/` | tests of the rules |
| `docs/` | [design document](docs/DESIGN.md), [the game's videos](docs/VIDEOS.md) |

## License

Copyright (C) 2026 Adrien Besnier. The code is under the [GNU GPL, version 3](LICENSE) or later. The parts written by others keep their own license, listed in [site/LICENSES.txt](site/LICENSES.txt).

This license does not cover *PUKEY GODDESS SHOT TRICK*, which belongs to its rights holders: neither the glass shown in `icon/icon-game.png`, nor the assets that you convert from your copy, which you must not distribute.
