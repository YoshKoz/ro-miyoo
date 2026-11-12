/* M1 device benchmark — driver.
 *
 * Built twice (see build.sh bench):
 *   robench     meminfo + software 2D benches; writes results.txt fresh.
 *   robench_gl  (-DBENCH_GL) the GLES2/SwiftShader benches; appends to it.
 * Separate binaries so the software run's memory figures do not include
 * SwiftShader, and so a GL failure cannot cost the software results.
 *
 * launch.sh runs both from the app directory. ROBENCH_OUT overrides the
 * results path, ROBENCH_SECS the duration of each bench (host checks),
 * ROBENCH_SNAPSHOT writes the last scene frame as a PPM.
 */
#include "bench.h"

#include <stdio.h>
#include <stdlib.h>

#define RESULTS_PATH "/mnt/SDCARD/App/ROBench/results.txt"

#ifndef RO_VERSION
#define RO_VERSION "unknown"
#endif

static int secs_or(int def)
{
    const char *s = getenv("ROBENCH_SECS");
    int v = s ? atoi(s) : 0;
    return v > 0 && v < 600 ? v : def;
}

int main(void)
{
    const char *env_out = getenv("ROBENCH_OUT");
    const char *path = env_out ? env_out : RESULTS_PATH;
#ifdef BENCH_GL
    FILE *out = fopen(path, "a");
#else
    FILE *out = fopen(path, "w");
#endif
    if (!out)
        out = stdout; /* fall back if the SD path is not writable */

#ifdef BENCH_GL
    fprintf(out, "--- GLES2 / SwiftShader (robench_gl) ---\n\n");
    if (bench_gl_open(out) == 0) {
        bench_sprites(out, secs_or(20));
        bench_map(out, secs_or(20));
        bench_gl_close();
    } else {
        fprintf(out, "[gl] FAILED (gl_setup)\n\n");
    }
#else
    fprintf(out, "M1 ROBench results (build %s)\n", RO_VERSION);
    fprintf(out, "==================\n\n");
    bench_meminfo(out);
    fprintf(out, "--- software 2D (robench) ---\n\n");
    int pass = -1;
    if (bench_soft_open(out) == 0) {
        bench_soft_sprites(out, secs_or(20));
        pass = bench_soft_scene(out, secs_or(30));
        const char *snap = getenv("ROBENCH_SNAPSHOT");
        if (snap)
            bench_soft_snapshot(snap);
        bench_soft_close();
    }
    long avail = bench_mem_available_kb();
    fprintf(out, "[gate] soft_scene >= 30 fps: %s\n", pass == 1 ? "PASS" : pass == 0 ? "FAIL" : "ERROR");
    fprintf(out, "[gate] MemAvailable after the run: %ld kB (%s 64 MB)\n\n", avail,
            avail >= 64 * 1024 ? ">=" : "<");
#endif

    if (out != stdout) {
        fclose(out);
        fprintf(stdout, "results written to %s\n", path);
    }
    return 0;
}
