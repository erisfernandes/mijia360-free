/* tlsd: HTTPS for the camera page. Port 443 decrypts and passes the bytes to busybox httpd on 127.0.0.1:8080;
 * port 80 sends to https://, or serves the page itself while the camera has no account yet or its owner chose no HTTPS
 * (HTTPS=0 in the settings file), so a new camera opens without a browser warning. Each client gets its own process.
 * Key and certificate in /mnt/data/mijia360 (the camera's memory, never the card), made at the first start:
 * self-signed P-256, so the browser asks once per device to trust it.
 * Usage: tlsd [key dir] [name] [page port] [settings file]   (defaults /mnt/data/mijia360 mijia360-free 8080). Built with mbedTLS 3.6.2 (Apache-2.0): scripts/build/build-tlsd.sh */
#define _GNU_SOURCE
#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#include "mbedtls/ctr_drbg.h"
#include "mbedtls/entropy.h"
#include "mbedtls/net_sockets.h"
#include "mbedtls/pk.h"
#include "mbedtls/ssl.h"
#include "mbedtls/oid.h"
#include "mbedtls/x509_crt.h"

static mbedtls_entropy_context ent;
static mbedtls_ctr_drbg_context rng;
static mbedtls_pk_context key;
static mbedtls_x509_crt crt;
static mbedtls_ssl_config conf;
static const char *CONF;   /* config.txt; none: port 80 always sends to https */
static int BACKEND = 8080;   /* the page, plain HTTP on 127.0.0.1 */

static int listen_on(int port) {
  int s = socket(AF_INET, SOCK_STREAM, 0), one = 1;
  setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
  struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(port) };
  if (s < 0 || bind(s, (struct sockaddr *)&a, sizeof a) || listen(s, 8)) { fprintf(stderr, "tlsd: port %d busy\n", port); return -1; }
  return s;
}

static int write_file(const char *path, const unsigned char *p, mode_t mode) {
  FILE *f = fopen(path, "w"); if (!f) return -1;
  int ok = fputs((const char *)p, f) >= 0; ok &= fclose(f) == 0;
  chmod(path, mode); return ok ? 0 : -1;
}

static const char *NAME = "mijia360-free";
static char ip_now[16];   /* the address in the certificate */

/* the key, made once; the certificate, made again when the camera's address changes, because a browser only trusts
 * it for the names and addresses written in it. Self-signed CA (as openssl req -x509 makes it), so iPhone and Windows
 * can trust it. Valid 2025 to 2045: the camera clock may still be 1970 when it is made. */
static int make_cert(const char *kf, const char *cf, const char *ipf, const char *ip) {
  static unsigned char pem[4096];
  mbedtls_pk_context k; mbedtls_x509write_cert w; mbedtls_pk_init(&k); mbedtls_x509write_crt_init(&w);
  unsigned char serial[16], ipb[4]; int r = -1;
  if (access(kf, R_OK)) {
    if (mbedtls_pk_setup(&k, mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY)) ||
        mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1, mbedtls_pk_ec(k), mbedtls_ctr_drbg_random, &rng) ||
        mbedtls_pk_write_key_pem(&k, pem, sizeof pem) || write_file(kf, pem, 0600)) goto out;
  } else if (mbedtls_pk_parse_keyfile(&k, kf, 0, mbedtls_ctr_drbg_random, &rng)) goto out;
  char dn[64]; snprintf(dn, sizeof dn, "CN=%s", NAME);
  mbedtls_x509_san_list san_ip = { { MBEDTLS_X509_SAN_IP_ADDRESS, { .unstructured_name = { MBEDTLS_ASN1_OCTET_STRING, 4, ipb } } }, 0 };
  mbedtls_x509_san_list san = { { MBEDTLS_X509_SAN_DNS_NAME, { .unstructured_name = { MBEDTLS_ASN1_IA5_STRING, strlen(NAME), (unsigned char *)NAME } } }, 0 };
  if (ip[0] && inet_pton(AF_INET, ip, ipb) == 1) san.next = &san_ip;
  mbedtls_ctr_drbg_random(&rng, serial, sizeof serial); serial[0] &= 0x7f;
  mbedtls_x509write_crt_set_subject_key(&w, &k); mbedtls_x509write_crt_set_issuer_key(&w, &k);
  mbedtls_x509write_crt_set_md_alg(&w, MBEDTLS_MD_SHA256);
  if (mbedtls_x509write_crt_set_subject_name(&w, dn) || mbedtls_x509write_crt_set_issuer_name(&w, dn) ||
      mbedtls_x509write_crt_set_serial_raw(&w, serial, sizeof serial) ||
      mbedtls_x509write_crt_set_validity(&w, "20250101000000", "20450101000000") ||
      mbedtls_x509write_crt_set_basic_constraints(&w, 1, 0) ||
      mbedtls_x509write_crt_set_key_usage(&w, MBEDTLS_X509_KU_DIGITAL_SIGNATURE | MBEDTLS_X509_KU_KEY_CERT_SIGN) ||
      mbedtls_x509write_crt_set_subject_key_identifier(&w) || mbedtls_x509write_crt_set_authority_key_identifier(&w) ||
      mbedtls_x509write_crt_set_subject_alternative_name(&w, &san) ||
      mbedtls_x509write_crt_pem(&w, pem, sizeof pem, mbedtls_ctr_drbg_random, &rng) || write_file(cf, pem, 0644) ||
      write_file(ipf, (const unsigned char *)ip, 0644)) goto out;
  r = 0;
out:
  mbedtls_pk_free(&k); mbedtls_x509write_crt_free(&w); return r;
}

/* the camera's address as this client reached it; "" for the camera itself */
static void local_ip(int c, char *ip) {
  struct sockaddr_in me; socklen_t l = sizeof me; ip[0] = 0;
  if (!getsockname(c, (struct sockaddr *)&me, &l) && me.sin_addr.s_addr != htonl(INADDR_LOOPBACK)) inet_ntop(AF_INET, &me.sin_addr, ip, 16);
}

static int send_all(int fd, const unsigned char *p, int n) {
  while (n > 0) { int r = send(fd, p, n, MSG_NOSIGNAL); if (r <= 0) return -1; p += r; n -= r; }
  return 0;
}

static int backend(void) {
  int up = socket(AF_INET, SOCK_STREAM, 0);
  struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(BACKEND), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
  return up >= 0 && !connect(up, (struct sockaddr *)&a, sizeof a) ? up : -1;
}

/* port 80 serves the page: chosen so, or no account yet. A camera from before this choice has an account: https */
static int plain(void) {
  FILE *f = CONF ? fopen(CONF, "r") : 0; char l[512]; int account = 0, https = -1;
  if (!CONF) return 0;
  if (!f) return errno == ENOENT;
  while (fgets(l, sizeof l, f)) {
    if (!strncmp(l, "HA1=", 4) && l[4] > ' ') account = 1;
    if (https < 0 && !strncmp(l, "HTTPS=", 6)) https = l[6] != '0';
  }
  fclose(f); return https < 0 ? !account : !https;
}

static void serve_plain(int c) {
  static unsigned char b[16384]; int up = backend(); if (up < 0) return;
  struct pollfd p[2] = { { c, POLLIN, 0 }, { up, POLLIN, 0 } };
  while (poll(p, 2, 120000) > 0)
    for (int i = 0; i < 2; i++) if (p[i].revents) {
      int r = recv(p[i].fd, b, sizeof b, 0);
      if (r <= 0 || send_all(p[!i].fd, b, r)) return;
    }
}

static void serve_tls(int c) {
  mbedtls_ssl_context ssl; mbedtls_net_context net = { c }; mbedtls_ssl_init(&ssl);
  struct timeval tv = { 20, 0 }; setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);   /* a stuck handshake ends */
  if (mbedtls_ssl_setup(&ssl, &conf)) return;
  mbedtls_ssl_set_bio(&ssl, &net, mbedtls_net_send, mbedtls_net_recv, 0);
  int r; while ((r = mbedtls_ssl_handshake(&ssl)) == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE) ;
  if (r) return;
  tv.tv_sec = 0; setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  int up = backend(); if (up < 0) return;
  static unsigned char b[16384];
  struct pollfd p[2] = { { c, POLLIN, 0 }, { up, POLLIN, 0 } };
  for (;;) {
    if (!mbedtls_ssl_get_bytes_avail(&ssl) && poll(p, 2, 120000) <= 0) break;   /* 2 min without a byte: gone */
    if (mbedtls_ssl_get_bytes_avail(&ssl) || p[0].revents) {
      r = mbedtls_ssl_read(&ssl, b, sizeof b);
      if (r == MBEDTLS_ERR_SSL_WANT_READ || r == MBEDTLS_ERR_SSL_WANT_WRITE || r == MBEDTLS_ERR_SSL_RECEIVED_NEW_SESSION_TICKET) continue;
      if (r <= 0 || send_all(up, b, r)) break;
    }
    if (p[1].revents) {
      r = recv(up, b, sizeof b, 0); if (r <= 0) break;
      for (int o = 0; o < r; ) {
        int w = mbedtls_ssl_write(&ssl, b + o, r - o);
        if (w == MBEDTLS_ERR_SSL_WANT_WRITE || w == MBEDTLS_ERR_SSL_WANT_READ) continue;
        if (w <= 0) goto end;
        o += w;
      }
    }
  }
end:
  mbedtls_ssl_close_notify(&ssl); close(up);
}

/* port 80: the same address, on https */
static void serve_redirect(int c) {
  char req[2048] = "", host[256] = "", path[1024] = "/"; int n = 0;
  struct timeval tv = { 5, 0 }; setsockopt(c, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  while (n < (int)sizeof req - 1 && !strstr(req, "\r\n\r\n")) { int r = recv(c, req + n, sizeof req - 1 - n, 0); if (r <= 0) break; n += r; req[n] = 0; }
  sscanf(req, "%*s %1023s", path);
  const char *h = strcasestr(req, "\r\nHost:");
  if (h) { h += 7; while (*h == ' ') h++; int i = 0; while (h[i] && h[i] != '\r' && h[i] != ':' && i < (int)sizeof host - 1) { host[i] = h[i]; i++; } host[i] = 0; }
  for (char *p = host; *p; p++) if (!strchr("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-[]", *p)) { host[0] = 0; break; }
  if (path[0] != '/' || strpbrk(path, "\r\n")) strcpy(path, "/");
  if (!host[0]) { struct sockaddr_in me; socklen_t l = sizeof me; getsockname(c, (struct sockaddr *)&me, &l); inet_ntop(AF_INET, &me.sin_addr, host, sizeof host); }
  char out[1600]; int m = snprintf(out, sizeof out, "HTTP/1.0 302 Found\r\nCache-Control: no-store\r\nLocation: https://%s%s\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", host, path);
  send_all(c, (unsigned char *)out, m);
}

int main(int argc, char **argv) {
  const char *dir = argc > 1 ? argv[1] : "/mnt/data/mijia360";
  if (argc > 2) NAME = argv[2];
  if (argc > 3) BACKEND = atoi(argv[3]);
  if (argc > 4) CONF = argv[4];
  char kf[256], cf[256], ipf[256]; snprintf(kf, sizeof kf, "%s/tls.key", dir); snprintf(cf, sizeof cf, "%s/tls.crt", dir); snprintf(ipf, sizeof ipf, "%s/tls.ip", dir);
  mkdir(dir, 0700);
  mbedtls_entropy_init(&ent); mbedtls_ctr_drbg_init(&rng); mbedtls_pk_init(&key); mbedtls_x509_crt_init(&crt); mbedtls_ssl_config_init(&conf);
  if (psa_crypto_init() != PSA_SUCCESS || mbedtls_ctr_drbg_seed(&rng, mbedtls_entropy_func, &ent, (const unsigned char *)"tlsd", 4)) { fprintf(stderr, "tlsd: no random\n"); return 1; }
  FILE *f = fopen(ipf, "r"); if (f) { if (!fgets(ip_now, sizeof ip_now, f)) ip_now[0] = 0; fclose(f); }
  if (access(kf, R_OK) || access(cf, R_OK) || !f) {
    fprintf(stderr, "tlsd: making the key and certificate\n");
    if (make_cert(kf, cf, ipf, ip_now)) { fprintf(stderr, "tlsd: could not write %s\n", dir); return 1; }
  }
  if (mbedtls_x509_crt_parse_file(&crt, cf) || mbedtls_pk_parse_keyfile(&key, kf, 0, mbedtls_ctr_drbg_random, &rng)) { fprintf(stderr, "tlsd: bad key or certificate in %s\n", dir); return 1; }
  if (mbedtls_ssl_config_defaults(&conf, MBEDTLS_SSL_IS_SERVER, MBEDTLS_SSL_TRANSPORT_STREAM, MBEDTLS_SSL_PRESET_DEFAULT) ||
      mbedtls_ssl_conf_own_cert(&conf, &crt, &key)) { fprintf(stderr, "tlsd: bad configuration\n"); return 1; }
  mbedtls_ssl_conf_rng(&conf, mbedtls_ctr_drbg_random, &rng);
  mbedtls_ssl_conf_min_tls_version(&conf, MBEDTLS_SSL_VERSION_TLS1_2);
  signal(SIGCHLD, SIG_IGN); signal(SIGPIPE, SIG_IGN);
  int s443 = listen_on(443), s80 = listen_on(80);
  if (s443 < 0) return 1;
  struct pollfd p[2] = { { s443, POLLIN, 0 }, { s80, POLLIN, 0 } };
  for (;;) {
    if (poll(p, s80 < 0 ? 1 : 2, -1) <= 0) continue;
    for (int i = 0; i < 2; i++) if (p[i].revents & POLLIN) {
      int c = accept(p[i].fd, 0, 0); if (c < 0) continue;
      pid_t pid = fork();
      if (pid == 0) {
        close(s443); if (s80 >= 0) close(s80);
        mbedtls_ctr_drbg_reseed(&rng, 0, 0);   /* the child must not repeat the parent's random numbers */
        if (i == 0) serve_tls(c); else if (plain()) serve_plain(c); else serve_redirect(c);
        _exit(0);
      }
      char ip[16]; local_ip(c, ip); close(c);
      if (ip[0] && strcmp(ip, ip_now)) {   /* new address: certificate again with it, and start over with that */
        fprintf(stderr, "tlsd: certificate for %s\n", ip);
        if (!make_cert(kf, cf, ipf, ip)) { close(s443); if (s80 >= 0) close(s80); sleep(1); execv("/proc/self/exe", argv); }
        snprintf(ip_now, sizeof ip_now, "%s", ip);   /* could not write: keep serving, try no more */
      }
    }
  }
}
