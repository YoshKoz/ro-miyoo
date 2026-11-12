/* M1 device benchmark — memory probe (no SDL).
 *
 * Reads the device's /proc/meminfo and the process's /proc/self/status to
 * record total/free/available RAM and the process resident set size. This is
 * the "free RAM >= 64 MB" half of the M1 go/no-go gate.
 */
#include "bench.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

/* Read the first integer value on the line that begins with `key`.
 * Lines look like "MemTotal:       123456 kB" or "VmRSS:      1234 kB". */
static long read_proc_long(const char *path, const char *key)
{
    FILE *f = fopen(path, "r");
    if (!f)
        return -1;
    char line[256];
    long val = -1;
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, key, strlen(key)) == 0) {
            char *p = strchr(line, ':');
            if (p)
                val = strtol(p + 1, NULL, 10);
            break;
        }
    }
    fclose(f);
    return val;
}

long bench_rss_kb(void)
{
    return read_proc_long("/proc/self/status", "VmRSS:");
}

long bench_mem_available_kb(void)
{
    return read_proc_long("/proc/meminfo", "MemAvailable:");
}

int bench_meminfo(FILE *out)
{
    long total = read_proc_long("/proc/meminfo", "MemTotal:");
    long free  = read_proc_long("/proc/meminfo", "MemFree:");
    long avail = read_proc_long("/proc/meminfo", "MemAvailable:");
    long buff  = read_proc_long("/proc/meminfo", "Buffers:");
    long cache = read_proc_long("/proc/meminfo", "Cached:");
    long rss   = bench_rss_kb();

    fprintf(out, "[meminfo]\n");
    fprintf(out, "MemTotal:      %ld kB\n", total);
    fprintf(out, "MemFree:       %ld kB\n", free);
    fprintf(out, "MemAvailable:  %ld kB\n", avail);
    fprintf(out, "Buffers:       %ld kB\n", buff);
    fprintf(out, "Cached:        %ld kB\n", cache);
    fprintf(out, "VmRSS(start):  %ld kB\n", rss);
    fprintf(out, "\n");

    fprintf(stdout, "[meminfo] total=%ld free=%ld avail=%ld kB\n",
            total, free, avail);
    return 0;
}
