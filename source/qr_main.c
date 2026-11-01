/* qr_main.c -- Quadropus Rampage's part of the boot: the runtime's main()
 * (runtime/source/main.c) does the rest -- the log, config.ini, the NRO
 * self-update, the APK found by what it holds -- and calls these.
 *
 * The first launch (runtime/source/dcr_setup.c, from the plan below):
 * libc++_shared.so, liboboe.so and libyoyo.so out of lib/armeabi-v7a/, then
 * classes.txt (the Java classes the APK defines, which jni_core.c answers
 * FindClass with). game.droid stays in the APK: the runner reads it from
 * there. The bar, in permille:
 *     0- 200  (the APK found and checked: the runtime's main())
 *   200- 800  the libraries unpacked (by bytes written)
 *   800- 950  the Java class list
 *        1000 the game starts
 * MIT.
 */
#include "dcr_path.h"
#include "dcr_setup.h"
#include "error.h"
#include "qr.h"
#include "rt_boot.h"

static const char *const k_libs[] = {"libc++_shared.so", "liboboe.so", "libyoyo.so"};

const RtSetupPlan port_setup_plan = {
    .libs = k_libs,
    .nlibs = 3,
    .libs_what = "Unpacking the game's engine",
    .apk_requirement = "This port needs Quadropus Rampage 100.0.28 for 32-bit ARM\n"
                       "(armeabi-v7a): use the APK of your own copy.",
    .libs_p0 = 200,
    .libs_p1 = 800,
    .classes_p0 = 800,
    .classes_p1 = 950,
};

const char *port_apk_help(void) {
  return "Copy the APK of your own copy of Quadropus Rampage 100.0.28 into\n"
         "/switch/" PORT_NAME " (one file with the armeabi-v7a libraries, any name\n"
         "ending in .apk). Builds with Google Play's protection do not run here.";
}

static const char *g_apk;

/* From the APK to the runner's first code: the libraries (again when the
 * APK changed), then loaded, relocated, resolved against the shims and each
 * other, and mapped as code. */
int port_load(const char *apk) {
  g_apk = apk;
  dcr_setup_from_apk(apk);
  qr_assets_init(apk);
  if (qr_load_runner() != 0)
    fatal_error("Could not load the game's engine from the APK.\n\n"
                "It is unpacked on launch (lib/armeabi-v7a/): delete libyoyo.so and\n"
                ".setup in %s to unpack it again. See debug.log.",
                dcr_game_root());
  return 0;
}

/* System.loadLibrary("yoyo") (RunnerJNILib's static initialiser): the
 * libraries' constructors; then the activity and its renderer. */
void port_run(void) {
  qr_run_constructors();
  qr_game_run(g_apk);
}
