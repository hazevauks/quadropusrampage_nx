/* dcr_config.c -- Quadropus Rampage's settings: config.ini's options, on the
 * runtime's INI engine (runtime/source/rt_cfg.c).
 *
 * Written whole on the first start; options a newer build adds are appended
 * ("# Added by build ..."). Read once at start-up: changes apply the next
 * time the game starts. MIT.
 */
#include <switch.h>

#include "dcr_config.h"
#include "rt_cfg.h"
#include "util.h"

static DcrConfig g_cfg = {
    .res_w = 1280,
    .res_h = 720,
    .fullscreen = 1,
    .boost = 1,
};

const DcrConfig *dcr_config(void) { return &g_cfg; }

static const CfgOpt k_opts[] = {
    CFG_ROW_RESOLUTION("auto",
                       "Rendering resolution: 720, 1080 or auto (1080 if docked when the game\n"
                       "# starts). The game scales its own picture to it."),
    {"display", "fullscreen", "true",
     "Stretch the game over the whole screen. Off: its own proportions, with a\n"
     "# picture in the bars at the sides.",
     CFG_BOOL, NULL, &g_cfg.fullscreen, 0, 0, 0, 0},
    CFG_ROW_SWAP_AB("Swap A and B. Off, the face buttons go by position, as on Android: B is the\n"
                    "# game's first button (at the bottom), A its second.",
                    &g_cfg.swap_ab),
    CFG_ROW_BOOST("CPU at 1785 MHz while the game starts (until its first picture).", &g_cfg.boost),
    CFG_ROW_GL_SELFTEST(&g_cfg.gl_selftest),
    CFG_ROW_BOOT_LOG("Show the start-up log on screen at every launch. Off: the log appears only\n"
                     "# while something is being set up (first launch, a new APK or NRO).",
                     &g_cfg.boot_log),
    CFG_ROW_LOG_JNI("Write every Java method the game calls to debug.log (for bug reports).", &g_cfg.log_jni),
};

static void apply(void) {
  const RtConfig *rt = rt_config(); /* the resolution: rt_cfg.c sets the window to it */
  g_cfg.res_w = rt->res_w;
  g_cfg.res_h = rt->res_h;
  const int docked = appletGetOperationMode() == AppletOperationMode_Console;
  debugPrintf("[config] %dx%d (%s, %s); swap A/B %s, CPU boost %s\n", g_cfg.res_w, g_cfg.res_h,
              rt_config_get("display", "resolution"), docked ? "docked" : "handheld",
              g_cfg.swap_ab ? "on" : "off", g_cfg.boost ? "on" : "off");
}

static const CfgTable k_table = {
    .opts = k_opts,
    .nopts = CFG_COUNT(k_opts),
    .version = 1,
    .apply = apply,
};

void dcr_config_load(void) { rt_config_load(&k_table); }
