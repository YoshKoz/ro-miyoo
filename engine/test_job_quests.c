/* End-to-end Job-Guild Quest progression suite (#163, #164, #165):
 * Plays through compiled rAthena-syntax .rnpc Guild Masters via real UI interactions
 * covering ALL 6 first classes (Swordman, Mage, Archer, Acolyte, Merchant, Thief),
 * Expanded classes (Taekwon, Ninja, Gunslinger, Super Novice), 2nd-class advancement
 * (Knight, Wizard, Hunter, Priest, Blacksmith, Assassin), and Valkyrie Transcendent
 * Rebirth (Lord Knight, High Wizard, Sniper, High Priest, Whitesmith, Assassin Cross)
 * with cold v9 save/load persistence and signature X-skill verification.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core.h"
#include "npcvm.h"
#include "ro_jobs.h"
#include "ui.h"

/* Headless renderer stubs required by engine/ui.c */
void ro_draw_rect(RoRenderer *r, int x, int y, int w, int h, int cr, int cg, int cb, int ca) {
    (void)r; (void)x; (void)y; (void)w; (void)h; (void)cr; (void)cg; (void)cb; (void)ca;
}
void ro_draw_text(RoRenderer *r, const char *s, int x, int y, int cr, int cg, int cb) {
    (void)r; (void)s; (void)x; (void)y; (void)cr; (void)cg; (void)cb;
}
int  ro_text_width(RoRenderer *r, const char *s) { (void)r; return (int)strlen(s) * 8; }
void ro_draw_icon(RoRenderer *r, int item_id, int x, int y) { (void)r; (void)item_id; (void)x; (void)y; }
void ro_draw_panel(RoRenderer *r, int x, int y, int w, int h, const char *t) {
    (void)r; (void)x; (void)y; (void)w; (void)h; (void)t;
}
int  ro_draw_ui_icon(RoRenderer *r, const char *n, int x, int y, int w, int h) {
    (void)r; (void)n; (void)x; (void)y; (void)w; (void)h; return 0;
}
int  ro_draw_ui3(RoRenderer *r, const char *l, const char *m, const char *ri, int x, int y, int w) {
    (void)r; (void)l; (void)m; (void)ri; (void)x; (void)y; (void)w; return 0;
}
void ro_draw_player_preview(RoRenderer *r, int x, int y, int bp, int hp) {
    (void)r; (void)x; (void)y; (void)bp; (void)hp;
}

static int checks, fails;
static void CHECK(int ok, const char *what) {
    checks++;
    if (!ok) fails++;
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

static int npc_named(const RoWorld *w, const char *prefix) {
    for (int i = 0; i < w->map.n_npcs; i++)
        if (strncmp(w->map.npcs[i].name, prefix, strlen(prefix)) == 0) return i;
    return -1;
}

static void talk_to(RoWorld *w, RoUi *ui, const char *prefix) {
    int idx = npc_named(w, prefix);
    if (idx < 0) return;
    RoPlayer *p = RO_PL(w);
    p->pos.x = (float)(w->map.npcs[idx].x * RO_TILE);
    p->pos.y = (float)((w->map.npcs[idx].y + 1) * RO_TILE);
    RoInput in = { 0 };
    in.interact = 1;
    ro_tick(w, &in);
    RoUiKeys none = { 0 };
    ro_ui_update(ui, w, &none);
}

static void press_a(RoUi *ui, RoWorld *w) { RoUiKeys k = { 0 }; k.a = 1; ro_ui_update(ui, w, &k); }
static void press_down(RoUi *ui, RoWorld *w, int n) {
    RoUiKeys k = { 0 }; k.down = 1;
    for (int i = 0; i < n; i++) ro_ui_update(ui, w, &k);
}

int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: %s <fixture/conv/maps/jobhall.rmap>\n", argv[0]); return 2; }
    char db_dir[512];
    snprintf(db_dir, sizeof db_dir, "%s", argv[1]);
    char *slash = strstr(db_dir, "/maps/");
    if (slash) { strcpy(slash, "/db"); ro_db_load(db_dir); }

    typedef struct {
        const char *guild;
        RoJobId job1, job2, job_trans;
        RoSkillId trans_skill;
        int need_jellopy;
    } Branch;
    static const Branch BRANCHES[6] = {
        { "Swordman Guild", RO_JOB_SWORDMAN, RO_JOB_KNIGHT,     RO_JOB_LORD_KNIGHT,    RO_SKILL_SPIRAL_PIERCE,    1 },
        { "Mage Guild",     RO_JOB_MAGE,     RO_JOB_WIZARD,     RO_JOB_HIGH_WIZARD,    RO_SKILL_NAPALM_VULCAN,    0 },
        { "Archer Guild",   RO_JOB_ARCHER,   RO_JOB_HUNTER,     RO_JOB_SNIPER,         RO_SKILL_SHARPSHOOTING,    0 },
        { "Acolyte Guild",  RO_JOB_ACOLYTE,  RO_JOB_PRIEST,     RO_JOB_HIGH_PRIEST,    RO_SKILL_ASSUMPTIO,        0 },
        { "Merchant Guild", RO_JOB_MERCHANT, RO_JOB_BLACKSMITH, RO_JOB_WHITESMITH,     RO_SKILL_CART_TERMINATION, 0 },
        { "Thief Guild",    RO_JOB_THIEF,    RO_JOB_ASSASSIN,   RO_JOB_ASSASSIN_CROSS, RO_SKILL_METEOR_ASSAULT,   0 },
    };

    static RoWorld w;
    for (int b = 0; b < 6; b++) {
        CHECK(ro_world_new(&w, argv[1]) == 1 && w.map.n_npcs == 9, "jobhall loads with all 9 Guild Master NPCs");
        RoUi ui; ro_ui_init(&ui);
        RoPlayer *p = RO_PL(&w);

        /* 1. Novice -> 1st class via Guild Master script */
        p->job_level = 10;
        if (BRANCHES[b].need_jellopy) {
            talk_to(&w, &ui, BRANCHES[b].guild); /* accepts quest 3001 */
            press_a(&ui, &w);
            ro_inv_add(p, 909, 1);
        }
        talk_to(&w, &ui, BRANCHES[b].guild);
        CHECK(p->job_id == (int)BRANCHES[b].job1, "1st-class guild quest advances Novice -> 1st class");
        press_a(&ui, &w);

        /* 2. 1st class JLv 40 -> 2nd class via Second Master script */
        p->job_level = 40;
        talk_to(&w, &ui, "Second Master");
        CHECK(p->job_id == (int)BRANCHES[b].job2, "2nd-class guild quest advances 1st -> 2nd class");
        press_a(&ui, &w);

        /* 3. 2nd class BaseLv 99 / JLv 50 -> Transcendent via Valkyrie script */
        p->level = 99;
        p->job_level = 50;
        ro_recalc_stats(p);
        int hp_2nd = p->max_hp;
        talk_to(&w, &ui, "Valkyrie");
        CHECK(p->job_id == (int)BRANCHES[b].job_trans && p->max_hp > hp_2nd &&
              ro_player_active_skill(p) == BRANCHES[b].trans_skill,
              "Valkyrie transcends 2nd -> Transcendent (+25% HP & signature X-skill)");
        press_a(&ui, &w);

        /* Verify Upper == 1 and BaseClass reported cleanly by Valkyrie on follow-up */
        talk_to(&w, &ui, "Valkyrie");
        CHECK(strstr(ro_vm_line(w.vm, 1), "Upper=1") != NULL, "Valkyrie script reads Upper=1 after rebirth");
        press_a(&ui, &w);

        /* Cold v9 save/reload on Lord Knight branch */
        if (b == 0) {
            CHECK(ro_save(&w, "job_quests.sav") == 1, "saved Transcendent Lord Knight v9 state");
            static RoWorld w2;
            CHECK(ro_load(&w2, "job_quests.sav", argv[1]) == 1 &&
                  RO_PL(&w2)->job_id == RO_JOB_LORD_KNIGHT &&
                  ro_vm_get_int(w2.vm, RO_VS_CHAR, "__quest", 3001) == 2 &&
                  ro_vm_get_int(w2.vm, RO_VS_CHAR, "__quest", 3100) == 2,
                  "cold v9 reload preserves Lord Knight class and completed guild quests");
            ro_world_free(&w2);
            remove("job_quests.sav");
        }
        ro_world_free(&w);
    }

    /* 4. Expanded Master: Taekwon, Ninja, Gunslinger, Super Novice */
    static const RoJobId EXP_JOBS[4] = { RO_JOB_TAEKWON, RO_JOB_NINJA, RO_JOB_GUNSLINGER, RO_JOB_SUPERNOVICE };
    for (int e = 0; e < 4; e++) {
        ro_world_new(&w, argv[1]);
        RoUi ui; ro_ui_init(&ui);
        RoPlayer *p = RO_PL(&w);
        p->level = 45;
        p->job_level = 10;
        talk_to(&w, &ui, "Expanded Master");
        press_down(&ui, &w, e);
        press_a(&ui, &w); /* pick choice */
        CHECK(p->job_id == (int)EXP_JOBS[e], "Expanded Master script advances Novice -> Expanded class");
        press_a(&ui, &w); /* Close */
        ro_world_free(&w);
    }

    printf("JOB_QUESTS: %d/%d checks passed\n", checks - fails, checks);
    return fails ? 1 : 0;
}
