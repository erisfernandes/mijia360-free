/* motor: moves the Mijia 360 720p head through /dev/motor (stock motor.ko driver, MS41909 chip).
 * Usage: motor h|v <steps> | motor pos
 * Negative steps go the other way. Each step takes about 180 ms (4 pulses of 45 ms in the driver).
 * The stock app calibrates at boot; then the driver keeps the position (h 0-31, v 0-15) and stops at the ends. */
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

/* Read from motor_ioctl: type 'M', all _IOW(int). The driver ignores the speed. */
#define H_DIR   0x40044D03
#define H_DIST  0x40044D04
#define H_GET   0x40044D05
#define V_DIR   0x40044D17
#define V_DIST  0x40044D18
#define V_GET   0x40044D19

static int move(int fd, unsigned long dir_cmd, unsigned long dist_cmd, int steps) {
    int dir = steps > 0, n = abs(steps);
    if (ioctl(fd, dir_cmd, &dir) < 0 || ioctl(fd, dist_cmd, &n) < 0) { perror("ioctl"); return 1; }
    return 0;
}

int main(int argc, char **argv) {
    int fd = open("/dev/motor", O_RDWR), h = 0, v = 0;
    if (fd < 0) { perror("/dev/motor"); return 1; }
    if (argc == 3 && (!strcmp(argv[1], "h") || !strcmp(argv[1], "v"))) {
        int p = atoi(argv[2]);
        if (p < -99 || p > 99) { fprintf(stderr, "steps from -99 to 99\n"); return 2; }
        if (argv[1][0] == 'h' ? move(fd, H_DIR, H_DIST, p) : move(fd, V_DIR, V_DIST, p)) return 1;
    } else if (!(argc == 2 && !strcmp(argv[1], "pos"))) {
        fprintf(stderr, "usage: motor h|v <steps> | motor pos\n");
        return 2;
    }
    ioctl(fd, H_GET, &h);
    ioctl(fd, V_GET, &v);
    printf("h=%d v=%d\n", h, v);
    return 0;
}
