#include "core.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
    if (argc != 5) return 2;
    RoWorld w;
    if (!ro_world_new(&w, argv[1])) return 3;
    int x = atoi(argv[2]), y = ro_row_from_ra(&w, atoi(argv[3]));
    int found = 0, tx = x, ty = y;
    for (int radius = 0; radius <= 12 && !found; radius++)
        for (int dy = -radius; dy <= radius && !found; dy++)
            for (int dx = -radius; dx <= radius && !found; dx++) {
                int on_warp=0;
                for (int i=0;i<w.map.n_warps;i++) {
                    const RoWarp *wp=&w.map.warps[i];
                    if (abs(x+dx-wp->x)<=wp->xs && abs(y+dy-wp->y)<=wp->ys) on_warp=1;
                }
                if (!on_warp && ro_map_walkable(&w, x+dx, y+dy)) {
                    tx=x+dx;ty=y+dy;found=1;
                }
            }
    if (!found) {ro_world_free(&w);return 4;}
    w.player.pos.x = (tx+0.5f)*RO_TILE-24;
    w.player.pos.y = (ty+0.5f)*RO_TILE-40;
    for (int i=0;i<w.n_mons;i++) {
        w.mons[i].state=RO_MON_DEAD;
        w.mons[i].hp=0;
        w.mons[i].respawn_cd=1200;
    }
    int ok = ro_save(&w, argv[4]);
    printf("viewpoint map=%s requested_ra=%s,%s actual_cell=%d,%d saved=%d\n",
           w.map.name,argv[2],argv[3],tx,ty,ok);
    ro_world_free(&w);
    return ok?0:5;
}
