/* counts packets that leave or reach the camera by remote address; prints DNS names asked; never stores content */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <linux/if_packet.h>
#include <arpa/inet.h>
#include <sys/syscall.h>
struct e { unsigned ip; int proto, port, out, in; unsigned long bout, bin; } t[512]; int n;
static char names[200][80]; static int cnt[200], nn;
static int total, hit[16];
static long up(void) { struct { long s, n; } x; syscall(263, 1, &x); return x.s; }
int main(int c, char **v) {
  int s = socket(AF_PACKET, SOCK_DGRAM, htons(3)); if (s < 0) { perror("socket"); return 1; }
  struct { long s, u; } to = { 1, 0 }; setsockopt(s, SOL_SOCKET, 20, &to, sizeof to);
  long end = up() + atoi(v[1]); unsigned char b[2048];
  while (up() < end) {
    struct sockaddr_ll a; socklen_t l = sizeof a; int r = recvfrom(s, b, sizeof b, 0, (void *)&a, &l);
    if (r < 20 || a.sll_hatype == 772 || a.sll_protocol != htons(0x0800)) continue; total++;
    int h = (b[0] & 15) * 4, out = a.sll_pkttype == PACKET_OUTGOING, p = b[9], port = 0; unsigned ip; memcpy(&ip, b + (out ? 16 : 12), 4);
    if (p == 6 || p == 17) port = out ? b[h + 2] << 8 | b[h + 3] : b[h] << 8 | b[h + 1];
    if (out && p == 17 && port == 53) { char q[80]; int o = 0, i = h + 20; while (i < r && b[i] && o < 70) { int k = b[i++]; while (k-- && i < r && o < 78) q[o++] = b[i++]; q[o++] = '.'; } q[o] = 0;
      int j = 0; while (j < nn && strcmp(names[j], q)) j++; if (j == nn && nn < 200) strcpy(names[nn++], q); if (j < 200) cnt[j]++; }
    if (out) for (int k = 2; k < c && k < 18; k++) { int m = strlen(v[k]); if (m < 5) continue; for (int i = h; i + m <= r; i++) if (!memcmp(b + i, v[k], m)) { hit[k - 2]++; unsigned char *q = (void *)&ip; if (q[0] != 192) hit[k - 2] += 100000; break; } }
    if (port == 23 || (p == 6 && port > 30000)) port = -1;
    int j = 0; while (j < n && (t[j].ip != ip || t[j].proto != p || t[j].port != port)) j++;
    if (j == n) { if (n == 512) continue; n++; t[j].ip = ip; t[j].proto = p; t[j].port = port; }
    if (out) t[j].out++, t[j].bout += r; else t[j].in++, t[j].bin += r;
  }
  for (int j = 0; j < n; j++) printf("%s proto %d port %d out %d (%lu B) in %d (%lu B)\n", inet_ntoa(*(struct in_addr *)&t[j].ip), t[j].proto, t[j].port, t[j].out, t[j].bout, t[j].in, t[j].bin);
  for (int j = 0; j < nn; j++) printf("dns %s %d\n", names[j], cnt[j]);
  for (int k = 2; k < c && k < 18; k++) printf("pattern %d (len %d): %d packets out, %d of them to the internet\n", k - 2, (int)strlen(v[k]), hit[k - 2] % 100000, hit[k - 2] / 100000); printf("total %d\n", total); puts("END"); return 0;
}
