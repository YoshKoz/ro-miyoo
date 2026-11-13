#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core.h"
static void dump(const RoWorld *w, const char *tag) {
    const RoPlayer *p = &w->player;
    printf("%s map=%s zeny=%d hp=%d/%d pos=%.0f,%.0f", tag, w->map.name, p->gold, p->hp, p->max_hp, p->pos.x, p->pos.y);
    printf(" inv=");
    for (int i = 0; i < RO_MAX_INV; i++) if (p->inv[i]) printf("%d:%dx%d ", i, p->inv[i], p->inv_n[i]);
    printf("\n");
}
int main(int argc, char **argv) {
    ro_db_load("assets/db");
    if (!strcmp(argv[1], "dump")) { RoWorld w; if (!ro_load(&w, argv[2], argv[3])) { printf("LOAD FAILED\n"); return 1; } dump(&w, "dump"); return 0; }
    /* make <kind> <out> <map.rmap> */
    RoWorld w;
    if (!ro_world_new(&w, argv[3])) return 2;
    RoPlayer *p = &w.player;
    const char *k = argv[2];
    if (w.map.n_npcs) {
        const RoNpc *np = &w.map.npcs[0];
        for (int i = 0; i < w.map.n_npcs; i++) if (strstr(w.map.npcs[i].name, "Tool")) { np = &w.map.npcs[i]; break; }
        printf("npc %s at cell %d,%d shop:", np->name, np->x, np->y); for (int j = 0; j < np->n_shop; j++) printf(" [%d]%d=%s@%d", j, np->shop[j], ro_item_def(np->shop[j])->name, ro_item_def(np->shop[j])->price); printf("\n");
        if (strcmp(k, "field")) { p->pos.x = (float)(np->x * RO_TILE); p->pos.y = (float)((np->y + 1) * RO_TILE) - 40.0f; }
    }
    memset(p->inv, 0, sizeof p->inv); memset(p->inv_n, 0, sizeof p->inv_n);
    if (!strcmp(k, "shop")) { p->gold = 1000; ro_inv_add(p, ITEM_POTION, 3); }
    else if (!strcmp(k, "poor")) { p->gold = 10; }
    else if (!strcmp(k, "full")) { p->gold = 5000; for (int id = 500, n = 0; id < 20000 && n < RO_MAX_INV; id++) if (strcmp(ro_item_def(id)->name, "Unknown Item") && id != ITEM_POTION) { ro_inv_add(p, id, 1); n++; } }
    else if (!strcmp(k, "field")) { p->gold = 100; ro_inv_add(p, ITEM_POTION, 2); p->hp = p->max_hp - 30; }
    dump(&w, "made");
    if (!ro_save(&w, argv[4])) { printf("SAVE FAILED\n"); return 3; }
    return 0;
}
