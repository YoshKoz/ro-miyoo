/* Bounded input helper. Fail on invalid arguments/write errors; release an owned key on signals. */
#define _DEFAULT_SOURCE
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
static int fd = -1;
static volatile sig_atomic_t cancelled, down = -1;
static void stop(int sig) { cancelled = sig; }
static int ev(int code, int value) {
    struct input_event events[2] = {
        { .type = EV_KEY, .code = (unsigned short)code, .value = value },
        { .type = EV_SYN, .code = SYN_REPORT }
    };
    return write(fd, events, sizeof events) == (ssize_t)sizeof events;
}
static int number(const char *text, int max, int *value) {
    char *end;
    errno = 0;
    long result = strtol(text, &end, 10);
    if (errno || !*text || *end || result < 0 || result > max) return 0;
    *value = (int)result;
    return 1;
}
int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--protocol")) { puts("KEYTAP_OWNED_V1"); return 0; }
    int gap;
    if (argc < 3 || argc > 202 || !number(argv[1], 5000, &gap)) return 64;
    /* Validate the entire script before emitting anything. */
    int keys[200], holds[200];
    for (int i = 2; i < argc; i++) {
        char arg[64];
        if (strlen(argv[i]) >= sizeof arg) return 64;
        strcpy(arg, argv[i]);
        char *colon = strchr(arg, ':');
        holds[i-2] = 80;
        if (colon) { *colon++ = 0; if (!number(colon, 5000, &holds[i-2])) return 64; }
        if (!number(arg, KEY_MAX - 1, &keys[i-2])) return 64;
        switch (keys[i-2]) {
            case 103: case 108: case 105: case 106: case 57: case 29:
            case 42: case 56: case 28: case 1: case 97: break;
            default: return 64;
        }
    }
    const char *device = getenv("KEYTAP_DEVICE");
    fd = open(device ? device : "/dev/input/event0", O_WRONLY);
    if (fd < 0) { perror("event0"); return 1; }
    signal(SIGTERM, stop); signal(SIGINT, stop); signal(SIGHUP, stop);
    int rc = 0;
    for (int i = 0; i < argc - 2 && !cancelled; i++) {
        down = keys[i];
        if (!ev(down, 1)) { rc = 1; break; }
        usleep((useconds_t)holds[i] * 1000);
        if (!ev(down, 0)) { rc = 1; break; }
        down = -1;
        if (!cancelled) usleep((useconds_t)gap * 1000);
    }
    if (down >= 0 && !ev(down, 0)) rc = 1;
    close(fd);
    return cancelled ? 128 + cancelled : rc;
}
