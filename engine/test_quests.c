/* End-to-end NPC services & quest chain test (#163, #164):
 * Drives compiled rAthena-syntax NPC scripts (tools/gen_quest_fixture.py) through real core, UI, combat, and v9 save/load:
 *   1. Kafra Employee: Save (savepoint), Use Storage (close2 + openstorage -> RO_UI_STORAGE deposit), Teleport (Zeny + warp)
 *   2. Innkeeper: full HP/SP restore via `heal 0, 0` + Zeny fee
 *   3. Hollgrehenn Refiner: getequip* inspection, Phracon + Zeny refine (+0 -> +1 -> save/reload), and failedrefitem break
 *   4. Swordman Master Job-Change + Hunting Quest: SkillPoint/getskilllv/checkriding guards, setquest 1001,
 *      checkquest(1001, HUNTING) == 0 before kill -> real Poring kill & Jellopy loot -> v9 save/reload ->
 *      checkquest(1001, HUNTING) == 2 -> delitem + completequest + jobchange Job_Swordman -> v9 save/reload.
 *
 *   ./ro_quests <fixture>/conv/maps/town.rmap     (wired into build.sh test)
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core.h"
#include "npcvm.h"
#include "ui.h"

/* SDL-free render stubs (same pattern as engine/test_npcvm.c) */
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

static int checks, fails;
#define MAP_H 24
static void CHECK(int ok, const char *what) {
    checks++;
    if (!ok) fails++;
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

static int npc_named(const RoWorld *w, const char *name) {
    for (int i = 0; i < w->map.n_npcs; i++)
        if (strcmp(w->map.npcs[i].name, name) == 0) return i;
    return -1;
}

static void talk_to(RoWorld *w, RoUi *ui, const char *name) {
    int i = npc_named(w, name);
    if (i < 0) return;
    RO_PL(w)->pos.x = (float)(w->map.npcs[i].x * RO_TILE);
    RO_PL(w)->pos.y = (float)((w->map.npcs[i].y + 1) * RO_TILE - 40);
    RoInput in = { 0 };
    in.interact = 1;
    ro_tick(w, &in);
    RoUiKeys none = { 0 };
    ro_ui_update(ui, w, &none);
}

static void ui_press_a(RoUi *ui, RoWorld *w) { RoUiKeys k = { 0 }; k.a = 1; ro_ui_update(ui, w, &k); }
static void ui_press_b(RoUi *ui, RoWorld *w) { RoUiKeys k = { 0 }; k.b = 1; ro_ui_update(ui, w, &k); }
static void ui_press_down(RoUi *ui, RoWorld *w, int n) {
    RoUiKeys k = { 0 }; k.down = 1;
    for (int i = 0; i < n; i++) ro_ui_update(ui, w, &k);
}

static int kill_nearest_poring(RoWorld *w) {
    RoPlayer *p = RO_PL(w);
    int killed = 0;
    for (int t = 0; t < 400; t++) {
        int ti = -1;
        for (int i = 0; i < w->n_mons; i++)
            if (w->mons[i].state != RO_MON_DEAD) { ti = i; break; }
        if (ti < 0) { killed = 1; break; }
        RoMonster *m = &w->mons[ti];
        RoInput in = { 0 };
        float dx = m->pos.x - p->pos.x, dy = m->pos.y - p->pos.y;
        if (dx > 16.0f) in.right = 1; else if (dx < -16.0f) in.left = 1;
        if (dy > 16.0f) in.down = 1; else if (dy < -16.0f) in.up = 1;
        if (dx * dx + dy * dy <= 52.0f * 52.0f) in.attack = 1;
        ro_tick(w, &in);
    }
    /* Walk over ground loot to pick up Jellopy */
    for (int g = 0; g < w->n_items; g++) {
        if (w->items[g].type == ITEM_NONE) continue;
        p->pos.x = w->items[g].pos.x;
        p->pos.y = w->items[g].pos.y;
        RoInput none = { 0 };
        ro_tick(w, &none);
    }
    return killed;
}


/* ---------------- CDX-06 (W6, #164): Real converted .rnpc quest & service regression suite ---------------- */

static int placed_map_npc_for_vm(const RoWorld *w, int vmi) {
    for (int i = 0; i < w->map.n_npcs; i++)
        if (w->map.npcs[i].script == vmi + 1 && !w->map.npcs[i].hidden) return i;
    return -1;
}

static int talk_real_npc(RoWorld *w, RoUi *ui, const char *full_name) {
    if (!w || !w->vm) return 0;
    int vmi = ro_vm_npc_find(w->vm, full_name);
    if (vmi < 0) return 0;
    if (placed_map_npc_for_vm(w, vmi) < 0) return 0;
    const RoScriptNpc *s = ro_vm_npc(w->vm, vmi);
    /* Place player adjacent to the NPC and trigger via real interact input (fallback to direct click if crowded). */
    static const int dx[5] = { 0, 0, 1, -1, 0 };
    static const int dy[5] = { 1, -1, 0, 0, 0 };
    for (int k = 0; k < 5; k++) {
        int tx = s->x + dx[k], ty = s->y + dy[k];
        if (tx >= 0 && tx < w->map.w && ty >= 0 && ty < w->map.h && ro_map_walkable(w, tx, ty)) {
            RO_PL(w)->pos.x = (float)(tx * RO_TILE);
            RO_PL(w)->pos.y = (float)(ty * RO_TILE);
            break;
        }
    }
    w->warp_cd = 20; /* avoid stepping onto an unrelated door warp while standing next to indoor NPCs */
    RoInput in = { 0 };
    in.interact = 1;
    ro_tick(w, &in);
    if (ro_vm_talker(w->vm) != vmi) {
        ro_vm_abort(w->vm);
        ro_vm_start(w, vmi, RO_EV_CLICK);
    }
    RoUiKeys none = { 0 };
    ro_ui_update(ui, w, &none);
    return ro_vm_talker(w->vm) == vmi;
}

static void ui_advance_nexts(RoUi *ui, RoWorld *w, int max_steps) {
    for (int i = 0; i < max_steps && ro_vm_state(w->vm) == RO_VM_NEXT; i++)
        ui_press_a(ui, w);
}

static void ui_finish_dialog(RoUi *ui, RoWorld *w, int max_steps) {
    for (int i = 0; i < max_steps; i++) {
        int st = ro_vm_state(w->vm);
        if (st == RO_VM_NEXT || st == RO_VM_CLOSE) ui_press_a(ui, w);
        else break;
    }
}

static int dialog_contains(const RoNpcVm *vm, const char *needle) {
    int n = ro_vm_lines(vm);
    for (int i = 0; i < n; i++)
        if (strstr(ro_vm_line(vm, i), needle) != NULL) return 1;
    return 0;
}

static int ui_choose_substr(RoUi *ui, RoWorld *w, const char *substr) {
    if (ro_vm_state(w->vm) != RO_VM_MENU) return 0;
    int n = ro_vm_choices(w->vm);
    for (int i = 0; i < n; i++) {
        const char *c = ro_vm_choice(w->vm, i);
        if (c && strstr(c, substr) != NULL) {
            if (i > 0) ui_press_down(ui, w, i);
            ui_press_a(ui, w);
            return 1;
        }
    }
    return 0;
}

static int file_exists_nonempty(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fclose(f);
    return sz > 16;
}

static int run_real_quests(const char *assets_dir) {
    char prontera_map[512], prt_in_rnpc[512], izlude_in_rnpc[512], prt_fild05_rnpc[512], db_dir[512], save_path[512];
    snprintf(prontera_map, sizeof prontera_map, "%s/maps/prontera.rmap", assets_dir);
    snprintf(prt_in_rnpc, sizeof prt_in_rnpc, "%s/maps/prt_in.rnpc", assets_dir);
    snprintf(izlude_in_rnpc, sizeof izlude_in_rnpc, "%s/maps/izlude_in.rnpc", assets_dir);
    snprintf(prt_fild05_rnpc, sizeof prt_fild05_rnpc, "%s/maps/prt_fild05.rnpc", assets_dir);
    snprintf(db_dir, sizeof db_dir, "%s/db", assets_dir);
    snprintf(save_path, sizeof save_path, "quests_real_cdx06.sav");

    if (!file_exists_nonempty(prontera_map) || !file_exists_nonempty(prt_in_rnpc) ||
        !file_exists_nonempty(izlude_in_rnpc) || !file_exists_nonempty(prt_fild05_rnpc)) {
        fprintf(stderr, "quests --real: converted .rmap/.rnpc assets not staged in %s: NOT RUN\n", assets_dir);
        return 77;
    }

    CHECK(ro_db_load(db_dir) == 1, "real db/ (items.rdb + mobs.rdb) loaded");

    static RoWorld w;
    RoUi ui;
    ro_ui_init(&ui);
    CHECK(ro_world_new(&w, prontera_map) == 1 && w.vm != NULL && ro_vm_npc_count(w.vm) >= 50,
          "real prontera.rmap + prontera.rnpc loaded (>=50 script NPCs)");

    RoPlayer *p = RO_PL(&w);
    p->gold = 25000;
    p->job_level = 10; /* Novice JLv 10 eligible for 1-1 Swordman job quest */
    ro_inv_add(p, 501, 2);   /* Red Potions for Kafra storage */
    ro_inv_add(p, 1201, 1);  /* Knife (Lv1 weapon) */
    ro_inv_add(p, 2301, 1);  /* Cotton Shirt (Armor) */
    ro_inv_add(p, 985, 1);   /* Elunium for armor refine */
    ro_inv_add(p, 909, 10);  /* 10 Jellopy for Mr. Smile */
    ro_inv_add(p, 914, 10);  /* 10 Fluff for Mr. Smile */
    ro_inv_add(p, 705, 10);  /* 10 Clover for Mr. Smile */
    CHECK(ro_equip_item(&w, 1201) == 1 && ro_equip_item(&w, 2301) == 1,
          "equipped Knife (1201) and Cotton Shirt (2301) on Novice JLv 10");

    /* ---- 1. Real Prontera Kafra (Kafra Employee::kaf_prontera): Save + Storage ---- */
    CHECK(talk_real_npc(&w, &ui, "Kafra Employee::kaf_prontera") == 1,
          "opened dialog with real Kafra Employee::kaf_prontera");
    ui_advance_nexts(&ui, &w, 4);
    CHECK(ui_choose_substr(&ui, &w, "Save") == 1, "selected Kafra 'Save'");
    ui_finish_dialog(&ui, &w, 6);
    CHECK(strcmp(w.save_map, "prontera") == 0 && w.save_x == 157 && ui.mode == RO_UI_NONE,
          "real Kafra Save sets savepoint to prontera (x=157) and closes cleanly");

    int gold_before_kaf = p->gold;
    CHECK(talk_real_npc(&w, &ui, "Kafra Employee::kaf_prontera") == 1,
          "re-opened real Kafra Employee for Use Storage");
    ui_advance_nexts(&ui, &w, 4);
    CHECK(ui_choose_substr(&ui, &w, "Use Storage") == 1, "selected Kafra 'Use Storage'");
    ui_finish_dialog(&ui, &w, 6);
    CHECK(ui.mode == RO_UI_STORAGE && p->gold == gold_before_kaf - 40,
          "real Kafra deducts 40 Zeny fee and opens RO_UI_STORAGE via close2 + openstorage");
    ui_press_a(&ui, &w); /* deposit 1 Red Potion (501) */
    CHECK(ro_storage_count(p, 501) == 1 && ro_inv_count(p, 501) == 1,
          "deposited 1 Red Potion (501) into real Kafra Storage");
    ui_press_b(&ui, &w);
    CHECK(ui.mode == RO_UI_NONE && !w.paused, "closed Kafra Storage cleanly");

    /* ---- 2. Real Prontera Quest: Smile Girl (Smile Assistance#prt -> Mr. Smile 2278) ---- */
    CHECK(talk_real_npc(&w, &ui, "Smile Assistance#prt") == 1,
          "opened dialog with real Smile Assistance#prt in Prontera");
    ui_advance_nexts(&ui, &w, 4);
    CHECK(ui_choose_substr(&ui, &w, "Construct") == 1,
          "selected 'Construct Mr. Smile' crafting option");
    ui_finish_dialog(&ui, &w, 8);
    int expect_smile = ro_item_known(2278) ? 1 : 0;
    CHECK(ro_inv_count(p, 2278) == expect_smile && ro_inv_count(p, 909) == 0 &&
          ro_inv_count(p, 914) == 0 && ro_inv_count(p, 705) == 0 && ui.mode == RO_UI_NONE,
          "real Smile Girl consumes 10 Jellopy/Fluff/Clover and completes Mr. Smile quest");

    /* Also verify real Kafra Teleport Service (Prontera -> Izlude for 600 Zeny) */
    int gold_before_tp_real = p->gold;
    CHECK(talk_real_npc(&w, &ui, "Kafra Employee::kaf_prontera") == 1,
          "re-opened real Kafra Employee for Teleport Service");
    ui_advance_nexts(&ui, &w, 4);
    CHECK(ui_choose_substr(&ui, &w, "Use Teleport") == 1, "selected Kafra 'Use Teleport Service'");
    ui_advance_nexts(&ui, &w, 4);
    CHECK(ui_choose_substr(&ui, &w, "Izlude") == 1, "selected Kafra destination 'Izlude'");
    ui_finish_dialog(&ui, &w, 6);
    CHECK(strcmp(w.map.name, "izlude") == 0 && p->gold < gold_before_tp_real,
          "real Kafra Teleport deducts Zeny fee and warps player to izlude");

    /* ---- 3. Real Vurewell & Hollgrehenn on prt_in.rnpc (buy Phracon -> refine Weapon & Armor) ---- */
    CHECK(ro_world_goto(&w, "prt_in", 60, 135) == 1 && strcmp(w.map.name, "prt_in") == 0,
          "entered real prt_in smithy");
    int gold_before_vur = p->gold;
    CHECK(talk_real_npc(&w, &ui, "Vurewell") == 1, "opened dialog with real Vurewell material dealer");
    ui_advance_nexts(&ui, &w, 4);
    CHECK(ui_choose_substr(&ui, &w, "Phracon") == 1, "selected 'Phracon - 200 Zeny' from Vurewell");
    ui_advance_nexts(&ui, &w, 4);
    CHECK(ro_vm_state(w.vm) == RO_VM_MENU && ui_choose_substr(&ui, &w, "1") == 1,
          "entered quantity 1 via controller-friendly input() menu");
    ui_finish_dialog(&ui, &w, 6);
    CHECK(ro_inv_count(p, 1010) == 1 && p->gold == gold_before_vur - 200 && ui.mode == RO_UI_NONE,
          "real Vurewell sold 1 Phracon (1010) for 200 Zeny");

    /* Refine equipped Knife (1201) from +0 -> +1 via real Hollgrehenn refinemain */
    int gold_before_refw = p->gold;
    CHECK(talk_real_npc(&w, &ui, "Hollgrehenn") == 1, "opened dialog with real Hollgrehenn armsmith");
    ui_advance_nexts(&ui, &w, 4);
    CHECK(ui_choose_substr(&ui, &w, "Knife") == 1, "selected equipped Knife in Hollgrehenn's slot menu");
    CHECK(dialog_contains(w.vm, "Phracon") && dialog_contains(w.vm, "50 Zeny"),
          "real Hollgrehenn quotes Phracon + 50 Zeny via getequiprefinecost & IT_WEAPON");
    ui_advance_nexts(&ui, &w, 4);
    CHECK(ui_choose_substr(&ui, &w, "Yes") == 1, "confirmed Knife refinement");
    ui_finish_dialog(&ui, &w, 8);
    CHECK(p->refine_weapon == 1 && ro_inv_count(p, 1010) == 0 && p->gold == gold_before_refw - 50,
          "real Hollgrehenn refined Knife to +1 and consumed 1 Phracon + 50 Zeny");

    /* Refine equipped Cotton Shirt (2301) from +0 -> +1 via real Hollgrehenn refinemain */
    int gold_before_refa = p->gold;
    CHECK(talk_real_npc(&w, &ui, "Hollgrehenn") == 1, "re-opened real Hollgrehenn for Armor refinement");
    ui_advance_nexts(&ui, &w, 4);
    CHECK(ui_choose_substr(&ui, &w, "Cotton Shirt") == 1, "selected equipped Cotton Shirt in Hollgrehenn's menu");
    CHECK(dialog_contains(w.vm, "Elunium") && dialog_contains(w.vm, "2000 Zeny"),
          "real Hollgrehenn quotes Elunium + 2000 Zeny via getequiprefinecost & getequiparmorlv");
    ui_advance_nexts(&ui, &w, 4);
    CHECK(ui_choose_substr(&ui, &w, "Yes") == 1, "confirmed Cotton Shirt refinement");
    ui_finish_dialog(&ui, &w, 8);
    CHECK(p->refine_armor == 1 && ro_inv_count(p, 985) == 0 && p->gold == gold_before_refa - 2000,
          "real Hollgrehenn refined Cotton Shirt to +1 and consumed 1 Elunium + 2000 Zeny");

    /* ---- 4. Real Swordman Guild on izlude_in.rnpc (sign-up, hall staff & promotion) ---- */
    CHECK(ro_world_goto(&w, "izlude_in", 74, 30) == 1 && strcmp(w.map.name, "izlude_in") == 0,
          "entered real izlude_in Swordman Guild");
    CHECK(talk_real_npc(&w, &ui, "Swordman#swd_1") == 1, "opened dialog with real Swordman#swd_1");
    ui_advance_nexts(&ui, &w, 4);
    CHECK(ui_choose_substr(&ui, &w, "Job Change") == 1, "selected 'Job Change' at Swordman Guild");
    ui_advance_nexts(&ui, &w, 4);
    CHECK(ui_choose_substr(&ui, &w, "Sign up") == 1, "signed up for Swordman application");
    ui_finish_dialog(&ui, &w, 10);
    CHECK(ro_vm_get_int(w.vm, RO_VS_CHAR, "job_sword_q", 0) == 1,
          "real Swordman#swd_1 registered applicant (job_sword_q == 1)");

    /* Test Hall Staff#swd_1 advances job_sword_q 1 -> 2 (note: job_sword1 trial map is outside 25-map set,
     * so warp falls back safely while preserving job_sword_q = 2). */
    CHECK(talk_real_npc(&w, &ui, "Test Hall Staff#swd_1") == 1, "opened dialog with real Test Hall Staff#swd_1");
    ui_finish_dialog(&ui, &w, 8);
    CHECK(ro_vm_get_int(w.vm, RO_VS_CHAR, "job_sword_q", 0) == 2,
          "real Test Hall Staff#swd_1 advances job_sword_q to 2");

    /* Complete exam flag (job_sword_q = 4, as set by Mae#swd_1_success) and turn in at Swordman#swd_1 */
    ro_vm_set_int(w.vm, RO_VS_CHAR, "job_sword_q", 0, 4);
    CHECK(talk_real_npc(&w, &ui, "Swordman#swd_1") == 1, "returned to Swordman#swd_1 with passed exam (job_sword_q=4)");
    ui_advance_nexts(&ui, &w, 4);
    CHECK(ui_choose_substr(&ui, &w, "Job Change") == 1, "selected 'Job Change' after passing exam");
    ui_finish_dialog(&ui, &w, 10);
    CHECK(p->job_id == RO_JOB_SWORDMAN && p->job_level == 1 &&
          ro_vm_get_int(w.vm, RO_VS_CHAR, "job_sword_q", 0) == 0,
          "real Swordman#swd_1 promotes Novice JLv 10 -> Swordman JLv 1 and clears job_sword_q");

    /* ---- 5. Real Prontera Culvert Quest (Recruiter in prt_in -> warp -> Culvert Guardian in prt_fild05) ---- */
    CHECK(ro_world_goto(&w, "prt_in", 88, 96) == 1 && strcmp(w.map.name, "prt_in") == 0,
          "entered prt_in Culvert Defense office");
    int red_before = ro_inv_count(p, 501);
    CHECK(talk_real_npc(&w, &ui, "Recruiter") == 1, "opened dialog with real Culvert Recruiter");
    ui_advance_nexts(&ui, &w, 4);
    CHECK(ui_choose_substr(&ui, &w, "Volunteer") == 1, "volunteered for Prontera Culvert campaign");
    ui_finish_dialog(&ui, &w, 10);
    int misc_q = ro_vm_get_int(w.vm, RO_VS_CHAR, "misc_quest", 0);
    CHECK((misc_q & 8) != 0 && strcmp(w.map.name, "prt_fild05") == 0 &&
          ro_inv_count(p, 501) == red_before + 3 && ro_inv_count(p, 519) >= 1 && ro_inv_count(p, 502) >= 1,
          "real Recruiter sets MISC_QUEST|8, grants 3 Red Potion + Milk + Orange Potion, and warps to prt_fild05");

    CHECK(talk_real_npc(&w, &ui, "Culvert Guardian") == 1, "talked to real Culvert Guardian on prt_fild05");
    CHECK(dialog_contains(w.vm, "volunteers"), "real Culvert Guardian recognizes volunteer status (MISC_QUEST & 8)");
    ui_advance_nexts(&ui, &w, 4);
    CHECK(ui_choose_substr(&ui, &w, "Quit") == 1, "chose 'Quit.' at Culvert Guardian before save/reload");
    ui_finish_dialog(&ui, &w, 4);

    /* ---- 6. Cold v9 Save & Reload across real maps/NPCs ---- */
    CHECK(ro_save(&w, save_path) == 1, "saved full real-quest progression to v9 save");

    static RoWorld wr;
    RoUi uir;
    ro_ui_init(&uir);
    CHECK(ro_load(&wr, save_path, prontera_map) == 1, "cold v9 reload into fresh RoWorld succeeded");
    RoPlayer *pr = RO_PL(&wr);
    CHECK(strcmp(wr.map.name, "prt_fild05") == 0 &&
          pr->job_id == RO_JOB_SWORDMAN && pr->refine_weapon == 1 && pr->refine_armor == 1 &&
          ro_storage_count(pr, 501) == 1 && ro_inv_count(pr, 2278) == expect_smile &&
          (ro_vm_get_int(wr.vm, RO_VS_CHAR, "misc_quest", 0) & 8) != 0,
          "cold v9 reload preserves map, Swordman job, +1 Knife/+1 Shirt, Kafra storage & MISC_QUEST|8");

    CHECK(talk_real_npc(&wr, &uir, "Culvert Guardian") == 1 && dialog_contains(wr.vm, "volunteers"),
          "after cold v9 reload, real Culvert Guardian still recognizes volunteer status");
    ui_advance_nexts(&uir, &wr, 4);
    char sewb1_map[512];
    snprintf(sewb1_map, sizeof sewb1_map, "%s/maps/prt_sewb1.rmap", assets_dir);
    int has_sewb1 = file_exists_nonempty(sewb1_map);
    CHECK(ui_choose_substr(&uir, &wr, "Sure") == 1, "accepted Culvert Guardian entry ('Sure.')");
    ui_finish_dialog(&uir, &wr, 4);
    CHECK(strcmp(wr.map.name, has_sewb1 ? "prt_sewb1" : "prt_fild05") == 0 && uir.mode == RO_UI_NONE,
          "Culvert Guardian handles prt_sewb1 entry cleanly (warps if map present, safe stay on 25-map set)");

    remove(save_path);
    ro_world_free(&wr);
    ro_world_free(&w);
    printf("QUESTS (real .rnpc): %d/%d checks passed\n", checks - fails, checks);
    return fails ? 1 : 0;
}

int main(int argc, char **argv) {
    if (argc == 3 && strcmp(argv[1], "--real") == 0)
        return run_real_quests(argv[2]);
    if (argc != 2) { fprintf(stderr, "usage: %s <fixture/conv/maps/town.rmap> | --real <assets_dir>\n", argv[0]); return 2; }
    /* Load fixture db/ alongside maps/ so Phracon (1010) and Poring drops (909) are known */
    char db_dir[512];
    snprintf(db_dir, sizeof db_dir, "%s", argv[1]);
    char *slash = strstr(db_dir, "/maps/");
    if (slash) { strcpy(slash, "/db"); ro_db_load(db_dir); }
    static RoWorld w;
    CHECK(ro_world_new(&w, argv[1]) == 1 && w.vm != NULL, "quest fixture town loads with compiled .rnpc");
    CHECK(w.map.n_npcs == 6 && npc_named(&w, "Kafra Employee") >= 0 && npc_named(&w, "Innkeeper") >= 0 &&
          npc_named(&w, "Hollgrehenn") >= 0 && npc_named(&w, "Swordman Master") >= 0 &&
          npc_named(&w, "Prontera Buffer") >= 0 && npc_named(&w, "Culvert Recruiter") >= 0,
          "all 6 pre-renewal service/quest NPCs placed on town map");

    RoUi ui;
    ro_ui_init(&ui);
    RoPlayer *p = RO_PL(&w);
    p->gold = 10000;
    p->job_level = 10; /* Novice JLv 10 ready for Swordman trial */
    ro_inv_add(p, 501, 3);  /* 3 Red Potions for Kafra storage test */
    ro_inv_add(p, 1010, 2); /* 2 Phracons for Hollgrehenn refine */
    ro_inv_add(p, 1201, 1); /* Knife to equip & refine */
    CHECK(ro_equip_item(&w, 1201) == 1 && p->equip_weapon == 1201, "equipped Knife (1201) for refinement");

    /* ---------------- 1. Kafra Employee: Save, openstorage -> RO_UI_STORAGE, Teleport ---------------- */
    talk_to(&w, &ui, "Kafra Employee");
    CHECK(ui.mode == RO_UI_TALK && ro_vm_state(w.vm) == RO_VM_NEXT, "Kafra greeting opens RO_UI_TALK");
    ui_press_a(&ui, &w); /* Next -> menu */
    CHECK(ro_vm_state(w.vm) == RO_VM_MENU && ro_vm_choices(w.vm) == 4, "Kafra shows 4-option service menu");
    ui_press_a(&ui, &w); /* Choice 1: Save */
    CHECK(ro_vm_state(w.vm) == RO_VM_CLOSE && strcmp(w.save_map, "town") == 0 && w.save_x == 6,
          "Kafra Save updates savepoint (town 6,10)");
    ui_press_a(&ui, &w); /* Close */
    CHECK(ui.mode == RO_UI_NONE && !w.paused, "Kafra dialog closes cleanly");

    /* Kafra -> Use Storage (choice 2): close2 -> openstorage -> automatic RO_UI_STORAGE transition */
    talk_to(&w, &ui, "Kafra Employee");
    ui_press_a(&ui, &w);          /* Next -> menu */
    ui_press_down(&ui, &w, 1);    /* highlight Use Storage */
    ui_press_a(&ui, &w);          /* select Use Storage -> close2 */
    CHECK(ui.mode == RO_UI_TALK && ro_vm_state(w.vm) == RO_VM_CLOSE, "Kafra Storage shows close2 prompt");
    ui_press_a(&ui, &w);          /* press A on close2 -> openstorage runs -> UI opens RO_UI_STORAGE */
    CHECK(ui.mode == RO_UI_STORAGE && w.paused, "openstorage transitions UI directly into RO_UI_STORAGE");
    ui_press_a(&ui, &w);          /* deposit 1 Red Potion (first inventory item) into storage */
    CHECK(ro_storage_count(p, 501) == 1 && ro_inv_count(p, 501) == 2,
          "deposited 1 Red Potion into Kafra Storage via script-opened UI");
    ui_press_b(&ui, &w);          /* close storage */
    CHECK(ui.mode == RO_UI_NONE && !w.paused, "closing Kafra Storage returns to world");

    /* ---------------- 2. Innkeeper: heal 0,0 + Zeny deduction ---------------- */
    p->hp = 15;
    p->sp = 3;
    int gold_before_inn = p->gold;
    talk_to(&w, &ui, "Innkeeper");
    ui_press_a(&ui, &w); /* Next -> menu */
    ui_press_a(&ui, &w); /* Choice 1: Rest - 5000 Zeny */
    CHECK(p->hp == p->max_hp && p->sp == p->max_sp && p->gold == gold_before_inn - 5000,
          "Innkeeper heal 0,0 restores full HP/SP and deducts 5000 Zeny");
    ui_press_a(&ui, &w); /* Close */

    /* ---------------- 3. Hollgrehenn Refiner: getequip* + successrefitem ---------------- */
    int atk_before = p->atk;
    talk_to(&w, &ui, "Hollgrehenn");
    CHECK(ro_vm_state(w.vm) == RO_VM_NEXT && ro_vm_lines(w.vm) >= 2 &&
          strstr(ro_vm_line(w.vm, 1), "Knife +0 Lv1 rate 100% ore 200") != NULL,
          "Hollgrehenn reads getequipname/refinerycnt/weaponlv/percentrefinery/getiteminfo accurately");
    ui_press_a(&ui, &w); /* Next -> menu */
    ui_press_a(&ui, &w); /* Choice 1: Refine Weapon */
    CHECK(p->refine_weapon == 1 && ro_inv_count(p, 1010) == 1 && p->gold == gold_before_inn - 5050 &&
          strstr(ro_vm_line(w.vm, 0), "+1") != NULL,
          "Hollgrehenn successrefitem refines Knife to +1, consumes 1 Phracon + 50 z");
    CHECK(p->atk >= atk_before, "refined weapon preserves/recalculates stats cleanly");
    ui_press_a(&ui, &w); /* Close */

    /* ---------------- 4. Swordman Master: Job-Change + Hunting Quest chain ---------------- */
    talk_to(&w, &ui, "Swordman Master");
    CHECK(ro_vm_state(w.vm) == RO_VM_NEXT &&
          strstr(ro_vm_line(w.vm, 1), "hunt a Poring") != NULL,
          "Swordman Master passes SkillPoint, getskilllv, and mount/cart guards and offers trial");
    ui_press_a(&ui, &w); /* Next -> menu */
    ui_press_a(&ui, &w); /* Accept Trial -> setquest 1001 */
    CHECK(ro_vm_get_int(w.vm, RO_VS_CHAR, "__quest", 1001) == 1, "setquest 1001 marks quest active");
    ui_press_a(&ui, &w); /* Close */

    /* Talking again BEFORE killing a monster must fail checkquest(1001, HUNTING) == 2 */
    talk_to(&w, &ui, "Swordman Master");
    CHECK(ro_vm_state(w.vm) == RO_VM_CLOSE &&
          strstr(ro_vm_line(w.vm, 1), "not defeated a monster") != NULL,
          "checkquest(1001, HUNTING) rejects turn-in before killing a monster");
    ui_press_a(&ui, &w); /* Close */

    /* Use Kafra Teleport Service (choice 3) to warp to field */
    int gold_before_tp = p->gold;
    talk_to(&w, &ui, "Kafra Employee");
    ui_press_a(&ui, &w);          /* Next -> menu */
    ui_press_down(&ui, &w, 2);    /* highlight Teleport to Field */
    ui_press_a(&ui, &w);          /* select -> close2 */
    ui_press_a(&ui, &w);          /* press A -> warp "field", 6, 12 */
    CHECK(strcmp(w.map.name, "field") == 0 && p->gold == gold_before_tp - 600,
          "Kafra Teleport deducts 600 z and warps player to field");
    CHECK(w.n_mons == 1, "field spawns Poring for hunting quest");

    /* Kill Poring in real combat and pick up Jellopy */
    int kills_before = w.kills;
    CHECK(kill_nearest_poring(&w) && w.kills == kills_before + 1 && ro_inv_count(p, 909) >= 1,
          "defeated Poring in combat (+1 kill) and looted Jellopy (909)");

    /* Return to town via map warp and test v9 save + cold reload mid-quest */
    CHECK(ro_world_goto(&w, "town", 18, MAP_H - 1 - 10) == 1 && strcmp(w.map.name, "town") == 0,
          "returned to town after hunt");
    CHECK(ro_save(&w, "quests_e2e.sav") == 1, "saved v9 state mid-quest with Kafra storage + +1 Knife + kill credit");

    static RoWorld w2;
    CHECK(ro_load(&w2, "quests_e2e.sav", argv[1]) == 1, "cold reload of v9 save succeeded");
    CHECK(RO_PL(&w2)->refine_weapon == 1 && ro_storage_count(RO_PL(&w2), 501) == 1 &&
          w2.kills == kills_before + 1 && ro_inv_count(RO_PL(&w2), 909) >= 1 &&
          ro_vm_get_int(w2.vm, RO_VS_CHAR, "__quest", 1001) == 1,
          "cold reload preserves +1 Knife, Kafra storage, kills, Jellopy, and active quest 1001");

    /* Turn in hunting quest + Job Change to Swordman on reloaded world */
    ro_ui_init(&ui);
    talk_to(&w2, &ui, "Swordman Master");
    CHECK(ro_vm_state(w2.vm) == RO_VM_CLOSE &&
          strstr(ro_vm_line(w2.vm, 1), "now a Swordman") != NULL,
          "after reload, checkquest(1001, HUNTING) == 2 completes quest and runs jobchange");
    CHECK(RO_PL(&w2)->job_id == RO_JOB_SWORDMAN && ro_inv_count(RO_PL(&w2), 909) == 0 &&
          ro_vm_get_int(w2.vm, RO_VS_CHAR, "__quest", 1001) == 2,
          "player is now Swordman, Jellopy consumed, quest 1001 marked complete (2)");
    ui_press_a(&ui, &w2); /* Close */

    /* Verify failedrefitem breaks weapon cleanly */
    talk_to(&w2, &ui, "Hollgrehenn");
    ui_press_a(&ui, &w2);       /* Next -> menu */
    ui_press_down(&ui, &w2, 1); /* Force Break Test */
    ui_press_a(&ui, &w2);       /* failedrefitem EQI_HAND_R */
    CHECK(RO_PL(&w2)->equip_weapon == 0 && RO_PL(&w2)->refine_weapon == 0,
          "Hollgrehenn failedrefitem destroys weapon and resets refine to 0");
    ui_press_a(&ui, &w2); /* Close */

    /* Final save + cold reload confirming completed quest & Swordman job persist */
    CHECK(ro_save(&w2, "quests_e2e.sav") == 1, "saved post-completion v9 state");
    static RoWorld w3;
    CHECK(ro_load(&w3, "quests_e2e.sav", argv[1]) == 1, "reloaded post-completion v9 save");
    CHECK(RO_PL(&w3)->job_id == RO_JOB_SWORDMAN && ro_vm_get_int(w3.vm, RO_VS_CHAR, "__quest", 1001) == 2,
          "completed quest 1001 and Swordman job persist across restart");

    ro_ui_init(&ui);
    talk_to(&w3, &ui, "Swordman Master");
    CHECK(ro_vm_state(w3.vm) == RO_VM_CLOSE &&
          strstr(ro_vm_line(w3.vm, 1), "Welcome back, Swordman") != NULL,
          "Swordman Master recognizes completed quest & Swordman class after restart");
    ui_press_a(&ui, &w3);

    /* ---------------- 5. Prontera Buffer & Stylist: sc_start/sc_end/itemskill/setlook/getitem2/strcharinfo(3) */
    RoPlayer *p3 = RO_PL(&w3);
    p3->status_poison_t = 200;
    int pot0 = ro_inv_count(p3, 501);
    talk_to(&w3, &ui, "Prontera Buffer");
    CHECK(ro_vm_state(w3.vm) == RO_VM_CLOSE &&
          strstr(ro_vm_line(w3.vm, 1), "Map: town") != NULL &&
          strstr(ro_vm_line(w3.vm, 2), "Look 3/2") != NULL,
          "Prontera Buffer reports strcharinfo(3)=town and setlook/getlook 3/2");
    CHECK(p3->status_poison_t == 0 && p3->blessing_t > 0 && p3->blessing_lv == 10 &&
          p3->inc_agi_t > 0 && p3->inc_agi_lv == 10 && p3->assumptio_t > 0,
          "sc_end clears Poison; sc_start applies Blessing/IncAGI; itemskill applies Assumptio");
    CHECK(p3->body_pal == 3 && p3->head_pal == 2 && ro_inv_count(p3, 501) == pot0 + 1,
          "setlook updated palettes (3/2) and getitem2(+2)/delitem2(-1) netted +1 Red Potion");
    ui_press_a(&ui, &w3);

    /* ---------------- 6. Culvert Recruiter: dynamic `monster` spawn, real combat, `mobcount` & quest 2001 */
    talk_to(&w3, &ui, "Culvert Recruiter");
    CHECK(ro_vm_state(w3.vm) == RO_VM_CLOSE && ro_count_quest_mobs(&w3) == 1 &&
          strstr(ro_vm_line(w3.vm, 1), "Remaining: 1") != NULL,
          "Culvert Recruiter spawns dynamic quest Poring via `monster` (mobcount=1)");
    ui_press_a(&ui, &w3);

    talk_to(&w3, &ui, "Culvert Recruiter");
    CHECK(strstr(ro_vm_line(w3.vm, 1), "still alive") != NULL,
          "Culvert Recruiter blocks completion while spawned monster lives");
    ui_press_a(&ui, &w3);

    CHECK(kill_nearest_poring(&w3) == 1 && ro_count_quest_mobs(&w3) == 0,
          "defeated dynamically spawned Culvert Poring in real combat (mobcount=0)");

    talk_to(&w3, &ui, "Culvert Recruiter");
    CHECK(ro_vm_state(w3.vm) == RO_VM_CLOSE &&
          strstr(ro_vm_line(w3.vm, 1), "Culvert unlocked") != NULL &&
          ro_vm_get_int(w3.vm, RO_VS_CHAR, "__quest", 2001) == 2,
          "Culvert Recruiter completes quest 2001 after spawned monster defeated");
    ui_press_a(&ui, &w3);

    /* Confirm Culvert quest 2001 persists cleanly across v9 save/reload even after dynamic spawn */
    CHECK(ro_save(&w3, "quests_e2e.sav") == 1, "saved v9 state after Culvert trial");
    static RoWorld w4;
    CHECK(ro_load(&w4, "quests_e2e.sav", argv[1]) == 1 &&
          ro_vm_get_int(w4.vm, RO_VS_CHAR, "__quest", 2001) == 2,
          "Culvert quest 2001 persists across cold v9 reload cleanly");
    ro_world_free(&w4);

    remove("quests_e2e.sav");
    ro_world_free(&w3);
    ro_world_free(&w2);
    ro_world_free(&w);
    printf("QUESTS: %d/%d checks passed\n", checks - fails, checks);
    return fails ? 1 : 0;
}
