/* GL-free parsers for the engine's private asset formats (written by
 * tools/ro_convert.py). Kept separate from render.c so they can be unit- and
 * fuzz-tested without a graphics context. All lengths are validated against
 * the buffer size before use; on failure nothing is left allocated. */
#ifndef RO_ASSETS_H
#define RO_ASSETS_H

#include <stdint.h>

#define RO_MAX_ASSET_BYTES (32L * 1024 * 1024)
#define RO_MAX_SPR_ACTIONS 1024
#define RO_MAX_SPR_FRAMES 4096

typedef struct { uint16_t x, y, w, h; int16_t ox, oy, ax, ay; } RoSprFrame;
typedef struct { uint16_t delay, n; RoSprFrame *f; } RoSprAction;
typedef struct { uint16_t atlas_w, atlas_h; int n_actions; RoSprAction *a; } RoSprMeta;

typedef struct { uint8_t slot; uint16_t uv[8]; uint8_t rgb[3]; } RoGndCell;
typedef struct { int w, h; uint16_t atlas_w, atlas_h; RoGndCell *c; } RoGndMeta;

/* .rspr: "RSPR", u16 atlas w, h, n_actions; per action u16 delay_ms,
 * u16 n_frames, then n_frames x (u16 x,y,w,h, i16 ox,oy,ax,ay). */
int  ro_rspr_parse(const uint8_t *b, long len, RoSprMeta *out);
void ro_rspr_free(RoSprMeta *m);

/* .rgnd: "RGND", u16 w, h, atlas w, atlas h; w*h x 20-byte cells
 * (u8 slot, 4 x (u16 u, u16 v), u8 r,g,b). */
int  ro_rgnd_parse(const uint8_t *b, long len, int max_w, int max_h, RoGndMeta *out);
void ro_rgnd_free(RoGndMeta *g);

/* Read a whole file (1 .. RO_MAX_ASSET_BYTES bytes). Caller frees. */
void *ro_slurp(const char *path, long *len);

#endif
