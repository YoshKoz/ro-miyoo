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

/* .rdec (tools/ro_decor.py): "RDE3", u16 n_types, u16 n_inst;
 * n_types x (u16 w, h, ax, ay, flags, fw, fd) billboard size + foot anchor in px (decor/<map>/<i>.png), the
 *   RO_DEC_FLAT flag and, for flat types, the footprint in 1/100 cell that the ground quad covers;
 * n_inst x (u16 type, f32 x, f32 y, u16 scale_x100, i16 lift), x/y in GAT cells, lift = screen px the model
 *   sits above the ground (a wall lamp, a pot on a table). */
#define RO_MAX_DECOR_TYPES 1024   /* models plus the GND wall runs (prt_in: 465) */
#define RO_MAX_DECOR_INST 4096
#define RO_MAX_DECOR_LIFT 2000
/* flags bit 0 = flat model: a plan view (ro_decor.py renders it from above) that the renderer draws as a quad
 * lying on the ground instead of a billboard, the way the client draws the geometry. fw/fd are its footprint in
 * 1/100 of a cell and are only used for that. */
#define RO_DEC_FLAT 1u
/* flags bit 1 = a run of the GND's own wall: drawn see-through while the player stands behind it, so the far
 * wall of the room south of the player does not hide the player's own room. */
#define RO_DEC_WALL 2u
/* RDE4 prefixes each type's records with u16 views (1, 8 or 16); the
 * following records have the RDE3 14-byte layout. Instance layout is unchanged.
 * Extra views live separately, so instance/type limits do not grow eightfold. */
typedef struct { uint16_t w, h, ax, ay, flags, fw, fd, views; } RoDecType;
typedef struct { uint16_t type, scale; int16_t lift; float x, y; } RoDecInst;
typedef struct { int n_types, n_inst, directional; RoDecType *t, *v; RoDecInst *i; } RoDecMeta;
/* View index (0..views-1) a type shows at camera step 0..15 (view.h): 16 views follow every step, 8 views the
 * nearest 45-degree one, a single view always 0. */
int ro_rdec_view_index(const RoDecMeta *d, int type, int step);
const RoDecType *ro_rdec_view(const RoDecMeta *d, int type, int yaw);
/* max_x/max_y bound the instance positions (the map size in GAT cells). */
int  ro_rdec_parse(const uint8_t *b, long len, int max_x, int max_y, RoDecMeta *out);
void ro_rdec_free(RoDecMeta *d);

/* Read a whole file (1 .. RO_MAX_ASSET_BYTES bytes). Caller frees. */
void *ro_slurp(const char *path, long *len);

#endif
