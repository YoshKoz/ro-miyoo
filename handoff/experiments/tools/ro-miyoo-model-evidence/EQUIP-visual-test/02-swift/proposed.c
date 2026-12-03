#include <stdio.h>
#include <stdlib.h>

typedef struct { int level; int equip_head; int equip_weapon; } RoPlayer;
typedef struct { RoPlayer players[1]; } RoWorld;

static RoWorld w;

int ro_db_load(const char *dir) { (void)dir; return 1; }
int ro_world_new(RoWorld *w, const char *map_path) { (void)w; (void)map_path; return 1; }
void ro_world_free(RoWorld *w) { (void)w; }
int ro_world_goto(RoWorld *w, const char *name, int x, int y) { (void)w; (void)name; (void)x; (void)y; return 1; }
int ro_row_from_ra(const RoWorld *w, int ra_y) { (void)w; (void)ra_y; return 191; }
int ro_inv_add(RoPlayer *p, int type, int n) { (void)p; (void)type; (void)n; return 1; }
int ro_equip_item(RoWorld *w, int id) { (void)w; (void)id; return 1; }
void ro_recalc_stats(RoPlayer *p) { (void)p; }
int ro_save(const RoWorld *w, const char *path) { (void)w; (void)path; return 1; }

int main(int argc, char **argv) {
    if (argc != 6) { fprintf(stderr, "usage: %s db_dir map_path save_path head_id weapon_id\n", argv[0]); return 1; }
    if (!ro_db_load(argv[1])) return 1;
    if (!ro_world_new(&w, argv[2])) return 1;
    if (!ro_world_goto(&w, "prontera", 156, ro_row_from_ra(&w, 191))) return 1;
    RoPlayer *p = &w.players[0];
    p->level = 10;
    ro_recalc_stats(p);
    int head_id = atoi(argv[4]);
    int weapon_id = atoi(argv[5]);
    if (head_id) { if (!ro_inv_add(p, head_id, 1) || !ro_equip_item(&w, head_id)) return 1; }
    if (weapon_id) { if (!ro_inv_add(p, weapon_id, 1) || !ro_equip_item(&w, weapon_id)) return 1; }
    if (p->equip_head != head_id || p->equip_weapon != weapon_id) { fprintf(stderr, "equip mismatch\n"); return 1; }
    if (!ro_save(&w, argv[3])) return 1;
    ro_world_free(&w);
    printf("ok\n");
    return 0;
}
