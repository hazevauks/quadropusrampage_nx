# Notes

Where the port stands, what the game is made of, and the plan.

## The game, from its APK

Quadropus Rampage 100.0.41 (`com.bscotch.quadropus`, versionCode 100000041),
from Google Play as a split install.

| | |
| --- | --- |
| Engine | GameMaker, compiled with YYC: 9,655 exported `gml_*` symbols in `libyoyo.so`, ARM mode |
| Native ABIs | armeabi-v7a, arm64-v8a, x86, x86_64 |
| Libraries (v7a) | `libyoyo.so` 28 MB, `libc++_shared.so`, `liboboe.so` (audio), `libpairipcore.so` (not loaded, below) |
| `base.apk` | `assets/game.droid` (20 MB, deflated), the music, `classes.dex` |
| `split_config.armeabi_v7a.apk` | the libraries |
| NDK | r21 |
| Orientation | landscape |

The APK has 64-bit libraries too. This port takes the 32-bit route on purpose:
it shares the android32 runtime and the loader with `onaftrilogy_nx`, the
closest port (the same engine).

## The split APK

Two APK roles (`PORT_APK_ROLES`): the game (holds `assets/game.droid`) and its
libraries (hold `lib/armeabi-v7a/libyoyo.so`). The runtime goes on with
`base.apk`: manifest, classes.txt, APK cache, and the path the runner is given.
`qr_main.c`'s setup step unpacks the libraries from whichever APK has them.

## `libpairipcore.so`: why this APK does not run

**This APK (100.0.41 from Google Play) cannot run on this port.** It needs an APK
without the protection.

Google Play's integrity layer (Play Automatic Protection). What the files show:

- `libyoyo.so` and `liboboe.so` name it in `DT_NEEDED` and import one symbol
  from it, `ExecuteProgram`.
- The import's only user is a small stub added at `DT_INIT`, in pages of their
  own (`0x19a4000`-`0x19a7fff` in `libyoyo.so`). No branch from `.text` reaches
  those pages. The stub runs a program named after an asset in the APK.
- `.text` is plain, but not all of the data is. The start of `g_RomDisk` (the
  runner's built-in textures, at `0x16a6998`, about 100 KB of it) is scrambled in
  the file. In `onaftrilogy_nx`'s runner the same 494,980-byte table starts plain,
  with a count of 18. The game's code only hands it to `RomDisk::Init`, so the
  stub is the only thing placed to unseal it. (An entropy figure for a whole
  section hid this; per-block figures show it.)
- The Java half (`com.pairip.*`) is in the dex, which never runs here.

The first hardware run (2026-11-01) crashes as that predicts, during `Startup`:
`RomDisk::Init` reads a negative count, `RomDisk::LoadTexture(15)` from
`GraphicsPerf::Init` passes a null pointer, and `Graphics::CreateTextureFromFile`
faults at +0xc8 reading the file's magic.

The port neither loads nor implements the library: `so_execute_init_array()` runs
`.init_array` only, not `DT_INIT`, and `ExecuteProgram` stays unresolved, on purpose
(`tools/imports.cfg`). **Do not work through the protection:** no reversing or
emulating it, no faking the environment it checks, no restoring what it seals. The
game's developer turned it on. The way forward is another APK.

To check an APK: `lib/armeabi-v7a/libpairipcore.so` must not be there, and the
`lib/armeabi-v7a/` libraries must exist at all. An older release may have an older
runner, so its natives and imports need checking again (`tools/imports.cfg`).

## The account service's license check

`BS_OwnershipVerification_android` (Google's licensing service) has one caller,
`google_license_query_license`, reached only from `o_rumpus_login_menu`: a token
for signing in to the BSID account service. It does not gate the game. The port
answers it like every other extension: nothing that means success.

## Ads

There are none in this version. The dex has no ad SDK, the game's code references
none of the runner's `ads_*` functions, and `AdvertisingBase` is GameMaker's
empty stock class. `button_store_adsmasher` is a store icon. So `dantheman_nx`'s
treatment (rewards without the ad) has nothing to apply to; there is no rewarded
video to answer.

## Purchases

The store goes through `GooglePlayBillingExtension`: `RunnerJNILib.
CallExtensionFunction`. `qr_java.c` answers every extension with 0 or `""`, so the
store stays disconnected and a purchase cannot complete. It does not unlock
anything by itself, on purpose.

## The runner's Java side

From `classes.dex` (`DemoRenderer` and friends):

- `DemoGLSurfaceView`: GLES 2 context, `RunnerJNILib.initGLFuncs(1)`.
- `DemoRenderer`'s setup: `SetKeyValue(key, int, string)`: 0 tablet, 1 cache dir,
  2 language, 3 and 4 dpi, 5 OS version, 8 region. `qr_run.c` sends them; the
  language is the console's.
- `onDrawFrame`: `Startup(sourceDir, getFilesDir() + "/", package, SleepMargin,
  false)` once, then `Process(w, h, ax, ay, az, keypad, orientation, refreshRate)`
  every frame: 0 = the game ended, 2 = `game_restart()`. `canFlip()` false: Process
  again before presenting.
- Touch: `TouchEvent(action & 0xff, pointerId, x, y)`, 0 down, 1 up, 2 move.
- `onPause` / `onResume`: `Pause(0)` / `Resume(0)`.
- HTTP: `HttpGet`, `HttpPost`, `HttpRequest` run on a thread in Java; a failed
  connection ends in `HttpResultString("IOException", 404, id)`. `qr_java.c` gives
  the same answer at the start of the next frame.

## Gamepad

`GamepadHandler_API12` and `libyoyo.so`'s `AndroidGamepad*`:

- `onGamepadChange()` makes the runner call `EnumerateGamepadDevices`, which
  reports devices with `onGPDeviceAdded(id, name, desc, product, vendor, axes,
  hats, mask)`.
- **Careful:** `AndroidGamepadOnButtonDown` walks the device lists with no null
  check at the end. A key for an unknown device id crashes it, so nothing is sent
  before the device is reported (`g_added`).
- With no vendor and product, and a descriptor in no database row, the runner
  makes its default mapping (`GenerateDefaultMapping`): `a:b0, b:b1, x:b2, y:b3,
  back:b4, start:b6, leftstick:b7, rightstick:b8, leftshoulder:b9,
  rightshoulder:b10`, the hat as the D-pad, `a0`-`a5` as sticks and triggers.
- `bN` is the index in `g_AndroidKeyCode`, the Android key codes in that order.
- The table's D-pad-down entry reads 32, not 20, so the D-pad goes as the hat.
- `gp_select` is key 4 (`KEYCODE_BACK`). The runner drops a BACK whose previous key
  was `BUTTON_B`, a quirk of some controllers: after A, the first press of − can be
  lost.

## Sound

The runner's sound is OpenAL over Oboe, which falls back to OpenSL ES without
`libaaudio.so`. `source/opensles.c` is `onaftrilogy_nx`'s copy of the runtime's
file: it adds `SLVolumeItf`, which the runner's OpenAL output requires.

## Roadmap

**Blocked:** waiting for an APK without `libpairipcore.so` (above).

1. **The raw port**
   1. The repository, the launcher (Quadropus Rampage, hazevauks, its icon) and
      the GitHub Actions build. *(done)*
   2. Loading the libraries: imports, constructors. *(works on hardware)*
   3. The Java side: the frame loop, touch, gamepad, HTTP failures, extensions.
      *(written; `Startup` crashes first on this APK, so the rest is untested)*
   4. Graphics (GLES 2 on Mesa), audio, files and saves: from the hardware logs.
2. **Controls:** the game's own gamepad support, in its default layout. *(written,
   untested on hardware)*
3. **Features:** nothing to do for ads (above).

## Testing

Every build is tested on hardware: send `debug.log` and `crash.log` from
`sd:/switch/quadropusrampage_nx/`. Unhandled Java calls are logged once each, and
are the next to-do list.

## What never goes into the repository

The APK, the folder extracted from it, anything out of them, and the console's
logs (`.gitignore`). `tools/imports_needed.txt` holds imported symbol names only.
