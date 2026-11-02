/* qr.h -- Quadropus Rampage's own declarations: the GameMaker runner's natives
 * and the parts of the port that share them. MIT.
 */
#ifndef QR_H
#define QR_H

#include <stdint.h>

#include "jni.h"
#include "rt_settings.h"

/* ---------------------------------------------------------- the runner */
/* com.yoyogames.runner.RunnerJNILib's natives, as libyoyo.so exports them
 * (qr_loader.c binds them). Every one takes the JNIEnv and the class first. */
typedef struct QrNatives {
  void (*Startup)(void *env, void *cls, void *apk, void *save_dir, void *package, jint sleep_margin,
                  jboolean dynamic_assets);
  jint (*Process)(void *env, void *cls, jint w, jint h, jfloat ax, jfloat ay, jfloat az, jint keypad,
                  jint orientation, jfloat refresh_rate);
  jint (*initGLFuncs)(void *env, void *cls, jint gl2);
  jboolean (*canFlip)(void *env, void *cls);
  void (*TouchEvent)(void *env, void *cls, jint type, jint id, jfloat x, jfloat y);
  void (*Pause)(void *env, void *cls, jint arg);
  void (*Resume)(void *env, void *cls, jint arg);
  void (*SetKeyValue)(void *env, void *cls, jint key, jint ival, void *sval);
  jint (*CreateVersionDSMap)(void *env, void *cls, jint sdk, void *release, void *model, void *device,
                             void *manufacturer, void *abi, void *abi2, void *bootloader, void *board,
                             void *os_version, void *region, void *version_name, jboolean keyboard);
  void (*HttpResultString)(void *env, void *cls, void *result, jint status, jint id);
  void (*onGPDeviceAdded)(void *env, void *cls, jint id, void *name, void *desc, jint product, jint vendor,
                          jint axes, jint hats, jint button_mask);
  void (*onGPKeyDown)(void *env, void *cls, jint id, jint keycode);
  void (*onGPKeyUp)(void *env, void *cls, jint id, jint keycode);
  void (*onGPNativeAxis)(void *env, void *cls, jint id, jint axis, jfloat value);
  void (*onGPNativeHat)(void *env, void *cls, jint id, jint hat, jfloat x, jfloat y);
} QrNatives;

extern QrNatives g_rn;

int qr_load_runner(void);         /* qr_loader.c */
void qr_run_constructors(void);
uintptr_t qr_runner_symbol(const char *name); /* an export's address, 0 if none */

/* ---------------------------------------------------------- the Java side */
#define QR_RJNI "com/yoyogames/runner/RunnerJNILib"
void qr_java_init(void);          /* qr_java.c */
void *qr_rjni_class(void);        /* RunnerJNILib's class object: the natives' jclass */
int qr_exit_asked(void);          /* RunnerJNILib.ExitApplication was called */
void qr_http_pump(void);          /* answers the HTTP requests of the last frame */

/* ---------------------------------------------------------- assets */
/* The base APK's assets/ as the NDK's AAssetManager shows them (qr_assets.c). */
void qr_assets_init(const char *apk);
JObj *qr_asset_manager(void);     /* the android.content.res.AssetManager object */

/* ---------------------------------------------------------- input */
void qr_input_init(void);         /* qr_input.c */
void qr_input_poll(void);         /* once a frame, before the runner's Process */
void qr_input_release(void);      /* the focus is lost: every button and finger up */
void qr_input_enumerate(void);    /* RunnerJNILib.EnumerateGamepadDevices */
void qr_input_report_now(void);   /* after Startup, before the first Process */

/* ---------------------------------------------------------- the game loop */
void qr_game_run(const char *apk); /* qr_run.c */
void qr_window(int *w, int *h);
void qr_art_init(void);            /* qr_art.c: the picture in the bars */

#endif /* QR_H */
