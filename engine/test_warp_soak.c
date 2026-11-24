/* Offline warp soak: load and free maps over and over and watch resident memory.
 * Full build (host SDL2_ttf): real world loader + real renderer per map, like a warp does.
 * -DWARP_SOAK_CORE_ONLY: world loader only, links without SDL, so it also builds for ARM and runs under qemu-arm.
 * usage: test_warp_soak <asset dir> <font file> [cycles] [rss growth limit in KiB]
 * Exit 0 pass, 1 growth over the limit or a load failure, 2 usage. */
#include "core.h"
#ifndef WARP_SOAK_CORE_ONLY
#include "render.h"
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static long status_kib(const char *key) {
    FILE *f = fopen("/proc/self/status", "r");
    char line[128];
    long v = -1;
    size_t n = strlen(key);
    while (f && fgets(line, sizeof line, f))
        if (strncmp(line, key, n) == 0) { v = atol(line + n); break; }
    if (f) fclose(f);
    return v;
}

int main(int argc, char **argv) {
    if (argc < 3) { fprintf(stderr, "usage: %s <asset dir> <font> [cycles] [limit KiB]\n", argv[0]); return 2; }
    const char *assets = argv[1], *font = argv[2];
    int cycles = argc > 3 ? atoi(argv[3]) : 100;
    long limit = argc > 4 ? atol(argv[4]) : 2048;
    static const char *const maps[] = { "prontera", "prt_fild08", "prontera", "prt_in", "prontera",
                                        "izlude", "prontera", "prt_castle" };
    const int n_maps = (int)(sizeof maps / sizeof maps[0]);
    long base = 0, last = 0, peak = 0;
    int warps = 0;
    (void)font;
    for (int c = 0; c < cycles; c++) {
        for (int m = 0; m < n_maps; m++) {
            char path[512];
            snprintf(path, sizeof path, "%s/maps/%s.rmap", assets, maps[m]);
            RoWorld *w = calloc(1, sizeof *w);
            if (!w || !ro_world_new(w, path)) { fprintf(stderr, "FAIL load %s\n", path); return 1; }
#ifndef WARP_SOAK_CORE_ONLY
            RoRenderer *r = ro_render_alloc();
            if (!r || !ro_render_init(r, font, assets, path)) { fprintf(stderr, "FAIL render %s\n", path); return 1; }
            for (int f = 0; f < 3; f++) ro_render_frame(r, w);
            ro_render_free(r);
#endif
            ro_world_free(w);
            free(w);
            warps++;
        }
        long rss = status_kib("VmRSS:");
        long hwm = status_kib("VmHWM:");
        if (hwm > peak) peak = hwm;
        if (c == 4) base = rss;      /* caches are warm after a few cycles */
        last = rss;
        if (c < 5 || c % 10 == 9 || c == cycles - 1)
            printf("cycle %3d warps %4d rss %7ld KiB hwm %7ld KiB\n", c + 1, warps, rss, hwm);
    }
    long growth = base > 0 ? last - base : 0;
    printf("%s: %d warps, rss after warm-up %ld KiB, final %ld KiB, growth %ld KiB (limit %ld), peak %ld KiB\n",
           growth <= limit ? "PASS" : "FAIL", warps, base, last, growth, limit, peak);
    return growth <= limit ? 0 : 1;
}
