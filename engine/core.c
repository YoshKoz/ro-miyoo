/* ro-miyoo engine core implementation. */
#include "core.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdarg.h>

/* ---------------- definitions ---------------- */

/* Stats from rAthena db/pre-re/mob_db.yml @ 1ca3e77009 (Level, Hp, Attack/Attack2, Defense, Agi/Vit/Dex/Luk,
 * BaseExp; unlisted Str/Agi/Vit/Int default to 1). The last two columns (zeny, drop) are this game's, not RO's. */
static const RoMonDef MON_DEFS[MON_COUNT] = {
    /* name       lv hp  atk   def str agi vit int dex luk exp zeny drop */
    { "Poring",   1, 50, 7, 10, 0, 1, 1, 1, 0, 6, 30, 2, 1, ITEM_POTION, 30 },
    { "Lunatic",  3, 60, 9, 12, 0, 1, 1, 1, 1, 8, 60, 6, 1, ITEM_POTION, 20 },
    { "Fabre",    2, 63, 8, 11, 0, 1, 2, 4, 1, 7, 5, 3, 2, ITEM_POTION_HIGH, 15 },
};

static const RoItemDef ITEM_DEFS[ITEM_COUNT] = {
    { "none", 0, 0 },
    { "Potion", 50, 50 },
    { "High Potion", 150, 200 },
};

const RoMonDef *ro_mon_def(int type) {
    return (type >= 0 && type < MON_COUNT) ? &MON_DEFS[type] : &MON_DEFS[0];
}
const RoItemDef *ro_item_def(int type) {
    return (type >= 0 && type < ITEM_COUNT) ? &ITEM_DEFS[type] : &ITEM_DEFS[0];
}

/* ---------------- rng ---------------- */

uint32_t ro_rng(RoWorld *w) {
    uint32_t x = w->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    w->rng = x;
    return x;
}

int ro_rand_range(RoWorld *w, int lo, int hi) {
    if (hi < lo) hi = lo;
    return lo + (int)(ro_rng(w) % (uint32_t)(hi - lo + 1));
}

/* ---------------- map ---------------- */

static int tile_walkable(int t) {
    switch (t) {
    case TILE_GRASS: case TILE_GRASS2: case TILE_DIRT:
    case TILE_FLOOR: case TILE_ROAD:
        return 1;
    default:
        return 0;
    }
}

int ro_map_tile(const RoWorld *w, int tx, int ty) {
    if (tx < 0 || ty < 0 || tx >= w->map.w || ty >= w->map.h) return -1;
    return w->map.tiles[ty * w->map.w + tx];
}

int ro_map_walkable(const RoWorld *w, int tx, int ty) {
    int t = ro_map_tile(w, tx, ty);
    return t >= 0 && tile_walkable(t);
}

/* 24x24 hitbox: x in [pos.x+12, pos.x+36], y in [pos.y+24, pos.y+48]. */
int ro_can_move_box(const RoWorld *w, RVec2 pos) {
    float x0 = pos.x + 12.0f, x1 = pos.x + 36.0f;
    float y0 = pos.y + 24.0f, y1 = pos.y + 48.0f;
    int tx0 = (int)(x0 / RO_TILE), tx1 = (int)((x1 - 0.001f) / RO_TILE);
    int ty0 = (int)(y0 / RO_TILE), ty1 = (int)((y1 - 0.001f) / RO_TILE);
    for (int ty = ty0; ty <= ty1; ty++)
        for (int tx = tx0; tx <= tx1; tx++)
            if (!ro_map_walkable(w, tx, ty))
                return 0;
    return 1;
}

void ro_camera(const RoWorld *w, int *cam_x, int *cam_y) {
    float cx = w->player.pos.x + 24.0f - RO_SCREEN_W / 2.0f;
    float cy = w->player.pos.y + 24.0f - RO_SCREEN_H / 2.0f;
    int mw = w->map.w * RO_TILE, mh = w->map.h * RO_TILE;
    if (cx < 0) cx = 0;
    if (cy < 0) cy = 0;
    if (cx > mw - RO_SCREEN_W) cx = (mw > RO_SCREEN_W) ? mw - RO_SCREEN_W : 0;
    if (cy > mh - RO_SCREEN_H) cy = (mh > RO_SCREEN_H) ? mh - RO_SCREEN_H : 0;
    *cam_x = (int)cx;
    *cam_y = (int)cy;
}

/* Release a map and reset it to the empty state. */
static void map_reset(RoMap *m) {
    uint8_t *t = m->tiles;
    m->tiles = NULL;
    free(t);
    memset(m, 0, sizeof *m);
}

/* .rmap from tools/ro_convert.py: "RMAP", u16le w, u16le h, w*h cells
 * (0 walk, 1 blocked, 2 water, 3 blocked-but-shootable), row 0 = north. */
static int parse_rmap(RoMap *m, FILE *f) {
    uint8_t wh[4];
    if (fread(wh, 1, 4, f) != 4) return 0;
    int w = wh[0] | (wh[1] << 8), h = wh[2] | (wh[3] << 8);
    if (w <= 0 || h <= 0 || w > RO_MAX_MAP_W || h > RO_MAX_MAP_H) return 0;
    m->tiles = (uint8_t *)malloc((size_t)w * (size_t)h);
    if (!m->tiles) return 0;
    if (fread(m->tiles, 1, (size_t)w * h, f) != (size_t)w * h) { map_reset(m); return 0; }
    static const uint8_t remap[4] = { TILE_GRASS, TILE_WALL, TILE_DIRT, TILE_TREE };
    for (int i = 0; i < w * h; i++) m->tiles[i] = remap[m->tiles[i] & 3];
    m->w = w; m->h = h;

    /* player spawn: walkable cell nearest the map centre */
    int best = -1, bd = 1 << 30;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            if (!tile_walkable(m->tiles[y * w + x])) continue;
            int d = (x - w / 2) * (x - w / 2) + (y - h / 2) * (y - h / 2);
            if (d < bd) { bd = d; best = y * w + x; }
        }
    if (best < 0) { map_reset(m); return 0; }
    m->spawn_x = best % w; m->spawn_y = best / w;

    /* monsters scattered on walkable cells within 24 cells of the spawn */
    static const int mix[10] = { 0, 0, 0, 0, 0, 1, 1, 1, 2, 2 }; /* poring 50%, lunatic 30%, fabre 20% */
    uint32_t s = 0x9E3779B9u;
    for (int tries = 0; tries < 20000 && m->n_mons < RO_MAX_MONSTERS; tries++) {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        int x = m->spawn_x - 24 + (int)(s % 49);
        int y = m->spawn_y - 24 + (int)((s >> 8) % 49);
        if (x < 0 || y < 0 || x >= w || y >= h) continue;
        if (abs(x - m->spawn_x) + abs(y - m->spawn_y) < 6) continue;
        if (!tile_walkable(m->tiles[y * w + x])) continue;
        m->mon_type[m->n_mons] = mix[(s >> 16) % 10];
        m->mon_tx[m->n_mons] = x;
        m->mon_ty[m->n_mons] = y;
        m->n_mons++;
    }
    return 1;
}

/* Legacy/test ASCII map: first line "W H", then H rows of W chars. Rows may be
 * up to RO_MAX_MAP_W chars; longer rows are truncated, shorter rows padded. */
static int parse_ascii(RoMap *m, FILE *f) {
    char line[RO_MAX_MAP_W + 8];
    int w = 0, h = 0;
    if (!fgets(line, sizeof line, f)) return 0;
    if (sscanf(line, " %d %d", &w, &h) != 2 || w <= 0 || h <= 0 || w > RO_MAX_MAP_W || h > RO_MAX_MAP_H)
        return 0;
    m->tiles = (uint8_t *)calloc((size_t)w * (size_t)h, 1);
    if (!m->tiles) return 0;
    m->w = w; m->h = h;
    m->spawn_x = w / 2; m->spawn_y = h / 2;
    int ty = 0;
    while (ty < h && !feof(f) && !ferror(f) && fgets(line, sizeof line, f)) {
        size_t len = strlen(line);
        int complete = len > 0 && line[len - 1] == '\n';
        if (!complete && !feof(f)) {           /* over-long row: drop the tail */
            int c;
            while ((c = fgetc(f)) != EOF && c != '\n') {}
        }
        if (line[0] == '\n' || line[0] == '\r') continue;
        int n = 0;
        for (const char *c = line; *c && *c != '\n' && *c != '\r' && n < w; c++, n++) {
            int t = TILE_GRASS, mon_t = -1, item_t = 0;
            switch (*c) {
            case ',': t = TILE_GRASS2; break;
            case 'd': t = TILE_DIRT; break;
            case 'w': t = TILE_WATER; break;
            case 't': t = TILE_TREE; break;
            case '#': t = TILE_WALL; break;
            case 'f': t = TILE_FLOOR; break;
            case 'r': t = TILE_ROAD; break;
            case 'P': m->spawn_x = n; m->spawn_y = ty; break;
            case '1': mon_t = MON_PORING; break;
            case '2': mon_t = MON_LUNATIC; break;
            case '3': mon_t = MON_FABRE; break;
            case 'a': item_t = ITEM_POTION; break;
            case 'b': item_t = ITEM_POTION_HIGH; break;
            default: break;
            }
            m->tiles[ty * w + n] = (uint8_t)t;
            if (mon_t >= 0 && m->n_mons < RO_MAX_MONSTERS) {
                m->mon_type[m->n_mons] = mon_t;
                m->mon_tx[m->n_mons] = n;
                m->mon_ty[m->n_mons] = ty;
                m->n_mons++;
            }
            if (item_t && m->n_items < RO_MAX_GROUND_ITEMS) {
                m->item_type[m->n_items] = item_t;
                m->item_tx[m->n_items] = n;
                m->item_ty[m->n_items] = ty;
                m->n_items++;
            }
        }
        ty++;
    }
    if (!tile_walkable(m->tiles[m->spawn_y * w + m->spawn_x])) { map_reset(m); return 0; }
    return 1;
}

static int parse_map_file(RoMap *m, const char *path) {
    memset(m, 0, sizeof *m);
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    char magic[4];
    int ok;
    if (fread(magic, 1, 4, f) == 4 && memcmp(magic, "RMAP", 4) == 0) {
        ok = parse_rmap(m, f);
    } else {
        rewind(f);
        ok = parse_ascii(m, f);
    }
    fclose(f);
    if (!ok && m->tiles) map_reset(m);
    return ok;
}

/* ---------------- progression (rAthena pre-renewal, see ro_recalc_stats) ---------------- */

/* Base exp to the next level for a Novice: rAthena db/pre-re/job_exp.yml @ 1ca3e77009 (BaseExp). */
static const int BASE_EXP[RO_MAX_LEVEL] = {
    9, 16, 25, 36, 77, 112, 153, 200,
    253, 320, 385, 490, 585, 700, 830, 970,
    1120, 1260, 1420, 1620, 1860, 1990, 2240, 2504,
    2950, 3426, 3934, 4474, 6889, 7995, 9174, 10425,
    11748, 13967, 15775, 17678, 19677, 21773, 30543, 34212,
    38065, 42102, 46323, 53026, 58419, 64041, 69892, 75973,
    102468, 115254, 128692, 142784, 157528, 178184, 196300, 215198,
    234879, 255341, 330188, 365914, 403224, 442116, 482590, 536948,
    585191, 635278, 687211, 740988, 925400, 1473746, 1594058, 1718928,
    1848355, 1982340, 2230113, 2386162, 2547417, 2713878, 3206160, 3681024,
    4022472, 4377024, 4744680, 5125440, 5767272, 6204000, 6655464, 7121664,
    7602600, 9738720, 11649960, 13643520, 18339300, 23836800, 35658000, 48687000,
    58135000, 99999998, 99999999,
};

int ro_exp_next(int level) {
    if (level < 1) level = 1;
    if (level > RO_MAX_LEVEL) level = RO_MAX_LEVEL;
    return BASE_EXP[level - 1];
}

/* Pre-renewal player stats. Sources @ 1ca3e77009:
 *   max HP/SP: src/map/pc.cpp JobDatabase::calc_basehp / calc_basesp with the Novice defaults
 *     (HpIncrease 500, SpIncrease 100, no factors): base_hp = 35 + 5*lv, base_sp = 10 + lv;
 *     src/map/status.cpp status_calc_maxhp_pc / status_calc_maxsp_pc: * (1 + VIT/INT * 0.01)
 *   batk: status.cpp status_base_atk  = STR + (STR/10)^2 + DEX/5 + LUK/5
 *   hit/flee/soft DEF/crit/perfect flee: status.cpp status_calc_misc (#else branch, not RENEWAL)
 * Not ported: job-level bonus stats, equipment other than the starter knife. */
void ro_recalc_stats(RoPlayer *p) {
    int base_hp = 35 + p->level * 5, base_sp = 10 + p->level;
    p->max_hp = (int)(base_hp * (1.0 + p->vit * 0.01));
    p->max_sp = (int)(base_sp * (1.0 + p->int_ * 0.01));
    int dstr = p->str / 10;
    p->atk = p->str + dstr * dstr + p->dex / 5 + p->luk / 5;
    p->def = p->vit;
    p->hit = p->level + p->dex;
    p->flee = p->level + p->agi;
    p->cri = 10 + p->luk * 10 / 3;
    p->flee2 = p->luk + 10;
    if (p->hp > p->max_hp) p->hp = p->max_hp;
    if (p->sp > p->max_sp) p->sp = p->max_sp;
}

void ro_msg(RoWorld *w, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(w->player.msg, sizeof w->player.msg, fmt, ap);
    va_end(ap);
    w->player.msg_t = 160; /* 4 s */
}

/* ---------------- world lifecycle ---------------- */

static void spawn_monster_at(RoWorld *w, int i, int tx, int ty) {
    RoMonster *m = &w->mons[i];
    const RoMonDef *d = ro_mon_def(w->map.mon_type[i]);
    memset(m, 0, sizeof *m);
    m->id = i;
    m->type = w->map.mon_type[i];
    m->pos.x = (float)(tx * RO_TILE);
    m->pos.y = (float)(ty * RO_TILE);
    m->facing = 0;
    m->hp = m->max_hp = d->hp;
    m->atk_min = d->atk_min; m->atk_max = d->atk_max;
    m->def = d->def; m->agi = d->agi; m->vit = d->vit; m->dex = d->dex; m->luk = d->luk;
    m->mlevel = d->level;
    m->exp = d->exp; m->sp = d->sp;
    m->state = RO_MON_IDLE;
    m->spawn_tx = tx; m->spawn_ty = ty;
    m->wander_t = ro_rand_range(w, 120, 480);
    m->wander_dir = ro_rand_range(w, 0, 7);
}

int ro_world_new(RoWorld *w, const char *map_path) {
    memset(w, 0, sizeof *w);
    if (!parse_map_file(&w->map, map_path)) { memset(w, 0, sizeof *w); return 0; }
    w->rng = 0xC0FFEEu;
    w->n_mons = w->map.n_mons;
    for (int i = 0; i < w->n_mons; i++) spawn_monster_at(w, i, w->map.mon_tx[i], w->map.mon_ty[i]);
    w->n_items = w->map.n_items;
    for (int i = 0; i < w->n_items; i++) {
        w->items[i].id = i;
        w->items[i].type = w->map.item_type[i];
        w->items[i].pos.x = (float)(w->map.item_tx[i] * RO_TILE);
        w->items[i].pos.y = (float)(w->map.item_ty[i] * RO_TILE);
        w->items[i].bob_t = ro_rand_range(w, 0, 40);
    }
    RoPlayer *p = &w->player;
    p->pos.x = (float)(w->map.spawn_x * RO_TILE);
    p->pos.y = (float)(w->map.spawn_y * RO_TILE);
    p->facing = 0;
    p->level = 1; p->job_level = 1;
    p->exp = 0; p->exp_next = ro_exp_next(1);
    p->str = 10; p->agi = 10; p->vit = 10; p->int_ = 10; p->dex = 10; p->luk = 10;
    p->gold = 0;
    ro_recalc_stats(p);
    p->hp = p->max_hp; p->sp = p->max_sp;
    return 1;
}

void ro_world_free(RoWorld *w) {
    free(w->map.tiles);
    w->map.tiles = NULL;
}

/* ---------------- combat helpers ---------------- */

/* 8-way facing from a direction vector. A component counts only if it is at
 * least ~40% of the other (about 22 degrees), so chasing monsters walk straight
 * instead of zig-zagging diagonally when the target is almost in line. */
static int ro_facing_f(float fx, float fy) {
    float ax = fabsf(fx), ay = fabsf(fy);
    int dx = ax >= 0.4f * ay && ax > 0.0f ? (fx > 0 ? 1 : -1) : 0;
    int dy = ay >= 0.4f * ax && ay > 0.0f ? (fy > 0 ? 1 : -1) : 0;
    if (dx > 0 && dy < 0) return 5;
    if (dx > 0 && dy > 0) return 4;
    if (dx < 0 && dy < 0) return 6;
    if (dx < 0 && dy > 0) return 7;
    if (dx > 0) return 1;
    if (dx < 0) return 3;
    if (dy < 0) return 2;
    return 0;
}

static int ro_facing(int dx, int dy) {
    if (dx > 0 && dy < 0) return 5;
    if (dx > 0 && dy > 0) return 4;
    if (dx < 0 && dy < 0) return 6;
    if (dx < 0 && dy > 0) return 7;
    if (dx > 0) return 1;
    if (dx < 0) return 3;
    if (dy < 0) return 2;
    return 0;
}

static const float DIRV[8][2] = {
    { 0, 1 }, { 1, 0 }, { 0, -1 }, { -1, 0 },
    { 0.7071f, 0.7071f }, { 0.7071f, -0.7071f },
    { -0.7071f, -0.7071f }, { -0.7071f, 0.7071f }
};

static int ro_box_overlap(RVec2 a, RVec2 b) {
    /* 24x24 hitboxes as in ro_can_move_box */
    float ax0 = a.x + 12, ax1 = a.x + 36, ay0 = a.y + 24, ay1 = a.y + 48;
    float bx0 = b.x + 12, bx1 = b.x + 36, by0 = b.y + 24, by1 = b.y + 48;
    return ax0 < bx1 && bx0 < ax1 && ay0 < by1 && by0 < ay1;
}

static int ro_find_attack_target(RoWorld *w) {
    RoPlayer *p = &w->player;
    float px = p->pos.x + 24, py = p->pos.y + 24;
    int best = -1;
    float best_d = 64.0f * 64.0f;
    for (int i = 0; i < w->n_mons; i++) {
        RoMonster *m = &w->mons[i];
        if (m->state == RO_MON_DEAD) continue;
        float dx = m->pos.x + 24 - px, dy = m->pos.y + 24 - py;
        float d = dx * dx + dy * dy;
        if (d < best_d) { best_d = d; best = i; }
    }
    return best;
}

static void ro_player_die(RoWorld *w) {
    RoPlayer *p = &w->player;
    p->hp = p->max_hp;
    p->pos.x = (float)(w->map.spawn_x * RO_TILE);
    p->pos.y = (float)(w->map.spawn_y * RO_TILE);
    ro_msg(w, "You died. Respawned at Prontera.");
}

static void ro_kill_monster(RoWorld *w, RoMonster *m) {
    RoPlayer *p = &w->player;
    m->state = RO_MON_DEAD;
    m->respawn_cd = 1200; /* 30 s */
    w->kills++;
    p->exp += m->exp;
    p->gold += m->sp;
    ro_msg(w, "%s defeated! +%d EXP, +%d zeny", ro_mon_def(m->type)->name, m->exp, m->sp);
    const RoMonDef *d = ro_mon_def(m->type);
    if (ro_rand_range(w, 0, 99) < d->drop_chance && w->n_items < RO_MAX_GROUND_ITEMS) {
        int idx = w->n_items++;
        w->items[idx].id = idx;
        w->items[idx].type = d->drop_item;
        w->items[idx].pos.x = m->pos.x;
        w->items[idx].pos.y = m->pos.y;
        w->items[idx].bob_t = 0;
    }
    while (p->level < RO_MAX_LEVEL && p->exp >= p->exp_next) {
        p->exp -= p->exp_next;
        p->level++;
        /* no stat-point UI yet: each level adds one point, cycling STR / VIT / AGI / DEX */
        switch (p->level % 4) {
        case 0: p->str++; break;
        case 1: p->vit++; break;
        case 2: p->agi++; break;
        default: p->dex++; break;
        }
        ro_recalc_stats(p);
        p->hp = p->max_hp;
        p->sp = p->max_sp;
        p->exp_next = ro_exp_next(p->level);
        ro_msg(w, "Level up! Now level %d", p->level);
    }
}

/* ---- combat, rAthena pre-renewal (src/map/battle.cpp @ 1ca3e77009) ----
 * hit rate: battle_calc_weapon_attack's is_attack_hitting: 80 + hit - flee, clamped to [5, 100]
 * crit: is_attack_critical: player cri (1/10 %) - target LUK*2, a crit always hits, uses max weapon ATK
 * weapon damage: battle_calc_base_damage: min = DEX * (80 + 20*weapon level) / 100 capped at max
 * defence: battle_calc_defense: dmg * (100 - DEF) / 100 - vit_def;
 *   player vit_def = 0.3*VIT + rnd(0, VIT^2/150 - 0.3*VIT - 1) + 0.5*VIT, monster vit_def = VIT + rnd % (VIT/20)^2
 * Mobs neither crit nor perfect-dodge here (battle.conf enable_critical 17, enable_baseatk 0x9: players only). */
static int ro_hit_roll(RoWorld *w, int hit, int flee) {
    int rate = 80 + hit - flee;
    if (rate < 5) rate = 5;
    if (rate > 100) rate = 100;
    return ro_rand_range(w, 0, 99) < rate;
}

static int ro_mob_vit_def(RoWorld *w, int vit) {
    int sq = (vit / 20) * (vit / 20);
    return vit + (sq > 0 ? (int)(ro_rng(w) % (uint32_t)sq) : 0);
}

static int ro_pc_vit_def(RoWorld *w, int vit) {
    int v = 3 * vit / 10;
    int hi = vit * vit / 150 - 3 * vit / 10 - 1;
    return v + ro_rand_range(w, 0, hi > 0 ? hi : 0) + vit / 2;
}

/* mult_pct: damage multiplier (100 = normal attack); hit_bonus is added to the hit value. */
static void ro_player_hit(RoWorld *w, int target, int mult_pct, int hit_bonus, const char *skill) {
    RoPlayer *p = &w->player;
    RoMonster *m = &w->mons[target];
    int cri = p->cri - m->luk * 2;
    int crit = cri > 0 && ro_rand_range(w, 0, 999) < cri;
    if (!crit && !ro_hit_roll(w, p->hit + hit_bonus, m->mlevel + m->agi)) {
        ro_msg(w, "You missed %s.", ro_mon_def(m->type)->name);
        return;
    }
    int wmax = RO_WEAPON_ATK;
    int wmin = p->dex * (80 + RO_WEAPON_LEVEL * 20) / 100;
    if (wmin > wmax) wmin = wmax;
    int weapon = crit ? wmax : wmin + (wmax > wmin ? (int)(ro_rng(w) % (uint32_t)(wmax - wmin)) : 0);
    int d = (weapon + p->atk) * mult_pct / 100;
    d = d * (100 - m->def) / 100 - ro_mob_vit_def(w, m->vit);
    if (d < 1) d = 1;
    m->hp -= d;
    m->state = RO_MON_CHASE;
    ro_msg(w, "%s %s for %d%s", skill, ro_mon_def(m->type)->name, d, crit ? " (crit!)" : "");
    if (m->hp <= 0) ro_kill_monster(w, m);
}

static void ro_player_attack(RoWorld *w, int target) { ro_player_hit(w, target, 100, 0, "Hit"); }

static void ro_monster_attack(RoWorld *w, RoMonster *m) {
    RoPlayer *p = &w->player;
    if (ro_rand_range(w, 0, 999) < p->flee2 || !ro_hit_roll(w, m->mlevel + m->dex, p->flee)) {
        ro_msg(w, "%s missed you.", ro_mon_def(m->type)->name);
        return;
    }
    int atk = m->atk_min + (m->atk_max > m->atk_min ? (int)(ro_rng(w) % (uint32_t)(m->atk_max - m->atk_min)) : 0);
    int d = atk - ro_pc_vit_def(w, p->def);
    if (d < 1) d = 1;
    p->hp -= d;
    ro_msg(w, "%s hit you for %d", ro_mon_def(m->type)->name, d);
    if (p->hp <= 0) ro_player_die(w);
}

/* ---------------- items ---------------- */

int ro_inv_count(const RoPlayer *p, int type) {
    int n = 0;
    for (int i = 0; i < RO_MAX_INV; i++)
        if (p->inv[i] == type) n += p->inv_n[i];
    return n;
}

int ro_inv_add(RoPlayer *p, int type, int n) {
    if (type <= ITEM_NONE || type >= ITEM_COUNT || n <= 0) return 0;
    for (int i = 0; i < RO_MAX_INV; i++)
        if (p->inv[i] == type) {
            if (p->inv_n[i] + n > RO_MAX_STACK) return 0;
            p->inv_n[i] += n;
            return 1;
        }
    if (n > RO_MAX_STACK) return 0;
    for (int i = 0; i < RO_MAX_INV; i++)
        if (p->inv[i] == ITEM_NONE) { p->inv[i] = type; p->inv_n[i] = n; return 1; }
    return 0;
}

int ro_inv_take(RoPlayer *p, int type) {
    for (int i = 0; i < RO_MAX_INV; i++)
        if (p->inv[i] == type && p->inv_n[i] > 0) {
            if (--p->inv_n[i] == 0) p->inv[i] = ITEM_NONE;
            return 1;
        }
    return 0;
}

/* ---------------- monster AI ---------------- */

/* ---------------- pathfinding ---------------- */

/* Straight tile line (Bresenham) from a to b; 1 when every tile on it is walkable. */
static int ro_line_clear(const RoWorld *w, int ax, int ay, int bx, int by) {
    int dx = abs(bx - ax), dy = -abs(by - ay);
    int sx = ax < bx ? 1 : -1, sy = ay < by ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        if (!ro_map_walkable(w, ax, ay)) return 0;
        if (ax == bx && ay == by) return 1;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; ax += sx; }
        if (e2 <= dx) { err += dx; ay += sy; }
    }
}

#define PATH_W (2 * RO_PATH_R + 1)
#define PATH_N (PATH_W * PATH_W)
#define PATH_MAX_EXPAND 400

int ro_path_next(const RoWorld *w, int sx, int sy, int gx, int gy, int *nx, int *ny) {
    if (sx == gx && sy == gy) return 0;
    int ox = sx - RO_PATH_R, oy = sy - RO_PATH_R;           /* window origin in map tiles */
    int lgx = gx - ox, lgy = gy - oy;
    if (lgx < 0 || lgy < 0 || lgx >= PATH_W || lgy >= PATH_W) return 0;
    if (!ro_map_walkable(w, gx, gy) || !ro_map_walkable(w, sx, sy)) return 0;

    static const int D[8][2] = { {1,0},{-1,0},{0,1},{0,-1},{1,1},{-1,1},{1,-1},{-1,-1} };
    int g[PATH_N], f[PATH_N], parent[PATH_N];
    uint8_t state[PATH_N];                                  /* 0 unseen, 1 open, 2 closed */
    for (int i = 0; i < PATH_N; i++) { g[i] = 0; f[i] = 0; parent[i] = -1; state[i] = 0; }

    int start = RO_PATH_R * PATH_W + RO_PATH_R, goal = lgy * PATH_W + lgx;
    #define H(ix, iy) (10 * (abs((ix) - lgx) + abs((iy) - lgy)) - 6 * ((abs((ix) - lgx) < abs((iy) - lgy)) ? abs((ix) - lgx) : abs((iy) - lgy)))
    state[start] = 1;
    f[start] = H(RO_PATH_R, RO_PATH_R);
    for (int expanded = 0; expanded < PATH_MAX_EXPAND; expanded++) {
        int cur = -1;
        for (int i = 0; i < PATH_N; i++)                    /* linear scan: the window is only 625 nodes */
            if (state[i] == 1 && (cur < 0 || f[i] < f[cur])) cur = i;
        if (cur < 0) return 0;
        if (cur == goal) {
            int step = goal;
            while (parent[step] != start) step = parent[step];
            *nx = ox + step % PATH_W;
            *ny = oy + step / PATH_W;
            return 1;
        }
        state[cur] = 2;
        int cx = cur % PATH_W, cy = cur / PATH_W;
        for (int k = 0; k < 8; k++) {
            int ax = cx + D[k][0], ay = cy + D[k][1];
            if (ax < 0 || ay < 0 || ax >= PATH_W || ay >= PATH_W) continue;
            if (!ro_map_walkable(w, ox + ax, oy + ay)) continue;
            if (k >= 4 && (!ro_map_walkable(w, ox + cx + D[k][0], oy + cy) ||
                           !ro_map_walkable(w, ox + cx, oy + cy + D[k][1])))
                continue;                                   /* no cutting corners */
            int ni = ay * PATH_W + ax, ng = g[cur] + (k < 4 ? 10 : 14);
            if (state[ni] == 2 || (state[ni] == 1 && ng >= g[ni])) continue;
            g[ni] = ng;
            f[ni] = ng + H(ax, ay);
            parent[ni] = cur;
            state[ni] = 1;
        }
    }
    #undef H
    return 0;
}

static void ro_monster_step(RoWorld *w, RoMonster *m, int dir, float speed) {
    /* Try dir, then rotated alternatives; update facing on success. */
    int order[4] = { dir, (dir + 1) & 7, (dir + 3) & 7, (dir + 2) & 7 };
    for (int k = 0; k < 4; k++) {
        int d = order[k];
        RVec2 np = { m->pos.x + DIRV[d][0] * speed, m->pos.y + DIRV[d][1] * speed };
        if (ro_can_move_box(w, np)) {
            m->pos = np;
            m->facing = d;
            return;
        }
    }
}

static void ro_monster_tick(RoWorld *w, int i) {
    RoMonster *m = &w->mons[i];
    RoPlayer *p = &w->player;

    if (m->state == RO_MON_DEAD) {
        if (m->respawn_cd > 0) m->respawn_cd--;
        else {
            spawn_monster_at(w, i, m->spawn_tx, m->spawn_ty);
            m->state = RO_MON_IDLE;
        }
        return;
    }
    if (m->attack_cd > 0) m->attack_cd--;

    float dx = (p->pos.x + 24) - (m->pos.x + 24);
    float dy = (p->pos.y + 24) - (m->pos.y + 24);
    float dist = sqrtf(dx * dx + dy * dy);

    int aggro_range = 144, atk_range = 48;
    int moved = 0;
    switch (m->state) {
    case RO_MON_IDLE:
        if (dist < aggro_range) {
            m->state = RO_MON_CHASE;
        } else if (m->wander_t > 0) {
            m->wander_t--;
            ro_monster_step(w, m, m->wander_dir, 1.0f);
            moved = 1;
        } else {
            m->wander_t = ro_rand_range(w, 120, 480);
            m->wander_dir = ro_rand_range(w, 0, 7);
            if (ro_rand_range(w, 0, 99) >= 15) m->wander_t = 0; /* mostly stand still */
        }
        break;
    case RO_MON_CHASE:
        if (dist < atk_range) {
            m->state = RO_MON_ATTACK;
        } else if (dist > aggro_range * 2) {
            m->state = RO_MON_IDLE;
        } else {
            /* Straight at the player when the way is clear; otherwise follow an A* waypoint
             * (recomputed every 10 ticks) so trees and walls do not trap the monster. */
            int mtx = (int)((m->pos.x + 24) / RO_TILE), mty = (int)((m->pos.y + 36) / RO_TILE);
            int ptx = (int)((p->pos.x + 24) / RO_TILE), pty = (int)((p->pos.y + 36) / RO_TILE);
            float tx = dx, ty = dy;
            if (ro_line_clear(w, mtx, mty, ptx, pty)) {
                m->wp_ok = 0;
            } else {
                if (m->path_t-- <= 0) {
                    m->path_t = 10;
                    m->wp_ok = ro_path_next(w, mtx, mty, ptx, pty, &m->wp_x, &m->wp_y);
                }
                if (m->wp_ok) {
                    tx = (float)(m->wp_x * RO_TILE + 24) - (m->pos.x + 24);
                    ty = (float)(m->wp_y * RO_TILE + 24) - (m->pos.y + 36);
                }
            }
            ro_monster_step(w, m, ro_facing_f(tx, ty), 2.0f);
            moved = 1;
        }
        break;
    case RO_MON_ATTACK:
        if (dist > (float)atk_range * 1.5f) {
            m->state = RO_MON_CHASE;
        } else {
            m->facing = ro_facing_f(dx, dy);
            if (m->attack_cd == 0) {
                m->attack_cd = 40; /* 1 s */
                ro_monster_attack(w, m);
            }
        }
        break;
    }

    if (moved) {
        m->anim_t++;
        if (m->anim_t >= 12) { m->anim_t = 0; m->anim_frame ^= 1; }
    } else {
        m->anim_t = 0;
        m->anim_frame = 0;
    }
}

/* ---------------- main tick ---------------- */

void ro_tick(RoWorld *w, const RoInput *in) {
    if (in->pause) w->paused = !w->paused;
    if (w->paused) return;
    w->tick++;

    RoPlayer *p = &w->player;

    /* player movement: 6 px/tick (240 px/s) */
    int dx = (in->right ? 1 : 0) - (in->left ? 1 : 0);
    int dy = (in->down ? 1 : 0) - (in->up ? 1 : 0);
    if (dx || dy) {
        float len = sqrtf((float)dx * dx + (float)dy * dy);
        float sp = 6.0f;
        float nx = (float)dx / len * sp;
        float ny = (float)dy / len * sp;
        p->facing = ro_facing(dx, dy);
        RVec2 np = { p->pos.x + nx, p->pos.y };
        if (ro_can_move_box(w, np)) p->pos.x = np.x;
        np.x = p->pos.x;
        np.y = p->pos.y + ny;
        if (ro_can_move_box(w, np)) p->pos.y = np.y;
        p->anim_t++;
        if (p->anim_t >= 12) { p->anim_t = 0; p->anim_frame ^= 1; }
    } else {
        p->anim_t = 0;
        p->anim_frame = 0;
    }

    /* player attack: 1 s cooldown, nearest monster within 64 px */
    if (p->attack_cd > 0) p->attack_cd--;
    if (in->attack && p->attack_cd == 0) {
        p->attack_cd = 40;
        int target = ro_find_attack_target(w);
        if (target >= 0) ro_player_attack(w, target);
        else ro_msg(w, "Nothing to attack nearby.");
    }

    /* Bash: 8 SP, +60% damage, +25 hit, 1.5 s cooldown; only fires with a target in reach */
    if (p->skill_cd > 0) p->skill_cd--;
    if (in->skill && p->skill_cd == 0) {
        if (p->sp < RO_BASH_SP) {
            ro_msg(w, "Not enough SP for Bash (%d/%d).", p->sp, RO_BASH_SP);
        } else {
            int target = ro_find_attack_target(w);
            if (target < 0) {
                ro_msg(w, "Nothing to Bash nearby.");
            } else {
                p->sp -= RO_BASH_SP;
                p->skill_cd = RO_BASH_CD;
                p->attack_cd = 40;
                ro_player_hit(w, target, 160, 25, "Bash hit");
            }
        }
    }

    /* natural regeneration, RO style: slow trickle that scales with the pool */
    if (p->hp > 0 && w->tick % RO_HP_REGEN_TICKS == 0 && p->hp < p->max_hp) {
        p->hp += 1 + p->max_hp / 100;
        if (p->hp > p->max_hp) p->hp = p->max_hp;
    }
    if (w->tick % RO_SP_REGEN_TICKS == 0 && p->sp < p->max_sp) {
        p->sp += 1 + p->max_sp / 50;
        if (p->sp > p->max_sp) p->sp = p->max_sp;
    }

    /* monsters */
    for (int i = 0; i < w->n_mons; i++) ro_monster_tick(w, i);

    /* ground items: bob + pickup */
    for (int i = 0; i < w->n_items; i++) {
        w->items[i].bob_t++;
        if (ro_box_overlap(p->pos, w->items[i].pos)) {
            if (ro_inv_add(p, w->items[i].type, 1)) {
                ro_msg(w, "Picked up %s.", ro_item_def(w->items[i].type)->name);
            } else {
                continue; /* inventory full, leave on ground */
            }
            /* remove item, shift tail */
            w->n_items--;
            for (int j = i; j < w->n_items; j++) w->items[j] = w->items[j + 1];
            i--;
        }
    }

    /* interact: drink a potion (red first, then yellow) */
    if (in->interact) {
        static const int order[2] = { ITEM_POTION, ITEM_POTION_HIGH };
        int used = 0;
        for (int k = 0; k < 2 && !used; k++) {
            if (!ro_inv_take(p, order[k])) continue;
            int heal = ro_item_def(order[k])->heal;
            p->hp += heal;
            if (p->hp > p->max_hp) p->hp = p->max_hp;
            ro_msg(w, "Used %s. +%d HP", ro_item_def(order[k])->name, heal);
            used = 1;
        }
        if (!used) ro_msg(w, "No potions left.");
    }

    if (p->msg_t > 0) p->msg_t--;
}

/* ---------------- save / load ----------------
 * v2 layout, all little-endian:
 *   "ROMS" u32 version
 *   u32 tick, u32 kills
 *   player: f32 x, f32 y, u8 facing, u16 level, u16 job_level, u32 exp,
 *           6 x u16 stats (str agi vit int dex luk), u32 hp, u32 sp, u32 gold,
 *           RO_MAX_INV x (u8 type, u16 count)
 *   u8 n_mons, n x (u8 type, f32 x, f32 y, u32 hp, u8 state, u16 respawn_cd)
 *   u8 n_items, n x (u8 type, f32 x, f32 y)
 */

typedef struct { FILE *f; int ok; } Io;

static void put_bytes(Io *io, const uint8_t *b, size_t n) {
    if (io->ok && fwrite(b, 1, n, io->f) != n) io->ok = 0;
}
static void put_u8(Io *io, uint32_t v) { uint8_t b = (uint8_t)v; put_bytes(io, &b, 1); }
static void put_u16(Io *io, uint32_t v) { uint8_t b[2] = { (uint8_t)v, (uint8_t)(v >> 8) }; put_bytes(io, b, 2); }
static void put_u32(Io *io, uint32_t v) {
    uint8_t b[4] = { (uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24) };
    put_bytes(io, b, 4);
}
static void put_f32(Io *io, float v) { uint32_t u; memcpy(&u, &v, 4); put_u32(io, u); }

static void get_bytes(Io *io, uint8_t *b, size_t n) {
    if (io->ok && fread(b, 1, n, io->f) != n) io->ok = 0;
    if (!io->ok) memset(b, 0, n);
}
static uint32_t get_u8(Io *io) { uint8_t b; get_bytes(io, &b, 1); return b; }
static uint32_t get_u16(Io *io) { uint8_t b[2]; get_bytes(io, b, 2); return (uint32_t)b[0] | ((uint32_t)b[1] << 8); }
static uint32_t get_u32(Io *io) {
    uint8_t b[4]; get_bytes(io, b, 4);
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}
static float get_f32(Io *io) { uint32_t u = get_u32(io); float v; memcpy(&v, &u, 4); return v; }

static uint32_t clamp_u32(int v) { return v < 0 ? 0u : (uint32_t)v; }

int ro_save(const RoWorld *w, const char *path) {
    char tmp[512];
    if (snprintf(tmp, sizeof tmp, "%s.tmp", path) >= (int)sizeof tmp) return 0;
    FILE *f = fopen(tmp, "wb");
    if (!f) return 0;
    Io io = { f, 1 };
    put_bytes(&io, (const uint8_t *)RO_SAVE_MAGIC, 4);
    put_u32(&io, RO_SAVE_VERSION);
    put_u32(&io, clamp_u32(w->tick));
    put_u32(&io, clamp_u32(w->kills));
    const RoPlayer *p = &w->player;
    put_f32(&io, p->pos.x); put_f32(&io, p->pos.y);
    put_u8(&io, (uint32_t)(p->facing & 7));
    put_u16(&io, clamp_u32(p->level)); put_u16(&io, clamp_u32(p->job_level));
    put_u32(&io, clamp_u32(p->exp));
    put_u16(&io, clamp_u32(p->str)); put_u16(&io, clamp_u32(p->agi)); put_u16(&io, clamp_u32(p->vit));
    put_u16(&io, clamp_u32(p->int_)); put_u16(&io, clamp_u32(p->dex)); put_u16(&io, clamp_u32(p->luk));
    put_u32(&io, clamp_u32(p->hp)); put_u32(&io, clamp_u32(p->sp)); put_u32(&io, clamp_u32(p->gold));
    for (int i = 0; i < RO_MAX_INV; i++) {
        put_u8(&io, clamp_u32(p->inv[i]));
        put_u16(&io, clamp_u32(p->inv_n[i]));
    }
    put_u8(&io, clamp_u32(w->n_mons));
    for (int i = 0; i < w->n_mons; i++) {
        const RoMonster *m = &w->mons[i];
        put_u8(&io, clamp_u32(m->type));
        put_f32(&io, m->pos.x); put_f32(&io, m->pos.y);
        put_u32(&io, clamp_u32(m->hp));
        put_u8(&io, clamp_u32(m->state));
        put_u16(&io, clamp_u32(m->respawn_cd));
    }
    put_u8(&io, clamp_u32(w->n_items));
    for (int i = 0; i < w->n_items; i++) {
        const RoGroundItem *it = &w->items[i];
        put_u8(&io, clamp_u32(it->type));
        put_f32(&io, it->pos.x); put_f32(&io, it->pos.y);
    }
    if (fflush(f) != 0) io.ok = 0;
    if (fclose(f) != 0) io.ok = 0;
    if (!io.ok || rename(tmp, path) != 0) { remove(tmp); return 0; }
    return 1;
}

/* A saved position must be a finite pixel position whose hitbox is walkable. */
static int pos_valid(const RoWorld *w, RVec2 pos) {
    if (!isfinite(pos.x) || !isfinite(pos.y)) return 0;
    if (pos.x < 0 || pos.y < 0) return 0;
    if (pos.x > (float)(w->map.w * RO_TILE) || pos.y > (float)(w->map.h * RO_TILE)) return 0;
    return ro_can_move_box(w, pos);
}

static int in_range(uint32_t v, uint32_t lo, uint32_t hi) { return v >= lo && v <= hi; }

int ro_load(RoWorld *w, const char *path, const char *map_path) {
    /* Build into a scratch world and only commit on full success, so the
     * caller's world is never half-overwritten and never freed uninitialised. */
    RoWorld t;
    memset(w, 0, sizeof *w);
    if (!ro_world_new(&t, map_path)) return 0;
    FILE *f = fopen(path, "rb");
    if (!f) { ro_world_free(&t); return 0; }
    Io io = { f, 1 };

    uint8_t magic[4];
    get_bytes(&io, magic, 4);
    int ok = io.ok && memcmp(magic, RO_SAVE_MAGIC, 4) == 0 && get_u32(&io) == RO_SAVE_VERSION;
    uint32_t tick = get_u32(&io), kills = get_u32(&io);

    RoPlayer *p = &t.player;
    RVec2 ppos = { get_f32(&io), get_f32(&io) };
    uint32_t facing = get_u8(&io), level = get_u16(&io), job = get_u16(&io), exp = get_u32(&io);
    uint32_t st[6];
    for (int i = 0; i < 6; i++) st[i] = get_u16(&io);
    uint32_t hp = get_u32(&io), sp = get_u32(&io), gold = get_u32(&io);
    ok = ok && io.ok && facing < 8 && in_range(level, 1, 99) && in_range(job, 1, 99) &&
         exp <= 0x7FFFFFFFu && gold <= 0x7FFFFFFFu && hp <= 0x7FFFFFFFu && sp <= 0x7FFFFFFFu;
    for (int i = 0; i < 6; i++) ok = ok && in_range(st[i], 1, 255);
    for (int i = 0; i < RO_MAX_INV; i++) {
        uint32_t ty = get_u8(&io), n = get_u16(&io);
        int empty = ty == ITEM_NONE && n == 0;
        int filled = ty > ITEM_NONE && ty < ITEM_COUNT && in_range(n, 1, RO_MAX_STACK);
        ok = ok && io.ok && (empty || filled);
        p->inv[i] = (int)ty;
        p->inv_n[i] = (int)n;
    }
    if (ok) {
        p->facing = (int)facing; p->level = (int)level; p->job_level = (int)job; p->exp = (int)exp;
        p->str = (int)st[0]; p->agi = (int)st[1]; p->vit = (int)st[2];
        p->int_ = (int)st[3]; p->dex = (int)st[4]; p->luk = (int)st[5];
        p->gold = (int)gold;
        ro_recalc_stats(p);
        p->hp = hp > (uint32_t)p->max_hp ? p->max_hp : (int)hp;
        p->sp = sp > (uint32_t)p->max_sp ? p->max_sp : (int)sp;
        if (p->hp <= 0) p->hp = 1;
        p->exp_next = ro_exp_next(p->level);
        if (pos_valid(&t, ppos)) p->pos = ppos;   /* else keep the map spawn */
    }

    /* Monsters: the save must describe the same spawn table as the map. */
    uint32_t nm = get_u8(&io);
    ok = ok && io.ok && nm == (uint32_t)t.n_mons;
    for (int i = 0; ok && i < t.n_mons; i++) {
        RoMonster *m = &t.mons[i];
        uint32_t mt = get_u8(&io);
        RVec2 mpos = { get_f32(&io), get_f32(&io) };
        uint32_t mhp = get_u32(&io), mst = get_u8(&io), rc = get_u16(&io);
        ok = io.ok && mt == (uint32_t)m->type && mst <= RO_MON_DEAD && rc <= 1200;
        if (!ok) break;
        if (mst == RO_MON_DEAD) {
            m->state = RO_MON_DEAD;
            m->respawn_cd = (int)rc;
        } else {
            if (pos_valid(&t, mpos)) m->pos = mpos;
            m->hp = (mhp == 0 || mhp > (uint32_t)m->max_hp) ? m->max_hp : (int)mhp;
            m->state = RO_MON_IDLE;   /* re-evaluate aggro on the first tick */
        }
    }

    uint32_t ni = get_u8(&io);
    ok = ok && io.ok && ni <= RO_MAX_GROUND_ITEMS;
    t.n_items = 0;
    for (uint32_t i = 0; ok && i < ni; i++) {
        uint32_t ity = get_u8(&io);
        RVec2 ipos = { get_f32(&io), get_f32(&io) };
        ok = io.ok && ity > ITEM_NONE && ity < ITEM_COUNT;
        if (ok && pos_valid(&t, ipos)) {
            RoGroundItem *it = &t.items[t.n_items];
            it->id = t.n_items;
            it->type = (int)ity;
            it->pos = ipos;
            it->bob_t = 0;
            t.n_items++;
        }
    }
    /* trailing garbage means this is not a file we wrote */
    uint8_t extra;
    if (ok && fread(&extra, 1, 1, f) == 1) ok = 0;
    fclose(f);

    if (!ok || tick > 0x7FFFFFFFu || kills > 0x7FFFFFFFu) { ro_world_free(&t); return 0; }
    t.tick = (int)tick;
    t.kills = (int)kills;
    *w = t;
    return 1;
}
