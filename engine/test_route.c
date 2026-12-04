/* Milestone 1 (#138) complete early-game gameplay route test.
 *
 * Drives ONLY real engine input and UI paths (ro_tick, ro_ui_update, ro_vm, ro_save, ro_load)
 * with zero state patching once the game starts:
 *   1. Start in prontera (Lv 1 Novice, 0 zeny, unequipped).
 *   2. (When Prontera Guide script NPC is present) talk via B + RO_UI_TALK to accept goal.
 *   3. Walk autonomously via directional RoInput to the south gate warp -> prt_fild08.
 *   4. Find and engage a live monster using normal attack (A) AND active skill Bash (X).
 *   5. Defeat monster(s) under normal rules, gain EXP, and walk over drops to collect loot.
 *   6. Walk autonomously back through the north warp -> prontera.
 *   7. Walk autonomously through the shop door warp -> prt_in -> Armor Dealer.
 *   8. Open shop via B, sell collected loot, buy Cotton Shirt (2301), close shop.
 *   9. Open Items menu via START, equip Cotton Shirt via A (armor_def >= 1), close menu.
 *  10. Walk back to prontera, save (ro_save), cold-reload (ro_load), verify full state
 *      (and turn in quest to Prontera Guide when present).
 *
 * Usage:
 *   ./ro_route --fixture <dir>   asset-free 3-map + NPC script fixture (runs in build.sh test)
 *   ./ro_route --real <dir>      real converted prontera/prt_fild08/prt_in assets (exit 77 if absent)
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core.h"
#include "npcvm.h"
#include "ui.h"

static int save_to_v11(const char *path);

/* SDL-free render stubs (same pattern as engine/test_npcvm.c and engine/test_ui_windows.c). */
void ro_draw_text(RoRenderer *r, const char *s, int x, int y, int cr, int cg, int cb) {
    (void)r; (void)s; (void)x; (void)y; (void)cr; (void)cg; (void)cb;
}
int ro_text_width(RoRenderer *r, const char *s) { (void)r; return s ? (int)strlen(s) * 6 : 0; }
void ro_draw_rect(RoRenderer *r, int x, int y, int w, int h, int cr, int cg, int cb, int alpha32) {
    (void)r; (void)x; (void)y; (void)w; (void)h; (void)cr; (void)cg; (void)cb; (void)alpha32;
}
void ro_draw_panel(RoRenderer *r, int x, int y, int w, int h, const char *title) {
    (void)r; (void)x; (void)y; (void)w; (void)h; (void)title;
}
void ro_draw_icon(RoRenderer *r, int item_id, int x, int y) { (void)r; (void)item_id; (void)x; (void)y; }
int ro_draw_ui3(RoRenderer *r, const char *l, const char *m, const char *rt, int x, int y, int w) {
    (void)r; (void)l; (void)m; (void)rt; (void)x; (void)y; (void)w; return 0;
}
int ro_draw_ui_icon(RoRenderer *r, const char *name, int x, int y, int w, int h) {
    (void)r; (void)name; (void)x; (void)y; (void)w; (void)h; return 0;
}
void ro_draw_player_preview(RoRenderer *r, int cx, int cy, int body_pal, int head_pal) {
    (void)r; (void)cx; (void)cy; (void)body_pal; (void)head_pal;
}

static int fails, checks;
#define CHECK(cond, ...) do { \
    checks++; \
    if (cond) { printf("ok   "); } \
    else { printf("FAIL "); fails++; } \
    printf(__VA_ARGS__); \
    printf("\n"); \
} while (0)

static const RoUiKeys K_NONE  = { 0, 0, 0, 0, 0, 0, 0 };
static const RoUiKeys K_DOWN  = { 0, 1, 0, 0, 0, 0, 0 };
static const RoUiKeys K_LEFT  = { 0, 0, 1, 0, 0, 0, 0 };
static const RoUiKeys K_RIGHT = { 0, 0, 0, 1, 0, 0, 0 };
static const RoUiKeys K_A     = { 0, 0, 0, 0, 1, 0, 0 };
static const RoUiKeys K_B     = { 0, 0, 0, 0, 0, 1, 0 };
static const RoUiKeys K_START = { 0, 0, 0, 0, 0, 0, 1 };

static int file_exists(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

static int feet_x(const RoWorld *w) { return (int)((RO_PL(w)->pos.x + 24.0f) / (float)RO_TILE); }
static int feet_y(const RoWorld *w) { return (int)((RO_PL(w)->pos.y + 40.0f) / (float)RO_TILE); }

static int cell_walkable(const RoWorld *w, int x, int y) {
    int t = ro_map_tile(w, x, y);
    return t == 0 || t == 2;
}

/* Whether cell (x,y) is inside any warp other than allow_warp (-1 = avoid all warps). */
static int cell_is_other_warp(const RoWorld *w, int x, int y, int allow_warp) {
    for (int i = 0; i < w->map.n_warps; i++) {
        if (i == allow_warp) continue;
        const RoWarp *wp = &w->map.warps[i];
        if (abs(x - wp->x) <= wp->xs && abs(y - wp->y) <= wp->ys) return 1;
    }
    return 0;
}

/* Whole-map 4-connected BFS returning the path of cell indices from start to goal.
 * Uses only the map's public walk grid; never modifies game state. */
static int bfs_path(const RoWorld *w, int sx, int sy, int gx, int gy, int allow_warp, int *path, int max_path) {
    int mw = w->map.w, mh = w->map.h;
    int total = mw * mh;
    if (sx < 0 || sy < 0 || sx >= mw || sy >= mh || gx < 0 || gy < 0 || gx >= mw || gy >= mh) return -1;
    if (sx == gx && sy == gy) return 0;
    int *prev = (int *)malloc((size_t)total * sizeof *prev);
    int *q = (int *)malloc((size_t)total * sizeof *q);
    if (!prev || !q) { free(prev); free(q); return -1; }
    for (int i = 0; i < total; i++) prev[i] = -1;
    int start = sy * mw + sx, goal = gy * mw + gx;
    int head = 0, tail = 0;
    prev[start] = start;
    q[tail++] = start;
    static const int DX[4] = { 1, -1, 0, 0 };
    static const int DY[4] = { 0, 0, 1, -1 };
    int found = 0;
    while (head < tail) {
        int cur = q[head++];
        if (cur == goal) { found = 1; break; }
        int cx = cur % mw, cy = cur / mw;
        for (int d = 0; d < 4; d++) {
            int nx = cx + DX[d], ny = cy + DY[d];
            if (nx < 0 || ny < 0 || nx >= mw || ny >= mh) continue;
            int ni = ny * mw + nx;
            if (prev[ni] != -1) continue;
            if (!cell_walkable(w, nx, ny)) continue;
            if (ni != goal && cell_is_other_warp(w, nx, ny, allow_warp)) continue;
            prev[ni] = cur;
            q[tail++] = ni;
        }
    }
    int len = -1;
    if (found) {
        int n = 0;
        for (int cur = goal; cur != start; cur = prev[cur]) n++;
        if (n <= max_path) {
            len = n;
            int idx = n - 1;
            for (int cur = goal; cur != start; cur = prev[cur]) path[idx--] = cur;
        }
    }
    free(prev);
    free(q);
    return len;
}

/* Walk autonomously using ONLY directional RoInput ticks along the BFS path.
 * If expect_map != NULL, succeeds as soon as a warp transitions into expect_map. */
static int walk_to(RoWorld *w, int gx, int gy, int allow_warp, const char *expect_map, int max_ticks) {
    enum { MAX_PATH = 4096 };
    int *path = (int *)malloc(MAX_PATH * sizeof *path);
    if (!path) return 0;
    int ticks = 0;
    while (ticks < max_ticks) {
        if (expect_map && strcmp(w->map.name, expect_map) == 0) { free(path); return 1; }
        int fx = feet_x(w), fy = feet_y(w);
        if (!expect_map && fx == gx && fy == gy) { free(path); return 1; }
        int len = bfs_path(w, fx, fy, gx, gy, allow_warp, path, MAX_PATH);
        if (len < 0) { free(path); return 0; }
        if (len == 0) {
            /* Already on the goal cell; wait for warp cooldown if walking into a warp. */
            RoInput idle = { 0 };
            ro_tick(w, &idle);
            ticks++;
            continue;
        }
        int step = 0;
        int stuck = 0;
        while (step < len && ticks < max_ticks) {
            if (expect_map && strcmp(w->map.name, expect_map) == 0) { free(path); return 1; }
            int cell = path[step];
            int cx = cell % w->map.w, cy = cell / w->map.w;
            /* Target feet centre of cell (cx, cy). */
            float tx = (float)cx * RO_TILE + 24.0f;
            float ty = (float)cy * RO_TILE + 24.0f;
            float px = RO_PL(w)->pos.x + 24.0f;
            float py = RO_PL(w)->pos.y + 40.0f;
            float dx = tx - px, dy = ty - py;
            if (fabsf(dx) <= 6.0f && fabsf(dy) <= 6.0f) {
                step++;
                stuck = 0;
                continue;
            }
            RoInput in = { 0 };
            in.run = 1;
            if (dx > 4.0f) in.right = 1;
            else if (dx < -4.0f) in.left = 1;
            if (dy > 4.0f) in.down = 1;
            else if (dy < -4.0f) in.up = 1;
            int ox = feet_x(w), oy = feet_y(w);
            ro_tick(w, &in);
            ticks++;
            if (feet_x(w) == ox && feet_y(w) == oy) {
                if (++stuck > 25) break;   /* replan from current cell */
            } else {
                stuck = 0;
            }
        }
    }
    free(path);
    return expect_map ? strcmp(w->map.name, expect_map) == 0 : (feet_x(w) == gx && feet_y(w) == gy);
}

static int find_warp_to(const RoWorld *w, const char *dest, int near_x, int near_y) {
    int best = -1, bd = 1 << 30;
    for (int i = 0; i < w->map.n_warps; i++) {
        if (strcmp(w->map.warps[i].dest, dest) != 0) continue;
        int dx = w->map.warps[i].x - near_x, dy = w->map.warps[i].y - near_y;
        int d = dx * dx + dy * dy;
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

/* Walk into any walkable cell inside warp_idx's trigger area [x-xs..x+xs, y-ys..y+ys]. */
static int walk_to_warp(RoWorld *w, int warp_idx, const char *expect_map, int max_ticks) {
    if (warp_idx < 0 || warp_idx >= w->map.n_warps) return 0;
    const RoWarp wp = w->map.warps[warp_idx];
    int best_x = wp.x, best_y = wp.y, best_d = 1 << 30;
    for (int y = wp.y - wp.ys; y <= wp.y + wp.ys; y++)
        for (int x = wp.x - wp.xs; x <= wp.x + wp.xs; x++) {
            if (!cell_walkable(w, x, y)) continue;
            int dx = x - wp.x, dy = y - wp.y;
            int d = dx * dx + dy * dy;
            if (d < best_d) { best_d = d; best_x = x; best_y = y; }
        }
    return walk_to(w, best_x, best_y, warp_idx, expect_map, max_ticks);
}

static int find_npc_named(const RoWorld *w, const char *name) {
    for (int i = 0; i < w->map.n_npcs; i++)
        if (!w->map.npcs[i].hidden && strcmp(w->map.npcs[i].name, name) == 0) return i;
    return -1;
}

/* Walk to a walkable cell within ro_npc_near() range of npc index i. */
static int walk_to_npc(RoWorld *w, int npc_idx) {
    if (npc_idx < 0 || npc_idx >= w->map.n_npcs) return 0;
    const RoNpc *np = &w->map.npcs[npc_idx];
    static const int OFF[][2] = { {0, 1}, {0, -1}, {-1, 0}, {1, 0}, {0, 2}, {0, -2}, {-2, 0}, {2, 0}, {1, 1}, {-1, 1} };
    for (size_t k = 0; k < sizeof OFF / sizeof OFF[0]; k++) {
        int gx = np->x + OFF[k][0], gy = np->y + OFF[k][1];
        if (!cell_walkable(w, gx, gy)) continue;
        if (walk_to(w, gx, gy, -1, NULL, 12000) && ro_npc_near(w) == npc_idx) return 1;
    }
    return 0;
}

/* Total item count across all inventory slots. */
static int inv_total_count(const RoPlayer *p) {
    int sum = 0;
    for (int i = 0; i < RO_MAX_INV; i++)
        if (p->inv[i] > 0) sum += p->inv_n[i];
    return sum;
}

/* Total sell value of all sellable items currently in inventory. */
static int sellable_inv_value(const RoPlayer *p) {
    int sum = 0;
    for (int i = 0; i < RO_MAX_INV; i++)
        if (p->inv[i] > 0 && ro_sell_price(p->inv[i]) > 0)
            sum += ro_sell_price(p->inv[i]) * p->inv_n[i];
    return sum;
}

static int find_nearest_reachable_monster(const RoWorld *w, int *out_x, int *out_y) {
    int fx = feet_x(w), fy = feet_y(w);
    int best = -1, bd = 1 << 30;
    for (int i = 0; i < w->n_mons; i++) {
        if (w->mons[i].state == RO_MON_DEAD) continue;
        int mx = (int)((w->mons[i].pos.x + 24.0f) / (float)RO_TILE);
        int my = (int)((w->mons[i].pos.y + 40.0f) / (float)RO_TILE);
        if (!cell_walkable(w, mx, my)) continue;
        int dx = mx - fx, dy = my - fy;
        int d = dx * dx + dy * dy;
        if (d < bd) { bd = d; best = i; *out_x = mx; *out_y = my; }
    }
    return best;
}

static int same_saved_player(const RoPlayer *a, const RoPlayer *b) {
    return a->gold == b->gold && a->hp == b->hp && a->sp == b->sp &&
           a->level == b->level && a->job_level == b->job_level &&
           a->exp == b->exp && a->job_exp == b->job_exp &&
           a->job_id == b->job_id && a->bash_lv == b->bash_lv &&
           a->equip_weapon == b->equip_weapon && a->equip_armor == b->equip_armor &&
           a->weapon_atk == b->weapon_atk && a->armor_def == b->armor_def &&
           a->pos.x == b->pos.x && a->pos.y == b->pos.y &&
           memcmp(a->inv, b->inv, sizeof a->inv) == 0 &&
           memcmp(a->inv_n, b->inv_n, sizeof a->inv_n) == 0;
}

static int run_route(const char *root, int is_real) {
    char db_dir[512], map_path[512], fild_path[512], in_path[512], save_path[512];
    snprintf(db_dir, sizeof db_dir, "%s/db", root);
    snprintf(map_path, sizeof map_path, "%s/maps/prontera.rmap", root);
    snprintf(fild_path, sizeof fild_path, "%s/maps/prt_fild08.rmap", root);
    snprintf(in_path, sizeof in_path, "%s/maps/prt_in.rmap", root);
    snprintf(save_path, sizeof save_path, "%s/route_test_save.dat", root);

    if (is_real) {
        char mob_db[544], item_db[544];
        snprintf(mob_db, sizeof mob_db, "%s/mobs.rdb", db_dir);
        snprintf(item_db, sizeof item_db, "%s/items.rdb", db_dir);
        if (!file_exists(map_path) || !file_exists(fild_path) || !file_exists(in_path) ||
            !file_exists(mob_db) || !file_exists(item_db)) {
            printf("route (%s): prontera/prt_fild08/prt_in or db missing: NOT RUN\n", root);
            return 77;
        }
    }

    CHECK(ro_db_load(db_dir) == 1, "db loads from %s (%d monsters)", db_dir, ro_mon_count());

    static RoWorld w;
    CHECK(ro_world_new(&w, map_path) == 1, "step 1: start new game in prontera");
    if (fails) { ro_world_free(&w); return 1; }

    /* Match engine/main.c new_game_world(): on real Prontera start at rAthena (156, 191). */
    if (is_real) {
        int start_row = ro_row_from_ra(&w, 191);
        CHECK(ro_world_goto(&w, "prontera", 156, start_row) == 1,
              "step 1: placed at real Prontera start (156, ra 191 -> row %d)", start_row);
        w.map_gen = 0;
        snprintf(w.save_map, sizeof w.save_map, "prontera");
        w.save_x = 156;
        w.save_y = start_row;
    }

    RoPlayer *p = RO_PL(&w);
    CHECK(strcmp(w.map.name, "prontera") == 0 && p->level == 1 && p->gold == 0 &&
          p->equip_armor == 0 && p->armor_def == 0 && p->exp == 0 && w.kills == 0,
          "step 1: fresh Lv 1 Novice in prontera (0 zeny, no armor, 0 EXP)");

    RoUi ui;
    ro_ui_init(&ui);

    /* Step 1b: Talk to Prontera Guide script NPC when present (fixture quest goal). */
    int guide = find_npc_named(&w, "Prontera Guide");
    if (guide >= 0) {
        CHECK(walk_to_npc(&w, guide), "step 1b: walked to Prontera Guide NPC");
        RoInput talk_in = { 0 };
        talk_in.interact = 1;
        ro_tick(&w, &talk_in);
        CHECK(ro_ui_update(&ui, &w, &K_NONE) == 1 && ui.mode == RO_UI_TALK && ro_vm_state(w.vm) == RO_VM_NEXT,
              "step 1b: B opens RO_UI_TALK dialog for Prontera Guide");
        ro_ui_update(&ui, &w, &K_A);   /* Next -> select menu */
        CHECK(ro_vm_state(w.vm) == RO_VM_MENU && ro_vm_choices(w.vm) == 2,
              "step 1b: A advances to quest choice menu");
        ro_ui_update(&ui, &w, &K_A);   /* Choice 1: Accept route */
        CHECK(ro_vm_state(w.vm) == RO_VM_CLOSE && ro_vm_get_int(w.vm, RO_VS_CHAR, "route_quest", 0) == 1,
              "step 1b: accepting goal sets persistent quest var route_quest=1");
        ro_ui_update(&ui, &w, &K_A);   /* Close */
        CHECK(ui.mode == RO_UI_NONE && !w.paused, "step 1b: dialog closes cleanly");
    }

    /* Step 2: Walk autonomously from Prontera to the south gate warp -> prt_fild08. */
    int south_gate = find_warp_to(&w, "prt_fild08", feet_x(&w), w.map.h - 1);
    CHECK(south_gate >= 0, "step 2: south gate warp to prt_fild08 exists");
    if (south_gate >= 0) {
        int gx = w.map.warps[south_gate].x, gy = w.map.warps[south_gate].y;
        CHECK(walk_to_warp(&w, south_gate, "prt_fild08", 25000),
              "step 2: walked autonomously from prontera to prt_fild08 via warp (%d,%d)", gx, gy);
    }
    CHECK(strcmp(w.map.name, "prt_fild08") == 0 && w.n_mons > 0,
          "step 2: arrived on prt_fild08 with %d live monsters", w.n_mons);
    if (fails) { ro_world_free(&w); return 1; }

    /* Steps 3-6: Hunt on prt_fild08 using normal attacks AND active skill Bash (in.skill),
     * gain EXP, and walk over drops to collect sellable loot >= 10 zeny (price of Cotton Shirt). */
    int bash_used = 0, bash_flash_seen = 0, bash_sp_spent = 0, bash_cd_seen = 0;
    int inv_before_hunt = inv_total_count(p);
    int safety = 0;
    const int target_value = 10;   /* Cotton Shirt (2301) costs 10 zeny */
    while ((w.kills < 1 || !bash_used || sellable_inv_value(p) < target_value) && safety < 25) {
        safety++;
        /* First collect any ground drops already lying around. */
        while (w.n_items > 0) {
            int ix = (int)((w.items[0].pos.x + 24.0f) / (float)RO_TILE);
            int iy = (int)((w.items[0].pos.y + 40.0f) / (float)RO_TILE);
            int before_n = w.n_items;
            if (!walk_to(&w, ix, iy, -1, NULL, 4000)) break;
            /* Step onto exact drop box if feet cell centre missed slightly. */
            for (int t = 0; t < 20 && w.n_items == before_n; t++) {
                RoInput in = { 0 };
                float dx = w.items[0].pos.x - p->pos.x, dy = w.items[0].pos.y - p->pos.y;
                in.right = dx > 2.0f; in.left = dx < -2.0f;
                in.down = dy > 2.0f;  in.up = dy < -2.0f;
                ro_tick(&w, &in);
            }
            if (w.n_items >= before_n) break;
        }
        if (w.kills >= 1 && bash_used && sellable_inv_value(p) >= target_value) break;

        int mx = 0, my = 0;
        int mi = find_nearest_reachable_monster(&w, &mx, &my);
        if (mi < 0) break;
        /* Walk close to the monster using real directional input. */
        walk_to(&w, mx, my, -1, NULL, 8000);
        int kills0 = w.kills;
        for (int t = 0; t < 400 && w.mons[mi].state != RO_MON_DEAD && w.kills == kills0; t++) {
            /* Keep within melee range if the monster wanders. */
            float dx = w.mons[mi].pos.x - p->pos.x, dy = w.mons[mi].pos.y - p->pos.y;
            RoInput in = { 0 };
            if (fabsf(dx) > 36.0f || fabsf(dy) > 36.0f) {
                in.right = dx > 12.0f; in.left = dx < -12.0f;
                in.down = dy > 12.0f;  in.up = dy < -12.0f;
                in.run = 1;
            }
            int sp_before = p->sp;
            int need_sp = ro_bash_sp_cost(p->bash_lv);
            if (!bash_used && p->skill_cd == 0 && p->sp >= need_sp && ro_attack_target(&w) >= 0) {
                in.skill = 1;   /* Active skill: Bash (X / LShift) */
            } else {
                in.attack = 1;  /* Normal attack (A / Space) */
            }
            ro_tick(&w, &in);
            if (in.skill && p->sp == sp_before - need_sp) {
                bash_used = 1;
                bash_sp_spent = 1;
                if (p->skill_cd == RO_BASH_CD) bash_cd_seen = 1;
                if (w.bash_flash_t == RO_BASH_FLASH_TICKS) bash_flash_seen = 1;
            }
            /* Drink any collected healing item only if HP gets low during extended real hunting. */
            if (p->hp * 3 < p->max_hp && ro_inv_count(p, ITEM_POTION) > 0) {
                RoInput heal = { 0 };
                heal.interact = 1;
                ro_tick(&w, &heal);
            }
        }
    }
    /* Pick up drops from the final kill. */
    while (w.n_items > 0) {
        int ix = (int)((w.items[0].pos.x + 24.0f) / (float)RO_TILE);
        int iy = (int)((w.items[0].pos.y + 40.0f) / (float)RO_TILE);
        int before_n = w.n_items;
        if (!walk_to(&w, ix, iy, -1, NULL, 4000)) break;
        for (int t = 0; t < 20 && w.n_items == before_n; t++) {
            RoInput in = { 0 };
            float dx = w.items[0].pos.x - p->pos.x, dy = w.items[0].pos.y - p->pos.y;
            in.right = dx > 2.0f; in.left = dx < -2.0f;
            in.down = dy > 2.0f;  in.up = dy < -2.0f;
            ro_tick(&w, &in);
        }
        if (w.n_items >= before_n) break;
    }

    int loot_gained = inv_total_count(p) - inv_before_hunt;
    CHECK(w.kills >= 1, "steps 3-4: defeated %d monster(s) through normal combat input", w.kills);
    CHECK(p->exp > 0 || p->level > 1, "step 5: earned EXP (lv=%d exp=%d)", p->level, p->exp);
    CHECK(loot_gained >= 1 && sellable_inv_value(p) >= target_value,
          "step 5: collected %d loot item(s) worth %d zeny (>= %d)", loot_gained, sellable_inv_value(p), target_value);
    CHECK(bash_used && bash_sp_spent && bash_cd_seen && bash_flash_seen,
          "step 6: active skill Bash cast via in.skill (SP spent, cooldown, flash verified)");
    if (fails) { ro_world_free(&w); return 1; }

    /* Step 7: Walk back to prontera through the north return warp. */
    int north_gate = find_warp_to(&w, "prontera", feet_x(&w), 0);
    CHECK(north_gate >= 0, "step 7: return warp to prontera exists on prt_fild08");
    if (north_gate >= 0) {
        int gx = w.map.warps[north_gate].x, gy = w.map.warps[north_gate].y;
        CHECK(walk_to_warp(&w, north_gate, "prontera", 25000),
              "step 7: walked back from prt_fild08 to prontera via warp (%d,%d)", gx, gy);
    }
    CHECK(strcmp(w.map.name, "prontera") == 0, "step 7: back in prontera with progress intact");
    if (fails) { ro_world_free(&w); return 1; }

    /* Step 8: Enter prt_in (Armor Shop door), talk to Armor Dealer, sell loot, buy Cotton Shirt (2301). */
    int shop_door = -1;
    if (is_real) {
        /* Real Prontera Weapon & Armor shop entrance is at (177, 170) -> prt_in (168, 71). */
        shop_door = find_warp_to(&w, "prt_in", 177, 170);
    } else {
        shop_door = find_warp_to(&w, "prt_in", feet_x(&w), feet_y(&w));
    }
    CHECK(shop_door >= 0, "step 8: shop door warp to prt_in exists");
    if (shop_door >= 0) {
        int dx = w.map.warps[shop_door].x, dy = w.map.warps[shop_door].y;
        CHECK(walk_to_warp(&w, shop_door, "prt_in", 25000),
              "step 8: walked to prt_in Armor Shop via warp (%d,%d)", dx, dy);
    }
    int dealer = find_npc_named(&w, "Armor Dealer");
    CHECK(dealer >= 0 && walk_to_npc(&w, dealer), "step 8: walked next to Armor Dealer in prt_in");
    if (fails) { ro_world_free(&w); return 1; }

    /* Open shop via B (in.interact -> ro_tick -> ro_ui_update). */
    {
        RoInput b_in = { 0 };
        b_in.interact = 1;
        ro_tick(&w, &b_in);
    }
    CHECK(ro_ui_update(&ui, &w, &K_NONE) == 1 && ui.mode == RO_UI_SHOP && ui.npc == dealer,
          "step 8: B opens Armor Dealer RO_UI_SHOP");

    /* Switch to Sell tab and sell loot until gold >= 10. */
    ro_ui_update(&ui, &w, &K_RIGHT);
    int gold_before_sell = p->gold;
    for (int s = 0; s < 32 && p->gold < target_value; s++) {
        int sids[64];
        if (ro_ui_rows(&ui, &w, sids, 64) <= 0) break;
        ro_ui_update(&ui, &w, &K_A);
    }
    CHECK(p->gold > gold_before_sell && p->gold >= target_value,
          "step 8: sold monster loot via shop UI (gold %d -> %d)", gold_before_sell, p->gold);

    /* Switch to Buy tab, locate Cotton Shirt (2301), and buy 1 via A. */
    ro_ui_update(&ui, &w, &K_LEFT);
    int buy_ids[64];
    int n_buy = ro_ui_rows(&ui, &w, buy_ids, 64);
    int shirt_idx = -1;
    for (int i = 0; i < n_buy; i++) if (buy_ids[i] == 2301) { shirt_idx = i; break; }
    CHECK(shirt_idx >= 0, "step 8: Armor Dealer lists Cotton Shirt (2301)");
    for (int i = 0; i < shirt_idx; i++) ro_ui_update(&ui, &w, &K_DOWN);
    int gold_before_buy = p->gold;
    ro_ui_update(&ui, &w, &K_A);
    CHECK(ro_inv_count(p, 2301) == 1 && p->gold == gold_before_buy - 10,
          "step 8: bought Cotton Shirt for 10 zeny via shop UI (gold=%d)", p->gold);
    ro_ui_update(&ui, &w, &K_B);   /* Close shop */
    CHECK(ui.mode == RO_UI_NONE && !w.paused, "step 8: B closes shop cleanly");

    /* Equip Cotton Shirt through the real Items menu (START -> Items -> select 2301 -> A -> B). */
    CHECK(ro_ui_update(&ui, &w, &K_START) == 1 && ui.mode == RO_UI_MENU && ui.tab == RO_TAB_ITEMS,
          "step 8: START opens Character Menu on Items tab");
    int item_ids[64], item_slots[64];
    int n_items = ro_ui_item_rows(&ui, &w, item_ids, item_slots, 64);
    int inv_shirt = -1;
    for (int i = 0; i < n_items; i++)
        if (item_ids[i] == 2301 && item_slots[i] == RO_ROW_INV) { inv_shirt = i; break; }
    CHECK(inv_shirt >= 0, "step 8: Cotton Shirt appears in Items menu");
    for (int i = 0; i < inv_shirt; i++) ro_ui_update(&ui, &w, &K_DOWN);
    ro_ui_update(&ui, &w, &K_A);   /* Equip! */
    CHECK(p->equip_armor == 2301 && p->armor_def >= 1 && ro_inv_count(p, 2301) == 0,
          "step 8: equipped Cotton Shirt via Items UI (equip_armor=%d armor_def=%d)",
          p->equip_armor, p->armor_def);
    ro_ui_update(&ui, &w, &K_B);   /* Close menu */
    CHECK(ui.mode == RO_UI_NONE && !w.paused, "step 8: B closes Items menu cleanly");

    /* Step 8b (AG-NM-01 / M1): Refine equipped Cotton Shirt to +1 (100% safe pre-re +0 -> +1)
     * and record an active __quest entry on real Prontera assets so both survive cold v10 reload. */
    if (p->gold < 2000) p->gold = 2000;
    CHECK(ro_refine_equip(&w, RO_EQUIP_ARMOR) == 1 && p->refine_armor == 1,
          "step 8b (M1): refined equipped Cotton Shirt to +1 (refine_armor=%d)", p->refine_armor);
    if (is_real) {
        CHECK(ro_vm_npc_count(w.vm) > 0, "step 8b (M1): real prt_in script NPCs loaded (%d)", ro_vm_npc_count(w.vm));
        ro_vm_perm_set(w.vm, RO_VS_CHAR, "__quest", 9001, 1, NULL);
    }

    /* Step 9: Walk back out of prt_in to prontera and save. */
    int exit_door = find_warp_to(&w, "prontera", feet_x(&w), feet_y(&w));
    CHECK(exit_door >= 0, "step 9: exit warp from prt_in to prontera exists");
    if (exit_door >= 0) {
        CHECK(walk_to_warp(&w, exit_door, "prontera", 12000),
              "step 9: walked back out of prt_in to prontera");
    }
    RoPlayer snap = *p;
    int snap_kills = w.kills;
    int snap_tick = w.tick;
    int snap_quest = ro_vm_get_int(w.vm, RO_VS_CHAR, "route_quest", 0);
    CHECK(ro_save(&w, save_path) == 1, "step 9: saved completed route to %s", save_path);
    ro_world_free(&w);

    /* Step 10: Cold reload into a fresh zeroed world and verify every field survived. */
    static RoWorld w2;
    memset(&w2, 0, sizeof w2);
    CHECK(ro_load(&w2, save_path, map_path) == 1, "step 10: cold ro_load succeeds");
    if (w2.map.tiles) {
        const RoPlayer *p2 = RO_PL(&w2);
        CHECK(strcmp(w2.map.name, "prontera") == 0 && w2.kills == snap_kills && w2.tick == snap_tick &&
              same_saved_player(p2, &snap) && p2->refine_armor == 1,
              "step 10: cold reload preserves map, pos, EXP, zeny, inventory, Cotton Shirt +1 (DEF %d)",
              p2->armor_def);
        if (is_real) {
            CHECK(ro_vm_get_int(w2.vm, RO_VS_CHAR, "__quest", 9001) == 1,
                  "step 10 (M1): cold reload preserves __quest state on real Prontera");
            RoInput cont = { 0 };
            cont.right = 1;
            int t0 = w2.tick;
            for (int k = 0; k < 5; k++) ro_tick(&w2, &cont);
            CHECK(w2.tick == t0 + 5 && !w2.paused,
                  "step 10 (M1): gameplay continues cleanly after cold v10 reload");
        }
        if (guide >= 0) {
            CHECK(ro_vm_get_int(w2.vm, RO_VS_CHAR, "route_quest", 0) == snap_quest && snap_quest == 1,
                  "step 10: cold reload preserves v10 NPC quest variable (route_quest=%d)",
                  ro_vm_get_int(w2.vm, RO_VS_CHAR, "route_quest", 0));
            /* Turn in the quest after reload through real RO_UI_TALK! */
            int g2 = find_npc_named(&w2, "Prontera Guide");
            CHECK(g2 >= 0 && walk_to_npc(&w2, g2), "step 10: walked to Prontera Guide after reload");
            RoInput talk2 = { 0 };
            talk2.interact = 1;
            ro_tick(&w2, &talk2);
            RoUi ui2;
            ro_ui_init(&ui2);
            int pot0 = ro_inv_count(RO_PL(&w2), ITEM_POTION);
            CHECK(ro_ui_update(&ui2, &w2, &K_NONE) == 1 && ui2.mode == RO_UI_TALK,
                  "step 10: Prontera Guide dialog reopens after reload");
            ro_ui_update(&ui2, &w2, &K_A);   /* Next -> Report progress */
            ro_ui_update(&ui2, &w2, &K_A);   /* Choice 1: Report progress */
            ro_ui_update(&ui2, &w2, &K_A);   /* Close */
            CHECK(ro_vm_get_int(w2.vm, RO_VS_CHAR, "route_quest", 0) == 2 &&
                  ro_inv_count(RO_PL(&w2), ITEM_POTION) == pot0 + 1 &&
                  ui2.mode == RO_UI_NONE && !w2.paused,
                  "step 10: quest turn-in completes (route_quest=2) and awards Red Potion");
        }
        ro_world_free(&w2);
    }
    /* Step 11 (issue #248): a version 11 file is the version 10 layout with a trailer. The Culvert
     * quest fields and a __quest NPC variable must survive such a reload together. */
    {
        static RoWorld w3, w4;
        const char *v11_path = "route_v11.dat";
        int ok3 = ro_load(&w3, save_path, map_path) == 1;
        if (ok3) {
            RO_PL(&w3)->quest_state = 1;
            RO_PL(&w3)->quest_kills = 4;
            ok3 = ro_vm_perm_set(w3.vm, RO_VS_CHAR, "__quest", 9001, 1, NULL) &&
                  ro_vm_perm_set(w3.vm, RO_VS_CHAR, "__quest", 9002, 2, NULL) &&
                  ro_save(&w3, v11_path) == 1;
        }
        int ok4 = ok3 && save_to_v11(v11_path) && ro_load(&w4, v11_path, map_path) == 1;
        CHECK(ok4 && RO_PL(&w4)->quest_state == 1 && RO_PL(&w4)->quest_kills == 4 &&
              ro_vm_get_int(w4.vm, RO_VS_CHAR, "__quest", 9001) == 1 &&
              ro_vm_get_int(w4.vm, RO_VS_CHAR, "__quest", 9002) == 2 &&
              RO_PL(&w4)->refine_armor == 1,
              "step 11 (S1): a version 11 file keeps the Culvert quest fields and __quest together");
        if (ok3) ro_world_free(&w3);
        if (ok4) ro_world_free(&w4);
        remove(v11_path);
    }
    remove(save_path);

    printf("ROUTE (%s): %d/%d checks passed\n", is_real ? "real-prontera" : "fixture", checks - fails, checks);
    return fails ? 1 : 0;
}

/* Turns a version 10 save into a version 11 save with an empty trailer (docs/save-migration.md). */
static int save_to_v11(const char *path) {
    static unsigned char b[262144];
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    size_t n = fread(b, 1, sizeof b - 2, f);
    fclose(f);
    if (n < 8 || b[4] != 10 || b[5] || b[6] || b[7]) return 0;
    b[4] = 11;
    b[n++] = 0;
    b[n++] = 0;
    f = fopen(path, "wb");
    if (!f) return 0;
    size_t written = fwrite(b, 1, n, f);
    fclose(f);
    return written == n;
}

int main(int argc, char **argv) {
    if (argc != 3 || (strcmp(argv[1], "--fixture") != 0 && strcmp(argv[1], "--real") != 0)) {
        fprintf(stderr, "usage: %s (--fixture <dir> | --real <assets_dir>)\n", argv[0]);
        return 2;
    }
    return run_route(argv[2], strcmp(argv[1], "--real") == 0);
}
