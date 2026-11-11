/* ro-miyoo engine core implementation. */
#include "core.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdarg.h>

/* ---------------- definitions ---------------- */

static const RoMonDef MON_DEFS[MON_COUNT] = {
    /* Poring: lv1, 50hp, atk 8-11, def 1, luk 4, 10 exp, drops potion 30% */
    { "Poring",  1, 50, 8, 11, 1, 4, 4, 3, 1, 4, 4, 10, 1, ITEM_POTION, 30 },
    /* Lunatic: lv4, 100hp, atk 12-16, def 2, luk 4, 25 exp, drops potion 20% */
    { "Lunatic", 4, 100, 12, 16, 2, 5, 4, 4, 2, 4, 4, 25, 1, ITEM_POTION, 20 },
    /* Fabre: lv6, 200hp, atk 18-24, def 5, luk 5, 60 exp, drops high potion 15% */
    { "Fabre",   6, 200, 18, 24, 5, 6, 5, 5, 3, 5, 5, 60, 2, ITEM_POTION_HIGH, 15 },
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

/* .rmap from tools/ro_convert.py: "RMAP", u16 w, u16 h, w*h cells
 * (0 walk, 1 blocked, 2 water, 3 blocked-but-shootable), row 0 = north. */
static int parse_rmap(RoMap *m, FILE *f) {
    uint16_t wh[2];
    if (fread(wh, 2, 2, f) != 2) return 0;
    int w = wh[0], h = wh[1];
    if (w <= 0 || h <= 0 || w > RO_MAX_MAP_W || h > RO_MAX_MAP_H) return 0;
    m->tiles = (uint8_t *)malloc((size_t)w * h);
    if (!m->tiles || fread(m->tiles, 1, (size_t)w * h, f) != (size_t)w * h) return 0;
    static const uint8_t remap[4] = { TILE_GRASS, TILE_WALL, TILE_DIRT, TILE_TREE };
    for (int i = 0; i < w * h; i++) m->tiles[i] = remap[m->tiles[i] & 3];
    m->w = w; m->h = h;

    /* player spawn: walkable cell nearest the map centre */
    int best = -1, bd = 1 << 30;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            if (m->tiles[y * w + x] == TILE_WALL || m->tiles[y * w + x] == TILE_TREE) continue;
            int d = (x - w / 2) * (x - w / 2) + (y - h / 2) * (y - h / 2);
            if (d < bd) { bd = d; best = y * w + x; }
        }
    if (best < 0) return 0;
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
        uint8_t t = m->tiles[y * w + x];
        if (t == TILE_WALL || t == TILE_TREE) continue;
        m->mon_type[m->n_mons] = mix[(s >> 16) % 10];
        m->mon_tx[m->n_mons] = x;
        m->mon_ty[m->n_mons] = y;
        m->n_mons++;
    }
    return 1;
}

static int parse_map_file(RoMap *m, const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    int ok = 0;
    char line[256];
    if (fread(line, 1, 4, f) == 4 && memcmp(line, "RMAP", 4) == 0) {
        ok = parse_rmap(m, f);
        fclose(f);
        return ok;
    }
    rewind(f);
    if (fgets(line, sizeof line, f)) {
        int w = 0, h = 0;
        if (sscanf(line, " %d %d", &w, &h) == 2 && w > 0 && h > 0 &&
            w <= RO_MAX_MAP_W && h <= RO_MAX_MAP_H) {
            m->w = w; m->h = h;
            m->tiles = (uint8_t *)calloc((size_t)w * h, 1);
            m->spawn_x = w / 2; m->spawn_y = h / 2;
            for (int ty = 0; ty < h && fgets(line, sizeof line, f); ty++) {
                if (line[0] == '\n' || line[0] == '\r') continue;
                int n = 0;
                for (const char *c = line; *c && *c != '\n' && *c != '\r'; c++) {
                    if (n >= w) break;
                    int t;
                    int is_mon = 0, is_item = 0, mon_t = 0, item_t = 0;
                    switch (*c) {
                    case '.': t = TILE_GRASS; break;
                    case ',': t = TILE_GRASS2; break;
                    case 'd': t = TILE_DIRT; break;
                    case 'w': t = TILE_WATER; break;
                    case 't': t = TILE_TREE; break;
                    case '#': t = TILE_WALL; break;
                    case 'f': t = TILE_FLOOR; break;
                    case 'r': t = TILE_ROAD; break;
                    case 'P': t = TILE_GRASS; m->spawn_x = n; m->spawn_y = ty; break;
                    case '1': t = TILE_GRASS; is_mon = 1; mon_t = MON_PORING; break;
                    case '2': t = TILE_GRASS; is_mon = 1; mon_t = MON_LUNATIC; break;
                    case '3': t = TILE_GRASS; is_mon = 1; mon_t = MON_FABRE; break;
                    case 'a': t = TILE_GRASS; is_item = 1; item_t = ITEM_POTION; break;
                    case 'b': t = TILE_GRASS; is_item = 1; item_t = ITEM_POTION_HIGH; break;
                    default:  t = TILE_GRASS; break;
                    }
                    m->tiles[ty * w + n] = (uint8_t)t;
                    if (is_mon && m->n_mons < RO_MAX_MONSTERS) {
                        m->mon_type[m->n_mons] = mon_t;
                        m->mon_tx[m->n_mons] = n;
                        m->mon_ty[m->n_mons] = ty;
                        m->n_mons++;
                    }
                    if (is_item && m->n_items < RO_MAX_GROUND_ITEMS) {
                        m->item_type[m->n_items] = item_t;
                        m->item_tx[m->n_items] = n;
                        m->item_ty[m->n_items] = ty;
                        m->n_items++;
                    }
                    n++;
                }
            }
            ok = (m->tiles != NULL);
        }
    }
    fclose(f);
    return ok;
}

/* ---------------- progression (placeholder formulas) ---------------- */

int ro_exp_next(int level) {
    if (level < 1) level = 1;
    return (int)(powf((float)level, 2.2f) * 100.0f * ((float)level / 100.0f + 1.0f));
}

void ro_recalc_stats(RoPlayer *p) {
    p->max_hp = 30 + (p->level - 1) * 5 + p->vit * 10;
    p->max_sp = 8 + (p->level - 1) + p->int_;
    p->atk = 5 + p->str + (p->level - 1);
    p->def = 3 + p->vit;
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
    m->def = d->def; m->agi = d->agi; m->dex = d->dex; m->luk = d->luk;
    m->mlevel = d->level;
    m->exp = d->exp; m->sp = d->sp;
    m->state = RO_MON_IDLE;
    m->spawn_tx = tx; m->spawn_ty = ty;
    m->wander_t = ro_rand_range(w, 120, 480);
    m->wander_dir = ro_rand_range(w, 0, 7);
}

int ro_world_new(RoWorld *w, const char *map_path) {
    memset(w, 0, sizeof *w);
    if (!parse_map_file(&w->map, map_path)) return 0;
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
    if (w->map.tiles) { free(w->map.tiles); w->map.tiles = NULL; }
}

/* ---------------- combat helpers ---------------- */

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
    while (p->exp >= p->exp_next) {
        p->exp -= p->exp_next;
        p->level++;
        ro_recalc_stats(p);
        p->hp = p->max_hp;
        p->sp = p->max_sp;
        p->exp_next = ro_exp_next(p->level);
        ro_msg(w, "Level up! Now level %d", p->level);
    }
}

static void ro_player_attack(RoWorld *w, int target) {
    RoPlayer *p = &w->player;
    RoMonster *m = &w->mons[target];
    int hit = 50 + (p->dex - m->agi) * 2 + (p->level - m->mlevel) * 5;
    if (hit < 5) hit = 5;
    if (hit > 95) hit = 95;
    if (ro_rand_range(w, 0, 99) >= hit) {
        ro_msg(w, "You missed %s.", ro_mon_def(m->type)->name);
        return;
    }
    float dmg = (float)(p->atk - m->def) * (0.8f + (float)ro_rand_range(w, 0, 99) / 100.0f);
    int crit = ro_rand_range(w, 0, 99) < p->luk * 5;
    if (crit) dmg *= 1.5f;
    int d = (int)floorf(dmg);
    if (d < 1) d = 1;
    m->hp -= d;
    m->state = RO_MON_CHASE;
    ro_msg(w, "Hit %s for %d%s", ro_mon_def(m->type)->name, d, crit ? " (crit!)" : "");
    if (m->hp <= 0) ro_kill_monster(w, m);
}

static void ro_monster_attack(RoWorld *w, RoMonster *m) {
    RoPlayer *p = &w->player;
    int hit = 50 + (m->dex - p->agi) * 2 + (m->mlevel - p->level) * 5;
    if (hit < 5) hit = 5;
    if (hit > 95) hit = 95;
    if (ro_rand_range(w, 0, 99) >= hit) {
        ro_msg(w, "%s missed you.", ro_mon_def(m->type)->name);
        return;
    }
    int atk = ro_rand_range(w, m->atk_min, m->atk_max);
    float dmg = (float)(atk - p->def) * (0.8f + (float)ro_rand_range(w, 0, 99) / 100.0f);
    int crit = ro_rand_range(w, 0, 99) < m->luk * 5;
    if (crit) dmg *= 1.5f;
    int d = (int)floorf(dmg);
    if (d < 1) d = 1;
    p->hp -= d;
    ro_msg(w, "%s hit you for %d%s", ro_mon_def(m->type)->name, d, crit ? " (crit!)" : "");
    if (p->hp <= 0) ro_player_die(w);
}

/* ---------------- items ---------------- */

static int ro_add_item(RoWorld *w, int type) {
    RoPlayer *p = &w->player;
    for (int i = 0; i < RO_MAX_INV; i++)
        if (p->inv[i] == type) { p->inv[i]++; return 1; }
    for (int i = 0; i < RO_MAX_INV; i++)
        if (p->inv[i] == ITEM_NONE) { p->inv[i] = type; return 1; }
    return 0;
}

/* ---------------- monster AI ---------------- */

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
            ro_monster_step(w, m, ro_facing(dx, dy), 2.0f);
            moved = 1;
        }
        break;
    case RO_MON_ATTACK:
        if (dist > atk_range * 1.5f) {
            m->state = RO_MON_CHASE;
        } else {
            m->facing = ro_facing(dx, dy);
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

    /* monsters */
    for (int i = 0; i < w->n_mons; i++) ro_monster_tick(w, i);

    /* ground items: bob + pickup */
    for (int i = 0; i < w->n_items; i++) {
        w->items[i].bob_t++;
        if (ro_box_overlap(p->pos, w->items[i].pos)) {
            if (ro_add_item(w, w->items[i].type)) {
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

    /* interact: use first potion */
    if (in->interact) {
        for (int i = 0; i < RO_MAX_INV; i++) {
            if (p->inv[i] == ITEM_POTION || p->inv[i] == ITEM_POTION_HIGH) {
                int type = p->inv[i];
                p->inv[i]--;
                if (p->inv[i] < 0) p->inv[i] = 0;
                int heal = ro_item_def(type)->heal;
                p->hp += heal;
                if (p->hp > p->max_hp) p->hp = p->max_hp;
                ro_msg(w, "Used %s. +%d HP", ro_item_def(type)->name, heal);
                break;
            }
        }
    }

    if (p->msg_t > 0) p->msg_t--;
}

/* ---------------- save / load ---------------- */

static int write_u32(FILE *f, uint32_t v) { return fwrite(&v, 4, 1, f) == 1; }
static int write_u16(FILE *f, uint16_t v) { return fwrite(&v, 2, 1, f) == 1; }
static int write_u8(FILE *f, uint8_t v) { return fwrite(&v, 1, 1, f) == 1; }
static int write_f32(FILE *f, float v) { return fwrite(&v, 4, 1, f) == 1; }
static int read_u32(FILE *f, uint32_t *v) { return fread(v, 4, 1, f) == 1; }
static int read_u16(FILE *f, uint16_t *v) { return fread(v, 2, 1, f) == 1; }
static int read_u8(FILE *f, uint8_t *v) { return fread(v, 1, 1, f) == 1; }
static int read_f32(FILE *f, float *v) { return fread(v, 4, 1, f) == 1; }

int ro_save(const RoWorld *w, const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    int ok = 1;
    uint32_t ver = RO_SAVE_VERSION;
    ok = ok && fwrite(RO_SAVE_MAGIC, 4, 1, f) == 1 && write_u32(f, ver);
    uint32_t tick = (uint32_t)w->tick, kills = (uint32_t)w->kills;
    ok = ok && write_u32(f, tick) && write_u32(f, kills);
    const RoPlayer *p = &w->player;
    ok = ok && write_f32(f, p->pos.x) && write_f32(f, p->pos.y);
    ok = ok && write_u8(f, (uint8_t)p->facing) && write_u8(f, (uint8_t)p->level) &&
           write_u8(f, (uint8_t)p->job_level);
    uint32_t exp = (uint32_t)p->exp;
    ok = ok && write_u32(f, exp) && write_u8(f, (uint8_t)p->str) && write_u8(f, (uint8_t)p->agi) &&
           write_u8(f, (uint8_t)p->vit) && write_u8(f, (uint8_t)p->int_) && write_u8(f, (uint8_t)p->dex) &&
           write_u8(f, (uint8_t)p->luk);
    ok = ok && write_u16(f, (uint16_t)p->hp) && write_u16(f, (uint16_t)p->sp) &&
           write_u16(f, (uint16_t)p->gold);
    for (int i = 0; i < RO_MAX_INV; i++) ok = ok && write_u8(f, (uint8_t)p->inv[i]);
    uint8_t nm = (uint8_t)w->n_mons;
    ok = ok && write_u8(f, nm);
    for (int i = 0; i < w->n_mons; i++) {
        const RoMonster *m = &w->mons[i];
        ok = ok && write_u8(f, (uint8_t)m->type) && write_f32(f, m->pos.x) && write_f32(f, m->pos.y);
        ok = ok && write_u16(f, (uint16_t)m->hp) && write_u8(f, (uint8_t)m->state) &&
               write_u16(f, (uint16_t)m->respawn_cd);
    }
    uint8_t ni = (uint8_t)w->n_items;
    ok = ok && write_u8(f, ni);
    for (int i = 0; i < w->n_items; i++) {
        const RoGroundItem *it = &w->items[i];
        ok = ok && write_u8(f, (uint8_t)it->type) && write_f32(f, it->pos.x) && write_f32(f, it->pos.y);
    }
    fclose(f);
    return ok;
}

int ro_load(RoWorld *w, const char *path, const char *map_path) {
    /* Fresh world from map, then overlay saved state. */
    ro_world_free(w);
    memset(w, 0, sizeof *w);
    if (!parse_map_file(&w->map, map_path)) return 0;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    char magic[4];
    uint32_t ver;
    int ok = fread(magic, 4, 1, f) == 1 && memcmp(magic, RO_SAVE_MAGIC, 4) == 0 && read_u32(f, &ver);
    ok = ok && ver == RO_SAVE_VERSION;
    uint32_t tick, kills;
    ok = ok && read_u32(f, &tick) && read_u32(f, &kills);
    RoPlayer *p = &w->player;
    ok = ok && read_f32(f, &p->pos.x) && read_f32(f, &p->pos.y);
    uint8_t u8;
    ok = ok && read_u8(f, &u8) && (p->facing = u8) >= 0 && read_u8(f, &u8) && (p->level = u8) >= 1 &&
           read_u8(f, &u8) && (p->job_level = u8) >= 1;
    uint32_t exp;
    ok = ok && read_u32(f, &exp) && (p->exp = (int)exp) >= 0 &&
           read_u8(f, &u8) && (p->str = u8) >= 0 && read_u8(f, &u8) && (p->agi = u8) >= 0 &&
           read_u8(f, &u8) && (p->vit = u8) >= 0 && read_u8(f, &u8) && (p->int_ = u8) >= 0 &&
           read_u8(f, &u8) && (p->dex = u8) >= 0 && read_u8(f, &u8) && (p->luk = u8) >= 0;
    uint16_t u16;
    ok = ok && read_u16(f, &u16) && (p->hp = u16) >= 0 && read_u16(f, &u16) && (p->sp = u16) >= 0 &&
           read_u16(f, &u16) && (p->gold = u16) >= 0;
    for (int i = 0; i < RO_MAX_INV; i++) ok = ok && read_u8(f, &u8) && (p->inv[i] = u8) >= 0;
    uint8_t nm;
    ok = ok && read_u8(f, &nm) && nm <= RO_MAX_MONSTERS;
    w->n_mons = w->map.n_mons;
    w->rng = 0xC0FFEEu;
    for (int i = 0; i < w->n_mons; i++) spawn_monster_at(w, i, w->map.mon_tx[i], w->map.mon_ty[i]);
    for (int i = 0; i < w->n_mons && ok; i++) {
        RoMonster *m = &w->mons[i];
        uint8_t mt, st;
        uint16_t hp, rc;
        ok = ok && read_u8(f, &mt) && read_f32(f, &m->pos.x) && read_f32(f, &m->pos.y) &&
               read_u16(f, &hp) && read_u8(f, &st) && read_u16(f, &rc);
        if (ok && mt < MON_COUNT) m->type = mt;
        m->hp = (int)hp;
        if (m->hp > m->max_hp) m->hp = m->max_hp;
        m->state = (int)st;
        m->respawn_cd = (int)rc;
    }
    uint8_t ni;
    ok = ok && read_u8(f, &ni) && ni <= RO_MAX_GROUND_ITEMS;
    w->n_items = 0;
    for (int i = 0; i < (int)ni && ok; i++) {
        RoGroundItem *it = &w->items[w->n_items];
        uint8_t ity;
        ok = ok && read_u8(f, &ity) && read_f32(f, &it->pos.x) && read_f32(f, &it->pos.y);
        if (ok) {
            it->id = w->n_items;
            it->type = (int)ity;
            it->bob_t = 0;
            w->n_items++;
        }
    }
    ro_recalc_stats(p);
    if (p->hp > p->max_hp) p->hp = p->max_hp;
    if (p->sp > p->max_sp) p->sp = p->max_sp;
    w->tick = (int)tick;
    w->kills = (int)kills;
    p->exp_next = ro_exp_next(p->level);
    fclose(f);
    return ok;
}
