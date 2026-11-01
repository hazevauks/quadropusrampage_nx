<div align="center">

<img src="launcher/icon.jpg" alt="Quadropus Rampage" width="160">

# quadropusrampage_nx

**Quadropus Rampage on Nintendo Switch**

</div>

An unofficial Nintendo Switch wrapper for the Android version of **Quadropus
Rampage**, built on the [android32](https://github.com/aks796/android32)
runtime.

The port is a wrapper: it loads the game's own code from your APK and gives it
what it expects from Android. **No game files are included.** You need your own
copy of the game.

> **Status: blocked.** The Google Play build (100.0.41) crashes at start-up: its
> data is sealed by Google Play's protection, which this port does not run. It
> needs an APK without `libpairipcore.so`. See [NOTES.md](NOTES.md).

## The game

| | |
| --- | --- |
| Package | `com.bscotch.quadropus` |
| Version | 100.0.41 (versionCode 100000041) |
| Engine | GameMaker (YYC: the game's code is compiled into `libyoyo.so`) |

## What you need

- A Switch with Atmosphère and [sphaira](https://github.com/ITotalJustice/sphaira)
- Your own copy of the game's split APK, from which you need two files:
  `base.apk` and `split_config.armeabi_v7a.apk` (a `.apkm` is a zip that holds
  them). One merged APK holding both the assets and the `armeabi-v7a`
  libraries also works.

## Installing

1. Copy `quadropusrampage_nx.nro` to `sd:/switch/quadropusrampage_nx/`.
2. Copy `base.apk` and `split_config.armeabi_v7a.apk` into the same folder.
3. In sphaira: **Homebrew › Quadropus Rampage › Install Forwarder**.
4. Start the new icon on the HOME menu.

The first start unpacks the game's libraries from the APK.

## Controls

The game's own gamepad support, in its default layout, with the face buttons by
position, as on Android:

| Switch | Game |
| --- | --- |
| B, A, Y, X | `gp_face1`, `gp_face2`, `gp_face3`, `gp_face4` |
| L, R | `gp_shoulderl`, `gp_shoulderr` |
| ZL, ZR | `gp_shoulderlb`, `gp_shoulderrb` |
| +, − | `gp_start`, `gp_select` |
| Sticks, their clicks, D-pad | as labelled |

The touch screen works too, as on a phone. `swap_a_b = true` under `[controls]`
in `config.ini` swaps A and B.

## Saves

Saves are in `sd:/switch/quadropusrampage_nx/save/`.

## No network, no store

This port has no network access and no Google Play services. The game's account
service and leaderboards stay offline, and the store cannot complete a purchase.
This version of the game contains no ads.

## Reporting a problem

Send `debug.log` and, after a crash, `crash.log` from
`sd:/switch/quadropusrampage_nx/`.

## Building

GitHub Actions builds every push (`.github/workflows/build.yml`): the NSP, the
launcher NRO and an SD card layout, as artifacts. Locally, with Docker:
`./build.sh`, then `launcher/build.sh` (see `runtime/README.md`).

The import table (`source/imports.c`) comes from `tools/imports_needed.txt`, the
symbol names the game's libraries import. To refresh it from the APK, see the
note in `tools/imports.cfg`, then run `python3 runtime/tools/gen_imports.py`.

## Credits

- [android32](https://github.com/aks796/android32) by aks796: the runtime.
- libnx (switchbrew), libnx32 and mesa32, Mesa.

Quadropus Rampage is © Butterscotch Shenanigans. This project is not affiliated
with them.
