/* qr_libc.c -- the bionic functions the GameMaker runner (and libc++ / Oboe)
 * import that the runtime does not serve, as b_* shims for the import table
 * (gen_imports.py binds each import to b_<name>). The ones whose bionic and
 * newlib ABIs agree are PASSTHROUGH in tools/imports.cfg instead.
 *
 * Mostly bionic's 64-bit time functions (time64.h: the runner's date_*
 * functions), and file and system queries whose types differ: FILE's standard
 * streams, struct dirent, fpos_t. MIT.
 */
#include <malloc.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "bionic.h"

/* bionic_*.c */
struct b_tm *b_gmtime(const b_time_t *t);
struct b_tm *b_localtime(const b_time_t *t);
b_time_t b_mktime(struct b_tm *btm);
int b_clock_gettime(int clk, struct b_timespec *ts);
int b_nanosleep(const struct b_timespec *req, struct b_timespec *rem);
long b_ftell(void *fp);
void *b_opendir(const char *path);
struct b_dirent *b_readdir(void *h);
int b_closedir(void *h);
extern unsigned char b___sF[];

/* ------------------------------------------------------------ time64.h */
struct b_tm *b_gmtime64(const int64_t *t) {
  b_time_t tt = (b_time_t)*t;
  return b_gmtime(&tt);
}

struct b_tm *b_localtime64(const int64_t *t) {
  b_time_t tt = (b_time_t)*t;
  return b_localtime(&tt);
}

int64_t b_mktime64(struct b_tm *tm) { return (int64_t)b_mktime(tm); }

/* newlib's mktime with no TZ set is UTC: timegm. */
int64_t b_timegm64(const struct b_tm *b) {
  struct tm t;
  memset(&t, 0, sizeof t);
  t.tm_sec = b->tm_sec;
  t.tm_min = b->tm_min;
  t.tm_hour = b->tm_hour;
  t.tm_mday = b->tm_mday;
  t.tm_mon = b->tm_mon;
  t.tm_year = b->tm_year;
  return (int64_t)mktime(&t);
}

/* TIMER_ABSTIME (1): until the clock reads req; else for req. Returns the
 * error number, not -1 (POSIX). */
int b_clock_nanosleep(int clk, int flags, const struct b_timespec *req, struct b_timespec *rem) {
  if (!req)
    return 14; /* EFAULT */
  struct b_timespec d = *req;
  if (flags & 1) {
    struct b_timespec now;
    if (b_clock_gettime(clk, &now) != 0)
      return 22; /* EINVAL */
    int64_t ns = ((int64_t)req->tv_sec - now.tv_sec) * 1000000000ll + (req->tv_nsec - now.tv_nsec);
    if (ns <= 0)
      return 0;
    d.tv_sec = (int32_t)(ns / 1000000000ll);
    d.tv_nsec = (int32_t)(ns % 1000000000ll);
    rem = NULL;
  }
  return b_nanosleep(&d, rem) == 0 ? 0 : 4; /* EINTR */
}

/* ------------------------------------------------------------ stdio */
/* The standard streams are bionic's __sF[] (bionic_stdio.c); any other
 * FILE* is newlib's. */
int b_fileno(void *fp) {
  for (int i = 0; i < 3; i++)
    if ((unsigned char *)fp == &b___sF[i * B_FILE_SIZE])
      return i;
  return fp ? fileno((FILE *)fp) : -1;
}

/* fpos_t is a 32-bit off_t in bionic. */
int b_fgetpos(void *fp, int32_t *pos) {
  long p = b_ftell(fp);
  if (p < 0)
    return -1;
  *pos = (int32_t)p;
  return 0;
}

/* ------------------------------------------------------------ dirent */
int b_scandir(const char *dir, struct b_dirent ***list, int (*filter)(const struct b_dirent *),
              int (*compar)(const struct b_dirent **, const struct b_dirent **)) {
  void *d = b_opendir(dir);
  if (!d)
    return -1;
  struct b_dirent **v = NULL;
  int n = 0, cap = 0;
  struct b_dirent *e;
  while ((e = b_readdir(d))) {
    if (filter && !filter(e))
      continue;
    if (n == cap) {
      cap = cap ? cap * 2 : 16;
      struct b_dirent **nv = realloc(v, (size_t)cap * sizeof *v);
      if (!nv)
        break;
      v = nv;
    }
    struct b_dirent *copy = malloc(sizeof *copy);
    if (!copy)
      break;
    *copy = *e;
    v[n++] = copy;
  }
  b_closedir(d);
  if (compar && n > 1)
    qsort(v, (size_t)n, sizeof *v, (int (*)(const void *, const void *))compar);
  *list = v;
  return n;
}

/* ------------------------------------------------------------ the rest */
int b_isnan(double x) { return __builtin_isnan(x); }

intmax_t b_strtoimax(const char *s, char **end, int base) { return strtoll(s, end, base); }
uintmax_t b_strtoumax(const char *s, char **end, int base) { return strtoull(s, end, base); }

/* No network interfaces by name. */
unsigned b_if_nametoindex(const char *name) {
  (void)name;
  return 0;
}

/* SCHED_OTHER */
int b_sched_getscheduler(int pid) {
  (void)pid;
  return 0;
}

/* bionic's struct mallinfo: the same ten size_t as newlib's. */
struct b_mallinfo {
  size_t arena, ordblks, smblks, hblks, hblkhd, usmblks, fsmblks, uordblks, fordblks, keepcost;
};

struct b_mallinfo b_mallinfo(void) {
  struct mallinfo m = mallinfo();
  struct b_mallinfo r = {m.arena, m.ordblks, m.smblks, m.hblks, m.hblkhd,
                         m.usmblks, m.fsmblks, m.uordblks, m.fordblks, m.keepcost};
  return r;
}
