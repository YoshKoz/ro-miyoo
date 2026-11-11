/* GLES2 renderer: atlas quads, Y-sorted entities, SDL2_ttf HUD. */
#ifndef RO_RENDER_H
#define RO_RENDER_H

#include <GLES2/gl2.h>
#include "core.h"

typedef struct RoRenderer RoRenderer;

RoRenderer *ro_render_alloc(void);
int  ro_render_init(RoRenderer *r, const char *font_path);
void ro_render_free(RoRenderer *r);
void ro_render_frame(RoRenderer *r, const RoWorld *w);

#endif
