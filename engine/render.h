/* Software renderer (engine/soft_gfx.c): RO ground cells + sprite atlases, Y-sorted entities, SDL2_ttf HUD.
 * Draws into an RGB565 framebuffer; the caller presents it. */
#ifndef RO_RENDER_H
#define RO_RENDER_H

#include <stdint.h>
#include "core.h"

typedef struct RoRenderer RoRenderer;

RoRenderer *ro_render_alloc(void);
/* asset_dir holds sprites/<name>.{png,rspr}; map_path's .rgnd/_ground.png sit next to it */
int  ro_render_init(RoRenderer *r, const char *font_path, const char *asset_dir, const char *map_path);
void ro_render_free(RoRenderer *r);
void ro_render_frame(RoRenderer *r, const RoWorld *w);
/* The finished frame: RO_SCREEN_W x RO_SCREEN_H RGB565, valid until ro_render_free. */
const uint16_t *ro_render_pixels(const RoRenderer *r);
/* Per-section draw cost, accumulated over frames until taken (perf log). */
enum { RP_CLEAR, RP_GROUND, RP_SHADOW, RP_SPRITE, RP_HUD, RP_TEXT, RP_N };
typedef struct {
    double ms[RP_N];     /* summed milliseconds per section */
    long frames;         /* frames summed */
    long text_renders;   /* HUD lines re-rendered with SDL_ttf (cache misses) */
    long sprites;        /* monsters + items + player drawn */
    long cells;          /* ground cells / tiles drawn */
} RoRenderProf;
/* Copy the accumulated counters into *out and reset them. */
void ro_render_prof_take(RoRenderer *r, RoRenderProf *out);
/* Short status line drawn top-right (e.g. fps); empty string hides it. */
void ro_render_set_debug(RoRenderer *r, const char *line);

#endif
