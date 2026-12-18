/* Test stand-in for the camera's libgm.so: serves an H.264 file (one AUD per frame) at 15 fps and checks what
 * src/video.c passes in. Used by tests/test-video.sh under qemu, with the camera's own libc. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAKE: failed: %s\n", #c); exit(99); } } while (0)
static unsigned char data[8 << 20]; static int size, at, polls, keys, bound, dirty, asked, encfps, sens, ups, downs;
static int objs[4];
static int next(int from) { /* start of the next access unit delimiter */
  for (int i = from; i + 4 < size; i++) if (!data[i] && !data[i + 1] && !data[i + 2] && data[i + 3] == 1 && (data[i + 4] & 31) == 9) return i;
  return size;
}
int gm_init_private(int v) { CHECK(v == 0x34); FILE *f = fopen(getenv("FAKE_H264"), "rb"); CHECK(f); size = fread(data, 1, sizeof data, f); fclose(f); CHECK(next(0) == 0); return 0; }
int gm_get_sysinfo(void *p) { int *i = p; memset(p, 0, 11140); i[5] = sens = asked++ % 6 < 3 && asked > 1 ? 15 : 5 /* starts at night, day comes, night again, and so on */; i[6] = 1280; i[7] = 720; return 0; }
void gm_init_attr(void *a, const char *n, int size_, int v) {
  CHECK(v == 0x34);
  CHECK(size_ == (!strcmp(n, "gm_cap_attr_t") ? 64 : !strcmp(n, "gm_3dnr_attr_t") ? 56 : !strcmp(n, "gm_h264e_attr_t") ? 120 : -1));
  memset(a, 0xfe, size_); *(int *)a = size_;   /* as the real one: 0xfe means "not set" */
}
void *gm_new_obj(unsigned t) { CHECK(t == 0xfefe0001u || t == 0xfefe0002u); return &objs[t & 3]; }
int gm_set_attr(void *o, void *a) {
  int *v = a; dirty = 1;
  if (v[0] == 64) CHECK(o == &objs[1] && v[8] == 0 && v[9] == 3 && v[10] == 0);
  if (v[0] == 56) CHECK(o == &objs[1] && v[8] == 1);
  if (v[0] == 120) CHECK(o == &objs[2] && v[8] == 1280 && v[9] == 720 && v[10] == sens && ((ups += v[10] > encfps && encfps), (downs += v[10] < encfps), (encfps = v[10])) && v[11] == 1 && v[12] == 60 && v[15] == 51 && v[16] == v[17]);
  return 0;
}
void *gm_new_groupfd(void) { return &objs[3]; }
void *gm_bind(void *g, void *i, void *o) { CHECK(g == &objs[3] && i == &objs[1] && o == &objs[2]); bound = 1; return &objs[0]; }
int gm_apply(void *g) { CHECK(g == &objs[3]); dirty = 0; return 0; }
int gm_request_keyframe(void *b) { CHECK(b == &objs[0]); keys++; return 0; }
int gm_recv_multi_bitstreams(int *f, int n) {   /* like the chip: nothing ready (timeout) unless the next frame is due */
  CHECK(*(void **)f == &objs[0] && n == 1 && bound && !dirty);
  if (++polls % 50 == 0) { f[20] = -4; return -4; }
  usleep(66000); if (at >= size) at = 0;
  int len = next(at + 1) - at; CHECK((unsigned)f[2] >= (unsigned)len);
  memcpy((void *)f[1], data + at, len); f[5] = len; at += len; return 0;
}
int gm_unbind(void *b) { CHECK(b == &objs[0]); bound = 0; dirty = 1; return 0; }
int gm_delete_obj(void *o) { (void)o; CHECK(!bound && !dirty); return 0; }
int gm_delete_groupfd(void *g) { (void)g; return 0; }
int gm_release(void) { fprintf(stderr, "FAKE: released, %d keyframe requests, %d fps, %d up, %d down\n", keys, encfps, ups, downs); CHECK(asked < 8 || (ups && downs)); return 0; }
