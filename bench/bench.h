/* M1 device benchmark — shared declarations.
 *
 * The Miyoo Mini Plus has no 3D GPU. The only on-device presentation path is
 * the GL swap: SDL_GL_SwapWindow -> eglSwapBuffers -> GFX_CB (registered in
 * Mini_CreateWindow via glUpdateBufferSettings) -> MI_GFX_BitBlit to /dev/fb0.
 * The classic 2D surface path (SDL_GetWindowSurface + SDL_UpdateWindow) is a
 * no-op in the mini video driver (Mini_UpdateWindowFramebuffer returns 0) and
 * never reaches the screen. So every bench below renders through GLES2, which
 * on this device is a software rasterizer (no HW 3D) — consistent with the
 * "all software rendering" constraint.
 */
#ifndef BENCH_H
#define BENCH_H

#include <stdio.h>

#define WIN_W 640
#define WIN_H 480

/* No SDL: read /proc/meminfo and /proc/self/status. */
int  bench_meminfo(FILE *out);

/* GLES2: 50 textured 64x64 quads, 60 s. */
int  bench_sprites(FILE *out);

/* GLES2: scrolling tiled map with a simulated walk, 30 s. */
int  bench_map(FILE *out);

/* Current resident set size in kB (-1 if unavailable). */
long bench_rss_kb(void);

#endif /* BENCH_H */
