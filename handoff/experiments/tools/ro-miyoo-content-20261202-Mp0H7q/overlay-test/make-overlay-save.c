#include <stdio.h>
#include <stdlib.h>
#include "core.h"

static RoWorld w;

int main(int argc, char **argv) {
    if (argc != 6) { fprintf(stderr, "usage: %s db_dir map_path save_path head_id weapon_id\n", argv[0]); return 1; }
    if (!ro_db_load(argv[1])) return 1;
    if (!ro_world_new(&w, argv[2])) return 1;
    if (!ro_world_goto(&w, "prontera", 156, ro_row_from_ra(&w, 191))) {
        ro_world_free(&w);
        return 1;
    }
    RoPlayer *p = &w.players[0];
    p->level = 10;
    ro_recalc_stats(p);
    int head_id = atoi(argv[4]);
    int weapon_id = atoi(argv[5]);
    if (head_id) { if (!ro_inv_add(p, head_id, 1) || !ro_equip_item(&w, head_id)) { ro_world_free(&w); return 1; } }
    if (weapon_id) { if (!ro_inv_add(p, weapon_id, 1) || !ro_equip_item(&w, weapon_id)) { ro_world_free(&w); return 1; } }
    if (p->equip_head != head_id || p->equip_weapon != weapon_id) { fprintf(stderr, "equip mismatch\n"); ro_world_free(&w); return 1; }
    if (!ro_save(&w, argv[3])) { ro_world_free(&w); return 1; }
    ro_world_free(&w);
    printf("ok\n");
    return 0;
}
