<div align="center">

<img src="banner.webp" alt="Quadropus Rampage" width="264">

# quadropusrampage_nx

**Quadropus Rampage on Nintendo Switch**

An unofficial Nintendo Switch wrapper for the Android version of
**Quadropus Rampage**.

[![Switch](https://img.shields.io/badge/Nintendo_Switch-Homebrew-E60012?style=for-the-badge&logo=nintendoswitch&logoColor=white)](#)
[![Version](https://img.shields.io/badge/Version-0.1.0-4C8BF5?style=for-the-badge)](#)
[![ARM32](https://img.shields.io/badge/Android-armeabi--v7a_(32--bit)-3DDC84?style=for-the-badge&logo=android&logoColor=white)](#)
[![Downloads](https://img.shields.io/github/downloads/hazevauks/quadropusrampage_nx/total?style=for-the-badge&label=Downloads&color=8A2BE2)](https://github.com/hazevauks/quadropusrampage_nx/releases)

</div>

---

The port is built on the [android32](https://github.com/aks796/android32)
runtime. It is an early release:
[docs/release-completion.md](docs/release-completion.md) lists what is done and
what is not, [NOTES.md](NOTES.md) how it works.

The port is a wrapper: it loads the game's own code from your APK and gives
it what it expects from Android. **No game files are included.** You need
your own copy of the game.

## What you need

- A Switch with Atmosphère and [sphaira](https://github.com/ITotalJustice/sphaira)
- Your own APK of **Quadropus Rampage 100.0.28** (`com.bscotch.quadropus`,
  versionCode 100000028, one file of about 84 MB with the `armeabi-v7a`
  libraries inside). Builds with Google Play's protection, such as the split
  install of 100.0.41, do not run: an APK with
  `lib/armeabi-v7a/libpairipcore.so` is refused.

## Installing

1. Copy `quadropusrampage_nx.nro` to `sd:/switch/quadropusrampage_nx/`.
2. Copy your APK into the same folder (any file name ending in `.apk`).
3. In sphaira: **Homebrew › Quadropus Rampage › Install Forwarder**.
4. Start the new icon on the HOME menu. The first start unpacks the game's
   libraries from the APK, once.

To update, replace the NRO in the folder and start the icon: the port
updates itself.

To remove it, delete `sd:/switch/quadropusrampage_nx/` and the folder under
`atmosphere/contents/` named in `title_id.txt`.

Saves are in `sd:/switch/quadropusrampage_nx/save/`.

## Controls

The game's own gamepad support, in its default layout, with the face buttons
by position, as on Android:

| Switch | Game |
| --- | --- |
| B, A, Y, X | `gp_face1`, `gp_face2`, `gp_face3`, `gp_face4` |
| L, R | `gp_shoulderl`, `gp_shoulderr` |
| ZL, ZR | `gp_shoulderlb`, `gp_shoulderrb` |
| +, − | `gp_start`, `gp_select` |
| Sticks, their clicks, D-pad | as labelled |
| Touch screen | as on a phone (handheld) |

In the menus, the game's own pointer: the stick moves it and a face button presses
what is under it.

## Settings

The options (resolution, full screen, swapping A and B) are in
`sd:/switch/quadropusrampage_nx/config.ini`, written on the first start. Each
option is explained in the file.

## No network, no store

The port has no network access and no Google Play services. The game's account
service and leaderboards stay offline, and the store cannot complete a purchase.
This version of the game contains no ads.

## Reporting a problem

Open an issue with `debug.log` (and `crash.log`, if there is one) from the
game's folder. The logs carry an identifier of the port's install on your
console.

## Building

GitHub Actions builds every push (`.github/workflows/build.yml`); the
`quadropusrampage_nx_sd` artifact is the SD card layout. Locally, with Docker:
`git submodule update --init`, libnx32 and mesa32 as the android32 README
says, `python3 runtime/tools/gen_imports.py`, `./build.sh`, then
`launcher/build.sh`.

## Credits

- [android32](https://github.com/aks796/android32), libnx32 and mesa32 by aks796
- The `.so` loader derives from the work of Andy Nguyen (TheOfficialFloW) and fgsfds

## Disclaimer

Quadropus Rampage is © Butterscotch Shenanigans. This project is not affiliated
with, endorsed or sponsored by Butterscotch Shenanigans. It contains no code,
executables or data of the game; its icon, banner and the picture beside the game
show the game's artwork, which belongs to its owner.

## License

MIT, see [LICENSE](LICENSE).
