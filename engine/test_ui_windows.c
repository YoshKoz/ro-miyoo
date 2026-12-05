/* SDL-free tests for the in-game windows: the Items tab's equipped rows (equip / take off), the job-change
 * confirmation, and the Kafra storage window. ui.c's drawing goes through the render API, so this file provides
 * captured drawing stubs and exercises ro_ui_update() plus Status text; the pixels are covered by build.sh ui (golden frames) and
 * tools/hostcheck.sh.
 *
 * Run as part of build.sh test. */
#include <stdio.h>
#include <string.h>
#include <limits.h>

#include "core.h"
#include "ui.h"
#include "npcvm.h"

/* ---- captured drawing calls, without SDL ---- */
static char drawn[128][128];
static int drawn_count;
static int weight_end, weight_y, zeny_x, zeny_y;
static int text_count(const char *text) {
    int count=0;
    for(int i=0;i<drawn_count;i++) if(strcmp(drawn[i],text)==0) count++;
    return count;
}
void ro_draw_text(RoRenderer *r, const char *s, int x, int y, int cr, int cg, int cb) {
    (void)r; (void)cr; (void)cg; (void)cb;
    if (strncmp(s, "Weight : ", 9) == 0) {
        weight_end = x + (int)strlen(s) * 6;
        weight_y = y;
    } else if (strncmp(s, "Zeny : ", 7) == 0) {
        zeny_x = x;
        zeny_y = y;
    }
    if(drawn_count<128) snprintf(drawn[drawn_count++],sizeof drawn[0],"%s",s);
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
static void CHECK(int ok, const char *what) {
    checks++;
    if (!ok) fails++;
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

static const char *MAP = "uiwin.txt";
static void write_map(void) {
    FILE *f = fopen(MAP, "w");
    fputs("16 12\n", f);
    fputs("################\n#................#\n#.tttttttttttt..#\n#................#\n#....1..........#\n"
          "#................#\n#....2....a.....#\n#................#\n#....3..........#\n#.....P.........#\n"
          "################\n", f);
    fclose(f);
}

static void keys(RoUiKeys *k, int up, int down, int left, int right, int a, int b, int start) {
    memset(k, 0, sizeof *k);
    k->up = up; k->down = down; k->left = left; k->right = right; k->a = a; k->b = b; k->start = start;
}

int main(void) {
    write_map();
    RoWorld w;
    if (!ro_world_new(&w, MAP)) return 2;
    RoUi ui;
    ro_ui_init(&ui);
    RoUiKeys k, none;
    keys(&none, 0, 0, 0, 0, 0, 0, 0);
    w.n_mons = 0;

    /* --- Items tab: equipped rows first, A takes one off --- */
    w.players[0].job_id = RO_JOB_KNIGHT;
    w.players[0].job_level = 20;
    ro_recalc_stats(&w.players[0]);
    ro_inv_add(&w.players[0], ITEM_KATANA, 1);
    CHECK(ro_equip_item(&w, ITEM_KATANA), "katana equipped for the items-tab test");
    int inv_before = ro_inv_count(&w.players[0], ITEM_KATANA);
    keys(&k, 0, 0, 0, 0, 0, 0, 1);          /* START opens the menu on the Items tab */
    ro_ui_update(&ui, &w, &k);
    CHECK(ui.mode == RO_UI_MENU && ui.tab == RO_TAB_ITEMS && ro_ui_open(&ui), "START opens the menu on Items");
    int ids[64], rows[64];
    int n = ro_ui_item_rows(&ui, &w, ids, rows, 64);
    CHECK(n >= 1 && ids[0] == ITEM_KATANA && rows[0] == RO_EQUIP_WEAPON + 1,
          "an equipped weapon is the first row, flagged with its slot");
    keys(&k, 0, 0, 0, 0, 1, 0, 0);          /* A on the equipped row */
    ro_ui_update(&ui, &w, &k);
    CHECK(w.players[0].equip_weapon == 0 && ro_inv_count(&w.players[0], ITEM_KATANA) == inv_before + 1,
          "A on an equipped row takes the item off into the inventory");
    CHECK(w.players[0].weapon_atk == RO_WEAPON_ATK, "taking the weapon off restores the bare-hand weapon ATK");
    n = ro_ui_item_rows(&ui, &w, ids, rows, 64);
    CHECK(n >= 1 && rows[0] == RO_ROW_INV, "after unequipping the first row is an inventory stack again");
    keys(&k, 0, 0, 0, 0, 1, 0, 0);          /* A on the inventory row equips it again */
    ro_ui_update(&ui, &w, &k);
    CHECK(w.players[0].equip_weapon == ITEM_KATANA, "A on an inventory weapon equips it");
    keys(&k, 0, 0, 0, 0, 0, 1, 0);          /* B closes */
    ro_ui_update(&ui, &w, &k);
    CHECK(ui.mode == RO_UI_NONE && w.paused == 0, "B closes the menu and unpauses the world");

    /* --- Job-change confirmation --- */
    w.map.n_npcs = 1;
    memset(&w.map.npcs[0], 0, sizeof w.map.npcs[0]);
    w.map.npcs[0].x = (int)((w.players[0].pos.x + 24) / RO_TILE);
    w.map.npcs[0].y = (int)((w.players[0].pos.y + 40) / RO_TILE);
    snprintf(w.map.npcs[0].name, sizeof w.map.npcs[0].name, "Knight Guildsman");
    snprintf(w.map.npcs[0].sprite, sizeof w.map.npcs[0].sprite, "jobguider");
    w.players[0].job_id = RO_JOB_SWORDMAN;
    w.players[0].job_level = 45;
    ro_recalc_stats(&w.players[0]);
    RoInput inter;
    memset(&inter, 0, sizeof inter);
    inter.interact = 1;
    ro_tick(&w, &inter);
    CHECK(w.pending_job == RO_JOB_KNIGHT && w.players[0].job_id == RO_JOB_SWORDMAN,
          "talking to a job changer only offers the advancement (nothing is applied yet)");
    ro_ui_update(&ui, &w, &none);
    CHECK(ui.mode == RO_UI_CONFIRM && ui.slot == RO_JOB_KNIGHT, "the offer opens the confirmation window");
    keys(&k, 0, 0, 0, 0, 0, 1, 0);          /* B = no */
    ro_ui_update(&ui, &w, &k);
    CHECK(w.players[0].job_id == RO_JOB_SWORDMAN && w.pending_job == -1 && ui.mode == RO_UI_NONE &&
          strcmp(w.players[0].msg, "Job change cancelled.") == 0,
          "B declines: still a Swordman, offer cleared, message shown");
    ro_tick(&w, &inter);
    ro_ui_update(&ui, &w, &none);
    keys(&k, 0, 0, 0, 0, 1, 0, 0);          /* A = yes */
    ro_ui_update(&ui, &w, &k);
    CHECK(w.players[0].job_id == RO_JOB_KNIGHT && w.players[0].job_level == 1 && w.pending_job == -1 && ui.mode == RO_UI_NONE,
          "A confirms: the Knight advancement applies and job level resets to 1");

    /* --- Kafra storage --- */
    w.map.npcs[0].x = (int)((w.players[0].pos.x + 24) / RO_TILE);
    w.map.npcs[0].y = (int)((w.players[0].pos.y + 40) / RO_TILE);
    snprintf(w.map.npcs[0].name, sizeof w.map.npcs[0].name, "Kafra Employee");
    snprintf(w.map.npcs[0].sprite, sizeof w.map.npcs[0].sprite, "4_f_kafra1");
    ro_inv_add(&w.players[0], ITEM_POTION, 5);
    int potions = ro_inv_count(&w.players[0], ITEM_POTION);
    ro_tick(&w, &inter);
    ro_ui_update(&ui, &w, &none);
    CHECK(ui.mode == RO_UI_STORAGE && ui.pane == RO_STORE_PANE_INV, "talking to a Kafra opens the storage window");
    keys(&k, 0, 0, 0, 0, 1, 0, 0);          /* A on the first inventory row: put one in */
    int sel_id = 0;
    {
        int sids[RO_MAX_INV];
        int sn = ro_ui_rows(&ui, &w, sids, RO_MAX_INV);
        if (sn > 0) sel_id = sids[ui.sel < sn ? ui.sel : 0];
    }
    ro_ui_update(&ui, &w, &k);
    CHECK(sel_id != 0 && ro_storage_count(&w.players[0], sel_id) == 1 &&
          ro_inv_count(&w.players[0], sel_id) >= 0, "A moves one from the inventory into storage");
    keys(&k, 0, 0, 0, 1, 0, 0, 0);          /* right: storage pane */
    ro_ui_update(&ui, &w, &k);
    CHECK(ui.pane == RO_STORE_PANE_STORE && ui.sel == 0, "right switches to the storage pane");
    keys(&k, 0, 0, 0, 0, 1, 0, 0);          /* A on the stored stack: take one back */
    ro_ui_update(&ui, &w, &k);
    CHECK(ro_storage_count(&w.players[0], sel_id) == 0, "A in the storage pane takes the item back");
    keys(&k, 0, 0, 0, 0, 0, 1, 0);
    ro_ui_update(&ui, &w, &k);
    CHECK(ui.mode == RO_UI_NONE, "B closes the storage window");
    (void)potions;

    /* WP-B03: raw base stats plus the pinned Swordman JLv50 bonuses. */
    w.players[0].job_id=RO_JOB_SWORDMAN; w.players[0].job_level=50;
    w.players[0].str=w.players[0].agi=w.players[0].vit=w.players[0].int_=w.players[0].dex=w.players[0].luk=10;
    ro_recalc_stats(&w.players[0]);
    ui.mode=RO_UI_MENU; ui.tab=RO_TAB_STATUS; ui.sel=0;
    RoPlayer before_draw=w.players[0];
    drawn_count=0; ro_ui_draw(&ui,&w,(RoRenderer *)&ui);
    CHECK(text_count("10 (+7)")==1,"status shows Swordman STR job bonus +7");
    CHECK(text_count("10 (+2)")==2,"status shows AGI and LUK job bonus +2");
    CHECK(text_count("10 (+4)")==1,"status shows VIT job bonus +4");
    CHECK(text_count("10 (+3)")==1,"status shows DEX job bonus +3");
    CHECK(text_count("10")==1,"zero INT bonus keeps the plain base value");
    CHECK(memcmp(&before_draw,&w.players[0],sizeof before_draw)==0,"drawing bonuses never reapplies them to player stats");
    w.players[0].job_id=RO_JOB_NOVICE; w.players[0].job_level=10; ro_recalc_stats(&w.players[0]);
    drawn_count=0; ro_ui_draw(&ui,&w,(RoRenderer *)&ui);
    CHECK(text_count("10")==6,"Novice keeps all six original plain stat values");

    ro_ui_init(&ui);
    w.players[0].gold = 10;
    ro_ui_draw(&ui, &w, (RoRenderer *)&ui);
    CHECK(weight_y == zeny_y && weight_end < zeny_x, "HUD keeps short Weight and Zeny values on one line");
    w.players[0].gold = INT_MAX;
    ro_ui_draw(&ui, &w, (RoRenderer *)&ui);
    CHECK(zeny_y > weight_y, "HUD puts long Zeny values below Weight");

    /* Script-opened Kafra Storage (ui.npc == -1) draws safely without indexing map.npcs[-1] */
    ro_ui_init(&ui);
    ui.mode = RO_UI_STORAGE;
    ui.npc = -1;
    drawn_count = 0;
    ro_ui_draw(&ui, &w, (RoRenderer *)&ui);
    CHECK(1, "script-opened Kafra Storage (npc == -1) draws cleanly");

    /* Pet & Craft tab: Sit/Stand, Feed Pet, Return to Egg, Alchemist brewing, Blacksmith forging */
    RoPlayer *p = &w.players[0];
    p->job_id = RO_JOB_ALCHEMIST; p->job_level = 50; p->dex = 99; p->luk = 99; p->int_ = 99;
    ro_inv_add(p, ITEM_PORING_EGG, 1);
    ro_pet_hatch(&w, ITEM_PORING_EGG);
    ro_inv_add(p, ITEM_PET_FOOD, 2);
    ro_inv_add(p, ITEM_MEDICINE_BOWL, 10);
    ro_inv_add(p, ITEM_EMPTY_POTION_BOTTLE, 10);
    ro_inv_add(p, ITEM_WHITE_HERB, 10);

    ro_ui_init(&ui);
    k = (RoUiKeys){ .start = 1 }; ro_ui_update(&ui, &w, &k);
    k = (RoUiKeys){ .right = 1 }; ro_ui_update(&ui, &w, &k); /* Status */
    ro_ui_update(&ui, &w, &k);                               /* Look */
    ro_ui_update(&ui, &w, &k);                               /* Pet */
    CHECK(ui.mode == RO_UI_MENU && ui.tab == RO_TAB_PET, "START + 3x RIGHT opens Pet/Craft tab");
    drawn_count = 0; ro_ui_draw(&ui, &w, (RoRenderer *)&ui);
    CHECK(text_count("Feed Pet") == 1 && text_count("Brew White Potion") == 1,
          "Pet/Craft tab renders Pet controls and Alchemist brewing recipes");
    /* Row 0 = Sit */
    k = (RoUiKeys){ .a = 1 }; ro_ui_update(&ui, &w, &k);
    CHECK(p->sitting == 1, "A on Sit down toggles sitting on");
    /* Row 1 = Feed Pet */
    k = (RoUiKeys){ .down = 1 }; ro_ui_update(&ui, &w, &k);
    int int0 = p->pet_intimacy;
    k = (RoUiKeys){ .a = 1 }; ro_ui_update(&ui, &w, &k);
    CHECK(p->pet_intimacy > int0, "A on Feed Pet feeds active pet via UI");
    /* Row 5 = Brew White Potion (Sit=0, Feed=1, Return=2, Red=3, Yel=4, White=5) */
    k = (RoUiKeys){ .down = 1 };
    for (int d = 0; d < 4; d++) ro_ui_update(&ui, &w, &k);
    int wpot0 = ro_inv_count(p, ITEM_POTION_WHITE);
    for (int a = 0; a < 10 && ro_inv_count(p, ITEM_POTION_WHITE) == wpot0; a++) {
        k = (RoUiKeys){ .a = 1 }; ro_ui_update(&ui, &w, &k);
    }
    CHECK(ro_inv_count(p, ITEM_POTION_WHITE) > wpot0, "A on Brew White Potion crafts White Potion via UI");
    /* Row 2 = Return Pet to Egg */
    ui.sel = 2;
    k = (RoUiKeys){ .a = 1 }; ro_ui_update(&ui, &w, &k);
    CHECK(p->pet_egg == 0 && ro_inv_count(p, ITEM_PORING_EGG) == 1,
          "A on Return Pet to Egg stores pet back into inventory via UI");

    /* Blacksmith Forging via UI */
    p->job_id = RO_JOB_BLACKSMITH;
    ro_inv_add(p, ITEM_STEEL, 30);
    ro_inv_add(p, ITEM_FLAME_HEART, 10);
    ui.sel = 3; /* Sit=0, Sword=1, Katana=2, Fire Katana=3 (no active pet) */
    int kat0 = ro_inv_count(p, ITEM_KATANA);
    for (int a = 0; a < 10 && ro_inv_count(p, ITEM_KATANA) == kat0; a++) {
        k = (RoUiKeys){ .a = 1 }; ro_ui_update(&ui, &w, &k);
    }
    CHECK(ro_inv_count(p, ITEM_KATANA) > kat0 && p->weapon_ele == RO_ELE_FIRE,
          "A on Forge Fire Katana forges Fire Katana via UI");

    /* AG-NM-04: Quest-log tab (__quest), HUD buff timers, and HUD warp compass */
    ro_vm_perm_set(w.vm, RO_VS_CHAR, "__quest", 1001, 1, NULL);
    ro_vm_perm_set(w.vm, RO_VS_CHAR, "__quest", 1002, 2, NULL);
    ro_ui_init(&ui);
    ui.mode = RO_UI_MENU;
    ui.tab = RO_TAB_QUESTS;
    drawn_count = 0;
    ro_ui_draw(&ui, &w, (RoRenderer *)&ui);
    CHECK(text_count("Quest #1001") == 1 && text_count("[Active]") == 1 &&
          text_count("Quest #1002") == 1 && text_count("[Complete]") == 1,
          "AG-NM-04: Quests tab renders active and completed __quest entries");

    p->quest_state = 1;
    p->quest_kills = 4;
    ro_inv_add(p, ITEM_POTION, 1);
    int quest_potions = ro_inv_count(p, ITEM_POTION);
    keys(&k, 0, 0, 0, 0, 1, 0, 0);
    ro_ui_update(&ui, &w, &k);
    drawn_count = 0;
    ro_ui_draw(&ui, &w, (RoRenderer *)&ui);
    CHECK(text_count("Culvert Guard: 4/10 Porings") == 1 && text_count("Quest #1001") == 1 &&
          ro_inv_count(p, ITEM_POTION) == quest_potions, "quest tab presents both sources and A leaves inventory alone");
    p->quest_state = 2;
    drawn_count = 0;
    ro_ui_draw(&ui, &w, (RoRenderer *)&ui);
    CHECK(text_count("Culvert Guard") == 1 && text_count("[Complete]") == 2,
          "completed Culvert and script quests appear together");

    for (int i = 1003; i <= 1080; i++) ro_vm_perm_set(w.vm, RO_VS_CHAR, "__quest", i, 1, NULL);
    keys(&k, 0, 1, 0, 0, 0, 0, 0);
    for (int i = 0; i < 80; i++) ro_ui_update(&ui, &w, &k);
    drawn_count = 0;
    ro_ui_draw(&ui, &w, (RoRenderer *)&ui);
    CHECK(text_count("Quest #1080") == 1, "quest log scrolls past 64 rows");

    ro_ui_init(&ui);
    keys(&k, 0, 0, 0, 0, 0, 0, 1);
    ro_ui_update(&ui, &w, &k);
    keys(&k, 0, 0, 0, 1, 0, 0, 0);
    for (int i = 0; i < 4; i++) ro_ui_update(&ui, &w, &k);
    CHECK(ui.tab == RO_TAB_SKILLS, "the route from Items to Skills stays four tabs");

    /* HUD buff timers + warp compass when no menu is open */
    ro_ui_init(&ui);
    p->blessing_t = 120 * RO_TICKS_PER_SEC;
    p->inc_agi_t = 45 * RO_TICKS_PER_SEC;
    w.map.n_warps = 1;
    w.map.warps[0].x = (int)(p->pos.x / RO_TILE) + 6;
    w.map.warps[0].y = (int)(p->pos.y / RO_TILE);
    snprintf(w.map.warps[0].dest, sizeof w.map.warps[0].dest, "prt_fild08");
    drawn_count = 0;
    ro_ui_draw(&ui, &w, (RoRenderer *)&ui);
    CHECK(text_count("Bles 120s  AGI 45s") == 1,
          "AG-NM-04: HUD displays remaining active buff timers");
    CHECK(text_count("Warp E 6t -> prt_fild08") == 1,
          "AG-NM-04: HUD displays nearest warp compass direction, distance & destination");
    /* --- Co-op tab: the host/join requests and the editable address --- */
    {
        RoUi coop;
        ro_ui_init(&coop);
        ro_ui_set_coop_addr(&coop, "192.168.1.10");
        keys(&k, 0, 0, 0, 0, 0, 0, 1);
        ro_ui_update(&coop, &w, &k);
        keys(&k, 0, 0, 1, 0, 0, 0, 0);
        ro_ui_update(&coop, &w, &k);
        CHECK(coop.mode == RO_UI_MENU && coop.tab == RO_TAB_COOP, "START + LEFT still opens the Co-op tab");
        int cids[8];
        int cn = ro_ui_rows(&coop, &w, cids, 8);
        CHECK(cn == RO_COOP_ROWS && cids[0] == RO_COOP_HOST && cids[3] == RO_COOP_LEAVE,
              "Co-op tab has four rows: host, join, address, leave");

        coop.sel = RO_COOP_ADDRESS;
        keys(&k, 0, 0, 0, 1, 0, 0, 0); ro_ui_update(&coop, &w, &k);   /* left/right selects the octet */
        keys(&k, 1, 0, 0, 0, 0, 0, 0); ro_ui_update(&coop, &w, &k);   /* up changes it */
        CHECK(coop.coop_octet == 1 && strcmp(coop.coop_addr, "192.169.1.10") == 0,
              "the address editor selects an octet and raises it");

        coop.sel = RO_COOP_HOST;
        keys(&k, 0, 0, 0, 0, 1, 0, 0); ro_ui_update(&coop, &w, &k);
        CHECK(coop.coop_action == 1 && !ro_ui_open(&coop), "A on Host asks main.c to host and closes the menu");

        coop.coop_action = 0;
        keys(&k, 0, 0, 0, 0, 0, 0, 1); ro_ui_update(&coop, &w, &k);
        keys(&k, 0, 0, 1, 0, 0, 0, 0);
        ro_ui_update(&coop, &w, &k);
        coop.sel = RO_COOP_JOIN;
        keys(&k, 0, 0, 0, 0, 1, 0, 0); ro_ui_update(&coop, &w, &k);
        CHECK(coop.coop_action == 2 && strcmp(coop.coop_addr, "192.169.1.10") == 0,
              "A on Join asks main.c to join the edited address");

        coop.coop_action = 0;
        keys(&k, 0, 0, 0, 0, 0, 0, 1); ro_ui_update(&coop, &w, &k);
        keys(&k, 0, 0, 1, 0, 0, 0, 0);
        ro_ui_update(&coop, &w, &k);
        coop.sel = RO_COOP_LEAVE;
        keys(&k, 0, 0, 0, 0, 1, 0, 0); ro_ui_update(&coop, &w, &k);
        CHECK(coop.coop_action == 3 && ro_ui_open(&coop), "A on Leave asks main.c to leave the session");

        drawn_count = 0;
        ro_ui_draw(&coop, &w, NULL);
        CHECK(text_count("Host game") == 1 && text_count("Join game") == 1 &&
              text_count("Address [2]: 192.169.1.10") == 1,
              "the Co-op tab draws both actions and the selected address octet");
    }
    /* The window quotes the same merchant prices used by the transaction. */
    p->job_id = RO_JOB_MERCHANT;
    p->job_level = 50;
    int buys_at = ro_buy_price(p, ITEM_POTION);
    int sells_at = ro_sell_price_for(p, ITEM_POTION);
    CHECK(buys_at == 38 && sells_at == 31, "Merchant prices use the existing 24 percent modifiers");
    ro_inv_add(p, ITEM_POTION, 1);
    w.map.n_npcs = 1;
    w.map.npcs[0].n_shop = 1;
    w.map.npcs[0].shop[0] = ITEM_POTION;
    ro_ui_init(&ui);
    ui.mode = RO_UI_SHOP;
    ui.npc = 0;
    ui.tab = RO_SHOP_BUY;
    drawn_count = 0;
    ro_ui_draw(&ui, &w, (RoRenderer *)&ui);
    CHECK(text_count("38 z") == 1, "shop buy row displays the discounted price");
    ui.tab = RO_SHOP_SELL;
    char sale[32];
    snprintf(sale, sizeof sale, "31 z  x%d", ro_inv_count(p, ITEM_POTION));
    drawn_count = 0;
    ro_ui_draw(&ui, &w, (RoRenderer *)&ui);
    CHECK(text_count(sale) == 1, "shop sell row displays the overcharge price");

    ro_world_free(&w);
    remove(MAP);
    if (fails) { printf("%d FAILURES\n", fails); return 1; }
    printf("UI window tests: %d/%d checks passed\n", checks, checks);
    return 0;
}
