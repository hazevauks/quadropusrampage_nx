/* port_config.h -- Quadropus Rampage's settings for the android32 runtime.
 *
 * Macros only: the runtime's C files, its assembly and the launcher all read
 * this (runtime/source/rt_settings.h). What each setting does is next to its
 * default in the runtime; runtime/docs/ lists them all. MIT.
 */
#ifndef PORT_CONFIG_H
#define PORT_CONFIG_H

/* ------------------------------------------------------------------ the game */
#define PORT_TITLE    "Quadropus Rampage"
#define PORT_NAME     "quadropusrampage_nx"
#define PORT_PACKAGE  "com.bscotch.quadropus"
#define PORT_BANNER   "quadropusrampage_nx: Quadropus Rampage 100.0.28 (GameMaker runner, armeabi-v7a)"

#define PORT_APK_DESC "Quadropus Rampage 100.0.28 (com.bscotch.quadropus)"
/* The APK, by what is in it (any file name): one file with the game's data and
 * its 32-bit libraries. A build with Google Play's protection is not the game
 * here: its data is sealed (NOTES.md). */
#define PORT_APK_ROLES                                                                        \
  {.what = "the game",                                                                        \
   .need = (const char *const[]){"assets/game.droid", "lib/armeabi-v7a/libyoyo.so", NULL},    \
   .reject = (const char *const[]){"lib/armeabi-v7a/libpairipcore.so", NULL},                 \
   .package = PORT_PACKAGE, .version_code = 100000028}

#define PORT_LAUNCHER_BYLINE "by hazevauks (the Switch port); the game by Butterscotch Shenanigans"
#define PORT_LAUNCHER_START_NOTE "(the first start unpacks the game's libraries from the APK)"

/* The modules' highest p_vaddr + p_memsz: libyoyo.so 25.6 MB, libc++_shared.so
 * 0.6 MB, liboboe.so 0.3 MB. */
#define PORT_SO_REGION_BYTES (32u * 1024 * 1024)

/* ------------------------------------------------------------------ sound */
/* The runner's sound is OpenAL over Oboe, which takes OpenSL ES when there is
 * no AAudio: opensles.c on audout. */
#define RT_OPENSLES 1

/* One player: the first controller slot and the Joy-Cons on the console. */
#define RT_PAD_MAX_PLAYERS 1

#endif
