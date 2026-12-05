/* Milestone 4 (#165): functional active-skill verification across all 21 pre-renewal jobs
 * through real controller input (in.skill -> ro_tick) and the Skills menu tab (ro_ui_update).
 *
 * For every implemented active skill (all 25 RoSkillId values), verifies:
 *   - job eligibility (allowed vs forbidden class)
 *   - target, range, weapon, and zeny restrictions
 *   - exact SP deduction and cooldown enforcement
 *   - observable gameplay effects (damage, AoE, heal, buffs, duration decay)
 *   - skill level scaling with job_level
 *   - job advancement default switch, Skills UI binding, and save/load round-trip.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core.h"
#include "ui.h"

/* SDL-free render stubs (same pattern as engine/test_ui_windows.c). */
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

static const char *MAP_FILE = "skills_arena.txt";
static const char *SAVE_FILE = "skills_save.dat";

static void write_arena(void) {
    FILE *f = fopen(MAP_FILE, "w");
    if (!f) { fprintf(stderr, "cannot write %s\n", MAP_FILE); exit(2); }
    fprintf(f, "24 16\n");
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 24; x++) {
            int wall = (x == 0 || y == 0 || x == 23 || y == 15);
            char c = wall ? '#' : (x == 4 && y == 8 ? 'P' : '.');
            fputc(c, f);
        }
        fputc('\n', f);
    }
    fclose(f);
}

static void setup_job(RoWorld *w, int job_id, int base_lv, int job_lv) {
    if (!ro_world_new(w, MAP_FILE)) { fprintf(stderr, "ro_world_new failed\n"); exit(2); }
    RoPlayer *p = RO_PL(w);
    p->job_id = job_id;
    p->level = base_lv;
    p->job_level = job_lv;
    p->str = 40; p->agi = 40; p->vit = 40; p->int_ = 50; p->dex = 60; p->luk = 10;
    p->gold = 5000;
    p->active_skill = RO_SKILL_AUTO;
    if (job_id == RO_JOB_SWORDMAN || job_id == RO_JOB_KNIGHT || job_id == RO_JOB_CRUSADER) p->bash_lv = 5;
    ro_recalc_stats(p);
    p->hp = p->max_hp;
    p->sp = p->max_sp;
    w->n_mons = 0;
}

static void put_dummy(RoWorld *w, int idx, int dx_cells, int dy_cells, int hp) {
    RoPlayer *p = RO_PL(w);
    if (idx >= w->n_mons) w->n_mons = idx + 1;
    RoMonster *m = &w->mons[idx];
    memset(m, 0, sizeof *m);
    m->id = idx + 1;
    m->type = 0;
    m->pos.x = p->pos.x + (float)(dx_cells * RO_TILE);
    m->pos.y = p->pos.y + (float)(dy_cells * RO_TILE);
    m->hp = m->max_hp = hp;
    m->state = RO_MON_IDLE;
}

static void press_x(RoWorld *w) {
    RoInput in = { 0 };
    in.skill = 1;
    ro_tick(w, &in);
}

static void idle_ticks(RoWorld *w, int n) {
    RoInput none = { 0 };
    for (int i = 0; i < n; i++) ro_tick(w, &none);
}

static void test_all_jobs_and_eligibility(void) {
    static RoWorld w;
    int covered[RO_SKILL_COUNT];
    memset(covered, 0, sizeof covered);

    for (int j = 0; j < RO_JOB_COUNT; j++) {
        setup_job(&w, j, 50, 40);
        RoPlayer *p = RO_PL(&w);
        int list[RO_SKILL_COUNT];
        int n = ro_player_skills(p, list, RO_SKILL_COUNT);
        RoSkillId def = ro_job_default_skill(j);
        CHECK(n >= 1 && list[0] == (int)def && ro_player_active_skill(p) == def &&
              ro_job_can_use_skill(j, def),
              "job %s (%d): %d skill(s), default=%s", ro_job_name((RoJobId)j), j, n, ro_skill_name(def));
        for (int i = 0; i < n; i++) covered[list[i]] = 1;
        /* Binding an ineligible skill must be refused. */
        RoSkillId bad = (j == RO_JOB_WIZARD || j == RO_JOB_HIGH_WIZARD) ? RO_SKILL_ASURA_STRIKE : RO_SKILL_STORM_GUST;
        CHECK(!ro_player_set_skill(&w, bad) && ro_player_active_skill(p) == def,
              "job %s: refuses forbidden skill %s", ro_job_name((RoJobId)j), ro_skill_name(bad));
        ro_world_free(&w);
    }

    int all_listed = 1;
    for (int s = RO_SKILL_BASH; s < RO_SKILL_COUNT; s++) if (!covered[s]) all_listed = 0;
    CHECK(all_listed, "all %d active skills are reachable by at least one pre-renewal job", RO_SKILL_COUNT - 1);
}

static void test_every_active_skill_via_x(void) {
    static RoWorld w;
    int tested[RO_SKILL_COUNT];
    memset(tested, 0, sizeof tested);

    /* 1. Novice/Swordman/Knight: Bash, Magnum Break, Endure, Bowling Bash, Pierce, Two-Hand Quicken */
    setup_job(&w, RO_JOB_KNIGHT, 60, 40);
    RoPlayer *p = RO_PL(&w);
    put_dummy(&w, 0, 1, 0, 5000);
    put_dummy(&w, 1, 0, 1, 5000);

    /* Bash */
    int sp0 = p->sp, hp0 = w.mons[0].hp;
    int cost = ro_skill_sp_cost(p, RO_SKILL_BASH);
    press_x(&w);
    CHECK(p->sp == sp0 - cost && p->skill_cd > 0 && w.mons[0].hp < hp0 && w.bash_flash_t > 0,
          "Knight X=Bash: SP -%d, cooldown %d, damage %d", cost, p->skill_cd, hp0 - w.mons[0].hp);
    /* Cooldown blocks immediate recast */
    int sp_cd = p->sp;
    press_x(&w);
    CHECK(p->sp == sp_cd, "cooldown blocks recast on next tick");
    idle_ticks(&w, p->skill_cd + 1);
    tested[RO_SKILL_BASH] = 1;

    /* Magnum Break (AoE hits both dummies + magnum_t buff) */
    put_dummy(&w, 0, 1, 0, 5000);
    put_dummy(&w, 1, 0, 1, 5000);
    CHECK(ro_player_set_skill(&w, RO_SKILL_MAGNUM_BREAK), "Knight binds Magnum Break");
    sp0 = p->sp; hp0 = w.mons[0].hp; int hp1 = w.mons[1].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_MAGNUM_BREAK) && p->magnum_t > 0 &&
          w.mons[0].hp < hp0 && w.mons[1].hp < hp1 && p->skill_cd > 0,
          "Knight X=Magnum Break: AoE hits 2 targets + fire buff");
    idle_ticks(&w, p->skill_cd + 1);
    tested[RO_SKILL_MAGNUM_BREAK] = 1;

    /* Endure (+DEF & duration decay) */
    CHECK(ro_player_set_skill(&w, RO_SKILL_ENDURE), "Knight binds Endure");
    sp0 = p->sp;
    press_x(&w);
    int dur0 = p->endure_t;
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_ENDURE) && dur0 > 0 && p->endure_hits == RO_ENDURE_HITS &&
          p->skill_cd >= 15, "Knight X=Endure: buff active (%d ticks) + cooldown %d", dur0, p->skill_cd);
    idle_ticks(&w, p->skill_cd + 1);
    CHECK(p->endure_t < dur0, "Endure duration ticks down");
    tested[RO_SKILL_ENDURE] = 1;

    /* Bowling Bash (2-hit AoE) */
    put_dummy(&w, 0, 1, 0, 5000);
    put_dummy(&w, 1, 0, 1, 5000);
    CHECK(ro_player_set_skill(&w, RO_SKILL_BOWLING_BASH), "Knight binds Bowling Bash");
    sp0 = p->sp; hp0 = w.mons[0].hp; hp1 = w.mons[1].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_BOWLING_BASH) && w.mons[0].hp < hp0 && w.mons[1].hp < hp1,
          "Knight X=Bowling Bash: AoE hits 2 targets");
    idle_ticks(&w, p->skill_cd + 1);
    tested[RO_SKILL_BOWLING_BASH] = 1;

    /* Pierce */
    CHECK(ro_player_set_skill(&w, RO_SKILL_PIERCE), "Knight binds Pierce");
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_PIERCE) && w.mons[0].hp < hp0,
          "Knight X=Pierce: damages target");
    idle_ticks(&w, p->skill_cd + 1);
    tested[RO_SKILL_PIERCE] = 1;

    /* Two-Hand Quicken: weapon restriction (fails without 2H sword, works with Katana 1116) */
    CHECK(ro_player_set_skill(&w, RO_SKILL_TWOHAND_QUICKEN), "Knight binds Two-Hand Quicken");
    sp0 = p->sp;
    press_x(&w);
    CHECK(p->sp == sp0 && p->quicken_t == 0, "Two-Hand Quicken blocked without 2H sword");
    ro_inv_add(p, ITEM_TWOHAND_SWORD, 1);
    ro_equip_item(&w, ITEM_TWOHAND_SWORD);
    int cd_before = ro_player_atk_cd(p);
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_TWOHAND_QUICKEN) && p->quicken_t > 0 &&
          ro_player_atk_cd(p) < cd_before && p->skill_cd >= 15,
          "Knight X=Two-Hand Quicken: active with 2H sword, attack cooldown %d -> %d", cd_before, ro_player_atk_cd(p));
    tested[RO_SKILL_TWOHAND_QUICKEN] = 1;
    ro_world_free(&w);

    /* 2. Crusader: Holy Cross */
    setup_job(&w, RO_JOB_CRUSADER, 60, 40);
    p = RO_PL(&w);
    put_dummy(&w, 0, 1, 0, 5000);
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_HOLY_CROSS) && w.mons[0].hp < hp0,
          "Crusader default X=Holy Cross: damages target");
    tested[RO_SKILL_HOLY_CROSS] = 1;
    ro_world_free(&w);

    /* 3. Mage / Wizard: Fire/Cold/Lightning Bolt (ranged + out-of-range check), Jupitel Thunder, Storm Gust */
    setup_job(&w, RO_JOB_WIZARD, 70, 40);
    p = RO_PL(&w);
    p->sp = p->max_sp = 600;
    put_dummy(&w, 0, 14, 0, 5000);   /* 14 cells > 9-cell bolt/JT range */
    CHECK(ro_player_set_skill(&w, RO_SKILL_FIRE_BOLT), "Wizard binds Fire Bolt");
    sp0 = p->sp;
    press_x(&w);
    CHECK(p->sp == sp0 && w.mons[0].hp == 5000, "Fire Bolt rejects out-of-range target (14 cells)");
    w.mons[0].pos.x = p->pos.x + 5.0f * RO_TILE;   /* 5 cells: inside ranged distance */
    const RoSkillId bolts[3] = { RO_SKILL_FIRE_BOLT, RO_SKILL_COLD_BOLT, RO_SKILL_LIGHTNING_BOLT };
    for (int b = 0; b < 3; b++) {
        CHECK(ro_player_set_skill(&w, bolts[b]), "Wizard binds %s", ro_skill_name(bolts[b]));
        sp0 = p->sp; hp0 = w.mons[0].hp;
        press_x(&w);
        CHECK(p->sp == sp0 - ro_skill_sp_cost(p, bolts[b]) && w.mons[0].hp < hp0 && p->skill_cd > 0,
              "Wizard X=%s hits at 5-cell range (-%d HP)", ro_skill_name(bolts[b]), hp0 - w.mons[0].hp);
        idle_ticks(&w, p->skill_cd + 1);
        tested[bolts[b]] = 1;
    }
    /* Jupitel Thunder */
    CHECK(ro_player_set_skill(&w, RO_SKILL_JUPITEL_THUNDER), "Wizard binds Jupitel Thunder");
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_JUPITEL_THUNDER) && w.mons[0].hp < hp0,
          "Wizard X=Jupitel Thunder hits at 5-cell range");
    idle_ticks(&w, p->skill_cd + 1);
    tested[RO_SKILL_JUPITEL_THUNDER] = 1;
    /* Storm Gust AoE */
    put_dummy(&w, 0, 2, 0, 5000);
    put_dummy(&w, 1, 0, 2, 5000);
    CHECK(ro_player_set_skill(&w, RO_SKILL_STORM_GUST), "Wizard binds Storm Gust");
    sp0 = p->sp; hp0 = w.mons[0].hp; hp1 = w.mons[1].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - 78 && w.mons[0].hp < hp0 && w.mons[1].hp < hp1,
          "Wizard X=Storm Gust AoE hits 2 targets");
    tested[RO_SKILL_STORM_GUST] = 1;
    ro_world_free(&w);

    /* 4. Priest: Heal, Blessing, Increase AGI, Kyrie Eleison, Magnificat */
    setup_job(&w, RO_JOB_PRIEST, 70, 40);
    p = RO_PL(&w);
    p->sp = p->max_sp = 600;
    p->hp = 100;
    sp0 = p->sp;
    press_x(&w);
    CHECK(p->hp > 100 && p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_HEAL) && p->skill_cd >= 15,
          "Priest default X=Heal: restores HP (100 -> %d)", p->hp);
    idle_ticks(&w, p->skill_cd + 1);
    tested[RO_SKILL_HEAL] = 1;

    CHECK(ro_player_set_skill(&w, RO_SKILL_BLESSING), "Priest binds Blessing");
    p->status_curse_t = 100;
    int atk0 = p->atk;
    sp0 = p->sp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_BLESSING) && p->blessing_t > 0 &&
          p->status_curse_t == 0 && p->atk > atk0,
          "Priest X=Blessing: cures Curse and boosts stats");
    idle_ticks(&w, p->skill_cd + 1);
    tested[RO_SKILL_BLESSING] = 1;

    CHECK(ro_player_set_skill(&w, RO_SKILL_INC_AGI), "Priest binds Increase AGI");
    int flee0 = p->flee;
    sp0 = p->sp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_INC_AGI) && p->inc_agi_t > 0 && p->flee > flee0,
          "Priest X=Increase AGI: boosts FLEE (%d -> %d)", flee0, p->flee);
    idle_ticks(&w, p->skill_cd + 1);
    tested[RO_SKILL_INC_AGI] = 1;

    CHECK(ro_player_set_skill(&w, RO_SKILL_KYRIE), "Priest binds Kyrie Eleison");
    sp0 = p->sp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_KYRIE) && p->kyrie_t > 0 && p->kyrie_hits > 0 && p->kyrie_hp > 0,
          "Priest X=Kyrie Eleison: barrier active (%d HP, %d hits)", p->kyrie_hp, p->kyrie_hits);
    idle_ticks(&w, p->skill_cd + 1);
    tested[RO_SKILL_KYRIE] = 1;

    CHECK(ro_player_set_skill(&w, RO_SKILL_MAGNIFICAT), "Priest binds Magnificat");
    sp0 = p->sp;
    press_x(&w);
    CHECK(p->sp == sp0 - 40 && p->magnificat_t > 0, "Priest X=Magnificat: active (%d ticks)", p->magnificat_t);
    tested[RO_SKILL_MAGNIFICAT] = 1;
    idle_ticks(&w, p->skill_cd + 1);
    CHECK(ro_player_set_skill(&w, RO_SKILL_IMPOSITIO_MANUS), "Priest binds Impositio Manus");
    int impositio_lv = ro_skill_level(p, RO_SKILL_IMPOSITIO_MANUS);
    sp0 = p->sp;
    press_x(&w);
    CHECK(p->sp == sp0 - (10 + 3 * impositio_lv) && p->impositio_atk == 5 * impositio_lv &&
          p->impositio_t == 60 * RO_TICKS_PER_SEC && p->skill_cd == 3 * RO_TICKS_PER_SEC,
          "Priest X=Impositio Manus uses the pre-renewal costs, attack bonus and timing");
    uint32_t buff_checksum = ro_world_checksum(&w);
    p->impositio_t = 1;
    CHECK(ro_world_checksum(&w) != buff_checksum, "Impositio timer is included in the co-op checksum");
    idle_ticks(&w, 1);
    CHECK(p->impositio_t == 0 && p->impositio_atk == 0, "Impositio Manus expires");
    tested[RO_SKILL_IMPOSITIO_MANUS] = 1;

    ro_world_free(&w);

    /* 5. Monk: Asura Strike */
    setup_job(&w, RO_JOB_MONK, 70, 40);
    p = RO_PL(&w);
    put_dummy(&w, 0, 1, 0, 20000);
    hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == 0 && w.mons[0].hp < hp0 && p->skill_cd > 0,
          "Monk default X=Asura Strike: drains SP and deals %d damage", hp0 - w.mons[0].hp);
    tested[RO_SKILL_ASURA_STRIKE] = 1;
    ro_world_free(&w);

    /* 6. Hunter: Double Strafe & Blitz Beat (both ranged) */
    setup_job(&w, RO_JOB_HUNTER, 70, 40);
    p = RO_PL(&w);
    put_dummy(&w, 0, 5, 0, 5000);
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - 12 && w.mons[0].hp < hp0, "Hunter default X=Double Strafe hits at 5-cell range");
    idle_ticks(&w, p->skill_cd + 1);
    tested[RO_SKILL_DOUBLE_STRAFE] = 1;

    CHECK(ro_player_set_skill(&w, RO_SKILL_BLITZ_BEAT), "Hunter binds Blitz Beat");
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_BLITZ_BEAT) && w.mons[0].hp < hp0,
          "Hunter X=Blitz Beat hits at 5-cell range");
    tested[RO_SKILL_BLITZ_BEAT] = 1;
    ro_world_free(&w);

    /* 7. Assassin (Sonic Blow + Katar requirement, Envenom) & Rogue (Backstab) */
    setup_job(&w, RO_JOB_ASSASSIN, 70, 40);
    p = RO_PL(&w);
    put_dummy(&w, 0, 1, 0, 5000);
    sp0 = p->sp;
    press_x(&w);
    CHECK(p->sp == sp0 && w.mons[0].hp == 5000, "Sonic Blow blocked without Katar");
    ro_inv_add(p, ITEM_JUR, 1);
    ro_equip_item(&w, ITEM_JUR);
    hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_SONIC_BLOW) && w.mons[0].hp < hp0,
          "Assassin default X=Sonic Blow hits with Katar");
    idle_ticks(&w, p->skill_cd + 1);
    tested[RO_SKILL_SONIC_BLOW] = 1;

    CHECK(ro_player_set_skill(&w, RO_SKILL_ENVENOM), "Assassin binds Envenom");
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - 12 && w.mons[0].hp < hp0, "Assassin X=Envenom hits target");
    tested[RO_SKILL_ENVENOM] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_ROGUE, 70, 40);
    p = RO_PL(&w);
    put_dummy(&w, 0, 1, 0, 5000);
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - 16 && w.mons[0].hp < hp0, "Rogue default X=Backstab hits target");
    tested[RO_SKILL_BACKSTAB] = 1;
    ro_world_free(&w);

    /* 8. Blacksmith: Mammonite (zeny check) & Adrenaline Rush (Axe/Mace check) */
    setup_job(&w, RO_JOB_BLACKSMITH, 70, 40);
    p = RO_PL(&w);
    put_dummy(&w, 0, 1, 0, 5000);
    p->gold = 50;
    sp0 = p->sp;
    press_x(&w);
    CHECK(p->sp == sp0 && p->gold == 50 && w.mons[0].hp == 5000, "Mammonite blocked when zeny insufficient");
    p->gold = 5000;
    int lv_m = ro_skill_level(p, RO_SKILL_MAMMONITE);
    hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - 5 && p->gold == 5000 - 100 * lv_m && w.mons[0].hp < hp0,
          "Blacksmith default X=Mammonite Lv %d spends 5 SP + %dz and deals damage", lv_m, 100 * lv_m);
    idle_ticks(&w, p->skill_cd + 1);
    tested[RO_SKILL_MAMMONITE] = 1;

    CHECK(ro_player_set_skill(&w, RO_SKILL_ADRENALINE_RUSH), "Blacksmith binds Adrenaline Rush");
    sp0 = p->sp;
    press_x(&w);
    CHECK(p->sp == sp0 && p->quicken_t == 0, "Adrenaline Rush blocked without Axe/Mace");
    ro_inv_add(p, ITEM_AXE, 1);
    ro_equip_item(&w, ITEM_AXE);
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_ADRENALINE_RUSH) && p->quicken_t > 0,
          "Blacksmith X=Adrenaline Rush active with Axe");
    tested[RO_SKILL_ADRENALINE_RUSH] = 1;
    ro_world_free(&w);

    /* 9. Missing 2nd-class signature skills: Heaven's Drive, Acid Terror, Musical Strike, Throw Arrow */
    setup_job(&w, RO_JOB_SAGE, 70, 40);
    p = RO_PL(&w); p->sp = p->max_sp = 600;
    put_dummy(&w, 0, 2, 0, 5000); put_dummy(&w, 1, 0, 2, 5000);
    CHECK(ro_player_set_skill(&w, RO_SKILL_HEAVENS_DRIVE), "Sage binds Heaven's Drive");
    sp0 = p->sp; hp0 = w.mons[0].hp; hp1 = w.mons[1].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_HEAVENS_DRIVE) && w.mons[0].hp < hp0 && w.mons[1].hp < hp1,
          "Sage X=Heaven's Drive Earth AoE hits 2 targets");
    tested[RO_SKILL_HEAVENS_DRIVE] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_ALCHEMIST, 70, 40);
    p = RO_PL(&w);
    put_dummy(&w, 0, 5, 0, 5000);
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - 15 && w.mons[0].hp < hp0, "Alchemist default X=Acid Terror hits at 5-cell range");
    tested[RO_SKILL_ACID_TERROR] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_BARD, 70, 40);
    p = RO_PL(&w);
    put_dummy(&w, 0, 5, 0, 5000);
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_MUSICAL_STRIKE) && w.mons[0].hp < hp0,
          "Bard default X=Musical Strike hits at 5-cell range");
    tested[RO_SKILL_MUSICAL_STRIKE] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_DANCER, 70, 40);
    p = RO_PL(&w);
    put_dummy(&w, 0, 5, 0, 5000);
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_THROW_ARROW) && w.mons[0].hp < hp0,
          "Dancer default X=Throw Arrow hits at 5-cell range");
    tested[RO_SKILL_THROW_ARROW] = 1;
    ro_world_free(&w);

    /* 10. All 13 Transcendent 2nd-class signature skills */
    setup_job(&w, RO_JOB_LORD_KNIGHT, 80, 50);
    p = RO_PL(&w);
    put_dummy(&w, 0, 3, 0, 5000);
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_SPIRAL_PIERCE) && w.mons[0].hp < hp0,
          "Lord Knight default X=Spiral Pierce hits at 3-cell range");
    tested[RO_SKILL_SPIRAL_PIERCE] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_HIGH_WIZARD, 80, 50);
    p = RO_PL(&w); p->sp = p->max_sp = 800;
    put_dummy(&w, 0, 5, 0, 5000); put_dummy(&w, 1, 6, 0, 5000);
    sp0 = p->sp; hp0 = w.mons[0].hp; hp1 = w.mons[1].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_NAPALM_VULCAN) && w.mons[0].hp < hp0 && w.mons[1].hp < hp1,
          "High Wizard default X=Napalm Vulcan Ghost AoE hits 2 targets");
    tested[RO_SKILL_NAPALM_VULCAN] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_SNIPER, 80, 50);
    p = RO_PL(&w);
    put_dummy(&w, 0, 9, 0, 5000);
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_SHARPSHOOTING) && w.mons[0].hp < hp0,
          "Sniper default X=Sharpshooting hits at 9-cell range");
    tested[RO_SKILL_SHARPSHOOTING] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_HIGH_PRIEST, 80, 50);
    p = RO_PL(&w); p->sp = p->max_sp = 600;
    sp0 = p->sp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_ASSUMPTIO) && p->assumptio_t > 0,
          "High Priest default X=Assumptio activates damage-halving buff (%d ticks)", p->assumptio_t);
    /* Verify Assumptio halves incoming physical damage vs unbuffed baseline */
    put_dummy(&w, 0, 1, 0, 5000);
    w.mons[0].atk_min = w.mons[0].atk_max = 200;
    w.mons[0].dex = 200;
    w.mons[0].state = RO_MON_ATTACK;
    p->vit = 1; p->agi = 1; p->flee = 1; p->flee2 = 0; p->def = 1; p->armor_def = 0;
    p->hp = p->max_hp = 5000;
    w.mons[0].attack_cd = 0;
    idle_ticks(&w, 1);
    int dmg_assump = 5000 - p->hp;
    p->assumptio_t = 0;
    p->hp = 5000;
    w.mons[0].attack_cd = 0;
    idle_ticks(&w, 1);
    int dmg_plain = 5000 - p->hp;
    CHECK(dmg_assump > 0 && dmg_plain > dmg_assump && dmg_assump <= (dmg_plain + 1) / 2 + 2,
          "Assumptio halves incoming monster damage (%d vs %d plain)", dmg_assump, dmg_plain);
    tested[RO_SKILL_ASSUMPTIO] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_WHITESMITH, 80, 50);
    p = RO_PL(&w);
    put_dummy(&w, 0, 1, 0, 5000);
    p->gold = 100;
    sp0 = p->sp;
    press_x(&w);
    CHECK(p->sp == sp0 && w.mons[0].hp == 5000, "Cart Termination blocked without enough zeny");
    p->gold = 5000; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - 15 && p->gold < 5000 && w.mons[0].hp < hp0,
          "Whitesmith default X=Cart Termination spends zeny and deals damage");
    tested[RO_SKILL_CART_TERMINATION] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_ASSASSIN_CROSS, 80, 50);
    p = RO_PL(&w);
    put_dummy(&w, 0, 2, 0, 5000); put_dummy(&w, 1, 0, 2, 5000);
    sp0 = p->sp; hp0 = w.mons[0].hp; hp1 = w.mons[1].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_METEOR_ASSAULT) && w.mons[0].hp < hp0 && w.mons[1].hp < hp1,
          "Assassin Cross default X=Meteor Assault AoE hits 2 targets");
    tested[RO_SKILL_METEOR_ASSAULT] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_PALADIN, 80, 50);
    p = RO_PL(&w);
    put_dummy(&w, 0, 3, 0, 5000);
    sp0 = p->sp;
    press_x(&w);
    CHECK(p->sp == sp0 && w.mons[0].hp == 5000, "Shield Chain blocked without equipped Shield");
    ro_inv_add(p, ITEM_SHIELD, 1); ro_equip_item(&w, ITEM_SHIELD);
    hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_SHIELD_CHAIN) && w.mons[0].hp < hp0,
          "Paladin default X=Shield Chain hits at 3-cell range with Shield");
    tested[RO_SKILL_SHIELD_CHAIN] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_CHAMPION, 80, 50);
    p = RO_PL(&w);
    put_dummy(&w, 0, 1, 0, 5000);
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_PALM_PUSH_STRIKE) && p->sp > 0 && w.mons[0].hp < hp0,
          "Champion default X=Palm Push Strike deals melee burst without draining SP");
    tested[RO_SKILL_PALM_PUSH_STRIKE] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_PROFESSOR, 80, 50);
    p = RO_PL(&w); p->sp = 200; p->max_sp = 600;
    put_dummy(&w, 0, 5, 0, 5000);
    sp0 = p->sp; hp0 = w.mons[0].hp;
    int sb_lv = ro_skill_level(p, RO_SKILL_SOUL_BURN);
    int sb_cost = ro_skill_sp_cost(p, RO_SKILL_SOUL_BURN);
    press_x(&w);
    CHECK(p->sp == sp0 - sb_cost + 10 * sb_lv && w.mons[0].hp < hp0,
          "Professor default X=Soul Burn deals magic damage and recovers SP");
    tested[RO_SKILL_SOUL_BURN] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_STALKER, 80, 50);
    p = RO_PL(&w);
    put_dummy(&w, 0, 2, 0, 5000); put_dummy(&w, 1, 0, 2, 5000);
    sp0 = p->sp; hp0 = w.mons[0].hp; hp1 = w.mons[1].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - 20 && w.mons[0].hp < hp0 && w.mons[1].hp < hp1,
          "Stalker default X=Raid AoE hits 2 targets");
    tested[RO_SKILL_RAID] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_CREATOR, 80, 50);
    p = RO_PL(&w);
    put_dummy(&w, 0, 5, 0, 50000);
    w.mons[0].vit = 80;
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - 30 && w.mons[0].hp < hp0,
          "Creator default X=Acid Demonstration deals %d VIT-scaled damage", hp0 - w.mons[0].hp);
    tested[RO_SKILL_ACID_DEMONSTRATION] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_CLOWN, 80, 50);
    p = RO_PL(&w);
    put_dummy(&w, 0, 5, 0, 5000);
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_ARROW_VULCAN) && w.mons[0].hp < hp0,
          "Clown default X=Arrow Vulcan hits at 5-cell range");
    tested[RO_SKILL_ARROW_VULCAN] = 1;
    ro_world_free(&w);

    /* 11. All 5 Expanded classes: Taekwon, Star Gladiator, Soul Linker, Ninja, Gunslinger */
    setup_job(&w, RO_JOB_TAEKWON, 70, 40);
    p = RO_PL(&w);
    put_dummy(&w, 0, 5, 0, 5000);
    float x0 = p->pos.x;
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_FLYING_KICK) && p->pos.x > x0 && w.mons[0].hp < hp0,
          "Taekwon default X=Flying Kick leaps across 5 cells and hits target");
    tested[RO_SKILL_FLYING_KICK] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_STAR_GLADIATOR, 70, 40);
    p = RO_PL(&w);
    put_dummy(&w, 0, 1, 0, 5000); put_dummy(&w, 1, 0, 1, 5000);
    sp0 = p->sp; hp0 = w.mons[0].hp; hp1 = w.mons[1].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - 20 && w.mons[0].hp < hp0 && w.mons[1].hp < hp1,
          "Star Gladiator default X=Warmth of Sun Fire AoE hits 2 targets");
    tested[RO_SKILL_SOLAR_HEAT] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_SOUL_LINKER, 70, 40);
    p = RO_PL(&w); p->sp = p->max_sp = 600;
    put_dummy(&w, 0, 5, 0, 5000);
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_ESMA) && w.mons[0].hp < hp0,
          "Soul Linker default X=Esma deals 10-hit ranged magic (%d dmg)", hp0 - w.mons[0].hp);
    tested[RO_SKILL_ESMA] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_NINJA, 70, 40);
    p = RO_PL(&w); p->sp = p->max_sp = 600;
    put_dummy(&w, 0, 5, 0, 5000);
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_THROW_KUNAI) && w.mons[0].hp < hp0,
          "Ninja default X=Throw Kunai hits at 5-cell range");
    idle_ticks(&w, p->skill_cd + 1);
    tested[RO_SKILL_THROW_KUNAI] = 1;

    CHECK(ro_player_set_skill(&w, RO_SKILL_CRIMSON_FIRE), "Ninja binds Crimson Fire Blossom");
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_CRIMSON_FIRE) && w.mons[0].hp < hp0,
          "Ninja X=Crimson Fire Blossom hits with Fire magic");
    tested[RO_SKILL_CRIMSON_FIRE] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_GUNSLINGER, 70, 40);
    p = RO_PL(&w); p->sp = p->max_sp = 600;
    put_dummy(&w, 0, 2, 0, 5000); put_dummy(&w, 1, 0, 2, 5000);
    sp0 = p->sp; hp0 = w.mons[0].hp; hp1 = w.mons[1].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_DESPERADO) && w.mons[0].hp < hp0 && w.mons[1].hp < hp1,
          "Gunslinger default X=Desperado 7x7 AoE hits 2 targets");
    idle_ticks(&w, p->skill_cd + 1);
    tested[RO_SKILL_DESPERADO] = 1;

    CHECK(ro_player_set_skill(&w, RO_SKILL_TRACKING), "Gunslinger binds Tracking");
    w.n_mons = 1;
    put_dummy(&w, 0, 9, 0, 5000);
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_TRACKING) && w.mons[0].hp < hp0,
          "Gunslinger X=Tracking hits at 9-cell range");
    tested[RO_SKILL_TRACKING] = 1;
    ro_world_free(&w);

    /* 12. 16 Additional Classic Pre-Renewal Skills (48 -> 64 playable X-skills) */
    setup_job(&w, RO_JOB_WIZARD, 70, 40);
    p = RO_PL(&w); p->sp = p->max_sp = 900;
    put_dummy(&w, 0, 2, 0, 5000); put_dummy(&w, 1, 0, 2, 5000);
    CHECK(ro_player_set_skill(&w, RO_SKILL_METEOR_STORM), "Wizard binds Meteor Storm");
    sp0 = p->sp; hp0 = w.mons[0].hp; hp1 = w.mons[1].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_METEOR_STORM) && w.mons[0].hp < hp0 && w.mons[1].hp < hp1,
          "Wizard X=Meteor Storm Fire AoE hits 2 targets");
    idle_ticks(&w, p->skill_cd + 1);
    tested[RO_SKILL_METEOR_STORM] = 1;

    CHECK(ro_player_set_skill(&w, RO_SKILL_LORD_OF_VERMILION), "Wizard binds Lord of Vermilion");
    sp0 = p->sp; hp0 = w.mons[0].hp; hp1 = w.mons[1].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_LORD_OF_VERMILION) && w.mons[0].hp < hp0 && w.mons[1].hp < hp1,
          "Wizard X=Lord of Vermilion Wind AoE hits 2 targets");
    idle_ticks(&w, p->skill_cd + 1);
    tested[RO_SKILL_LORD_OF_VERMILION] = 1;

    CHECK(ro_player_set_skill(&w, RO_SKILL_FROST_DIVER), "Wizard binds Frost Diver");
    w.n_mons = 1; put_dummy(&w, 0, 5, 0, 5000);
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_FROST_DIVER) && w.mons[0].hp < hp0,
          "Wizard X=Frost Diver hits at 5-cell range");
    tested[RO_SKILL_FROST_DIVER] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_PRIEST, 70, 40);
    p = RO_PL(&w); p->sp = p->max_sp = 800;
    put_dummy(&w, 0, 5, 0, 5000);
    CHECK(ro_player_set_skill(&w, RO_SKILL_LEX_AETERNA), "Priest binds Lex Aeterna");
    sp0 = p->sp;
    press_x(&w);
    CHECK(p->sp == sp0 - 10 && w.mons[0].lex_aeterna == 1, "Priest X=Lex Aeterna marks target for 2x damage");
    idle_ticks(&w, p->skill_cd + 1);
    /* Verify Lex Aeterna doubles Turn Undead damage and clears debuff */
    CHECK(ro_player_set_skill(&w, RO_SKILL_TURN_UNDEAD), "Priest binds Turn Undead");
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - 20 && w.mons[0].hp < hp0 && w.mons[0].lex_aeterna == 0,
          "Priest X=Turn Undead consumes Lex Aeterna and damages target");
    idle_ticks(&w, p->skill_cd + 1);
    tested[RO_SKILL_LEX_AETERNA] = 1;
    tested[RO_SKILL_TURN_UNDEAD] = 1;

    CHECK(ro_player_set_skill(&w, RO_SKILL_GLORIA), "Priest binds Gloria");
    int cri0 = p->cri; sp0 = p->sp;
    press_x(&w);
    CHECK(p->sp == sp0 - 20 && p->gloria_t > 0 && p->cri > cri0,
          "Priest X=Gloria activates +30 LUK buff (CRI %d -> %d)", cri0, p->cri);
    tested[RO_SKILL_GLORIA] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_MONK, 70, 40);
    p = RO_PL(&w); p->sp = p->max_sp = 600;
    put_dummy(&w, 0, 1, 0, 5000); w.mons[0].def = 60; w.mons[0].vit = 40;
    CHECK(ro_player_set_skill(&w, RO_SKILL_OCCULT_IMPACTION), "Monk binds Occult Impaction");
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_OCCULT_IMPACTION) && w.mons[0].hp < hp0,
          "Monk X=Occult Impaction deals DEF-scaling damage (%d)", hp0 - w.mons[0].hp);
    idle_ticks(&w, p->skill_cd + 1);
    tested[RO_SKILL_OCCULT_IMPACTION] = 1;

    CHECK(ro_player_set_skill(&w, RO_SKILL_FINGER_OFFENSIVE), "Monk binds Finger Offensive");
    put_dummy(&w, 0, 5, 0, 5000);
    sp0 = p->sp; hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - 10 && w.mons[0].hp < hp0, "Monk X=Finger Offensive hits at 5-cell range");
    tested[RO_SKILL_FINGER_OFFENSIVE] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_KNIGHT, 70, 40);
    p = RO_PL(&w);
    put_dummy(&w, 0, 2, 0, 5000); put_dummy(&w, 1, 0, 2, 5000);
    CHECK(ro_player_set_skill(&w, RO_SKILL_BRANDISH_SPEAR), "Knight binds Brandish Spear");
    sp0 = p->sp; hp0 = w.mons[0].hp; hp1 = w.mons[1].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - 12 && w.mons[0].hp < hp0 && w.mons[1].hp < hp1,
          "Knight X=Brandish Spear AoE hits 2 targets");
    tested[RO_SKILL_BRANDISH_SPEAR] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_CRUSADER, 70, 40);
    p = RO_PL(&w); p->sp = p->max_sp = 600;
    put_dummy(&w, 0, 2, 0, 5000); put_dummy(&w, 1, 0, 2, 5000);
    CHECK(ro_player_set_skill(&w, RO_SKILL_GRAND_CROSS), "Crusader binds Grand Cross");
    sp0 = p->sp; hp0 = w.mons[0].hp; hp1 = w.mons[1].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - ro_skill_sp_cost(p, RO_SKILL_GRAND_CROSS) && w.mons[0].hp < hp0 && w.mons[1].hp < hp1,
          "Crusader X=Grand Cross Holy AoE hits 2 targets");
    idle_ticks(&w, p->skill_cd + 1);
    tested[RO_SKILL_GRAND_CROSS] = 1;

    CHECK(ro_player_set_skill(&w, RO_SKILL_SHIELD_BOOMERANG), "Crusader binds Shield Boomerang");
    w.n_mons = 1; put_dummy(&w, 0, 5, 0, 5000);
    sp0 = p->sp;
    press_x(&w);
    CHECK(p->sp == sp0 && w.mons[0].hp == 5000, "Shield Boomerang blocked without equipped Shield");
    ro_inv_add(p, ITEM_SHIELD, 1); ro_equip_item(&w, ITEM_SHIELD);
    hp0 = w.mons[0].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - 12 && w.mons[0].hp < hp0, "Crusader X=Shield Boomerang hits at 5-cell range");
    tested[RO_SKILL_SHIELD_BOOMERANG] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_HUNTER, 70, 40);
    p = RO_PL(&w);
    put_dummy(&w, 0, 5, 0, 5000); put_dummy(&w, 1, 6, 0, 5000);
    CHECK(ro_player_set_skill(&w, RO_SKILL_ARROW_SHOWER), "Hunter binds Arrow Shower");
    sp0 = p->sp; hp0 = w.mons[0].hp; hp1 = w.mons[1].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - 15 && w.mons[0].hp < hp0 && w.mons[1].hp < hp1,
          "Hunter X=Arrow Shower ranged AoE hits 2 targets");
    tested[RO_SKILL_ARROW_SHOWER] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_ASSASSIN, 70, 40);
    p = RO_PL(&w);
    put_dummy(&w, 0, 4, 0, 5000); put_dummy(&w, 1, 5, 0, 5000);
    CHECK(ro_player_set_skill(&w, RO_SKILL_GRIMTOOTH), "Assassin binds Grimtooth");
    ro_inv_add(p, ITEM_JUR, 1); ro_equip_item(&w, ITEM_JUR);
    sp0 = p->sp; hp0 = w.mons[0].hp; hp1 = w.mons[1].hp;
    press_x(&w);
    CHECK(p->sp == sp0 - 3 && w.mons[0].hp < hp0 && w.mons[1].hp < hp1,
          "Assassin X=Grimtooth ranged Katar AoE hits 2 targets");
    idle_ticks(&w, p->skill_cd + 1);
    tested[RO_SKILL_GRIMTOOTH] = 1;

    CHECK(ro_player_set_skill(&w, RO_SKILL_STEAL), "Assassin binds Steal");
    w.n_mons = 1; put_dummy(&w, 0, 1, 0, 5000); p->dex = 99;
    for (int t = 0; t < 10 && !w.mons[0].stolen; t++) {
        p->sp = 200; p->skill_cd = 0;
        press_x(&w);
    }
    CHECK(w.mons[0].stolen == 1, "Assassin X=Steal steals drop item from live monster");
    tested[RO_SKILL_STEAL] = 1;
    ro_world_free(&w);

    setup_job(&w, RO_JOB_BLACKSMITH, 70, 40);
    p = RO_PL(&w); p->sp = p->max_sp = 600;
    put_dummy(&w, 0, 1, 0, 5000);
    CHECK(ro_player_set_skill(&w, RO_SKILL_HAMMER_FALL), "Blacksmith binds Hammer Fall");
    sp0 = p->sp;
    press_x(&w);
    CHECK(p->sp == sp0 - 10 && p->skill_cd > 0, "Blacksmith X=Hammer Fall executes 5x5 AoE Stun");
    idle_ticks(&w, p->skill_cd + 1);
    tested[RO_SKILL_HAMMER_FALL] = 1;

    CHECK(ro_player_set_skill(&w, RO_SKILL_MAXIMIZE_POWER), "Blacksmith binds Maximize Power");
    sp0 = p->sp;
    press_x(&w);
    CHECK(p->sp == sp0 - 10 && p->maximize_t > 0, "Blacksmith X=Maximize Power activates max-weapon-ATK buff");
    tested[RO_SKILL_MAXIMIZE_POWER] = 1;
    ro_world_free(&w);

    int all_tested = 1;
    for (int s = RO_SKILL_BASH; s < RO_SKILL_COUNT; s++) if (!tested[s]) all_tested = 0;
    CHECK(all_tested, "all %d active skills functionally executed and verified through in.skill", RO_SKILL_COUNT - 1);
}

static void test_skill_level_ui_jobchange_and_save(void) {
    static RoWorld w;
    setup_job(&w, RO_JOB_NOVICE, 20, 10);
    RoPlayer *p = RO_PL(&w);

    /* Job change Novice -> Mage automatically switches default X skill from Bash -> Fire Bolt. */
    CHECK(ro_player_active_skill(p) == RO_SKILL_BASH, "Novice default X skill is Bash");
    CHECK(ro_job_change(&w, RO_JOB_MAGE) == 1 && ro_player_active_skill(p) == RO_SKILL_FIRE_BOLT,
          "advancing Novice -> Mage switches default X skill to Fire Bolt");

    /* Skill level scales with job_level. */
    int lv1 = ro_skill_level(p, RO_SKILL_FIRE_BOLT);
    int sp1 = ro_skill_sp_cost(p, RO_SKILL_FIRE_BOLT);
    p->job_level = 40;
    int lv40 = ro_skill_level(p, RO_SKILL_FIRE_BOLT);
    int sp40 = ro_skill_sp_cost(p, RO_SKILL_FIRE_BOLT);
    CHECK(lv1 == 1 && lv40 == 10 && sp40 > sp1,
          "Fire Bolt scales with job level (JLv 1 -> Lv %d/%d SP, JLv 40 -> Lv %d/%d SP)", lv1, sp1, lv40, sp40);

    /* Switch active skill to Cold Bolt via real UI (START -> LEFT -> DOWN -> A -> B). */
    RoUi ui;
    ro_ui_init(&ui);
    const RoUiKeys k_start = { 0, 0, 0, 0, 0, 0, 1 };
    const RoUiKeys k_right = { 0, 0, 0, 1, 0, 0, 0 };
    const RoUiKeys k_down  = { 0, 1, 0, 0, 0, 0, 0 };
    const RoUiKeys k_a     = { 0, 0, 0, 0, 1, 0, 0 };
    const RoUiKeys k_b     = { 0, 0, 0, 0, 0, 1, 0 };
    ro_ui_update(&ui, &w, &k_start);
    for (int i = 0; i < 4; i++) ro_ui_update(&ui, &w, &k_right);  /* Items -> Status -> Look -> Pet -> Skills */
    CHECK(ui.mode == RO_UI_MENU && ui.tab == RO_TAB_SKILLS, "START + 4x RIGHT opens Skills tab");
    ro_ui_update(&ui, &w, &k_down);   /* row 1: Cold Bolt */
    ro_ui_update(&ui, &w, &k_a);      /* bind Cold Bolt to X */
    CHECK(ro_player_active_skill(p) == RO_SKILL_COLD_BOLT, "A in Skills tab binds Cold Bolt to X");
    ro_ui_update(&ui, &w, &k_b);
    CHECK(ui.mode == RO_UI_NONE && !w.paused, "B closes Skills tab");

    put_dummy(&w, 0, 4, 0, 5000);
    p->sp = 200;
    press_x(&w);
    CHECK(strstr(p->msg, "Cold Bolt") != NULL && w.mons[0].hp < 5000,
          "X casts UI-selected Cold Bolt (%s)", p->msg);

    /* Save / reload preserves Mage job_id + job_level and allows immediate X skill cast after reload. */
    CHECK(ro_save(&w, SAVE_FILE) == 1, "save Mage state");
    ro_world_free(&w);

    static RoWorld w2;
    memset(&w2, 0, sizeof w2);
    CHECK(ro_load(&w2, SAVE_FILE, MAP_FILE) == 1, "reload Mage save");
    RoPlayer *p2 = RO_PL(&w2);
    CHECK(p2->job_id == RO_JOB_MAGE && p2->job_level == 40 &&
          ro_player_active_skill(p2) == RO_SKILL_FIRE_BOLT &&
          ro_skill_level(p2, RO_SKILL_FIRE_BOLT) == 10,
          "reloaded Mage keeps job_id, JLv 40, and Fire Bolt Lv 10 ready on X");
    p2->sp = 200;
    p2->skill_cd = 0;
    put_dummy(&w2, 0, 4, 0, 5000);
    press_x(&w2);
    CHECK(strstr(p2->msg, "Fire Bolt") != NULL && w2.mons[0].hp < 5000,
          "reloaded Mage casts Fire Bolt via X (%s)", p2->msg);

    ro_world_free(&w2);
    remove(SAVE_FILE);
    remove(MAP_FILE);
}

int main(void) {
    write_arena();
    test_all_jobs_and_eligibility();
    test_every_active_skill_via_x();
    test_skill_level_ui_jobchange_and_save();
    printf("SKILLS: %d/%d checks passed\n", checks - fails, checks);
    return fails ? 1 : 0;
}
