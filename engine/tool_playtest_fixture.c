/* Host-only playtest preparation. Uses the real save/game API; never opens a personal save for writing. */
#define _POSIX_C_SOURCE 200809L
#include "core.h"
#include "ro_jobs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif

static void quoted(const char *s) {
    putchar('"');
    for (; *s; ++s) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') printf("\\%c", c);
        else if (c < 32 || c >= 127) printf("\\u%04x", c);
        else putchar(c);
    }
    putchar('"');
}
static int path(char *dst, size_t cap, const char *a, const char *b) {
    int n = snprintf(dst, cap, "%s/%s", a, b);
    return n >= 0 && (size_t)n < cap;
}
static void inventory(const int *ids, const int *counts, int n) {
    putchar('[');
    for (int i = 0; i < n; ++i) printf("%s[%d,%d]", i ? "," : "", ids[i], counts[i]);
    putchar(']');
}
static void snapshot(const RoWorld *w) {
    const RoPlayer *p = RO_PL(w);
    printf("PLAYTEST_JSON {\"schema\":1,\"save_version\":%d,\"persistent\":{\"map\":", RO_SAVE_VERSION);
    quoted(w->map.name);
    printf(",\"position\":[%.9g,%.9g],\"level\":%d,\"exp\":%d,\"job_id\":%d,\"job_level\":%d,\"job_exp\":%d,\"bash_lv\":%d,\"gold\":%d,\"status_points\":%d,\"stats\":[%d,%d,%d,%d,%d,%d],\"inventory\":",
           (double)p->pos.x, (double)p->pos.y, p->level, p->exp, p->job_id, p->job_level, p->job_exp,
           p->bash_lv, p->gold, p->status_points, p->str, p->agi, p->vit, p->int_, p->dex, p->luk);
    inventory(p->inv, p->inv_n, RO_MAX_INV);
    printf(",\"facing\":%d,\"weapon_atk\":%d,\"armor_def\":%d,\"storage\":", p->facing, p->weapon_atk, p->armor_def); inventory(p->storage, p->storage_n, RO_MAX_STORAGE);
    printf(",\"equipment\":[%d,%d,%d,%d,%d,%d,%d],\"refine\":[%d,%d],\"cards\":[%d,%d],\"palettes\":[%d,%d],\"weapon_ele\":%d,\"respawn\":[",
           p->equip_weapon, p->equip_armor, p->equip_shield, p->equip_head, p->equip_garment,
           p->equip_foot, p->equip_acc, p->refine_weapon, p->refine_armor, p->card_weapon, p->card_armor,
           p->body_pal, p->head_pal, p->weapon_ele);
    quoted(w->save_map); printf(",%d,%d]},\"volatile\":{\"hp\":%d,\"max_hp\":%d,\"sp\":%d,\"max_sp\":%d},\"expected\":{\"potion_id\":501,\"buy_price\":%d,\"sell_price\":%d,\"str_cost\":%d,\"bash_sp\":%d}}\n",
           w->save_x, w->save_y, p->hp, p->max_hp, p->sp, p->max_sp,
           ro_buy_price(p, 501), ro_sell_price_for(p, 501), ro_stat_cost(p->str), ro_bash_sp_cost(p->bash_lv));
}
static int load_db(const char *assets, char *map, size_t cap) {
    char db[1024];
    return path(db, sizeof db, assets, "db") && path(map, cap, assets, "maps/prontera.rmap") && ro_db_load(db);
}
static int fresh(RoWorld *w, const char *map) {
    if (!ro_world_new(w, map)) return 0;
    int row = ro_row_from_ra(w, 191);
    if (!ro_map_walkable(w, 156, row) || !ro_world_goto(w, "prontera", 156, row)) { ro_world_free(w); return 0; }
    snprintf(w->save_map, sizeof w->save_map, "%s", "prontera"); w->save_x = 156; w->save_y = row;
    return 1;
}
static int shop(RoWorld *w) {
    if (!ro_world_goto(w, "prt_in", 60, 60)) return 0;
    for (int i = 0; i < w->map.n_npcs; ++i) {
        const RoNpc *n = &w->map.npcs[i]; int sells = 0;
        for (int j = 0; j < n->n_shop; ++j) if (n->shop[j] == 501) sells = 1;
        if (!sells || !strstr(n->name, "Tool")) continue;
        for (int dy = -1; dy <= 1; ++dy) for (int dx = -1; dx <= 1; ++dx) {
            int x = n->x + dx, y = n->y + dy;
            if ((dx || dy) && ro_map_walkable(w, x, y) && ro_world_goto(w, "prt_in", x, y)) return 1;
        }
    }
    return 0;
}
static int make(const char *assets, const char *out, const char *map) {
    (void)assets;
#ifdef _WIN32
    int made = _mkdir(out);
#else
    int made = mkdir(out, 0700);
#endif
    if (made != 0) { perror("new fixture directory required"); return 1; }
    const char *names[] = {"fresh.dat", "shop-ready.dat", "novice-job10.dat", "swordman-job40.dat", "knight.dat"};
    for (int i = 0; i < 5; ++i) {
        RoWorld w, loaded;
        if (!fresh(&w, map)) { fprintf(stderr, "real Prontera start is unavailable\n"); return 77; }
        RoPlayer *p = &w.players[0];
        if (i == 1) {
            p->gold = 10000; p->status_points = 40;
            memset(p->inv, 0, sizeof p->inv); memset(p->inv_n, 0, sizeof p->inv_n);
            p->hp = p->max_hp > 1 ? p->max_hp / 2 : 1;
            if (!shop(&w)) { ro_world_free(&w); fprintf(stderr, "Tool Dealer/potion unavailable\n"); return 77; }
        }
        if (i >= 2) { p->level = 60; p->job_level = 10; ro_recalc_stats(p); }
        if (i >= 3) {
            if (!ro_job_change(&w, RO_JOB_SWORDMAN)) { ro_world_free(&w); return 1; }
            p->job_level = 40; ro_recalc_stats(p);
        }
        if (i == 4) {
            if (!ro_job_change(&w, RO_JOB_KNIGHT)) { ro_world_free(&w); return 1; }
            p->bash_lv = 10; p->gold = 10000; p->status_points = 40;
            if (!ro_inv_add(p, 1116, 1) || !ro_equip_item(&w, 1116)) { ro_world_free(&w); return 77; }
        }
        ro_recalc_stats(p); if (i != 1) { p->hp = p->max_hp; p->sp = p->max_sp; }
        char file[1024];
        if (!path(file, sizeof file, out, names[i]) || !ro_save(&w, file) || !ro_load(&loaded, file, map)) {
            ro_world_free(&w); fprintf(stderr, "fixture roundtrip failed\n"); return 1;
        }
        /* Python compares complete snapshots from fresh readbacks as well. */
        printf("FIXTURE %s\n", names[i]); snapshot(&w); snapshot(&loaded);
        ro_world_free(&loaded); ro_world_free(&w);
    }
    return 0;
}
static int maps(const char *assets) {
    const char *names[] = {"prontera", "prt_fild08", "prt_in"};
    printf("PLAYTEST_JSON {\"schema\":1,\"tile_size\":%d,\"maps\":[", RO_TILE);
    for (int i = 0; i < 3; ++i) {
        char part[128], file[1024]; RoWorld w;
        snprintf(part, sizeof part, "maps/%s.rmap", names[i]);
        if (!path(file, sizeof file, assets, part) || !ro_world_new(&w, file)) return 77;
        if (i) putchar(',');
        printf("{\"name\":"); quoted(w.map.name);
        printf(",\"width\":%d,\"height\":%d,\"walk\":[", w.map.w, w.map.h);
        for (int y = 0; y < w.map.h; ++y) {
            if (y) putchar(',');
            putchar('"');
            for (int x = 0; x < w.map.w; ++x) {
                RVec2 pos = { (float)(x * RO_TILE), (float)(y * RO_TILE) };
                putchar(ro_can_move_box(&w, pos) ? '.' : '#');
            }
            putchar('"');
        }
        printf("],\"warps\":[");
        for (int j = 0; j < w.map.n_warps; ++j) {
            const RoWarp *r = &w.map.warps[j]; if (j) putchar(',');
            printf("{\"cell\":[%d,%d],\"radius\":[%d,%d],\"dest\":", r->x, r->y, r->xs, r->ys); quoted(r->dest);
            printf(",\"landing\":[%d,%d]}", r->dx, r->dy);
        }
        printf("],\"npcs\":[");
        for (int j = 0; j < w.map.n_npcs; ++j) {
            const RoNpc *n = &w.map.npcs[j]; if (j) putchar(',');
            printf("{\"cell\":[%d,%d],\"name\":", n->x, n->y); quoted(n->name);
            printf(",\"items\":["); for (int k = 0; k < n->n_shop; ++k) printf("%s%d", k ? "," : "", n->shop[k]);
            printf("]}");
        }
        printf("]}"); ro_world_free(&w);
    }
    printf("]}\n"); return 0;
}
int main(int argc, char **argv) {
    char map[1024];
    if (argc < 3 || !load_db(argv[2], map, sizeof map)) { fprintf(stderr, "real DB/maps required; no fallback acceptance\n"); return 77; }
    if (argc == 4 && !strcmp(argv[1], "make")) return make(argv[2], argv[3], map);
    if (argc == 3 && !strcmp(argv[1], "maps")) return maps(argv[2]);
    if (argc == 4 && !strcmp(argv[1], "inspect")) {
        RoWorld w;
        if (!ro_load(&w, argv[3], map)) { fprintf(stderr, "save rejected (no recovery/write attempted)\n"); return 1; }
        snapshot(&w); ro_world_free(&w); return 0;
    }
    fprintf(stderr, "usage: playtest_fixture {make ASSETS NEWDIR|inspect ASSETS SAVE|maps ASSETS}\n"); return 2;
}
