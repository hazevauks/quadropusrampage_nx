/* qr_run.c -- plays the part of the game's Java: RunnerActivity, its
 * DemoGLSurfaceView and DemoRendererGL2.
 *
 *   DemoGLSurfaceView       an EGL context: OpenGL ES 2, the window surface
 *                           (here: libnx's default window, through the shared
 *                           EGL layer, gl_mesa.c); RunnerJNILib.initGLFuncs(1)
 *                           (the device has GLES 2)
 *   DemoRenderer's setup    RunnerJNILib.SetKeyValue: tablet or not, the cache
 *                           folder, the language, the dpi, the OS version, the
 *                           region
 *   DemoRenderer.onDrawFrame, state InitRunner
 *                           RunnerJNILib.Startup(sourceDir, getFilesDir()+"/",
 *                           package, SleepMargin, false): game.droid is read
 *                           here
 *   onDrawFrame, state Process
 *                           Process(w, h, accel x/y/z, keypad, orientation,
 *                           refresh rate) once a frame; 0: the game ended
 *                           (ExitApplication), 2: game_restart() (Startup
 *                           again); GLSurfaceView then presents the frame
 *   onPause / onResume      Pause(0) / Resume(0)
 *
 * The splash (RenderSplash: the APK's splash.png, drawn by the runner from a
 * texture the Java made) is skipped: the game starts at once.
 *
 * On Android the UI thread (input) and the GL thread (frames) run side by
 * side; here one thread does both, input first. MIT.
 */
#include <stdio.h>
#include <string.h>
#include <switch.h>
#include <sys/stat.h>

#include "dcr_boost.h"
#include "dcr_config.h"
#include "dcr_manifest.h"
#include "dcr_path.h"
#include "error.h"
#include "gl_layer.h"
#include "qr.h"
#include "rt_applet.h"
#include "rt_window.h"
#include "util.h"
#include "watchdog.h"

#define ENV g_jni_env
#define CLS qr_rjni_class()

/* The shared EGL layer (gl_mesa.c / gl_null.c), as plain C: both define
 * these with the same register-level signatures. */
typedef int32_t fEGLint;
void *b_eglGetDisplay(void *native);
unsigned b_eglInitialize(void *d, fEGLint *maj, fEGLint *min);
unsigned b_eglChooseConfig(void *d, const fEGLint *attrs, void **cfgs, fEGLint cap, fEGLint *num);
void *b_eglCreateWindowSurface(void *d, void *cfg, void *win, const fEGLint *attrs);
void *b_eglCreateContext(void *d, void *cfg, void *share, const fEGLint *attrs);
unsigned b_eglMakeCurrent(void *d, void *draw, void *read, void *ctx);
unsigned b_eglSwapInterval(void *d, fEGLint interval);
unsigned b_eglSwapBuffers(void *d, void *s);
unsigned b_eglDestroySurface(void *d, void *s);
unsigned b_eglDestroyContext(void *d, void *c);
unsigned b_eglTerminate(void *d);
fEGLint b_eglGetError(void);

#define EGL_NONE 0x3038
#define EGL_RED_SIZE 0x3024
#define EGL_GREEN_SIZE 0x3023
#define EGL_BLUE_SIZE 0x3022
#define EGL_ALPHA_SIZE 0x3021
#define EGL_DEPTH_SIZE 0x3025
#define EGL_SURFACE_TYPE 0x3033
#define EGL_WINDOW_BIT 0x0004
#define EGL_RENDERABLE_TYPE 0x3040
#define EGL_OPENGL_ES2_BIT 0x0004
#define EGL_CONTEXT_CLIENT_VERSION 0x3098
#define EGL_OPENGL_ES_API 0x30A0

static int g_w, g_h;
static void *g_dpy, *g_surf, *g_ctx;
static int g_started; /* Startup done: Process may run */
static const char *g_apk;
static char g_save[300];

/* For the watchdog: frames presented, and whether frames are expected. */
uint64_t dcr_boot_frames(void) { return dcr_gl_frames(); }

void qr_window(int *w, int *h) {
  *w = g_w;
  *h = g_h;
}

/* ---------------------------------------------------------------- EGL */
static void egl_up(void) {
  dcr_window_size(&g_w, &g_h);
  g_dpy = b_eglGetDisplay(NULL);
  fEGLint maj = 0, min = 0, n = 0;
  if (!g_dpy || !b_eglInitialize(g_dpy, &maj, &min))
    fatal_error("The graphics driver did not start (eglInitialize 0x%x).", (unsigned)b_eglGetError());
  unsigned (*bind_api)(unsigned) = (unsigned (*)(unsigned))dcr_gl_lookup("eglBindAPI");
  if (bind_api)
    bind_api(EGL_OPENGL_ES_API);
  /* DemoGLSurfaceView's chooser: ES 2, RGBA 8888, a 16-bit depth buffer */
  static const fEGLint cfg_attrs[] = {EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT, EGL_SURFACE_TYPE,
                                      EGL_WINDOW_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8,
                                      EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_DEPTH_SIZE, 16,
                                      EGL_NONE};
  void *cfg = NULL;
  if (!b_eglChooseConfig(g_dpy, cfg_attrs, &cfg, 1, &n) || n < 1)
    fatal_error("No OpenGL ES 2 window configuration (0x%x).", (unsigned)b_eglGetError());
  g_surf = b_eglCreateWindowSurface(g_dpy, cfg, nwindowGetDefault(), NULL);
  static const fEGLint ctx_attrs[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
  g_ctx = b_eglCreateContext(g_dpy, cfg, NULL, ctx_attrs);
  if (!g_surf || !g_ctx || !b_eglMakeCurrent(g_dpy, g_surf, g_surf, g_ctx))
    fatal_error("Could not create the OpenGL ES 2 context (surface %p, context %p, 0x%x).", g_surf, g_ctx,
                (unsigned)b_eglGetError());
  b_eglSwapInterval(g_dpy, 1);
  debugPrintf("[game] EGL %d.%d: OpenGL ES 2 on the window, %dx%d\n", (int)maj, (int)min, g_w, g_h);
}

static void egl_down(void) {
  if (!g_dpy)
    return;
  b_eglMakeCurrent(g_dpy, NULL, NULL, NULL);
  if (g_ctx)
    b_eglDestroyContext(g_dpy, g_ctx);
  if (g_surf)
    b_eglDestroySurface(g_dpy, g_surf);
  b_eglTerminate(g_dpy);
  g_dpy = g_surf = g_ctx = NULL;
}

/* --------------------------------------------------------- lifecycle */
/* The runtime's applet lifecycle (rt_applet.c) calls these from the frame
 * loop's rt_applet_poll(): RunnerActivity's onPause / onResume. */
void port_focus_lost(void) {
  qr_input_release();
  if (g_started)
    g_rn.Pause(ENV, CLS, 0);
}

void port_focus_gained(void) {
  if (g_started)
    g_rn.Resume(ENV, CLS, 0);
}

/* HOME and sleep freeze the whole process; what Android does around it is
 * onPause then onResume. */
void port_process_frozen(unsigned count) {
  debugPrintf("[game] the process was held (HOME menu or sleep; freeze %u)\n", count);
  port_focus_lost();
  port_focus_gained();
}

/* ---------------------------------------------------------------- run */
/* RunnerJNILib.SetKeyValue's keys, as libyoyo.so reads them. */
enum {
  KEY_TABLET = 0,   /* the int */
  KEY_CACHE = 1,    /* the string: getCacheDir() */
  KEY_LANGUAGE = 2, /* the string: Locale.getLanguage() */
  KEY_DPI_X = 3,    /* the int */
  KEY_DPI_Y = 4,    /* the int */
  KEY_OS = 5,       /* the int: SDK_INT; the string: RELEASE */
  KEY_REGION = 8,   /* the string: the country, or "zz" */
};

static void set_key(int key, int ival, const char *sval) {
  JObj *s = jni_str(sval);
  g_rn.SetKeyValue(ENV, CLS, key, ival, s);
  jni_release(s);
}

/* The console's language (set:sys: "en-US", "pt-BR", "ja", "zh-Hans"...) as
 * Locale would have it: "pt", and the country "BR" when the code names one. */
static void device_keys(void) {
  char lang[3] = "en", region[3] = "zz";
  u64 code = 0;
  if (R_SUCCEEDED(setInitialize())) {
    if (R_SUCCEEDED(setGetSystemLanguage(&code))) {
      char tag[9] = {0};
      memcpy(tag, &code, sizeof code);
      memcpy(lang, tag, 2);
      if (tag[2] == '-' && strlen(tag) == 5)
        memcpy(region, tag + 3, 2);
    }
    setExit();
  }
  char cache[320];
  snprintf(cache, sizeof cache, "%s/cache", dcr_game_root());
  mkdir(cache, 0777);
  const char *root = !strncmp(cache, "sdmc:", 5) ? cache + 5 : cache;
  debugPrintf("[game] language %s, region %s, cache %s\n", lang, region, root);
  set_key(KEY_TABLET, 0, "");
  set_key(KEY_CACHE, 0, root);
  set_key(KEY_LANGUAGE, 0, lang);
  set_key(KEY_DPI_X, 237, ""); /* the handheld's 6.2-inch 720p screen */
  set_key(KEY_DPI_Y, 237, "");
  set_key(KEY_OS, 28, "9");
  set_key(KEY_REGION, 0, region);
}

static void startup(void) {
  /* sourceDir, getFilesDir()+"/", the package: kept by the runner */
  JObj *apk = jni_str(g_apk), *save = jni_str(g_save),
       *pkg = jni_str(dcr_manifest_loaded() ? dcr_manifest_package() : PORT_PACKAGE);
  apk->immortal = save->immortal = pkg->immortal = 1;
  debugPrintf("[game] RunnerJNILib.Startup(%s, %s, %s, 0, false)\n", g_apk, g_save, jni_utf(pkg));
  log_flush_ring();
  g_rn.Startup(ENV, CLS, apk, save, pkg, 0, 0);
  g_started = 1;
  /* [display] fullscreen: the runner stretches the game's surface over the window.
   * It reads this flag for touch positions too, so they stay right. */
  uint8_t *keep_aspect = (uint8_t *)qr_runner_symbol("g_KeepAspectRatio");
  if (keep_aspect && dcr_config()->fullscreen)
    *keep_aspect = 0;
  debugPrintf("[game] Startup returned\n");
  log_flush_ring();
}

void qr_game_run(const char *apk) {
  g_apk = apk;
  /* the save folder, which the runner expects to exist (getFilesDir): under
   * the game folder, by the path rules' "<root>/..." */
  const char *root = dcr_game_root();
  if (!strncmp(root, "sdmc:", 5))
    root += 5;
  snprintf(g_save, sizeof g_save, "%s/save/", root);
  char dir[320];
  snprintf(dir, sizeof dir, "sdmc:%s", g_save);
  mkdir(dir, 0777);

  egl_up();
  qr_art_init();
  qr_java_init();
  qr_input_init();

  /* ---- DemoGLSurfaceView: the GL functions ---- */
  jint gl = g_rn.initGLFuncs(ENV, CLS, 1);
  debugPrintf("[game] initGLFuncs(1) -> %d\n", (int)gl);

  dcr_watchdog_start();
  device_keys();
  startup();
  qr_input_report_now();

  /* ---- onDrawFrame, and the UI thread's input, in turn ---- */
  u64 last_report = armGetSystemTick();
  int first = 1, ended = 0;
  unsigned long quiet_at = 0;
  while (!ended && !qr_exit_asked() && !rt_exit_requested() && appletMainLoop()) {
    rt_applet_poll(); /* focus, freezes: port_focus_lost/gained, port_process_frozen */
    if (!rt_focused()) {
      svcSleepThread(50000000ll);
      continue;
    }
    qr_input_poll();
    qr_http_pump();
    const jint ret = g_rn.Process(ENV, CLS, g_w, g_h, 0.0f, 0.0f, 0.0f, 0, 0, 60.0f);
    if (ret == 0) {
      debugPrintf("[game] RunnerJNILib.Process returned 0: the game ended\n");
      ended = 1;
    } else if (ret == 2) {
      debugPrintf("[game] RunnerJNILib.Process returned 2: restarting the runner\n");
      startup();
    }
    if (!g_rn.canFlip || g_rn.canFlip(ENV, CLS))
      b_eglSwapBuffers(g_dpy, g_surf);

    const unsigned long frames = (unsigned long)dcr_gl_frames();
    if (first && frames) {
      first = 0;
      dcr_boost_launch_end();
      debugPrintf("[game] first frame presented\n");
      quiet_at = frames + 180;
    }
    /* From ~3 s after the first picture the log goes to a RAM ring (util.c),
     * written out every 10 s and by the watchdog. */
    if (quiet_at && frames >= quiet_at) {
      quiet_at = 0;
      log_set_quiet(1);
    }
    const u64 now = armGetSystemTick();
    if (armTicksToNs(now - last_report) >= 10000000000ull) {
      last_report = now;
      debugPrintf("[game] %lu frames, %d Java objects\n", frames, jni_live_objects());
      dcr_boost_report();
      log_flush_ring();
    }
  }

  /* ---- onPause, onDestroy ---- */
  debugPrintf("[game] leaving (%s)\n", ended || qr_exit_asked() ? "the game ended" : "closed from the system");
  log_set_quiet(0);
  rt_applet_stop();
  if (g_started && rt_focused())
    g_rn.Pause(ENV, CLS, 0);
  egl_down();
  debugPrintf("[game] closed\n");
  log_flush_ring();
}
