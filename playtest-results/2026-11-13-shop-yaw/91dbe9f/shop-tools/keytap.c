/* keytap: press Miyoo keys through /dev/input/event0, like the hardware. usage: keytap <ms-between> code[:hold_ms] ... */
#include <fcntl.h>
#include <linux/input.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <unistd.h>
static int fd;
static void ev(int type, int code, int val) { struct input_event e; memset(&e, 0, sizeof e); gettimeofday(&e.time, 0); e.type = type; e.code = code; e.value = val; write(fd, &e, sizeof e); }
int main(int argc, char **argv) {
    fd = open("/dev/input/event0", O_WRONLY);
    if (fd < 0) { perror("event0"); return 1; }
    int gap = atoi(argv[1]);
    for (int i = 2; i < argc; i++) {
        int code = atoi(argv[i]), hold = 80;
        char *c = strchr(argv[i], ':'); if (c) hold = atoi(c + 1);
        ev(EV_KEY, code, 1); ev(EV_SYN, 0, 0); usleep(hold * 1000);
        ev(EV_KEY, code, 0); ev(EV_SYN, 0, 0); usleep(gap * 1000);
    }
    return 0;
}
