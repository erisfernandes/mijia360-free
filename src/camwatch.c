/* camwatch: reads the camera's own RTSP (bin/video, on 127.0.0.1) and does two things with the H.264:
 *  - recording: while /tmp/xf/rec holds "<quality> <folder> <local time>", writes 5-minute MP4 pieces (mp4.h)
 *  - motion: a still picture gives small P frames; one much larger than the running average is motion.
 *    Each detection writes the uptime to /tmp/xf/md_seen (md.sh sends the notice, rec.sh records by motion).
 *    /tmp/xf/md_ratio holds the threshold in percent of the average (md.sh writes it from MD_LEVEL).
 * The clock is never read here: the toolchain's 64-bit time calls are missing in kernel 3.3, so the piece name
 * comes from rec.sh (busybox date) and times from /proc/uptime. Usage: camwatch (runs until killed). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <errno.h>
#include "mp4.h"

#define RUN "/tmp/xf"
#define URL "rtsp://127.0.0.1/full/"
#define PIECE (300u * 90000u)   /* 5 minutes in RTP ticks */

static int sock = -1;
static struct mp4 rec;
static volatile int quit;

static void stop(int s) { (void)s; quit = 1; }
static long uptime(void) { long u = 0; FILE *f = fopen("/proc/uptime", "r"); if (f) { if (fscanf(f, "%ld", &u) != 1) u = 0; fclose(f); } return u; }
static void logline(const char *m) { FILE *f = fopen(RUN "/log", "a"); if (f) { fprintf(f, "camwatch: %s\n", m); fclose(f); } }

static int lost_why;   /* errno of the last failed read, 0 when the server closed */
static int readn(unsigned char *b, int n) { int g = 0; while (g < n) { int r = recv(sock, b + g, n - g, 0); if (r <= 0) { lost_why = r < 0 ? errno : 0; return 0; } g += r; } return 1; }

/* one RTSP request; the answer's headers land in h. Returns 1 on "200". */
static int ask(const char *m, const char *u, const char *extra, int cseq, char *h, int hn) {
  char q[512]; int n = snprintf(q, sizeof q, "%s %s RTSP/1.0\r\nCSeq: %d\r\n%s\r\n", m, u, cseq, extra);
  if (send(sock, q, n, 0) != n) return 0;
  int g = 0; h[0] = 0;
  while (g < hn - 1 && !strstr(h, "\r\n\r\n")) { int r = recv(sock, h + g, 1, 0); if (r <= 0) return 0; g += r; h[g] = 0; }
  char *cl = strstr(h, "Content-Length:"); int body = cl ? atoi(cl + 15) : 0;
  unsigned char skip[512]; while (body > 0) { int k = body > 512 ? 512 : body; if (!readn(skip, k)) return 0; body -= k; }
  return strncmp(h, "RTSP/1.0 200", 12) == 0;
}

static int open_stream(void) {
  struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(554) };
  a.sin_addr.s_addr = htonl(0x7f000001);
  char h[2048], extra[160], sid[96] = "";
  if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0) return 0;
  struct timeval tv = { 10, 0 }; setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  if (connect(sock, (struct sockaddr *)&a, sizeof a) < 0) goto fail;
  if (!ask("DESCRIBE", URL, "Accept: application/sdp\r\n", 1, h, sizeof h)) goto fail;
  if (!ask("SETUP", URL "trackID=0", "Transport: RTP/AVP/TCP;unicast;interleaved=0-1\r\n", 2, h, sizeof h)) goto fail;
  char *s = strstr(h, "Session:"); if (!s) goto fail;
  s += 8; while (*s == ' ') s++;
  int i = 0; while (s[i] && s[i] != ';' && s[i] != '\r' && i < (int)sizeof sid - 1) { sid[i] = s[i]; i++; } sid[i] = 0;
  snprintf(extra, sizeof extra, "Session: %s\r\nRange: npt=0.000-\r\n", sid);
  if (!ask("PLAY", URL, extra, 3, h, sizeof h)) goto fail;
  return 1;
fail:
  close(sock); sock = -1; return 0;
}

/* ---------- one frame (access unit) built from the RTP packets ---------- */
static unsigned char frame[512 * 1024]; static int flen, fkey;
static void add_nal(const unsigned char *n, int len) {   /* stored as 4-byte length + NAL */
  if (flen + 4 + len > (int)sizeof frame) return;
  frame[flen] = len >> 24; frame[flen + 1] = len >> 16; frame[flen + 2] = len >> 8; frame[flen + 3] = len;
  memcpy(frame + flen + 4, n, len); flen += 4 + len;
  if ((n[0] & 0x1f) == 5) fkey = 1;
}

/* ---------- motion ---------- */
static double avg; static int seen_frames; static long quiet_until;
static int ratio(void) { int r = 250; FILE *f = fopen(RUN "/md_ratio", "r"); if (f) { if (fscanf(f, "%d", &r) != 1) r = 250; fclose(f); } return r < 110 ? 110 : r; }
static void motion(int bytes, int key) {
  static int r = 250, tick;
  if (key) return;   /* key frames are big on purpose */
  if (++tick % 75 == 0) r = ratio();
  if (seen_frames < 60) { avg = seen_frames ? avg + (bytes - avg) / (seen_frames + 1) : bytes; seen_frames++; return; }
  long now = uptime();
  if (bytes > 1500 && bytes * 100.0 > avg * r) {
    if (now >= quiet_until) { FILE *f = fopen(RUN "/md_seen", "w"); if (f) { fprintf(f, "%ld\n", now); fclose(f); } quiet_until = now + 1; }
    avg += (bytes - avg) / 512;   /* motion moves the average only a little: long movement still counts */
  } else avg += (bytes - avg) / 64;
}

/* ---------- recording ---------- */
static long last_check; static char want[200];
static void recording(unsigned ts) {
  long now = uptime();
  if (now != last_check) {   /* /tmp/xf/rec read once a second */
    last_check = now; want[0] = 0;
    FILE *f = fopen(RUN "/rec", "r"); if (f) { if (!fgets(want, sizeof want, f)) want[0] = 0; fclose(f); }
  }
  char q[16], dir[120], when[32];
  int on = sscanf(want, "%15s %119s %31s", q, dir, when) == 3;
  if (rec.f && (!on || ((mp4_length(&rec) >= PIECE || mp4_full(&rec)) && fkey))) {
    if (!mp4_close(&rec)) { char m[120]; snprintf(m, sizeof m, "recording: piece not saved (%s)", mp4_why); logline(m); }
  }
  if (on && !rec.f && fkey) {   /* a piece starts on a key frame so it plays from the first second */
    char name[160]; snprintf(name, sizeof name, "%s/%s.mp4", dir, when);
    if (!mp4_open(&rec, name, 1280, 720)) logline("recording: cannot write to the card");
  }
  if (rec.f) {
    for (int p = 0; p + 4 <= flen; ) {
      int n = frame[p] << 24 | frame[p + 1] << 16 | frame[p + 2] << 8 | frame[p + 3];
      mp4_nal(&rec, frame + p + 4, n); p += 4 + n;
    }
    mp4_frame_end(&rec, ts, fkey);
    if (ferror(rec.f)) { logline("recording: card write failed"); mp4_close(&rec); }
  }
}

static unsigned char sps[64], pps[64]; static int nsps, npps;
static void frame_done(unsigned ts) {
  if (!flen) return;
  if (fkey) {   /* SPS and PPS ride with every key frame, so each new piece has them */
    unsigned char tmp[sizeof frame]; int old = flen; memcpy(tmp, frame, old); flen = 0;
    if (nsps) add_nal(sps, nsps);
    if (npps) add_nal(pps, npps);
    if (flen + old <= (int)sizeof frame) { memcpy(frame + flen, tmp, old); flen += old; }
    fkey = 1;
  }
  motion(flen, fkey);
  recording(ts);
  flen = 0; fkey = 0;
}

static void nal_in(const unsigned char *n, int len) {
  int t = n[0] & 0x1f;
  if (t == 7 && len <= (int)sizeof sps) { memcpy(sps, n, len); nsps = len; return; }
  if (t == 8 && len <= (int)sizeof pps) { memcpy(pps, n, len); npps = len; return; }
  add_nal(n, len);
}

int main(void) {
  signal(SIGTERM, stop); signal(SIGINT, stop); signal(SIGPIPE, SIG_IGN);
  static unsigned char pk[65536 + 4], fu[512 * 1024]; int fulen = 0; unsigned cur_ts = 0; int have_ts = 0;
  logline("start");
  while (!quit) {
    if (sock < 0) {
      if (rec.f) mp4_close(&rec);
      seen_frames = 0; flen = fkey = 0; have_ts = 0;
      if (!open_stream()) { sleep(5); continue; }
    }
    unsigned char hd[4];
    if (!readn(hd, 1)) goto lost;
    if (hd[0] != '$') continue;   /* an RTSP answer between packets: skipped a byte at a time */
    if (!readn(hd + 1, 3)) goto lost;
    int n = hd[2] << 8 | hd[3];
    if (!readn(pk, n)) goto lost;
    if (hd[1] != 0 || n < 13) continue;   /* channel 1 is RTCP */
    int cc = pk[0] & 0x0f, off = 12 + cc * 4;
    if (pk[0] & 0x10) { if (n < off + 4) continue; off += 4 + ((pk[off + 2] << 8 | pk[off + 3]) * 4); }
    if (off >= n) continue;
    unsigned ts = (unsigned)pk[4] << 24 | pk[5] << 16 | pk[6] << 8 | pk[7];
    if (have_ts && ts != cur_ts) frame_done(cur_ts);
    cur_ts = ts; have_ts = 1;
    unsigned char *p = pk + off; int len = n - off, t = p[0] & 0x1f;
    if (t >= 1 && t <= 23) nal_in(p, len);
    else if (t == 24) {   /* STAP-A: several small NALs */
      for (int i = 1; i + 2 <= len; ) { int s = p[i] << 8 | p[i + 1]; i += 2; if (i + s > len) break; nal_in(p + i, s); i += s; }
    } else if (t == 28 && len > 2) {   /* FU-A: one NAL in pieces */
      if (p[1] & 0x80) { fulen = 0; fu[fulen++] = (p[0] & 0xe0) | (p[1] & 0x1f); }
      if (fulen && fulen + len - 2 <= (int)sizeof fu) { memcpy(fu + fulen, p + 2, len - 2); fulen += len - 2; }
      if ((p[1] & 0x40) && fulen) { nal_in(fu, fulen); fulen = 0; }
    }
    if (pk[1] & 0x80) { frame_done(ts); have_ts = 0; }   /* marker bit: last packet of the frame */
    continue;
  lost:
    { char m[80]; snprintf(m, sizeof m, "lost the video (%s), reconnecting", lost_why ? strerror(lost_why) : "closed by the video server"); logline(m); }
    close(sock); sock = -1; sleep(2);
  }
  if (rec.f) mp4_close(&rec);
  if (sock >= 0) close(sock);
  return 0;
}
