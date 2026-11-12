/* Procedural placeholder atlas: 512x512 RGBA, generated in code.
 * Layout (48x48 cells):
 *   y=0    : tiles 0..7
 *   y=48   : player rows (8 dirs x 2 frames)
 *   y=144  : poring  (4 dirs x 2 frames)
 *   y=240  : lunatic (4 dirs x 2 frames)
 *   y=336  : fabre   (4 dirs x 2 frames)
 *   y=432  : items (24x24): red potion, yellow potion, loot bag
 */
#ifndef RO_ATLAS_H
#define RO_ATLAS_H

#include <stdint.h>
#include "core.h"

#define RO_ATLAS_SIZE 512

void ro_atlas_build(uint8_t *px, int w, int h);

/* UV rect (0..1) lookups */
void ro_atlas_tile_uv(int tile, float *u0, float *v0, float *u1, float *v1);
void ro_atlas_player_uv(int facing, int frame, float *u0, float *v0, float *u1, float *v1);
void ro_atlas_monster_uv(int type, int dir, int frame, float *u0, float *v0, float *u1, float *v1);
void ro_atlas_item_uv(int type, float *u0, float *v0, float *u1, float *v1);

#endif
