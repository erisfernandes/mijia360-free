/* Time calls for kernel 3.3: the toolchain's libc uses 64-bit time syscalls the camera kernel lacks.
   Linked with -Wl,--wrap=... so every call in dropbear and in libc lands here and uses the old syscalls. */
#define _LARGEFILE64_SOURCE   /* struct stat64, for the stat64 wrapper below */
#include <sys/syscall.h>
#include <sys/select.h>
#include <sys/time.h>
#include <time.h>
#include <unistd.h>

struct tv32 { long s, us; };
struct ts32 { long s, ns; };
/* ARM EABI numbers, fixed by the kernel ABI */
#define NR_GETTIMEOFDAY 78
#define NR_NEWSELECT 142
#define NR_NANOSLEEP 162
#define NR_CLOCK_GETTIME 263

int __wrap_select(int n, fd_set *r, fd_set *w, fd_set *e, struct timeval *tv) {
  struct tv32 t, *p = 0;
  if (tv) { t.s = tv->tv_sec; t.us = tv->tv_usec; p = &t; }
  int ret = syscall(NR_NEWSELECT, n, r, w, e, p);
  if (tv) { tv->tv_sec = t.s; tv->tv_usec = t.us; }
  return ret;
}
int __wrap_clock_gettime(clockid_t c, struct timespec *ts) {
  struct ts32 t; int ret = syscall(NR_CLOCK_GETTIME, c, &t);
  if (ret == 0) { ts->tv_sec = t.s; ts->tv_nsec = t.ns; }
  return ret;
}
int __wrap_gettimeofday(struct timeval *tv, void *tz) {
  struct tv32 t; int ret = syscall(NR_GETTIMEOFDAY, &t, tz);
  if (ret == 0 && tv) { tv->tv_sec = t.s; tv->tv_usec = t.us; }
  return ret;
}
time_t __wrap_time(time_t *out) {
  struct tv32 t; syscall(NR_GETTIMEOFDAY, &t, 0);
  if (out) *out = t.s;
  return t.s;
}
int __wrap_nanosleep(const struct timespec *req, struct timespec *rem) {
  struct ts32 a = { req->tv_sec, req->tv_nsec }, b = { 0, 0 };
  int ret = syscall(NR_NANOSLEEP, &a, &b);
  if (rem) { rem->tv_sec = b.s; rem->tv_nsec = b.ns; }
  return ret;
}

/* ttyname: the libc version fails on old kernels and dropbear then drops every interactive login
   ("ttyname fails for openpty device", 13/12/2026). The kernel already knows the name: /proc/self/fd/N. */
#include <stdio.h>
#define NR_READLINK 85
char *__wrap_ttyname(int fd) {
  static char name[64]; char link[32];
  snprintf(link, sizeof link, "/proc/self/fd/%d", fd);
  long n = syscall(NR_READLINK, link, name, sizeof name - 1);
  if (n <= 0 || n >= (long)sizeof name - 1 || name[0] != '/') return 0;
  name[n] = 0;
  return name;
}

/* stat and stat64: the libc uses statx (kernel 4.11+), so every call failed with "Function not implemented"
   and dropbear dropped interactive logins at pty_setowner (13/12/2026). The old stat64 syscall fills the
   kernel's own struct, copied field by field into the libc's (its times are 64-bit, the kernel's are not). */
#include <string.h>
#include <sys/stat.h>
#define NR_STAT64 195
struct kstat64 {   /* arch/arm/include/asm/stat.h, same compiler and ABI as the kernel */
  unsigned long long st_dev; unsigned char pad0[4]; unsigned long ino32; unsigned int st_mode; unsigned int st_nlink;
  unsigned long st_uid, st_gid; unsigned long long st_rdev; unsigned char pad3[4]; long long st_size;
  unsigned long st_blksize; unsigned long long st_blocks;
  unsigned long at, atn, mt, mtn, ct, ctn; unsigned long long st_ino;
};
#define FILL(st) do { memset(st, 0, sizeof *st); \
  st->st_dev = k.st_dev; st->st_ino = k.st_ino; st->st_mode = k.st_mode; st->st_nlink = k.st_nlink; \
  st->st_uid = k.st_uid; st->st_gid = k.st_gid; st->st_rdev = k.st_rdev; st->st_size = k.st_size; \
  st->st_blksize = k.st_blksize; st->st_blocks = k.st_blocks; \
  st->st_atim.tv_sec = k.at; st->st_atim.tv_nsec = k.atn; st->st_mtim.tv_sec = k.mt; st->st_mtim.tv_nsec = k.mtn; \
  st->st_ctim.tv_sec = k.ct; st->st_ctim.tv_nsec = k.ctn; } while (0)
int __wrap_stat(const char *path, struct stat *st) {
  struct kstat64 k; if (syscall(NR_STAT64, path, &k) != 0) return -1;
  FILL(st); return 0;
}
int __wrap_stat64(const char *path, struct stat64 *st) {
  struct kstat64 k; if (syscall(NR_STAT64, path, &k) != 0) return -1;
  FILL(st); return 0;
}
