/* savedump <assets> <save.dat>: one JSON line with every saved field (ro_load of build 3caeda0's core.c). */
#include <stdio.h>
#include "core.h"
int main(int argc, char **argv) {
    if (argc != 3) { fprintf(stderr, "usage: savedump <assets> <save.dat>\n"); return 2; }
    char db[512], map[512];
    snprintf(db, sizeof db, "%s/db", argv[1]);
    snprintf(map, sizeof map, "%s/maps/prontera.rmap", argv[1]);
    ro_db_load(db);
    static RoWorld w;
    if (!ro_load(&w, argv[2], map)) { puts("{\"ok\":0}"); return 1; }
    const RoPlayer *p = &w.player;
    printf("{\"ok\":1,\"map\":\"%s\",\"x\":%.1f,\"y\":%.1f,\"cell\":[%d,%d],\"facing\":%d,\"level\":%d,\"job_level\":%d,\"exp\":%d,"
           "\"hp\":%d,\"max_hp\":%d,\"sp\":%d,\"max_sp\":%d,\"gold\":%d,\"status_points\":%d,"
           "\"str\":%d,\"agi\":%d,\"vit\":%d,\"int\":%d,\"dex\":%d,\"luk\":%d,\"kills\":%d,\"save_map\":\"%s\",\"save_cell\":[%d,%d],\"inv\":{",
           w.map.name, p->pos.x, p->pos.y, (int)((p->pos.x + 24) / RO_TILE), (int)((p->pos.y + 40) / RO_TILE), p->facing,
           p->level, p->job_level, p->exp, p->hp, p->max_hp, p->sp, p->max_sp, p->gold, p->status_points,
           p->str, p->agi, p->vit, p->int_, p->dex, p->luk, w.kills, w.save_map, w.save_x, w.save_y);
    int first = 1;
    for (int i = 0; i < RO_MAX_INV; i++) {
        if (!p->inv[i]) continue;
        printf("%s\"%d\":%d", first ? "" : ",", p->inv[i], p->inv_n[i]);
        first = 0;
    }
    puts("}}");
    ro_world_free(&w);
    return 0;
}
