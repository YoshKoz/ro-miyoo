/* M1 device benchmark — shared declarations.
 *
 * The Miyoo Mini Plus has no 3D GPU. Two presentation paths exist in the
 * steward-fu SDL2 port, and the benchmark measures both:
 *
 *   robench    (soft.c)  CPU-drawn RGB565 frame -> SDL_Renderer "Miyoo Mini"
 *                        -> MI_GFX 2D blitter -> /dev/fb0. No GL.
 *   robench_gl (gles.c)  GLES2 via SwiftShader (CPU) -> eglSwapBuffers ->
 *                        GFX_CB -> MI_GFX -> /dev/fb0. The 2026-11-12 baseline.
 *
 * The classic surface path (SDL_GetWindowSurface + SDL_UpdateWindowSurface)
 * is a no-op in the mini video driver and never reaches the screen.
 */
#ifndef BENCH_H
#define BENCH_H

#include <stdio.h>

#define WIN_W 640
#define WIN_H 480

/* No SDL: read /proc/meminfo and /proc/self/status. */
int  bench_meminfo(FILE *out);

/* Current resident set size in kB (-1 if unavailable). */
long bench_rss_kb(void);

/* MemAvailable in kB (-1 if unavailable). */
long bench_mem_available_kb(void);

/* Software 2D path: one window + renderer shared by both benches. */
int  bench_soft_open(FILE *out);
void bench_soft_close(void);
int  bench_soft_sprites(FILE *out, int secs);
/* Returns 1 if it reached 30 fps, 0 if not, -1 on error. */
int  bench_soft_scene(FILE *out, int secs);
int  bench_soft_snapshot(const char *path);

/* GLES2 path: one window + context shared by both benches. */
int  bench_gl_open(FILE *out);
void bench_gl_close(void);
int  bench_sprites(FILE *out, int secs);
int  bench_map(FILE *out, int secs);

#endif /* BENCH_H */
