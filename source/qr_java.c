/* qr_java.c -- the Java side of the GameMaker runner, as libyoyo.so sees it.
 *
 * The game's Java (RunnerActivity, DemoGLSurfaceView, DemoRenderer) does not
 * run here: qr_run.c does what the renderer did. What the runner calls back is
 * com.yoyogames.runner.RunnerJNILib's static methods (by GetStaticMethodID);
 * the ones answered below are those whose default (0, null, nothing) would be
 * wrong. Anything else it calls is logged once as unhandled by jni_core.c, and
 * gets the default -- that log is the to-do list. MIT.
 */
#include <stdio.h>
#include <string.h>

#include "dcr_manifest.h"
#include "qr.h"
#include "util.h"

#define S "Ljava/lang/String;"
#define H(fn) static jvalue fn(JObj *self, const jvalue *a, const JMethod *m)

static JObj *g_activity;
static void *g_rjni;
static volatile int g_exit;

void *qr_rjni_class(void) { return g_rjni; }
int qr_exit_asked(void) { return g_exit; }

/* ------------------------------------------------------------ RunnerJNILib */
/* DemoGLSurfaceView picks DemoRendererGL2 when the device has GLES 2. */
H(h_UsingGL2) { return jv_i(1); }

/* OsGetInfo: Build.* and System properties into a ds_map, made by the
 * runner's own CreateVersionDSMap (os_get_info()). A Switch, said as an
 * Android 9 device. */
H(h_OsGetInfo) {
  if (!g_rn.CreateVersionDSMap)
    return jv_i(-1);
  JObj *s[11] = {
      jni_str("9"),           jni_str("Switch"),  jni_str("nx"),    jni_str("Nintendo"),
      jni_str("armeabi-v7a"), jni_str("armeabi"), jni_str("nx"),    jni_str("nx"),
      jni_str("4.4.0"),       jni_str(""),        jni_str(dcr_manifest_loaded() ? dcr_manifest_version_name() : ""),
  };
  jint id = g_rn.CreateVersionDSMap(g_jni_env, g_rjni, 28, s[0], s[1], s[2], s[3], s[4], s[5], s[6], s[7],
                                    s[8], s[9], s[10], 0);
  for (int i = 0; i < 11; i++)
    jni_release(s[i]);
  return jv_i(id);
}

/* Settings.Secure ANDROID_ID: a fixed id (nothing here reaches a server). */
H(h_GetUDID) { return jv_l(jni_str("0123456789abcdef")); }

H(h_GetApplicationContext) { return jv_l(jni_retain(g_activity)); }

H(h_GetAssetManager) { return jv_l(jni_retain(qr_asset_manager())); }

/* show_message(): a dialog on Android; here the log. */
H(h_ShowMessage) {
  debugPrintf("[game] show_message: %s\n", jni_utf(a[0].l));
  return jv_none();
}

/* game_end(): RunnerActivity.finish() and System.exit. */
H(h_ExitApplication) {
  debugPrintf("[game] RunnerJNILib.ExitApplication\n");
  g_exit = 1;
  return jv_none();
}

H(h_OpenURL) {
  debugPrintf("[game] url_open(%s): not on the Switch\n", jni_utf(a[0].l));
  return jv_none();
}

H(h_EnumerateGamepadDevices) {
  qr_input_enumerate();
  return jv_none();
}

/* ------------------------------------------------------------ HTTP */
/* http_get / http_post_string / http_request: there is no network here. The
 * Java answers from its own thread, later: a request that fails to connect
 * ends in HttpResultString("IOException", 404, id) (RunnerJNILib$24.run). The
 * same answer, at the start of the next frame. */
#define HTTP_PENDING 32
static jint g_http_ids[HTTP_PENDING];
static volatile int g_http_n;

static void http_fail(int id, const char *url) {
  debugPrintf("[http] request %d (%s): no network\n", id, url);
  if (g_http_n < HTTP_PENDING)
    g_http_ids[g_http_n++] = id;
}

void qr_http_pump(void) {
  const int n = g_http_n;
  if (!n)
    return;
  g_http_n = 0;
  JObj *msg = jni_str("IOException");
  for (int i = 0; i < n; i++)
    g_rn.HttpResultString(g_jni_env, g_rjni, msg, 404, g_http_ids[i]);
  jni_release(msg);
}

H(h_HttpGet) {
  http_fail(a[1].i, jni_utf(a[0].l));
  return jv_none();
}
H(h_HttpPost) {
  http_fail(a[2].i, jni_utf(a[0].l));
  return jv_none();
}
H(h_HttpRequest) {
  http_fail(a[4].i, jni_utf(a[0].l));
  return jv_none();
}

/* ------------------------------------------------------------ extensions */
/* java.lang.Double: what a Java extension function returns for a real. */
static JObj *new_double(double d) {
  JObj *o = jni_new("java/lang/Double");
  memcpy(o->v, &d, sizeof d);
  return o;
}

H(h_doubleValue) {
  (void)a, (void)m;
  double d = 0;
  if (self)
    memcpy(&d, self->v, sizeof d);
  jvalue r;
  memset(&r, 0, sizeof r);
  r.d = d;
  return r;
}

/* The game's extensions are Google Play Billing, Google Play Services, its
 * clipboard and the account service's license token. Their Java does not run
 * here, and none of them has an answer that means success: reals are 0,
 * strings "". The store stays offline, purchases and sign-ins never complete.
 * Each function is logged once. */
static int returns_string(const char *fn) {
  static const char *const k[] = {"GetOriginalJson", "GetSignature", "QueryPurchases", "clipboard_get", "Sku_Get"};
  if (strstr(fn, "Micros"))
    return 0;
  for (unsigned i = 0; i < sizeof k / sizeof k[0]; i++)
    if (strstr(fn, k[i]))
      return 1;
  return 0;
}

static void log_extension(const char *cls, const char *fn) {
  static char seen[64][48];
  static int n;
  for (int i = 0; i < n; i++)
    if (!strcmp(seen[i], fn))
      return;
  if (n < 64)
    snprintf(seen[n++], sizeof seen[0], "%s", fn);
  debugPrintf("[ext] %s.%s: not on the Switch\n", cls, fn);
}

H(h_CallExtensionFunction) {
  const char *fn = jni_utf(a[1].l);
  log_extension(jni_utf(a[0].l), fn);
  return jv_l(returns_string(fn) ? jni_str("") : new_double(0));
}

/* ------------------------------------------------------------ Context */
H(h_getPackageName) {
  return jv_l(jni_str(dcr_manifest_loaded() && dcr_manifest_package()[0] ? dcr_manifest_package() : PORT_PACKAGE));
}

const JMethodDef jni_method_defs[] = {
    {QR_RJNI, "UsingGL2", "()I", h_UsingGL2},
    {QR_RJNI, "GetDefaultFrameBuffer", "()I", jni_h_zero},
    {QR_RJNI, "HasVsyncHandler", "()I", jni_h_zero},
    {QR_RJNI, "OsGetInfo", "()I", h_OsGetInfo},
    {QR_RJNI, "GetUDID", "()" S, h_GetUDID},
    {QR_RJNI, "GetApplicationContext", "()Landroid/content/Context;", h_GetApplicationContext},
    {QR_RJNI, "GetAssetManager", "()Ljava/lang/Object;", h_GetAssetManager},
    {QR_RJNI, "ShowMessage", "(" S ")V", h_ShowMessage},
    {QR_RJNI, "ExitApplication", "()V", h_ExitApplication},
    {QR_RJNI, "OpenURL", "(" S ")V", h_OpenURL},
    {QR_RJNI, "isNetworkConnected", "()Z", jni_h_false},
    {QR_RJNI, "CheckPermission", "(" S ")I", jni_h_zero}, /* PERMISSION_GRANTED */
    {QR_RJNI, "SetThreadPriority", "(I)V", jni_h_void},
    {QR_RJNI, "powersaveEnable", "(Z)V", jni_h_void},
    {QR_RJNI, "EnumerateGamepadDevices", "()V", h_EnumerateGamepadDevices},
    {QR_RJNI, "VirtualKeyboardGetStatus", "()Z", jni_h_false},
    {QR_RJNI, "AchievementLoginStatus", "()I", jni_h_zero},
    {QR_RJNI, "HttpGet", "(" S "I)V", h_HttpGet},
    {QR_RJNI, "HttpPost", "(" S S "I)V", h_HttpPost},
    {QR_RJNI, "HttpRequest", "(" S S S "[BI)V", h_HttpRequest},
    {QR_RJNI, "CallExtensionFunction", NULL, h_CallExtensionFunction},
    {"java/lang/Double", "doubleValue", "()D", h_doubleValue},
    {"android/content/Context", "getPackageName", "()" S, h_getPackageName},
    {NULL, NULL, NULL, NULL},
};

/* RunnerJNILib.ms_context: the activity (RunnerJNILib.Init(Context)). */
static jvalue f_ms_context(JObj *self, const JField *f) {
  (void)self, (void)f;
  return jv_l(jni_retain(g_activity));
}

/* android.os.Build: the runner reads MANUFACTURER after "Entering main loop"
 * and strupr()s it, to compare it with "AMAZON". The same device as
 * OsGetInfo's. */
#define BUILD "android/os/Build"
#define BUILD_VERSION "android/os/Build$VERSION"

const JFieldDef jni_field_defs[] = {
    {QR_RJNI, "ms_context", f_ms_context, 0, NULL},
    {BUILD, "MANUFACTURER", NULL, 0, "Nintendo"},
    {BUILD, "BRAND", NULL, 0, "Nintendo"},
    {BUILD, "MODEL", NULL, 0, "Switch"},
    {BUILD, "DEVICE", NULL, 0, "nx"},
    {BUILD, "PRODUCT", NULL, 0, "nx"},
    {BUILD, "BOARD", NULL, 0, "nx"},
    {BUILD, "HARDWARE", NULL, 0, "nx"},
    {BUILD, "CPU_ABI", NULL, 0, "armeabi-v7a"},
    {BUILD, "CPU_ABI2", NULL, 0, "armeabi"},
    {BUILD_VERSION, "SDK_INT", NULL, 28, NULL},
    {BUILD_VERSION, "RELEASE", NULL, 0, "9"},
    {NULL, NULL, NULL, 0, NULL},
};

const char *const jni_class_supers[][2] = {
    {"android/app/Activity", "android/view/ContextThemeWrapper"},
    {"android/view/ContextThemeWrapper", "android/content/ContextWrapper"},
    {"android/content/ContextWrapper", "android/content/Context"},
    {NULL, NULL},
};

/* The game's own dex has no optional classes the runner probes for. */
const char *const jni_missing_classes[] = {
    NULL,
};

void qr_java_init(void) {
  jni_init();
  g_activity = jni_singleton("android/app/Activity");
  g_rjni = jni_class(QR_RJNI)->obj;
  debugPrintf("[java] activity %p, RunnerJNILib %p\n", (void *)g_activity, g_rjni);
}
