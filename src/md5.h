/* MD5 (RFC 1321), only for RTSP Digest authentication. md5_hex writes 32 hex digits and a final NUL. */
#ifndef MD5_H
#define MD5_H
#include <stdint.h>
#include <string.h>
#include <stdio.h>

static inline uint32_t md5_rol(uint32_t x, int c) { return (x << c) | (x >> (32 - c)); }

static void md5_bloco(uint32_t h[4], const unsigned char *b) {
  static const uint32_t K[64] = {
    0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501,
    0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821,
    0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
    0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a,
    0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
    0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
    0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1,
    0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391 };
  static const int R[64] = { 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22,
    5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20,
    4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23,
    6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21 };
  uint32_t w[16], a = h[0], b2 = h[1], c = h[2], d = h[3];
  for (int i = 0; i < 16; i++) w[i] = b[4 * i] | b[4 * i + 1] << 8 | b[4 * i + 2] << 16 | (uint32_t)b[4 * i + 3] << 24;
  for (int i = 0; i < 64; i++) {
    uint32_t f; int g;
    if (i < 16) { f = (b2 & c) | (~b2 & d); g = i; }
    else if (i < 32) { f = (d & b2) | (~d & c); g = (5 * i + 1) & 15; }
    else if (i < 48) { f = b2 ^ c ^ d; g = (3 * i + 5) & 15; }
    else { f = c ^ (b2 | ~d); g = (7 * i) & 15; }
    uint32_t t = d; d = c; c = b2;
    b2 = b2 + md5_rol(a + f + K[i] + w[g], R[i]);
    a = t;
  }
  h[0] += a; h[1] += b2; h[2] += c; h[3] += d;
}

static void md5_hex(const char *txt, char out[33]) {
  uint32_t h[4] = { 0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476 };
  size_t n = strlen(txt), i = 0;
  unsigned char b[64];
  for (; i + 64 <= n; i += 64) md5_bloco(h, (const unsigned char *)txt + i);
  size_t r = n - i; memset(b, 0, 64); memcpy(b, txt + i, r); b[r] = 0x80;
  if (r >= 56) { md5_bloco(h, b); memset(b, 0, 64); }
  uint64_t bits = (uint64_t)n * 8;
  for (int k = 0; k < 8; k++) b[56 + k] = bits >> (8 * k);
  md5_bloco(h, b);
  for (int k = 0; k < 16; k++) sprintf(out + 2 * k, "%02x", (h[k / 4] >> (8 * (k % 4))) & 0xff);
}
#endif
