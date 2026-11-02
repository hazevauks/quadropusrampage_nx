/* qr_input.c -- the controllers and the touch screen, as the game's Java
 * handed them to the runner.
 *
 * On Android:
 *   touch     DemoGLSurfaceView.onTouchEvent: TouchEvent(action, pointer id,
 *             x, y) per pointer, 0 down, 1 up, 2 move
 *   gamepads  GamepadHandler_API12: PollInputDevices reports each device with
 *             onGPDeviceAdded(id, name, descriptor, product, vendor, axes,
 *             hats, button mask); its buttons arrive as onGPKeyDown / Up with
 *             their Android key codes, its sticks and triggers as
 *             onGPNativeAxis (-1..1, in the order of the device's axis
 *             numbers), the D-pad as onGPNativeHat (-1..1, y down)
 *
 * The Joy-Cons on the console and the first controller are one device. It is
 * no gamepad the runner's database lists, so the runner makes its default
 * mapping from what the device says it has (AndroidGPDevice::
 * GenerateDefaultMapping): the standard Android layout, every button the game
 * knows. The face buttons go by position, as on Android, which puts the
 * game's gp_face1 on B: [controls] swap_a_b in config.ini swaps A and B.
 * Here one thread does it all, before the frame's Process (qr_run.c). MIT.
 */
#include <math.h>
#include <string.h>
#include <switch.h>

#include "dcr_config.h"
#include "qr.h"
#include "rt_pad.h"
#include "util.h"

#define ENV g_jni_env
#define CLS qr_rjni_class()

enum { GP_ID = 1, AXES = 6 };

/* android.view.KeyEvent */
enum {
  AK_BACK = 4,
  AK_BUTTON_A = 96,
  AK_BUTTON_B = 97,
  AK_BUTTON_X = 99,
  AK_BUTTON_Y = 100,
  AK_BUTTON_L1 = 102,
  AK_BUTTON_R1 = 103,
  AK_BUTTON_THUMBL = 106,
  AK_BUTTON_THUMBR = 107,
  AK_BUTTON_START = 108,
};

static const struct {
  u64 button;
  int code;
} k_keys[] = {
    {HidNpadButton_B, AK_BUTTON_A},      {HidNpadButton_A, AK_BUTTON_B},
    {HidNpadButton_Y, AK_BUTTON_X},      {HidNpadButton_X, AK_BUTTON_Y},
    {HidNpadButton_L, AK_BUTTON_L1},     {HidNpadButton_R, AK_BUTTON_R1},
    {HidNpadButton_StickL, AK_BUTTON_THUMBL}, {HidNpadButton_StickR, AK_BUTTON_THUMBR},
    {HidNpadButton_Plus, AK_BUTTON_START},    {HidNpadButton_Minus, AK_BACK},
};

/* GamepadHandler_API19.GetButtonMask: bit i is g_AndroidKeyCode[i] (libyoyo.so)
 * being on the device: A B X Y BACK, not MODE, START THUMBL THUMBR L1 R1. The
 * D-pad is the hat, the triggers are axes 4 and 5. */
#define GP_BUTTON_MASK 0x7DF

/* A trigger is an axis at rest at -1 (min 0, range 1, as the Java scales it). */
#define TRIGGER(on) ((on) ? 1.0f : -1.0f)

static PadState g_pads[2]; /* the first slot, the Joy-Cons on the console */
static int g_added;        /* the runner knows the device: its events may go */
static u64 g_held;
static float g_axes[AXES];
static float g_hat_x, g_hat_y;

/* ------------------------------------------------------------- touch */
/* The touch screen, as MotionEvents: a pointer per finger, its id the
 * finger's (small numbers, as Android's). The screen is 1280x720 whatever
 * the rendering size: scaled to the surface. */
#define TOUCH_MAX 10
static struct {
  int down;
  u32 finger;
  float x, y;
} g_touch[TOUCH_MAX];

static void touch_poll(void) {
  int w, h;
  qr_window(&w, &h);
  HidTouchScreenState st = {0};
  const int have = hidGetTouchScreenStates(&st, 1) ? 1 : 0;
  int seen[TOUCH_MAX] = {0};
  const float sx = (float)w / 1280.0f, sy = (float)h / 720.0f;
  for (int i = 0; have && i < st.count && i < TOUCH_MAX; i++) {
    const HidTouchState *t = &st.touches[i];
    const float x = (float)t->x * sx, y = (float)t->y * sy;
    int slot = -1;
    for (int k = 0; k < TOUCH_MAX; k++)
      if (g_touch[k].down && g_touch[k].finger == t->finger_id)
        slot = k;
    if (slot < 0) {
      for (int k = 0; k < TOUCH_MAX && slot < 0; k++)
        if (!g_touch[k].down)
          slot = k;
      if (slot < 0)
        continue;
      g_touch[slot].down = 1;
      g_touch[slot].finger = t->finger_id;
      g_touch[slot].x = x;
      g_touch[slot].y = y;
      g_rn.TouchEvent(ENV, CLS, 0, slot, x, y);
    } else if (x != g_touch[slot].x || y != g_touch[slot].y) {
      g_touch[slot].x = x;
      g_touch[slot].y = y;
      g_rn.TouchEvent(ENV, CLS, 2, slot, x, y);
    }
    seen[slot] = 1;
  }
  for (int k = 0; k < TOUCH_MAX; k++)
    if (g_touch[k].down && !seen[k]) {
      g_touch[k].down = 0;
      g_rn.TouchEvent(ENV, CLS, 1, k, g_touch[k].x, g_touch[k].y);
    }
}

/* -------------------------------------------------------------- pads */
static void send_axis(int axis, float v) {
  if (v != g_axes[axis]) {
    g_axes[axis] = v;
    g_rn.onGPNativeAxis(ENV, CLS, GP_ID, axis, v);
  }
}

static void send_hat(float x, float y) {
  if (x != g_hat_x || y != g_hat_y) {
    g_hat_x = x;
    g_hat_y = y;
    g_rn.onGPNativeHat(ENV, CLS, GP_ID, 0, x, y);
  }
}

static void send_buttons(u64 buttons) {
  const u64 changed = buttons ^ g_held;
  for (unsigned i = 0; changed && i < sizeof k_keys / sizeof k_keys[0]; i++)
    if (changed & k_keys[i].button) {
      if (buttons & k_keys[i].button)
        g_rn.onGPKeyDown(ENV, CLS, GP_ID, k_keys[i].code);
      else
        g_rn.onGPKeyUp(ENV, CLS, GP_ID, k_keys[i].code);
    }
  g_held = buttons;
}

/* The device as RunnerJNILib.EnumerateGamepadDevices reports it, once: it never
 * goes away (the console always has a pad, or will). No vendor and product, and
 * a descriptor in no row of the runner's database: the default mapping. */
void qr_input_enumerate(void) {
  if (g_added)
    return;
  JObj *name = jni_str("Nintendo Switch Controller"), *desc = jni_str("nintendo-switch-pad");
  g_rn.onGPDeviceAdded(ENV, CLS, GP_ID, name, desc, 0, 0, AXES, 1, GP_BUTTON_MASK);
  jni_release(name);
  jni_release(desc);
  g_added = 1;
  /* NAN: the first poll sends every axis, the triggers at rest above all. */
  for (int i = 0; i < AXES; i++)
    g_axes[i] = NAN;
  debugPrintf("[input] the gamepad reported to the runner\n");
}

/* On Android the Java has the devices reported when the activity starts, and
 * the runner takes them in at its next input update. The game asks for the menu's
 * pointer once, when the menu is created, and left to the first step the pad came
 * a step too late for the first menu. So it goes in now, before any step: the
 * report, then that same update. */
void qr_input_report_now(void) {
  qr_input_enumerate();
  void (*update)(void) = (void (*)(void))qr_runner_symbol("_Z14GamepadUpdateMv");
  if (update)
    update();
  else
    debugPrintf("[input] no GamepadUpdateM in this runner: the pad comes at its first step\n");
}

void qr_input_init(void) {
  rt_pad_setup(1, 1);
  rt_pad_slot(&g_pads[0], 0);
  rt_pad_slot(&g_pads[1], RT_PAD_HANDHELD);
  hidInitializeTouchScreen();
}

void qr_input_poll(void) {
  touch_poll();
  u64 buttons = 0;
  float best[4] = {0, 0, 0, 0};
  for (int i = 0; i < 2; i++) {
    padUpdate(&g_pads[i]);
    if (!padIsConnected(&g_pads[i]))
      continue;
    float sticks[4];
    buttons |= rt_pad_read(&g_pads[i], sticks);
    for (int s = 0; s < 2; s++) {
      const float *v = &sticks[s * 2];
      if (v[0] * v[0] + v[1] * v[1] > best[s * 2] * best[s * 2] + best[s * 2 + 1] * best[s * 2 + 1])
        best[s * 2] = v[0], best[s * 2 + 1] = v[1];
    }
  }
  if (!g_added)
    return;
  if (dcr_config()->swap_ab) {
    const u64 ab = buttons & (HidNpadButton_A | HidNpadButton_B);
    if (ab == HidNpadButton_A || ab == HidNpadButton_B)
      buttons ^= HidNpadButton_A | HidNpadButton_B;
  }
  send_buttons(buttons);
  /* AXIS_X, Y, Z, RZ, LTRIGGER, RTRIGGER: y is down on Android */
  send_axis(0, best[0]);
  send_axis(1, -best[1]);
  send_axis(2, best[2]);
  send_axis(3, -best[3]);
  send_axis(4, TRIGGER(buttons & HidNpadButton_ZL));
  send_axis(5, TRIGGER(buttons & HidNpadButton_ZR));
  send_hat(buttons & HidNpadButton_Right ? 1.0f : buttons & HidNpadButton_Left ? -1.0f : 0.0f,
           buttons & HidNpadButton_Down ? 1.0f : buttons & HidNpadButton_Up ? -1.0f : 0.0f);
}

/* Every finger and button up (focus lost: Android cancels the gesture). */
void qr_input_release(void) {
  for (int k = 0; k < TOUCH_MAX; k++)
    if (g_touch[k].down) {
      g_touch[k].down = 0;
      g_rn.TouchEvent(ENV, CLS, 1, k, g_touch[k].x, g_touch[k].y);
    }
  if (!g_added)
    return;
  send_buttons(0);
  for (int i = 0; i < 4; i++)
    send_axis(i, 0.0f);
  send_axis(4, TRIGGER(0));
  send_axis(5, TRIGGER(0));
  send_hat(0.0f, 0.0f);
}
