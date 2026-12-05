/* Host & ARM test for W4 (#162): Boss/MVP skill AI (AoE slam, slave summoning,
 * self-heal), MVP bonus EXP + guaranteed reward drop + slave dismissal, monster
 * Poison DoT & Stun immobilize (with boss immunity), and monster status attacks. */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core.h"
#include "ro_jobs.h"

static int g_pass, g_fail;

static void check(int ok, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    if (ok) { g_pass++; printf("ok   "); }
    else    { g_fail++; printf("FAIL "); }
    vprintf(fmt, ap);
    putchar('\n');
    va_end(ap);
}

static void put_u16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v & 0xFF); p[1] = (uint8_t)(v >> 8); }
static void put_u32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFF); p[1] = (uint8_t)((v >> 8) & 0xFF);
    p[2] = (uint8_t)((v >> 16) & 0xFF); p[3] = (uint8_t)((v >> 24) & 0xFF);
}

typedef struct {
    uint16_t id;
    const char *name;
    uint16_t lv;
    uint32_t hp;
    uint16_t atk1, atk2, def, mdef;
    uint16_t str, agi, vit, int_, dex, luk;
    uint32_t exp, jexp;
    uint16_t walk_ms, atk_ms, range, srange, crange;
    uint32_t mode;
    uint8_t size, race, ele, ele_lv;
} MobRow;

static int load_mvp_db(void) {
    static const MobRow MOBS[] = {
        /* 0: Baphomet (MVP Boss, Shadow/Demon/Large — spawned by ASCII 'M' on the test arena) */
        { 1039, "Baphomet", 81, 10000, 80, 120, 25, 25, 80, 60, 40, 50, 90, 50, 2000, 1000,
          120, 768, 2, 10, 12, RO_MD_CANMOVE | RO_MD_AGGRESSIVE | RO_MD_CANATTACK | RO_MD_MVP,
          RO_SIZE_LARGE, RO_RACE_DEMON, RO_ELE_SHADOW, 3 },
        /* 1: Poring (normal minion) */
        { 1002, "Poring", 1, 50, 7, 10, 0, 5, 1, 1, 1, 0, 6, 30, 2, 1,
          400, 1872, 1, 10, 12, RO_MD_CANMOVE | RO_MD_LOOTER | RO_MD_CANATTACK,
          RO_SIZE_MEDIUM, RO_RACE_PLANT, RO_ELE_WATER, 1 },
        /* 2: Poison Spore (Lv 19 Poison/Plant) */
        { 1077, "Poison Spore", 19, 400, 24, 30, 5, 5, 10, 15, 10, 10, 40, 10, 120, 70,
          250, 1200, 1, 10, 12, RO_MD_CANMOVE | RO_MD_CANATTACK,
          RO_SIZE_MEDIUM, RO_RACE_PLANT, RO_ELE_POISON, 1 },
        /* 3: Zombie (Lv 15 Undead/Undead) */
        { 1015, "Zombie", 15, 500, 22, 28, 0, 10, 10, 8, 10, 10, 40, 10, 80, 50,
          300, 1200, 1, 10, 12, RO_MD_CANMOVE | RO_MD_AGGRESSIVE | RO_MD_CANATTACK,
          RO_SIZE_MEDIUM, RO_RACE_UNDEAD, RO_ELE_UNDEAD, 1 },
        /* An ordinary foe with status immunity and a separate MVP with NoCast. */
        { 1100, "Mode Test", 30, 500, 20, 20, 0, 0, 10, 10, 10, 10, 40, 10, 80, 50,
          300, 1200, 1, 10, 12, RO_MD_CANMOVE | RO_MD_CANATTACK | RO_MD_STATUSIMMUNE,
          RO_SIZE_MEDIUM, RO_RACE_FORMLESS, RO_ELE_NEUTRAL, 1 },
        { 1101, "Silent MVP", 60, 3000, 20, 20, 0, 0, 10, 10, 10, 10, 40, 10, 80, 50,
          300, 1200, 1, 10, 12, RO_MD_CANMOVE | RO_MD_CANATTACK | RO_MD_MVP | RO_MD_NOCAST,
          RO_SIZE_MEDIUM, RO_RACE_FORMLESS, RO_ELE_NEUTRAL, 1 },
    };
    typedef struct { uint16_t id; const char *name; uint8_t type; uint16_t hp1, hp2, price, weight; } ItemRow;
    static const ItemRow ITEMS[] = {
        { ITEM_POTION,          "Red Potion",      RO_ITEM_HEALING, 45, 65, 50, 70 },
        { ITEM_ROYAL_JELLY,     "Royal Jelly",     RO_ITEM_HEALING, 325, 405, 7000, 150 },
        { ITEM_YGGDRASIL_BERRY, "Yggdrasil Berry", RO_ITEM_HEALING, 9999, 9999, 5000, 300 },
        { ITEM_ORIDECON,        "Oridecon",        RO_ITEM_ETC, 0, 0, 1100, 200 },
        { ITEM_ELUNIUM,         "Elunium",         RO_ITEM_ETC, 0, 0, 1100, 200 },
        { 909,                  "Jellopy",         RO_ITEM_ETC, 0, 0, 6, 10 },
    };

    uint8_t mbuf[2048], ibuf[1024];
    int n_mobs = (int)(sizeof MOBS / sizeof MOBS[0]);
    int n_items = (int)(sizeof ITEMS / sizeof ITEMS[0]);
    memset(mbuf, 0, sizeof mbuf);
    memcpy(mbuf, "RMOB", 4); put_u16(mbuf + 4, (uint16_t)n_mobs);
    size_t mo = 6;
    for (int i = 0; i < n_mobs; i++) {
        const MobRow *r = &MOBS[i];
        uint8_t *p = mbuf + mo;
        put_u16(p + 0, r->id);
        snprintf((char *)(p + 2), RO_NAME_LEN, "%s", r->name);
        snprintf((char *)(p + 26), RO_NAME_LEN, "poring");
        put_u16(p + 50, r->lv);
        put_u32(p + 52, r->hp);
        put_u16(p + 56, r->atk1); put_u16(p + 58, r->atk2);
        put_u16(p + 60, r->def);  put_u16(p + 62, r->mdef);
        p[64] = (uint8_t)r->str;  p[65] = (uint8_t)r->agi;  p[66] = (uint8_t)r->vit;
        p[67] = (uint8_t)r->int_; p[68] = (uint8_t)r->dex;  p[69] = (uint8_t)r->luk;
        put_u32(p + 70, r->exp);  put_u32(p + 74, r->jexp);
        put_u16(p + 78, r->walk_ms); put_u16(p + 80, r->atk_ms);
        p[86] = (uint8_t)r->range; p[87] = (uint8_t)r->srange; p[88] = (uint8_t)r->crange;
        p[89] = r->size; p[90] = r->race; p[91] = r->ele; p[92] = r->ele_lv;
        put_u32(p + 93, r->mode);
        p[97] = 0; /* 0 normal drops so MVP reward drop is cleanly isolated */
        mo += 130;
    }

    memset(ibuf, 0, sizeof ibuf);
    memcpy(ibuf, "RITM", 4); put_u16(ibuf + 4, (uint16_t)n_items);
    size_t io = 6;
    for (int i = 0; i < n_items; i++) {
        const ItemRow *r = &ITEMS[i];
        uint8_t *p = ibuf + io;
        put_u16(p + 0, r->id);
        snprintf((char *)(p + 2), RO_NAME_LEN, "%s", r->name);
        p[26] = r->type;
        put_u16(p + 27, r->hp1); put_u16(p + 29, r->hp2);
        put_u32(p + 35, r->price); put_u16(p + 39, r->weight);
        io += 41;
    }
    return ro_db_parse(mbuf, (long)mo, ibuf, (long)io);
}

static const char *write_arena(const char *path) {
    FILE *f = fopen(path, "w");
    if (!f) return NULL;
    fprintf(f, "16 12\n");
    for (int y = 0; y < 12; y++) {
        for (int x = 0; x < 16; x++) {
            char c = (x == 0 || y == 0 || x == 15 || y == 11) ? '#' : '.';
            if (x == 6 && y == 6) c = '1';
            if (x == 8 && y == 6) c = 'M';
            fputc(c, f);
        }
        fputc('\n', f);
    }
    fclose(f);
    return path;
}

static void setup_mob(RoWorld *w, int idx, int type, int tx, int ty, int hp) {
    const RoMonDef *d = ro_mon_def(type);
    RoMonster *m = &w->mons[idx];
    memset(m, 0, sizeof *m);
    m->id = idx;
    m->type = type;
    m->pos.x = (float)(tx * RO_TILE);
    m->pos.y = (float)(ty * RO_TILE);
    m->hp = hp > 0 ? hp : d->hp;
    m->max_hp = d->hp;
    m->atk_min = d->atk_min; m->atk_max = d->atk_max;
    m->def = d->def; m->agi = d->agi; m->vit = d->vit; m->dex = d->dex; m->luk = d->luk;
    m->mlevel = d->level;
    m->exp = d->exp;
    m->state = RO_MON_IDLE;
    m->spawn_tx = tx; m->spawn_ty = ty;
    m->master_idx = -1;
}

static int is_mvp_reward(int id) {
    return id == ITEM_YGGDRASIL_BERRY || id == ITEM_ORIDECON ||
           id == ITEM_ELUNIUM || id == ITEM_ROYAL_JELLY;
}

int main(void) {
    const char *map_path = "/tmp/ro_mvp_arena.txt";
    const char *save_path = "/tmp/ro_mvp_save.dat";
    check(write_arena(map_path) != NULL, "wrote MVP test arena");
    check(load_mvp_db(), "loaded MVP/status test DB (Poring, Baphomet, Poison Spore, Zombie)");

    int t_poring = ro_mon_index(1002);
    int t_bapho  = ro_mon_index(1039);
    int t_pspore = ro_mon_index(1077);
    int t_zombie = ro_mon_index(1015);
    check(t_poring >= 0 && t_bapho >= 0 && t_pspore >= 0 && t_zombie >= 0, "resolved all 4 test monster indices");
    check(ro_mon_is_boss(t_bapho) == 1 && ro_mon_is_boss(t_poring) == 0,
          "Baphomet recognized as MVP boss; Poring is normal");

    static RoWorld w;
    check(ro_world_new(&w, map_path), "created MVP test world");
    RoPlayer *p = RO_PL(&w);
    p->level = 70; p->job_id = RO_JOB_KNIGHT; p->job_level = 40;
    p->str = 70; p->agi = 30; p->vit = 40; p->dex = 60;
    ro_recalc_stats(p);
    p->hp = p->max_hp = 5000;
    p->sp = p->max_sp = 500;

    /* 1. Monster Poison DoT + Stun immobilize + Boss status immunity */
    w.n_mons = 1;
    w.map.n_mons = 1;
    w.map.mon_type[0] = t_poring;
    setup_mob(&w, 0, t_poring, 8, 6, 100);
    w.mons[0].max_hp = 100;
    check(ro_mon_apply_status(&w.mons[0], 160, 40) == 1, "Poring accepts Poison + Stun");
    RVec2 pos0 = w.mons[0].pos;
    w.mons[0].state = RO_MON_CHASE;
    RoInput none = { 0 };
    for (int i = 0; i < 40; i++) ro_tick(&w, &none);
    check(w.mons[0].pos.x == pos0.x && w.mons[0].pos.y == pos0.y && w.mons[0].status_stun_t == 0,
          "stunned Poring did not move during 40 stun ticks");
    check(w.mons[0].hp < 100 && w.mons[0].hp >= 1,
          "poisoned Poring took Poison DoT damage (HP 100 -> %d)", w.mons[0].hp);
    /* Verify poison never kills down to 0 HP on its own */
    w.mons[0].hp = 2;
    w.mons[0].status_poison_t = 120;
    for (int i = 0; i < 120; i++) ro_tick(&w, &none);
    check(w.mons[0].state != RO_MON_DEAD && w.mons[0].hp == 1,
          "Poison DoT stops at 1 HP so player keeps kill credit");

    /* 2. Boss status immunity + Boss AoE Slam (with Kyrie barrier check) */
    w.n_mons = 1;
    w.map.n_mons = 1;
    w.map.mon_type[0] = t_bapho;
    setup_mob(&w, 0, t_bapho, 9, 6, 10000);
    check(ro_mon_apply_status(&w.mons[0], 400, 80) == 0 &&
          w.mons[0].status_poison_t == 0 && w.mons[0].status_stun_t == 0,
          "MVP Baphomet is immune to Poison and Stun");
    w.mons[0].state = RO_MON_CHASE;
    w.mons[0].skill_cd = 0;
    int hp_before = p->hp;
    ro_tick(&w, &none);
    check(p->hp < hp_before && w.mons[0].skill_cd > 0 && strstr(p->msg, "MVP AoE") != NULL,
          "Baphomet casts 5-cell MVP AoE attack (HP %d -> %d)", hp_before, p->hp);

    /* Kyrie Eleison absorbs Boss AoE attack */
    p->hp = 5000;
    p->kyrie_t = 400; p->kyrie_hp = 1000; p->kyrie_hits = 5;
    w.mons[0].skill_cd = 0;
    w.mons[0].pos.x = (float)(9 * RO_TILE);
    w.mons[0].pos.y = (float)(6 * RO_TILE);
    ro_tick(&w, &none);
    check(p->hp == 5000 && p->kyrie_hits == 4, "Kyrie Eleison absorbs MVP AoE slam");
    p->kyrie_t = p->kyrie_hp = p->kyrie_hits = 0;

    /* 3. Boss Slave Summoning below 65% HP */
    w.mons[0].hp = 6000; /* 60% <= 65% */
    w.mons[0].skill_cd = 0;
    w.mons[0].slave_summoned = 0;
    ro_tick(&w, &none);
    check(w.mons[0].slave_summoned == 1 && w.n_mons == 3 &&
          w.mons[1].is_slave == 1 && w.mons[1].master_idx == 0 &&
          w.mons[2].is_slave == 1 && w.mons[2].master_idx == 0,
          "Baphomet <=65%% HP summons 2 chasing slave minions (n_mons=%d)", w.n_mons);

    /* 4. Save/load mid-boss-fight ignores transient slaves cleanly */
    check(ro_save(&w, save_path), "saved mid-boss-fight state with active slaves");
    static RoWorld w2;
    check(ro_load(&w2, save_path, map_path), "reloaded mid-boss-fight state cleanly");
    check(w2.n_mons == 1 && w2.mons[0].hp == 6000,
          "reloaded save preserves exact map boss HP (6000) without slave mismatch");
    ro_world_free(&w2);

    /* 5. Boss Self-Heal below 50% HP (move slaves out of melee so they don't overwrite p->msg) */
    w.mons[1].pos.x = (float)(13 * RO_TILE); w.mons[1].pos.y = (float)(2 * RO_TILE);
    w.mons[2].pos.x = (float)(13 * RO_TILE); w.mons[2].pos.y = (float)(9 * RO_TILE);
    w.mons[0].hp = 4000; /* 40% < 50% */
    w.mons[0].skill_cd = 0;
    ro_tick(&w, &none);
    check(w.mons[0].hp == 5000 && w.mons[0].skill_cd > 0 && strstr(p->msg, "Heal") != NULL,
          "Baphomet <50%% HP casts Self-Heal (4000 -> %d)", w.mons[0].hp);

    /* 6. MVP Kill Rewards (+50% Bonus EXP, guaranteed MVP drop, slave dismissal) */
    p->exp = 0; p->job_exp = 0; p->exp_next = 999999; p->job_exp_next = 999999;
    w.n_items = 0;
    w.mons[0].pos.x = p->pos.x + 48.0f; /* inside 64px attack range, outside 24px auto-pickup */
    w.mons[0].pos.y = p->pos.y;
    w.mons[0].hp = 1;
    p->attack_cd = 0;
    p->hit = 300;
    RoInput atk = { 0 };
    atk.attack = 1;
    ro_tick(&w, &atk);
    check(w.mons[0].state == RO_MON_DEAD, "player delivered killing blow to MVP Baphomet");
    check(p->exp == 3000 && p->job_exp == 1500,
          "MVP kill awards +50%% bonus EXP (Base %d/3000, Job %d/1500)", p->exp, p->job_exp);
    check(w.n_items >= 1 && is_mvp_reward(w.items[0].type),
          "MVP kill drops guaranteed MVP reward item (id=%d)", w.n_items > 0 ? w.items[0].type : 0);
    check(w.mons[1].state == RO_MON_DEAD && w.mons[2].state == RO_MON_DEAD,
          "MVP death immediately dismisses all summoned slaves");
    for (int i = 0; i < 400; i++) ro_tick(&w, &none);
    check(w.mons[1].state == RO_MON_DEAD && w.mons[2].state == RO_MON_DEAD,
          "dismissed boss slaves never respawn");

    /* 7. Monster status-inflicting attacks (Poison Spore -> Poison, Zombie -> Curse, Baphomet -> Stun) */
    p->vit = 1; p->luk = 1; p->int_ = 1; p->agi = 1; p->flee = 1; p->flee2 = 0;
    p->hp = p->max_hp = 50000;
    p->status_poison_t = p->status_curse_t = p->status_blind_t = p->status_stun_t = 0;

    w.n_mons = 1;
    setup_mob(&w, 0, t_pspore, 7, 6, 400);
    w.mons[0].pos.x = p->pos.x + 24.0f; w.mons[0].pos.y = p->pos.y;
    w.mons[0].dex = 200;
    w.mons[0].state = RO_MON_ATTACK;
    for (int t = 0; t < 120 && p->status_poison_t == 0; t++) {
        w.mons[0].attack_cd = 0;
        ro_tick(&w, &none);
    }
    check(p->status_poison_t > 0, "Poison Spore (Lv 19) inflicts Poison on hit");

    setup_mob(&w, 0, t_zombie, 7, 6, 500);
    w.mons[0].pos.x = p->pos.x + 24.0f; w.mons[0].pos.y = p->pos.y;
    w.mons[0].dex = 200;
    w.mons[0].state = RO_MON_ATTACK;
    for (int t = 0; t < 120 && p->status_curse_t == 0; t++) {
        w.mons[0].attack_cd = 0;
        ro_tick(&w, &none);
    }
    check(p->status_curse_t > 0, "Zombie (Lv 15 Undead) inflicts Curse on hit");

    setup_mob(&w, 0, t_bapho, 7, 6, 10000);
    w.mons[0].pos.x = p->pos.x + 24.0f; w.mons[0].pos.y = p->pos.y;
    w.mons[0].dex = 200;
    w.mons[0].skill_cd = 9999; /* force melee attacks to test Boss Stun infliction */
    w.mons[0].state = RO_MON_ATTACK;
    for (int t = 0; t < 120 && p->status_stun_t == 0; t++) {
        w.mons[0].attack_cd = 0;
        ro_tick(&w, &none);
    }
    check(p->status_stun_t > 0, "MVP Baphomet inflicts Stun on hit");

    setup_mob(&w, 0, 4, 8, 6, 500);
    check(!ro_mon_is_boss(4) && !ro_mon_apply_status(&w.mons[0], 40, 40),
          "StatusImmune also protects a non-MVP monster");
    w.n_mons = 1;
    setup_mob(&w, 0, 5, 8, 6, 300);
    w.mons[0].state = RO_MON_CHASE;
    RoInput no_input = {0};
    ro_tick(&w, &no_input);
    check(w.n_mons == 1 && w.mons[0].hp == 300 && w.mons[0].skill_cd == 0,
          "NoCast blocks MVP summoning, heal and AoE skills");

    ro_world_free(&w);
    ro_db_reset();
    remove(map_path);
    remove(save_path);

    printf("MVP_COMBAT: %d/%d checks passed\n", g_pass, g_pass + g_fail);
    return g_fail ? 1 : 0;
}
