# quadropusrampage_nx — port notes

Port of **Quadropus Rampage 100.0.28** (`com.bscotch.quadropus`, versionCode
100000028, armeabi-v7a) to Nintendo Switch on the
[android32](https://github.com/aks796/android32) runtime (submodule at
`runtime/`, commit `4b5e470`).

State: **plays on hardware**, handheld, with sound, the controller, the menus' pointer
and the picture in the bars. Released as 0.1.0; the pointer on the death screen went
into that release without a run on hardware. `docs/release-completion.md` has what
is left.

## The game

| | |
| --- | --- |
| Engine | GameMaker, compiled with YYC: the game's code is in `libyoyo.so`, ARM mode, 37,354 exported symbols |
| Native ABIs | armeabi-v7a, arm64-v8a, x86, x86_64 |
| Libraries (v7a) | `libyoyo.so` 24 MB, `libc++_shared.so`, `liboboe.so` (audio) |
| The APK | one file, 84 MB: `assets/game.droid` (20 MB, deflated), the music, `classes.dex`, the libraries |
| NDK | r21 |
| Orientation | landscape |

The APK has 64-bit libraries too. This port takes the 32-bit route on purpose:
it shares the android32 runtime and the loader with `onaftrilogy_nx`, the
closest port (the same engine).

## Why 100.0.28, not 100.0.41

100.0.41, the last release, carries `libpairipcore.so`, Google Play's integrity
layer (Play Automatic Protection), and cannot run on this port:

- `libyoyo.so` and `liboboe.so` name it in `DT_NEEDED` and import one symbol
  from it, `ExecuteProgram`. Its only user is a small stub added at `DT_INIT`.
- `.text` is plain, but the start of `g_RomDisk` (the runner's built-in textures,
  about 100 KB of it) is scrambled in the file. In 100.0.28 and in
  `onaftrilogy_nx`'s runner the same 494,980-byte table starts plain, with a count
  of 18. The game's code only hands it to `RomDisk::Init`, so the stub is the only
  thing placed to unseal it. (An entropy figure for a whole section hid this;
  per-block figures show it.)
- On hardware (2026-11-01): `RomDisk::Init` reads a negative count,
  `RomDisk::LoadTexture(15)` from `GraphicsPerf::Init` passes a null pointer, and
  `Graphics::CreateTextureFromFile` faults at +0xc8 reading the file's magic.

**Do not work through the protection:** no reversing or emulating it, no faking the
environment it checks, no restoring what it seals. The game's developer turned it
on. The port's APK role rejects any APK with that library (`PORT_APK_ROLES`), so a
protected build ends in a clear message, not a crash.

100.0.28 has none of it: no `libpairipcore.so`, no `DT_NEEDED` on it, no `DT_INIT`
stub, no `com.pairip` classes, and `g_RomDisk` plain. Its natives and imports are
the ones the port was written for.

## The account service's license check

`BS_OwnershipVerification_android` (Google's licensing service) has one caller,
`google_license_query_license`, reached only from `o_rumpus_login_menu`: a token
for signing in to the BSID account service. It does not gate the game. The port
answers it like every other extension: nothing that means success.

## Ads

There are none. The dex has no ad SDK, the game's code references none of the
runner's `ads_*` functions, and `IAdvertising` / `RunnerAdExt` are GameMaker's stock
classes. `button_store_adsmasher` is a store icon. So `dantheman_nx`'s treatment
(rewards without the ad) has nothing to apply to.

## Purchases

The store goes through the billing extension: `RunnerJNILib.CallExtensionFunction`.
`qr_java.c` answers every extension with 0 or `""`, so the store stays disconnected
and a purchase cannot complete. It does not unlock anything by itself, on purpose.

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

## The menus' pointer

The menus cannot be used with a controller as the game ships, and it is not the
port's input: the first run's log shows the gamepad found and mapped. The game has
its own pointer, `obj_cursor`, and every menu asks for it in its Create event
(`spawn_cursor`: main menu, store, pause, fortify, library, pets, masteries, skins,
character, game modes, the death screen). It moves with a stick and presses what is
under it (`instance_position`, then the button's alarm).

`spawn_cursor` makes it only if `check_current_gamepad()` says so, and that script
opens with: on iOS or Android, no gamepad. So the phones never get the pointer.

**Careful:** the menu asks once, in its Create event. Left to the runner's first
input update, the pad came a step too late for the first menu (hardware: no pointer
there, until coming back from a run). `qr_input_report_now()` reports it after
`Startup`, before the first `Process`, and runs that update (`GamepadUpdateM`) itself.

`qr_loader.c` patches the two comparisons with `os_android` in that script
(`mov r1, #4` at +0x1b0 and +0x5e0, one word each, after checking the code is
100.0.28's), so it runs the way it does on a console. `os_type` itself stays
Android everywhere else. The script's other callers (`obj_interface`, `obj_store`,
`o_mainmenu`, `obj_library`, `obj_masteries`, `obj_patchnotes`) now see a gamepad
too.

The death screen has a second gate: `obj_dead`'s Create event says `if (!mobile())
spawn_cursor()`, the only one of `spawn_cursor`'s 13 callers with that test. The
branch over the call (+0x2d4) becomes a nop.

**Open: the pointer shows under the menus.** `obj_cursor_Create_0` already sets depth
-1,000,000, so depth cannot help: it has only the automatic sprite draw (Draw), and the
menus are in Draw GUI, which comes later. It needs drawing in the GUI layer, or over the
frame from the present hook at its position.

## Full screen

`[display] fullscreen` (on by default) writes 0 to `g_KeepAspectRatio` after `Startup`:
the runner stretches the surface over the window, and its touch conversion reads the
same flag. Off, the proportions and the picture below come back.

## The picture in the bars

`RenderSurface_AspectAdjusted` (from `Draw_Room`, with `g_KeepAspectRatio`) draws the
application surface as a stretched quad, as large as it fits and centred: not a
viewport, so a wrapped `glViewport` would not see the bars. `qr_art.c` does the same
arithmetic on `g_ApplicationWidth` / `g_ApplicationHeight` every frame and, from the
present hook, fills the side bars from `art/sides.rgb`. All GL state it touches is
saved and put back, as in `dantheman_nx`'s `dtm_splash.c`. The log's `[art]` line
gives the sizes whenever they change.

The picture is 960x1080 RGB: the edges of a 1920x1080 picture, a quarter of its width
from each side, next to each other. The source was 597x335: its two sides went through
Real-ESRGAN (`realesrgan-ncnn-py`) on the PC, then Lanczos to 1920x1080 and the crop.
Only the result is in the repository.

## Gamepad

`GamepadHandler_API12` and `libyoyo.so`'s `AndroidGamepad*`; found and mapped on
hardware:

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

1. **The raw port**
   1. The repository, the launcher (Quadropus Rampage, hazevauks, its icon) and
      the GitHub Actions build. *(done)*
   2. Loading the libraries: imports, constructors. *(done)*
   3. The Java side: the frame loop, touch, gamepad, HTTP failures, extensions.
      *(done)*
   4. Graphics (GLES 2 on Mesa), audio, files and saves. *(played on hardware)*
2. **Controls:** the game's own gamepad support, in its default layout; the game's
   own pointer in the menus. *(done; on the death screen, untested)*
3. **Features:** nothing to do for ads (above); the picture in the bars. *(done)*

## Testing

Every build is tested on hardware: send `debug.log` and `crash.log` from
`sd:/switch/quadropusrampage_nx/`. Unhandled Java calls are logged once each, and
are the next to-do list.

## What never goes into the repository

The APK, the folder extracted from it, anything out of them, and the console's
logs (`.gitignore`). `tools/imports_needed.txt` holds imported symbol names only.
