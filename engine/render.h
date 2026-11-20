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
/* Still captures: call after the first scene frame to finish its presentation fade.
 * Does not advance the simulation or change normal realtime transitions. */
void ro_render_finish_transition(RoRenderer *r);
/* The finished frame: RO_SCREEN_W x RO_SCREEN_H RGB565, valid until ro_render_free. */
const uint16_t *ro_render_pixels(const RoRenderer *r);
/* Camera yaw in 45-degree steps (0..7). dir = +1 turns the view one step right, -1 left.
 * The step is presentation state: it is not saved and does not touch the simulation. */
void ro_render_rotate(RoRenderer *r, int dir);
int  ro_render_yaw(const RoRenderer *r);
/* Per-section draw cost, accumulated over frames until taken (perf log). */
enum { RP_CLEAR, RP_GROUND, RP_SHADOW, RP_SPRITE, RP_HUD, RP_TEXT, RP_N };
typedef struct {
    double ms[RP_N];     /* summed milliseconds per section */
    long frames;         /* frames summed */
    long text_renders;   /* HUD lines re-rendered with SDL_ttf (cache misses) */
    long sprites;        /* monsters + items + player drawn */
    long cells;          /* ground cells / tiles drawn */
    long ground_submits; /* nonempty cached cells blitted, or direct ground cells submitted */
} RoRenderProf;
/* Copy the accumulated counters into *out and reset them. */
void ro_render_prof_take(RoRenderer *r, RoRenderProf *out);
/* Drawing API for the UI layer, on top of the finished frame (call after ro_render_frame). Colours are 0..255,
 * alpha32 is 0..32 (32 = opaque). */
void ro_draw_text(RoRenderer *r, const char *s, int x, int y, int cr, int cg, int cb);
int  ro_text_width(RoRenderer *r, const char *s);
void ro_draw_rect(RoRenderer *r, int x, int y, int w, int h, int cr, int cg, int cb, int alpha32);
void ro_draw_panel(RoRenderer *r, int x, int y, int w, int h, const char *title);
void ro_draw_icon(RoRenderer *r, int item_id, int x, int y);   /* 24x24 */
/* The client's own window chrome from <asset_dir>/ui (tools/ro_ui.py): a three-slice row (left cap, stretched
 * middle, right cap) and a menu icon scaled into w x h. Both return 0 when the bitmaps are not installed. */
int  ro_draw_ui3(RoRenderer *r, const char *l, const char *m, const char *rt, int x, int y, int w);
int  ro_draw_ui_icon(RoRenderer *r, const char *name, int x, int y, int w, int h);
/* Short status line drawn top-right (e.g. fps); empty string hides it. */
void ro_render_set_debug(RoRenderer *r, const char *line);
/* Draw the player sprite idle facing south, centred on (cx, cy) with the given colour variants: the character-creation
 * preview. A variant that is not staged falls back to the base sprite, exactly like the in-game Look tab. */
void ro_draw_player_preview(RoRenderer *r, int cx, int cy, int body_pal, int head_pal);
/* Draw the gameplay HUD (vitals, messages, prompts) or hide it. The character select/creation screens hide it so the
 * world reads as a backdrop behind the panel; on is the default. */
void ro_render_set_hud(RoRenderer *r, int on);

#endif
