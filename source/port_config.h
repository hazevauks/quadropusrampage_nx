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
#define PORT_BANNER   "quadropusrampage_nx: Quadropus Rampage (GameMaker runner, armeabi-v7a)"

#define PORT_APK_DESC "Quadropus Rampage (com.bscotch.quadropus: base.apk and split_config.armeabi_v7a.apk)"
/* The APKs, by what is in them (any file names). The game comes from Google
 * Play as a split install: base.apk holds game.droid and the music, and
 * split_config.armeabi_v7a.apk the libraries. One merged APK holding both is
 * role 0 alone, so role 1 is optional. */
#define QR_ROLE_GAME 0
#define QR_ROLE_LIBS 1
#define PORT_APK_ROLES                                                                   \
  {.what = "the game", .need = (const char *const[]){"assets/game.droid", NULL},         \
   .package = PORT_PACKAGE},                                                             \
  {.what = "the game's 32-bit libraries",                                                \
   .need = (const char *const[]){"lib/armeabi-v7a/libyoyo.so", NULL},                    \
   .flags = RT_APK_OPTIONAL}

#define PORT_LAUNCHER_BYLINE "by hazevauks (the Switch port); the game by Butterscotch Shenanigans"
#define PORT_LAUNCHER_START_NOTE "(the first start unpacks the game's libraries from the APK)"

/* The modules' highest p_vaddr + p_memsz: libyoyo.so 26.7 MB, libc++_shared.so
 * 0.6 MB, liboboe.so 0.3 MB. */
#define PORT_SO_REGION_BYTES (32u * 1024 * 1024)

/* ------------------------------------------------------------------ sound */
/* The runner's sound is OpenAL over Oboe, which takes OpenSL ES when there is
 * no AAudio: opensles.c on audout. */
#define RT_OPENSLES 1

/* One player: the first controller slot and the Joy-Cons on the console. */
#define RT_PAD_MAX_PLAYERS 1

#endif
