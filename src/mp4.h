/* Recording to the memory card: H.264 (Annex B, as the encoder gives it) into MP4 pieces.
   The file is written as name.part and only becomes name.mp4 once the index (moov) is at the end:
   a power cut loses the piece being written, never an older one. Video only: the A-law audio has no
   MP4 entry that browsers play. Times are the 90 kHz clock the RTSP side already uses. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

#define MP4_MAX 12000   /* samples per piece: 6.6 minutes at 30 fps, above the 5 the recorder asks for */

#ifdef __arm__
#include <unistd.h>
#include <sys/syscall.h>
static int mp4_rename(const char *a, const char *b) { return syscall(38, a, b); }
#else
static int mp4_rename(const char *a, const char *b) { return rename(a, b); }
#endif
static const char *mp4_why = "";   /* why the last mp4_close failed, for the log */

struct mp4 {
  FILE *f; char part[160], name[160];
  unsigned w, h, n, nkeys, mdat, *size, *ts, *keys, cur;   /* cur: bytes of the sample being written */
  unsigned char sps[64], pps[64]; int nsps, npps;
};

static void be32(FILE *f, unsigned v) { unsigned char b[4] = { v >> 24, v >> 16, v >> 8, v }; fwrite(b, 1, 4, f); }
static void be16(FILE *f, unsigned v) { unsigned char b[2] = { v >> 8, v }; fwrite(b, 1, 2, f); }
static long box(FILE *f, const char *type) { long at = ftell(f); be32(f, 0); fwrite(type, 1, 4, f); return at; }
static void fullbox(FILE *f, int ver_flags) { be32(f, ver_flags); }
static void endbox(FILE *f, long at) { long now = ftell(f); fseek(f, at, SEEK_SET); be32(f, now - at); fseek(f, now, SEEK_SET); }
static void zeros(FILE *f, int n) { while (n--) fputc(0, f); }

/* Opens a piece. Returns 0 on failure (card full, missing, read only). */
static int mp4_open(struct mp4 *m, const char *name, unsigned w, unsigned h) {
  memset(m, 0, sizeof *m);
  snprintf(m->name, sizeof m->name, "%s", name);
  snprintf(m->part, sizeof m->part, "%s.part", name);
  m->size = malloc(MP4_MAX * 4); m->ts = malloc(MP4_MAX * 4); m->keys = malloc(MP4_MAX * 4);
  if (!m->size || !m->ts || !m->keys || !(m->f = fopen(m->part, "wb"))) {
    free(m->size); free(m->ts); free(m->keys); memset(m, 0, sizeof *m); return 0;
  }
  setvbuf(m->f, 0, _IOFBF, 65536);
  m->w = w; m->h = h;
  long b = box(m->f, "ftyp"); fwrite("isom", 1, 4, m->f); be32(m->f, 0x200); fwrite("isomiso2avc1mp41", 1, 16, m->f); endbox(m->f, b);
  m->mdat = ftell(m->f); be32(m->f, 0); fwrite("mdat", 1, 4, m->f);
  return 1;
}

static int mp4_full(const struct mp4 *m) { return m->n >= MP4_MAX - 1; }
static unsigned mp4_length(const struct mp4 *m) { return m->n ? m->ts[m->n - 1] - m->ts[0] : 0; }   /* in 90 kHz ticks */

/* One access unit: the NAL units of one frame. SPS and PPS go to the index, not to the samples. */
static void mp4_nal(struct mp4 *m, const unsigned char *nal, int n) {
  int t = nal[0] & 0x1f;
  if (t == 7 && n <= (int)sizeof m->sps) { memcpy(m->sps, nal, n); m->nsps = n; return; }
  if (t == 8 && n <= (int)sizeof m->pps) { memcpy(m->pps, nal, n); m->npps = n; return; }
  if (t == 9) return;   /* access unit delimiter */
  be32(m->f, n); fwrite(nal, 1, n, m->f); m->cur += 4 + n;
}
static void mp4_frame_end(struct mp4 *m, unsigned ts, int key) {
  if (!m->cur) return;
  if (key) m->keys[m->nkeys++] = m->n + 1;
  m->size[m->n] = m->cur; m->ts[m->n] = ts; m->n++; m->cur = 0;
}

/* Writes the index and renames the piece to .mp4. Returns 0 if the card failed: the .part is removed. */
static int mp4_close(struct mp4 *m) {
  FILE *f = m->f; int ok = 0;
  if (!f) return 0;
  mp4_why = !m->n ? "no frames" : !m->nsps || !m->npps ? "no SPS/PPS from the encoder" : "";
  if (m->n && m->nsps && m->npps) {
    unsigned dur = mp4_length(m) + 3000;   /* last frame lasts one 30 fps frame */
    long end = ftell(f); fseek(f, m->mdat, SEEK_SET); be32(f, end - m->mdat); fseek(f, end, SEEK_SET);
    long moov = box(f, "moov");
    long b = box(f, "mvhd"); fullbox(f, 0); be32(f, 0); be32(f, 0); be32(f, 90000); be32(f, dur);
    be32(f, 0x10000); be16(f, 0x100); zeros(f, 10);
    unsigned mx[9] = { 0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x40000000 };
    for (int i = 0; i < 9; i++) be32(f, mx[i]);
    zeros(f, 24); be32(f, 2); endbox(f, b);
    long trak = box(f, "trak");
    b = box(f, "tkhd"); fullbox(f, 3); be32(f, 0); be32(f, 0); be32(f, 1); be32(f, 0); be32(f, dur);
    zeros(f, 8); be16(f, 0); be16(f, 0); be16(f, 0); be16(f, 0);
    for (int i = 0; i < 9; i++) be32(f, mx[i]);
    be32(f, m->w << 16); be32(f, m->h << 16); endbox(f, b);
    long mdia = box(f, "mdia");
    b = box(f, "mdhd"); fullbox(f, 0); be32(f, 0); be32(f, 0); be32(f, 90000); be32(f, dur); be16(f, 0x55c4); be16(f, 0); endbox(f, b);
    b = box(f, "hdlr"); fullbox(f, 0); be32(f, 0); fwrite("vide", 1, 4, f); zeros(f, 12); fwrite("Video", 1, 6, f); endbox(f, b);
    long minf = box(f, "minf");
    b = box(f, "vmhd"); fullbox(f, 1); zeros(f, 8); endbox(f, b);
    long dinf = box(f, "dinf"); b = box(f, "dref"); fullbox(f, 0); be32(f, 1);
    long u = box(f, "url "); fullbox(f, 1); endbox(f, u); endbox(f, b); endbox(f, dinf);
    long stbl = box(f, "stbl");
    b = box(f, "stsd"); fullbox(f, 0); be32(f, 1);
    long avc1 = box(f, "avc1"); zeros(f, 6); be16(f, 1); zeros(f, 16); be16(f, m->w); be16(f, m->h);
    be32(f, 0x480000); be32(f, 0x480000); be32(f, 0); be16(f, 1); zeros(f, 32); be16(f, 0x18); be16(f, 0xffff);
    long avcc = box(f, "avcC"); fputc(1, f); fputc(m->sps[1], f); fputc(m->sps[2], f); fputc(m->sps[3], f);
    fputc(0xff, f); fputc(0xe1, f); be16(f, m->nsps); fwrite(m->sps, 1, m->nsps, f);
    fputc(1, f); be16(f, m->npps); fwrite(m->pps, 1, m->npps, f); endbox(f, avcc);
    endbox(f, avc1); endbox(f, b);
    b = box(f, "stts"); fullbox(f, 0); long count = ftell(f); be32(f, 0);   /* runs of equal durations */
    unsigned runs = 0, run = 0, last = 0;
    for (unsigned i = 0; i < m->n; i++) {
      unsigned d = i + 1 < m->n ? m->ts[i + 1] - m->ts[i] : 3000;
      if (run && d == last) { run++; continue; }
      if (run) { be32(f, run); be32(f, last); runs++; }
      run = 1; last = d;
    }
    be32(f, run); be32(f, last); runs++;
    long here = ftell(f); fseek(f, count, SEEK_SET); be32(f, runs); fseek(f, here, SEEK_SET); endbox(f, b);
    b = box(f, "stss"); fullbox(f, 0); be32(f, m->nkeys); for (unsigned i = 0; i < m->nkeys; i++) be32(f, m->keys[i]); endbox(f, b);
    b = box(f, "stsc"); fullbox(f, 0); be32(f, 1); be32(f, 1); be32(f, m->n); be32(f, 1); endbox(f, b);
    b = box(f, "stsz"); fullbox(f, 0); be32(f, 0); be32(f, m->n); for (unsigned i = 0; i < m->n; i++) be32(f, m->size[i]); endbox(f, b);
    b = box(f, "stco"); fullbox(f, 0); be32(f, 1); be32(f, m->mdat + 8); endbox(f, b);
    endbox(f, stbl); endbox(f, minf); endbox(f, mdia); endbox(f, trak); endbox(f, moov);
    ok = !ferror(f); if (!ok) mp4_why = strerror(errno);
  }
  if (fclose(f) != 0 && ok) { ok = 0; mp4_why = strerror(errno); }
  /* raw rename (38): the libc's rename calls renameat2, which kernel 2.6.35 lacks (ENOSYS, 13/12/2026) */
  if (ok && mp4_rename(m->part, m->name) != 0) { ok = 0; mp4_why = strerror(errno); }
  if (!ok) remove(m->part);
  free(m->size); free(m->ts); free(m->keys); memset(m, 0, sizeof *m);
  return ok;
}
