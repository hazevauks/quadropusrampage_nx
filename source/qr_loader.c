/* qr_loader.c -- loading the GameMaker runner: libc++_shared.so, liboboe.so and
 * libyoyo.so, in the order Android's loader would (each library's DT_NEEDED
 * first).
 *
 * libyoyo.so is the YoYo runner with the game compiled into it (YYC), ARM mode,
 * GLES 2 found at run time (dlopen libGLESv2.so + dlsym: no gl* imports), its
 * sound through Oboe (which takes OpenSL ES when libaaudio.so is not there).
 * Its C++ runtime is libc++_shared.so's, and its imports of it are bound to
 * that module's exports (so_resolve's step 3). The modules are all loaded
 * before any is resolved, so each sees the others' exports; then each is
 * sealed as code (RX text, RW data) before anything in it runs.
 *
 * The natives (Java_com_yoyogames_runner_RunnerJNILib_*) are exported by name:
 * the Java binds them lazily (no JNI_OnLoad, no RegisterNatives). They are
 * looked up once into g_rn. MIT.
 */
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <switch.h>

#include "dcr_path.h"
#include "imports.h"
#include "qr.h"
#include "so_util.h"
#include "util.h"

QrNatives g_rn;

static so_module g_mods[3];
static int g_nmods;

static const struct {
  const char *name;
  size_t off;
  int required;
} k_natives[] = {
#define NAT(n, req) {#n, offsetof(QrNatives, n), req}
    NAT(Startup, 1),          NAT(Process, 1),         NAT(initGLFuncs, 1),
    NAT(canFlip, 0),          NAT(TouchEvent, 1),      NAT(Pause, 1),
    NAT(Resume, 1),           NAT(SetKeyValue, 1),     NAT(CreateVersionDSMap, 0),
    NAT(HttpResultString, 1), NAT(onGamepadChange, 1), NAT(onGPDeviceAdded, 1),
    NAT(onGPKeyDown, 1),      NAT(onGPKeyUp, 1),       NAT(onGPNativeAxis, 1),
    NAT(onGPNativeHat, 1),
#undef NAT
};

static so_module *runner(void) { return g_nmods ? &g_mods[g_nmods - 1] : NULL; }

static int bind_natives(void) {
  int missing = 0;
  char sym[96];
  for (unsigned i = 0; i < sizeof k_natives / sizeof k_natives[0]; i++) {
    snprintf(sym, sizeof sym, "Java_com_yoyogames_runner_RunnerJNILib_%s", k_natives[i].name);
    uintptr_t a = so_try_find_addr_rx(runner(), sym);
    memcpy((uint8_t *)&g_rn + k_natives[i].off, &a, sizeof a); /* a function pointer's slot */
    if (!a) {
      debugPrintf("[boot] %s native %s%s\n", k_natives[i].required ? "MISSING" : "no", sym,
                  k_natives[i].required ? "" : " (optional)");
      missing += k_natives[i].required;
    }
  }
  return missing;
}

uintptr_t qr_runner_symbol(const char *name) { return so_try_find_addr_rx(runner(), name); }

/* The game's own pointer for the menus (obj_cursor, from spawn_cursor: a stick
 * moves it, a button presses what is under it) works on every platform but the
 * phones: check_current_gamepad opens with "os_type is iOS or Android: no
 * gamepad", and tests for Android once more further on. Here both comparisons
 * for Android (mov r1, #4, before YYRValue == int) ask for a platform that does
 * not exist, so the script goes the way it goes on a console. Only where the
 * code is 100.0.28's. */
static void native_cursor_on(void) {
  static const unsigned k_at[] = {0x1b0, 0x5e0};
  static const uint32_t k_was = 0xe3a01004, k_now = 0xe3a010ff;
  const uintptr_t fn = qr_runner_symbol("_Z32gml_Script_check_current_gamepadP9CInstanceS0_R8YYRValueiPPS1_");
  for (unsigned i = 0; fn && i < sizeof k_at / sizeof k_at[0]; i++)
    if (*(const uint32_t *)(fn + k_at[i]) != k_was) {
      debugPrintf("[boot] check_current_gamepad is not the code this port knows: no pointer in the menus\n");
      return;
    }
  if (!fn) {
    debugPrintf("[boot] no check_current_gamepad in this runner: no pointer in the menus\n");
    return;
  }
  for (unsigned i = 0; i < sizeof k_at / sizeof k_at[0]; i++)
    so_patch_code((void *)(fn + k_at[i]), &k_now, sizeof k_now);
  debugPrintf("[boot] the game's pointer for the menus is on\n");
}

static int load_one(const char *lib) {
  char path[512];
  snprintf(path, sizeof path, "%s/%s", dcr_game_root(), lib);
  so_module *m = &g_mods[g_nmods];
  int rc = so_load(m, path, NULL, PORT_SO_REGION_BYTES);
  if (rc < 0) {
    const char *why = rc == -1 ? "cannot open it, or it is not a 32-bit ARM ELF"
                    : rc == -2 ? "out of memory"
                    : rc == -3 ? "larger than PORT_SO_REGION_BYTES"
                    : rc == -4 ? "too many program headers" : "?";
    debugPrintf("[boot] so_load(%s) failed rc=%d: %s\n", path, rc, why);
    return -1;
  }
  so_relocate(m);
  g_nmods++;
  return 0;
}

int qr_load_runner(void) {
  if (load_one("libc++_shared.so") || load_one("liboboe.so") || load_one("libyoyo.so"))
    return -1;
  for (int i = 0; i < g_nmods; i++) {
    so_module *m = &g_mods[i];
    int missing = so_resolve(m, dcr_imports, dcr_imports_count, 1);
    so_fix_kuser_helpers(m);
    debugPrintf("[boot] %s %u KB  staged %p -> %p  (%d unresolved imports)\n", m->base_name,
                (unsigned)(m->load_size >> 10), m->load_base, m->load_virtbase, missing);
  }
  for (int i = 0; i < g_nmods; i++) {
    so_finalize(&g_mods[i]);
    so_flush_caches(&g_mods[i]);
  }
  if (bind_natives()) {
    debugPrintf("[boot] libyoyo.so is not the GameMaker runner this port knows\n");
    return -2;
  }
  native_cursor_on();
  debugPrintf("[boot] GameMaker runner mapped at %p (%d modules)\n", runner()->load_virtbase, g_nmods);
  return 0;
}

/* System.loadLibrary("yoyo"): Android runs each library's constructors as
 * it loads it, the needed ones first (libc++'s locale and streams, Oboe's,
 * the runner's statics). */
void qr_run_constructors(void) {
  for (int i = 0; i < g_nmods; i++) {
    so_execute_init_array(&g_mods[i]);
    debugPrintf("[boot] %s constructors done\n", g_mods[i].base_name);
  }
}
