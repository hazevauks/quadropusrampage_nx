/* qr_main.c -- Quadropus Rampage's part of the boot: the runtime's main()
 * (runtime/source/main.c) does the rest -- the log, config.ini, the NRO
 * self-update, the APKs found by what they hold -- and calls these.
 *
 * The first launch (runtime/source/dcr_setup.c, from the plan below):
 * libc++_shared.so, liboboe.so and libyoyo.so out of lib/armeabi-v7a/ of the
 * split APK (or of base.apk, when one merged APK holds everything), then
 * classes.txt (the Java classes base.apk defines, which jni_core.c answers
 * FindClass with). game.droid stays in base.apk: the runner reads it from
 * there. The bar, in permille:
 *     0- 200  (the APKs found and checked: the runtime's main())
 *   200- 800  the libraries unpacked (by bytes written)
 *   800- 950  the Java class list
 *        1000 the game starts
 *
 * The other library in the APK, libpairipcore.so (Google Play's integrity
 * layer), is never unpacked or loaded; see NOTES.md. MIT.
 */
#include <stdio.h>
#include <string.h>

#include "dcr_path.h"
#include "dcr_setup.h"
#include "error.h"
#include "qr.h"
#include "rt_boot.h"
#include "util.h"

static const struct {
  const char *name;
  int p0, p1;
} k_libs[] = {
    {"libc++_shared.so", 200, 220},
    {"liboboe.so", 220, 240},
    {"libyoyo.so", 240, 800},
};

const char *port_apk_help(void) {
  return "Copy base.apk and split_config.armeabi_v7a.apk of your own copy of\n"
         "Quadropus Rampage into /switch/" PORT_NAME " (a .apkm is a zip that holds\n"
         "them). Any file names ending in .apk work.";
}

static void unpack_lib(mz_zip_archive *zip, const char *from, unsigned i) {
  const char *lib = k_libs[i].name;
  char arc[96], dst[512];
  snprintf(arc, sizeof arc, PORT_ABI_DIR "%s", lib);
  rt_root_path(dst, sizeof dst, lib);
  const int idx = mz_zip_reader_locate_file(zip, arc, NULL, 0);
  mz_zip_archive_file_stat st;
  if (idx < 0 || !mz_zip_reader_file_stat(zip, (mz_uint)idx, &st))
    fatal_error("%s has no %s.\n\n%s", from, arc, port_apk_help());
  unsigned long crc, size;
  if (rt_setup_stamp_get(lib, &crc, &size) && crc == st.m_crc32 && size == st.m_uncomp_size &&
      rt_file_size(dst) == (long)st.m_uncomp_size)
    return;
  if (rt_setup_extract_entry(zip, idx, dst, "Unpacking the game's engine", k_libs[i].p0, k_libs[i].p1) != 0)
    fatal_error("Could not unpack %s from %s (see debug.log).", lib, from);
  rt_setup_stamp_set(lib, st.m_crc32, (unsigned long)st.m_uncomp_size);
}

/* The libraries, from the APK that holds them: ctx->apk is base.apk. */
static void step_libs(RtSetupCtx *ctx) {
  if (mz_zip_reader_locate_file(ctx->apk, PORT_ABI_DIR "libyoyo.so", NULL, 0) >= 0) {
    for (unsigned i = 0; i < sizeof k_libs / sizeof k_libs[0]; i++)
      unpack_lib(ctx->apk, ctx->apk_path, i);
    return;
  }
  const char *from = dcr_apk_role_path(QR_ROLE_LIBS);
  mz_zip_archive split;
  memset(&split, 0, sizeof split);
  if (!from[0])
    fatal_error("%s has no 32-bit libraries, and split_config.armeabi_v7a.apk is not here.\n\n%s",
                ctx->apk_path, port_apk_help());
  if (!mz_zip_reader_init_file(&split, from, 0))
    fatal_error("%s is unreadable.\n\n%s", from, port_apk_help());
  for (unsigned i = 0; i < sizeof k_libs / sizeof k_libs[0]; i++)
    unpack_lib(&split, from, i);
  mz_zip_reader_end(&split);
}

static const RtSetupStep k_steps[] = {
    {"the libraries", RT_STEP_BEFORE_LIBS, 200, 800, step_libs},
};

const RtSetupPlan port_setup_plan = {
    .classes_p0 = 800,
    .classes_p1 = 950,
    .steps = k_steps,
    .nsteps = 1,
};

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
