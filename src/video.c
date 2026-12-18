/* video: the camera's H.264 over RTSP, port 554: rtsp://<camera>/full (RTP over TCP).
 * Usage: video [-p port] [-a user:ha1] [-b kbps]
 * The picture comes from libgm.so, the chip maker's library that is already inside the camera (never shipped with us).
 * It has no header here: the few structs below were read from how the camera's own video app calls it.
 * With -a, RTSP asks for a Digest password (ha1 = md5(user:mijia360-free:password), as the page saves it), except
 * from the camera itself (camwatch). The RTSP part comes from the video.c of xiaofang-free. */
#define _GNU_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/syscall.h>
#include <unistd.h>
#include "md5.h"

/* ---------- libgm.so, version 0x34 ---------- */
#define GM_VERSION 0x34
#define GM_CAP 0xfefe0001u
#define GM_ENC 0xfefe0002u
#define GM_TIMEOUT (-4)
#define CAP_PATH 3       /* 0 to 2 belong to the stock video app */
struct gm_cap { int head[8]; int channel, path, motion_data, rest[5]; };
struct gm_denoise { int head[8]; int enabled, rest[5]; };
struct gm_h264 { int head[8]; int w, h, fps, rate_mode, gop, qp_init, qp_min, qp_max, kbps, kbps_max, rest[12]; };
struct gm_frame { void *bind; unsigned char *buf; unsigned max; void *motion; unsigned motion_max, len, motion_len, key, rest[12]; int result; int rest2[34]; };
_Static_assert(sizeof(struct gm_cap) == 64 && sizeof(struct gm_denoise) == 56 && sizeof(struct gm_h264) == 120, "attr size");
_Static_assert(sizeof(struct gm_frame) == 220 && __builtin_offsetof(struct gm_frame, result) == 80, "frame size");
int gm_init_private(int version);
int gm_get_sysinfo(void *info);
void gm_init_attr(void *attr, const char *name, int size, int version);
void *gm_new_obj(unsigned type);
int gm_set_attr(void *obj, void *attr);
void *gm_new_groupfd(void);
void *gm_bind(void *group, void *in, void *out);
int gm_apply(void *group);
int gm_recv_multi_bitstreams(struct gm_frame *f, int n);
int gm_request_keyframe(void *bind);
int gm_unbind(void *bind);
int gm_delete_obj(void *obj);
int gm_delete_groupfd(void *group);
int gm_release(void);

static void *group, *cap, *enc, *link_;
static int width, height, fps, kbps = 1536;   /* 8192 filled the queue of a viewer on Wi-Fi: seconds of lag (17/12/2026) */
static volatile sig_atomic_t stopping;
static volatile int want_key;

static void die(const char *what) { fprintf(stderr, "video: %s: %s\n", what, strerror(errno)); exit(1); }

static int info[4096];   /* gm_get_sysinfo clears and fills 11140 bytes here; only three fields matter */
static struct gm_h264 h;

static void open_encoder(void) {
  if (gm_init_private(GM_VERSION) < 0) die("gm_init");
  if (gm_get_sysinfo(info) < 0) die("gm_get_sysinfo");
  fps = info[5]; width = info[6]; height = info[7];
  if (fps < 1 || fps > 60 || width < 160 || width > 1920 || height < 120 || height > 1088) {
    fprintf(stderr, "video: unexpected sensor %dx%d %d fps\n", width, height, fps); gm_release(); exit(1);
  }
  struct gm_cap c; struct gm_denoise d;
  memset(&c, 0, sizeof c); memset(&d, 0, sizeof d); memset(&h, 0, sizeof h);
  gm_init_attr(&c, "gm_cap_attr_t", sizeof c, GM_VERSION);
  gm_init_attr(&d, "gm_3dnr_attr_t", sizeof d, GM_VERSION);
  gm_init_attr(&h, "gm_h264e_attr_t", sizeof h, GM_VERSION);
  c.channel = 0; c.path = CAP_PATH; c.motion_data = 0; d.enabled = 1;   /* gm_init_attr fills every field with "not set" */
  h.w = width; h.h = height; h.fps = fps; h.rate_mode = 1; h.gop = 60;
  h.qp_init = 25; h.qp_min = 20; h.qp_max = 51; h.kbps = h.kbps_max = kbps;
  group = gm_new_groupfd(); cap = gm_new_obj(GM_CAP); enc = gm_new_obj(GM_ENC);
  if (!group || !cap || !enc) die("gm_new");
  if (gm_set_attr(cap, &c) < 0 || gm_set_attr(cap, &d) < 0 || gm_set_attr(enc, &h) < 0) die("gm_set_attr");
  if (!(link_ = gm_bind(group, cap, enc))) die("gm_bind");
  if (gm_apply(group) < 0) die("gm_apply");
}

/* In the dark the stock app takes the sensor to 5 fps, and an encoder faster than the sensor sends no more frames.
   The encoder follows the sensor both ways. */
static void follow_sensor(void) {
  if (gm_get_sysinfo(info) < 0 || info[5] == fps || info[5] < 1 || info[5] > 60) return;
  h.fps = fps = info[5];
  if (gm_set_attr(enc, &h) < 0 || gm_apply(group) < 0) fprintf(stderr, "video: could not go to %d fps\n", fps);
  else fprintf(stderr, "video: now %d fps\n", fps);
}

static void close_encoder(void) {
  gm_unbind(link_); gm_apply(group); gm_delete_obj(enc); gm_delete_obj(cap); gm_delete_groupfd(group); gm_release();
}

/* 90 kHz RTP clock. Raw syscall 263: the 32-bit clock_gettime, the only one kernel 3.3 has. */
static unsigned now90k(void) {
  static long s0 = -1;
  struct { long sec, nsec; } t = { 0, 0 };
  syscall(263, 1 /* CLOCK_MONOTONIC */, &t);
  if (s0 < 0) s0 = t.sec;
  return (unsigned)(t.sec - s0) * 90000u + (unsigned)(t.nsec / 11111);
}

/* ---------- RTSP ---------- */
struct stream { unsigned char sps[64], pps[64]; int nsps, npps; unsigned short seq; unsigned ssrc; };
static struct stream st;
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;   /* clients and st: the capture thread sends, main reads */
#define MAXCLIENTS 8
struct client {
  int fd, playing, wait_key, vch, local;
  int sndbuf;          /* socket send buffer, to skip frames instead of blocking on a slow client */
  char in[4096]; int nin;
  char nonce[33]; unsigned session;
};
static struct client cl[MAXCLIENTS];
static char user[64], ha1[33];
static const char *REALM = "mijia360-free";

static void random_bytes(void *out, int n) {
  int fd = open("/dev/urandom", O_RDONLY);
  if (fd < 0 || read(fd, out, n) != n) die("/dev/urandom");
  close(fd);
}

static void drop(struct client *c) { if (c->fd >= 0) close(c->fd); memset(c, 0, sizeof *c); c->fd = -1; }

static int send_all(struct client *c, const void *p, int n) {
  const char *s = p;
  while (n > 0) {
    int r = send(c->fd, s, n, MSG_NOSIGNAL);
    if (r <= 0) { drop(c); return -1; }
    s += r; n -= r;
  }
  return 0;
}

static const char *header(const char *req, const char *name, char *val, int max) {
  int n = strlen(name);
  for (const char *p = req; (p = strstr(p, "\r\n")); ) {
    p += 2;
    if (!strncasecmp(p, name, n) && p[n] == ':') {
      p += n + 1; while (*p == ' ') p++;
      int i = 0; while (p[i] && p[i] != '\r' && i < max - 1) { val[i] = p[i]; i++; }
      val[i] = 0; return val;
    }
  }
  return 0;
}

static int auth_field(const char *auth, const char *name, char *val, int max) {
  char key[32]; snprintf(key, sizeof key, "%s=\"", name);
  const char *p = strstr(auth, key); if (!p) return 0;
  p += strlen(key);
  int i = 0; while (p[i] && p[i] != '"' && i < max - 1) { val[i] = p[i]; i++; }
  val[i] = 0; return 1;
}

static int same(const char *a, const char *b) { /* constant time */
  size_t n = strlen(a); if (n != strlen(b)) return 0;
  unsigned char d = 0; for (size_t i = 0; i < n; i++) d |= a[i] ^ b[i];
  return d == 0;
}

static int authorized(struct client *c, const char *req, const char *method) {
  if (!user[0] || c->local) return 1;
  char auth[1024], u[64], n[64], uri[512], r[64], ha2[33], want[33], tmp[1200];
  if (!header(req, "Authorization", auth, sizeof auth) || strncasecmp(auth, "Digest ", 7)) return 0;
  if (!auth_field(auth, "username", u, sizeof u) || !auth_field(auth, "nonce", n, sizeof n) ||
      !auth_field(auth, "uri", uri, sizeof uri) || !auth_field(auth, "response", r, sizeof r)) return 0;
  if (!c->nonce[0] || !same(n, c->nonce) || !same(u, user)) return 0;
  snprintf(tmp, sizeof tmp, "%s:%s", method, uri); md5_hex(tmp, ha2);
  snprintf(tmp, sizeof tmp, "%s:%s:%s", ha1, n, ha2); md5_hex(tmp, want);
  for (char *p = r; *p; p++) if (*p >= 'A' && *p <= 'F') *p += 32;
  return same(r, want);
}

static void base64(const unsigned char *in, int n, char *out) {
  static const char t[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
  int o = 0;
  for (int i = 0; i < n; i += 3) {
    unsigned v = in[i] << 16 | (i + 1 < n ? in[i + 1] << 8 : 0) | (i + 2 < n ? in[i + 2] : 0);
    out[o++] = t[v >> 18 & 63]; out[o++] = t[v >> 12 & 63];
    out[o++] = i + 1 < n ? t[v >> 6 & 63] : '='; out[o++] = i + 2 < n ? t[v & 63] : '=';
  }
  out[o] = 0;
}

static void reply(struct client *c, int code, const char *msg, const char *cseq, const char *extra, const char *body) {
  char r[2048];
  int n = snprintf(r, sizeof r, "RTSP/1.0 %d %s\r\nCSeq: %s\r\nServer: mijia360-free\r\n%s", code, msg, cseq, extra ? extra : "");
  if (body) n += snprintf(r + n, sizeof r - n, "Content-Type: application/sdp\r\nContent-Length: %d\r\n\r\n%s", (int)strlen(body), body);
  else n += snprintf(r + n, sizeof r - n, "\r\n");
  send_all(c, r, n);
}

static int known(const char *url) { /* /full, with or without a track after it */
  const char *p = strstr(url, "/full");
  return p && (p[5] == 0 || p[5] == '/');
}

static void handle(struct client *c, char *req) {
  char method[16] = "", url[512] = "", cseq[16] = "0", extra[512] = "", tr[256];
  sscanf(req, "%15s %511s", method, url);
  header(req, "CSeq", cseq, sizeof cseq);
  if (!strcmp(method, "OPTIONS")) {
    reply(c, 200, "OK", cseq, "Public: OPTIONS, DESCRIBE, SETUP, PLAY, TEARDOWN, GET_PARAMETER\r\n", 0); return;
  }
  if (!authorized(c, req, method)) {
    unsigned char r[16]; random_bytes(r, 16);
    for (int i = 0; i < 16; i++) sprintf(c->nonce + 2 * i, "%02x", r[i]);
    snprintf(extra, sizeof extra, "WWW-Authenticate: Digest realm=\"%s\", nonce=\"%s\"\r\n", REALM, c->nonce);
    reply(c, 401, "Unauthorized", cseq, extra, 0); return;
  }
  int ok = known(url);
  if (!strcmp(method, "DESCRIBE")) {
    if (!ok) { reply(c, 404, "Not Found", cseq, 0, 0); return; }
    if (!st.nsps || !st.npps) { reply(c, 503, "Service Unavailable", cseq, 0, 0); return; }
    char sps64[128], pps64[128], sdp[1024], base[600];
    base64(st.sps, st.nsps, sps64); base64(st.pps, st.npps, pps64);
    snprintf(sdp, sizeof sdp,
      "v=0\r\no=- 0 0 IN IP4 0.0.0.0\r\ns=mijia360-free\r\nt=0 0\r\nm=video 0 RTP/AVP 96\r\nc=IN IP4 0.0.0.0\r\n"
      "a=rtpmap:96 H264/90000\r\na=fmtp:96 packetization-mode=1;profile-level-id=%02x%02x%02x;sprop-parameter-sets=%s,%s\r\n"
      "a=control:trackID=0\r\n", st.sps[1], st.sps[2], st.sps[3], sps64, pps64);
    snprintf(base, sizeof base, "Content-Base: %s%s\r\n", url, url[strlen(url) - 1] == '/' ? "" : "/");
    reply(c, 200, "OK", cseq, base, sdp); return;
  }
  if (!strcmp(method, "SETUP")) {
    if (!ok) { reply(c, 404, "Not Found", cseq, 0, 0); return; }
    if (!header(req, "Transport", tr, sizeof tr) || !strstr(tr, "TCP")) {
      reply(c, 461, "Unsupported Transport", cseq, 0, 0); return; /* RTP over TCP only */
    }
    const char *il = strstr(tr, "interleaved=");
    int ch = il ? atoi(il + 12) & 0xfe : 0;
    c->vch = ch;
    if (!c->session) { random_bytes(&c->session, 4); c->session |= 1; }
    snprintf(extra, sizeof extra, "Transport: RTP/AVP/TCP;unicast;interleaved=%d-%d\r\nSession: %08x;timeout=60\r\n", ch, ch + 1, c->session);
    reply(c, 200, "OK", cseq, extra, 0); return;
  }
  if (!strcmp(method, "PLAY")) {
    if (!c->session) { reply(c, 455, "Method Not Valid in This State", cseq, 0, 0); return; }
    snprintf(extra, sizeof extra, "Session: %08x\r\nRange: npt=0.000-\r\n", c->session);
    reply(c, 200, "OK", cseq, extra, 0);
    c->playing = 1; c->wait_key = 1; want_key = 1; return;
  }
  if (!strcmp(method, "GET_PARAMETER")) { snprintf(extra, sizeof extra, "Session: %08x\r\n", c->session); reply(c, 200, "OK", cseq, extra, 0); return; }
  if (!strcmp(method, "TEARDOWN")) { reply(c, 200, "OK", cseq, 0, 0); drop(c); return; }
  reply(c, 501, "Not Implemented", cseq, 0, 0);
}

static void read_client(struct client *c) {
  int r = recv(c->fd, c->in + c->nin, sizeof c->in - 1 - c->nin, 0);
  if (r <= 0) { drop(c); return; }
  c->nin += r;
  for (;;) {
    if (c->nin >= 4 && c->in[0] == '$') { /* client RTCP over TCP: ignored */
      int n = 4 + ((unsigned char)c->in[2] << 8 | (unsigned char)c->in[3]);
      if (c->nin < n) break;
      memmove(c->in, c->in + n, c->nin - n); c->nin -= n; continue;
    }
    c->in[c->nin] = 0;
    char *end = strstr(c->in, "\r\n\r\n");
    if (!end) { if (c->nin >= (int)sizeof c->in - 1) drop(c); break; }
    int n = end + 4 - c->in; end[2] = 0;
    handle(c, c->in);
    if (c->fd < 0) return;
    memmove(c->in, c->in + n, c->nin - n); c->nin -= n;
  }
}

/* ---------- RTP ---------- */
/* Packets are joined into big sends: fewer system calls and fuller TCP segments. */
static unsigned char out[65536]; static int nout;
static void flush_out(struct client *c) { if (nout && c->fd >= 0) send_all(c, out, nout); nout = 0; }

static void rtp(struct client *c, const unsigned char *hdr, int nhdr, const unsigned char *d, int n, unsigned ts, int last) {
  int len = 12 + nhdr + n;
  if (nout + 4 + len > (int)sizeof out) flush_out(c);
  unsigned char *p = out + nout;
  p[0] = '$'; p[1] = c->vch; p[2] = len >> 8; p[3] = len;
  p[4] = 0x80; p[5] = 96 | (last ? 0x80 : 0);
  p[6] = st.seq >> 8; p[7] = st.seq; st.seq++;
  p[8] = ts >> 24; p[9] = ts >> 16; p[10] = ts >> 8; p[11] = ts;
  p[12] = st.ssrc >> 24; p[13] = st.ssrc >> 16; p[14] = st.ssrc >> 8; p[15] = st.ssrc;
  if (nhdr) memcpy(p + 16, hdr, nhdr);
  memcpy(p + 16 + nhdr, d, n); nout += 4 + len;
}

/* Room left in the client's send buffer. A client that is behind skips frames until the next
   key frame, so one slow Wi-Fi link never stalls the camera or the other clients. */
static int room(struct client *c) {
  int queued = 0;
  if (ioctl(c->fd, TIOCOUTQ, &queued) < 0) return 1 << 20;
  return c->sndbuf - queued;
}

static void send_nal(const unsigned char *nal, int n, unsigned ts, int last) {
  unsigned short seq0 = st.seq; /* every client gets the same numbering */
  for (int k = 0; k < MAXCLIENTS; k++) {
    struct client *c = &cl[k];
    if (c->fd < 0 || !c->playing || c->wait_key) continue;
    if (room(c) < n + n / 1400 * 20 + 64) { c->wait_key = 1; continue; }
    st.seq = seq0;
    if (n <= 1400) rtp(c, 0, 0, nal, n, ts, last);
    else { /* FU-A */
      unsigned char fu[2]; const unsigned char *p = nal + 1; int left = n - 1;
      fu[0] = (nal[0] & 0xe0) | 28;
      for (int first = 1; left > 0 && c->fd >= 0; first = 0) {
        int m = left > 1400 ? 1400 : left;
        fu[1] = (nal[0] & 0x1f) | (first ? 0x80 : 0) | (m == left ? 0x40 : 0);
        rtp(c, fu, 2, p, m, ts, last && m == left);
        p += m; left -= m;
      }
    }
    flush_out(c);
  }
  st.seq = seq0 + (n <= 1400 ? 1 : (n - 1 + 1399) / 1400);
}

/* Splits Annex B H.264 into NAL units, keeps SPS/PPS and sends them to the clients. */
static void publish(const unsigned char *d, int n, unsigned ts) {
  int key = 0, start[64], end[64], q = 0;
  for (int i = 0; i + 2 < n && q < 64; ) {
    if (d[i] == 0 && d[i + 1] == 0 && d[i + 2] == 1) {
      if (q) end[q - 1] = i > 0 && d[i - 1] == 0 ? i - 1 : i; /* 4-byte start code */
      start[q++] = i + 3; i += 3;
    } else i++;
  }
  if (!q) return;
  end[q - 1] = n;
  for (int k = 0; k < q; k++) {
    const unsigned char *nal = d + start[k]; int m = end[k] - start[k], t = nal[0] & 0x1f;
    if (m <= 0) continue;
    if (t == 7 && m <= (int)sizeof st.sps) { memcpy(st.sps, nal, m); st.nsps = m; }
    if (t == 8 && m <= (int)sizeof st.pps) { memcpy(st.pps, nal, m); st.npps = m; }
    if (t == 5) key = 1;
  }
  if (key) for (int k = 0; k < MAXCLIENTS; k++) if (cl[k].fd >= 0) cl[k].wait_key = 0;
  for (int k = 0; k < q; k++) {
    int m = end[k] - start[k];
    if (m > 0) send_nal(d + start[k], m, ts, k == q - 1);
  }
}

/* ---------- capture ---------- */
static void *capture(void *arg) {
  (void)arg;
  unsigned max = width * height * 3 / 2, last = 0, checked = now90k(); int quiet = 0;
  unsigned char *buf = malloc(max); if (!buf) die("frame buffer");
  while (!stopping) {
    if (now90k() - checked > 90000) { checked = now90k(); follow_sensor(); }
    if (want_key) { want_key = 0; gm_request_keyframe(link_); }   /* a new viewer does not wait for the next one */
    /* no gm_poll: a waiting gm_poll, or a check every 5 ms, gets 10 to 12 of the 15 fps; asking every 1 ms gets them all (measured 18/12/2026) */
    struct gm_frame f; memset(&f, 0, sizeof f); f.bind = link_; f.buf = buf; f.max = max;
    int r = gm_recv_multi_bitstreams(&f, 1);
    if (r < 0 || f.result < 0 || !f.len || f.len > max) {
      usleep(1000);
      if (++quiet == 5000) fprintf(stderr, "video: no frames (%d)\n", r);
      continue;
    }
    quiet = 0;
    unsigned ts = now90k(); if (ts == last) ts++;
    last = ts;
    pthread_mutex_lock(&mu); publish(buf, f.len, ts); pthread_mutex_unlock(&mu);
#ifdef STATS   /* test build only: frames from the encoder, longest gap, time spent sending */
    { static unsigned n, t0, gap, prev; unsigned nw = now90k(); n++; if (prev && nw - prev > gap) gap = nw - prev; prev = nw;
      if (!t0) t0 = nw; if (nw - t0 >= 10 * 90000) { fprintf(stderr, "stats: %u frames in 10 s, longest gap %u ms, sensor %d fps\n", n, gap / 90, fps); n = gap = 0; t0 = nw; } }
#endif
  }
  free(buf); return 0;
}

static void on_term(int sig) { (void)sig; stopping = 1; }

static void new_client(int srv) {
  struct sockaddr_in from; socklen_t fl = sizeof from;
  int c = accept(srv, (void *)&from, &fl), k = 0, one = 1, buf = 1 << 18; if (c < 0) return;
  while (k < MAXCLIENTS && cl[k].fd >= 0) k++;
  if (k == MAXCLIENTS) { close(c); return; }
  struct { long sec, usec; } to = { 10, 0 };   /* sends are sized to fit the buffer; this only catches a dead link */
  socklen_t len = sizeof buf;
  setsockopt(c, SOL_SOCKET, 21 /* SO_SNDTIMEO with 32-bit time */, &to, sizeof to);
  setsockopt(c, SOL_SOCKET, 32 /* SO_SNDBUFFORCE */, &buf, sizeof buf);   /* a whole key frame has to fit, and no more than about a second of video waits in it */
  setsockopt(c, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
  setsockopt(c, SOL_SOCKET, SO_KEEPALIVE, &one, sizeof one);
  memset(&cl[k], 0, sizeof cl[k]); cl[k].fd = c; cl[k].local = from.sin_addr.s_addr == htonl(INADDR_LOOPBACK);
  if (getsockopt(c, SOL_SOCKET, SO_SNDBUF, &cl[k].sndbuf, &len) < 0) cl[k].sndbuf = 65536;
  cl[k].sndbuf -= cl[k].sndbuf / 4;   /* the kernel counts its own overhead in the buffer */
}

int main(int argc, char **argv) {
  int port = 554;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "-p") && i + 1 < argc) port = atoi(argv[++i]);
    else if (!strcmp(argv[i], "-b") && i + 1 < argc && atoi(argv[i + 1]) >= 128 && atoi(argv[i + 1]) <= 8192) kbps = atoi(argv[++i]);
    else if (!strcmp(argv[i], "-a") && i + 1 < argc) {
      char *a = argv[++i], *colon = strchr(a, ':');
      if (!colon || colon == a || colon - a > 63 || strlen(colon + 1) != 32 || strspn(colon + 1, "0123456789abcdef") != 32) { fprintf(stderr, "-a user:ha1 (32 lowercase hex digits)\n"); return 2; }
      *colon = 0; snprintf(user, sizeof user, "%s", a); snprintf(ha1, sizeof ha1, "%s", colon + 1);
      memset(colon + 1, 0, 32);   /* hide it from the process list */
    } else { fprintf(stderr, "usage: video [-p port] [-a user:ha1] [-b kbps 128-8192]\n"); return 2; }
  }
  for (int k = 0; k < MAXCLIENTS; k++) cl[k].fd = -1;
  random_bytes(&st.ssrc, 4);

  /* the port first: while an old copy still lets go of the encoder it holds the port, and this one waits */
  int srv = socket(AF_INET, SOCK_STREAM, 0), one = 1; if (srv < 0) die("socket");
  setsockopt(srv, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(port);
  for (int n = 0; bind(srv, (void *)&a, sizeof a); n++) { if (n == 50) die("port"); usleep(200000); }

  open_encoder();
  signal(SIGPIPE, SIG_IGN); signal(SIGTERM, on_term); signal(SIGINT, on_term);   /* after the library, which sets its own */
  if (listen(srv, 8)) die("listen");
  pthread_t t; if (pthread_create(&t, 0, capture, 0)) die("thread");
  fprintf(stderr, "video: %dx%d %d fps, port %d, %s\n", width, height, fps, port, user[0] ? "password required" : "NO password");
  while (!stopping) {
    struct pollfd pf[1 + MAXCLIENTS]; int who[MAXCLIENTS], n = 1;
    pf[0].fd = srv;
    pthread_mutex_lock(&mu);
    for (int k = 0; k < MAXCLIENTS; k++) if (cl[k].fd >= 0) { who[n - 1] = k; pf[n++].fd = cl[k].fd; }
    pthread_mutex_unlock(&mu);
    for (int i = 0; i < n; i++) { pf[i].events = POLLIN; pf[i].revents = 0; }
    if (poll(pf, n, 500) <= 0) continue;
    pthread_mutex_lock(&mu);
    for (int i = 1; i < n; i++) if (pf[i].revents && cl[who[i - 1]].fd == pf[i].fd) read_client(&cl[who[i - 1]]);
    if (pf[0].revents) new_client(srv);
    pthread_mutex_unlock(&mu);
  }
  pthread_join(t, 0);
  close_encoder();
  return 0;
}
