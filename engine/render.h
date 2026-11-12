/* GLES2 renderer: RO ground mesh + sprite atlases, Y-sorted entities, SDL2_ttf HUD. */
#ifndef RO_RENDER_H
#define RO_RENDER_H

#include <GLES2/gl2.h>
#include "core.h"

typedef struct RoRenderer RoRenderer;

RoRenderer *ro_render_alloc(void);
/* asset_dir holds sprites/<name>.{png,rspr}; map_path's .rgnd/_ground.png sit next to it */
int  ro_render_init(RoRenderer *r, const char *font_path, const char *asset_dir, const char *map_path);
void ro_render_free(RoRenderer *r);
void ro_render_frame(RoRenderer *r, const RoWorld *w);
/* Short status line drawn top-right (e.g. fps); empty string hides it. */
void ro_render_set_debug(RoRenderer *r, const char *line);

#endif
