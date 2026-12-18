/* sink: listens on 127.0.0.1:54322 in place of Xiaomi's miio_client while the cloud is off, and throws away what it reads.
 * Without it the stock video app retries every 5 s and never closes the failed socket (otd_sock_init), so it runs
 * out of its 1024 files about 85 minutes after boot. */
#include <arpa/inet.h>
#include <poll.h>
#include <signal.h>
#include <sys/socket.h>
#include <unistd.h>
int main(void) {
  struct pollfd p[9] = {{0}}; int n = 1, on = 1; char b[2048];
  struct sockaddr_in a = { .sin_family = AF_INET, .sin_port = htons(54322), .sin_addr.s_addr = htonl(INADDR_LOOPBACK) };
  signal(SIGPIPE, SIG_IGN);
  p[0].fd = socket(AF_INET, SOCK_STREAM, 0); p[0].events = POLLIN;
  setsockopt(p[0].fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
  for (int i = 0; bind(p[0].fd, (void *)&a, sizeof a); i++) { if (i == 30) return 1; sleep(1); }   /* miio_client may still be leaving */
  if (listen(p[0].fd, 4)) return 1;
  for (;;) {
    if (poll(p, n, -1) < 0) continue;
    for (int i = n - 1; i > 0; i--) if (p[i].revents && read(p[i].fd, b, sizeof b) <= 0) { close(p[i].fd); p[i] = p[--n]; }
    if (p[0].revents) {
      int f = accept(p[0].fd, 0, 0);
      if (f < 0) { sleep(1); continue; }
      if (n == 9) { close(p[1].fd); p[1] = p[--n]; }   /* full: the oldest leaves */
      p[n].fd = f; p[n].events = POLLIN; p[n++].revents = 0;
    }
  }
}
