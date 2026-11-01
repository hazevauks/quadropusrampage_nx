/* qr_assets.c -- base.apk's assets/ as Android's AssetManager shows them: the
 * NDK's AAssetManager / AAsset (b_* shims, bound by the import table).
 *
 * The runner reads game.droid and the music out of the APK with its own zip
 * code; these are for what it asks of the AssetManager
 * (AAssetManager_fromJava(RunnerJNILib.GetAssetManager())). Stored files are
 * read straight from the APK at their offset; a compressed one is inflated into
 * memory when opened. The entries are listed once, at start-up; then any
 * thread may open its own assets. MIT.
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef MINIZ_NO_ZLIB_COMPATIBLE_NAMES
#define MINIZ_NO_ZLIB_COMPATIBLE_NAMES
#endif
#include <miniz/miniz.h>

#include "qr.h"
#include "rt_apkfind.h"
#include "util.h"

typedef struct {
  RtZipEntry *v;
  int n, cap;
} Entries;

static Entries g_entries;
static char g_apk[RT_APK_PATH_MAX];
static int g_mgr; /* what AAssetManager_fromJava hands out: one manager, one APK */

static int collect(const RtZipEntry *e, void *ctx) {
  Entries *es = ctx;
  if (strncmp(e->name, "assets/", 7) || e->name_len >= sizeof e->name)
    return 0;
  if (es->n == es->cap) {
    int cap = es->cap ? es->cap * 2 : 32;
    RtZipEntry *v = realloc(es->v, (size_t)cap * sizeof *v);
    if (!v)
      return 1;
    es->v = v;
    es->cap = cap;
  }
  es->v[es->n++] = *e;
  return 0;
}

void qr_assets_init(const char *apk) {
  snprintf(g_apk, sizeof g_apk, "%s", apk);
  if (rt_zip_walk_path(apk, collect, &g_entries) != 0)
    debugPrintf("[assets] %s: not a zip?\n", apk);
  debugPrintf("[assets] %d files under assets/\n", g_entries.n);
}

static const RtZipEntry *find(const char *name) {
  if (!name)
    return NULL;
  while (*name == '/')
    name++;
  if (!strncmp(name, "./", 2))
    name += 2;
  char want[600];
  snprintf(want, sizeof want, "assets/%s", name);
  for (int i = 0; i < g_entries.n; i++)
    if (!strcmp(g_entries.v[i].name, want))
      return &g_entries.v[i];
  return NULL;
}

/* ------------------------------------------------------------- assets */
typedef struct {
  FILE *f;        /* stored: the APK, read at data + pos */
  uint64_t data;
  uint8_t *mem;   /* compressed: the inflated file */
  uint32_t size, pos;
} QrAsset;

static QrAsset *asset_open(const char *name) {
  const RtZipEntry *e = find(name);
  if (!e || (e->method != 0 && e->method != 8))
    return NULL;
  FILE *f = fopen(g_apk, "rb");
  if (!f)
    return NULL;
  uint64_t data = rt_zip_data_offset(f, 0, e);
  if (!data) {
    fclose(f);
    return NULL;
  }
  QrAsset *a = calloc(1, sizeof *a);
  if (!a) {
    fclose(f);
    return NULL;
  }
  a->size = e->size;
  if (e->method == 0) {
    a->f = f;
    a->data = data;
    return a;
  }
  /* deflated: inflated whole, now */
  uint8_t *src = malloc(e->comp_size ? e->comp_size : 1);
  size_t out_len = 0;
  void *out = NULL;
  if (src && fseek(f, (long)data, SEEK_SET) == 0 && fread(src, 1, e->comp_size, f) == e->comp_size)
    out = tinfl_decompress_mem_to_heap(src, e->comp_size, &out_len, 0);
  free(src);
  fclose(f);
  if (!out || out_len != e->size) {
    debugPrintf("[assets] %s: could not inflate it\n", e->name);
    mz_free(out);
    free(a);
    return NULL;
  }
  a->mem = out;
  return a;
}

/* ------------------------------------------------- the NDK (b_* shims) */
void *b_AAssetManager_fromJava(void *env, void *obj) {
  (void)env, (void)obj;
  return &g_mgr;
}

void *b_AAssetManager_open(void *mgr, const char *name, int mode) {
  (void)mgr, (void)mode;
  QrAsset *a = asset_open(name);
  debugPrintf("[assets] AAssetManager_open(%s) -> %s%s\n", name ? name : "(null)", a ? "found" : "not found",
              a ? (a->mem ? ", inflated" : ", stored") : "");
  return a;
}

void b_AAsset_close(void *p) {
  QrAsset *a = p;
  if (!a)
    return;
  if (a->f)
    fclose(a->f);
  mz_free(a->mem);
  free(a);
}

int32_t b_AAsset_getLength(void *a) { return a ? (int32_t)((QrAsset *)a)->size : -1; }

int b_AAsset_read(void *p, void *buf, size_t count) {
  QrAsset *a = p;
  if (!a)
    return -1;
  if (a->pos >= a->size || !count)
    return 0;
  if (count > a->size - a->pos)
    count = a->size - a->pos;
  if (a->mem) {
    memcpy(buf, a->mem + a->pos, count);
  } else {
    if (fseek(a->f, (long)(a->data + a->pos), SEEK_SET) != 0)
      return -1;
    count = fread(buf, 1, count, a->f);
  }
  a->pos += (uint32_t)count;
  return (int)count;
}

/* ------------------------------------------------- the Java side */
JObj *qr_asset_manager(void) { return jni_singleton("android/content/res/AssetManager"); }
