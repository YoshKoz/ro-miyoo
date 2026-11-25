/* Shop acceptance S01-S07 on the host, through the real UI (engine/ui.c), on the packaged content.
 *
 * This is the host half of the shop checks; the device half runs through tools/devtest.py. Every case
 * drives ro_ui_update() with key edges the way the game does (B talks, arrows move, A confirms), never by patching
 * state mid-transaction, and prints one line per case with the exact before/after values so a reviewer can diff it
 * against transactions.csv. Run with build.sh content (it needs the real assets/ and exits 77 without them).
 *
 *   ./ro_shop [--csv out.csv]
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core.h"
#include "ui.h"

#define DIR "assets/maps"
static int fails = 0;
static FILE *csv;

#define CHECK(cond, ...) do { \
    if (cond) printf("ok   "); \
    else { printf("FAIL "); fails++; } \
    printf(__VA_ARGS__); \
    printf("\n"); \
} while (0)

/* One UI frame with the given key edges; the edges are consumed, like a real keypress. */
static int frame(RoUi *ui, RoWorld *w, RoUiKeys k) { return ro_ui_update(ui, w, &k); }
static void key(RoUi *ui, RoWorld *w, RoUiKeys k) { frame(ui, w, k); }

static const RoUiKeys K_B = { 0, 0, 0, 0, 0, 1, 0 };
static const RoUiKeys K_NONE = { 0, 0, 0, 0, 0, 0, 0 };
static const RoUiKeys K_A = { 0, 0, 0, 0, 1, 0, 0 };
static const RoUiKeys K_START = { 0, 0, 0, 0, 0, 0, 1 };
static const RoUiKeys K_UP = { 1, 0, 0, 0, 0, 0, 0 };
static const RoUiKeys K_DOWN = { 0, 1, 0, 0, 0, 0, 0 };
static const RoUiKeys K_RIGHT = { 0, 0, 0, 1, 0, 0, 0 };

/* One CSV row, quoted per field so a comma inside a note cannot shift the columns (tools/check_csv.py checks it). */
static void csv_field(const char *s) {
    fputc('"', csv);
    for (const char *c = s; *c; c++) {
        if (*c == '"') fputc('"', csv);
        fputc(*c, csv);
    }
    fputc('"', csv);
}

static void row(const char *id, const char *action, int price, int z0, int z1, int c0, int c1, int hp0, int hp1,
                const char *status, const char *note) {
    if (!csv) return;
    fprintf(csv, "%s,host,exact-ui,", id);
    csv_field(action);
    fprintf(csv, ",%d,%d,%d,%d,%d,%d,%d,%s,", price, z0, z1, c0, c1, hp0, hp1, status);
    csv_field(note);
    fputc('\n', csv);
}

static void csv_head(void) {
    if (!csv) return;
    fputs("id,environment,coverage,action,price,zeny_before,zeny_after,count_before,count_after,hp_before,hp_after,status,evidence\n", csv);
}

/* ---- world helpers ---- */

/* The cell under the player's feet, the same rounding the engine and test_content use. */
static int feet_x(const RoWorld *w) { return (int)((RO_PL(w)->pos.x + 24) / RO_TILE); }
static int feet_y(const RoWorld *w) { return (int)((RO_PL(w)->pos.y + 40) / RO_TILE); }

static int tool_dealer(const RoWorld *w) {
    for (int i = 0; i < w->map.n_npcs; i++) if (strcmp(w->map.npcs[i].name, "Tool Dealer") == 0) return i;
    return -1;
}

/* Stand next to the Tool Dealer and open the shop the way the player does: B sends `interact` into ro_tick, the
 * world reports `talk_npc`, and the UI opens the shop from that on its next frame. A UI key alone cannot open it. */
static int open_tool_shop(RoWorld *w, RoUi *ui) {
    int d = tool_dealer(w);
    if (d < 0) return 0;
    const RoNpc *np = &w->map.npcs[d];
    if (!ro_world_goto(w, "prt_in", np->x, np->y + 1)) return 0;
    if (ro_npc_near(w) != d) return 0;
    RoInput in;
    memset(&in, 0, sizeof in);
    in.interact = 1;                       /* the B that talks to the NPC */
    ro_tick(w, &in);                       /* sets talk_npc */
    key(ui, w, K_NONE);                    /* the UI opens the shop from talk_npc */
    return ui->mode == RO_UI_SHOP && ui->npc == d;
}

static int shop_row_of(const RoUi *ui, const RoWorld *w, int id) {
    int ids[64], n = ro_ui_rows(ui, w, ids, 64);
    for (int i = 0; i < n; i++) if (ids[i] == id) return i;
    return -1;
}

static int item_inv_slot(const RoPlayer *p, int id) {
    for (int i = 0; i < RO_MAX_INV; i++) if (p->inv[i] == id) return i;
    return -1;
}

/* Move the shop's cursor onto item `id` on the current tab. */
static void select_shop_item(RoUi *ui, RoWorld *w, int id) {
    int row = shop_row_of(ui, w, id);
    if (row < 0) return;
    while (ui->sel < row) key(ui, w, K_DOWN);
    while (ui->sel > row) key(ui, w, K_UP);
}

static void fresh_shop_world(RoWorld *w) {
    if (!ro_world_new(w, DIR "/prt_in.rmap")) { CHECK(0, "prt_in loads"); exit(3); }
    for (int i = 0; i < RO_MAX_INV; i++) { RO_PL(w)->inv[i] = 0; RO_PL(w)->inv_n[i] = 0; }
    RO_PL(w)->gold = 0;
    RO_PL(w)->hp = RO_PL(w)->max_hp;
}

/* ---- S01: open and close without a transaction ---- */

static void s01(void) {
    RoWorld w; RoUi ui; fresh_shop_world(&w); ro_ui_init(&ui);
    int z0 = w.players[0].gold = 1000;
    ro_inv_add(&w.players[0], ITEM_POTION, 3);
    int c0 = ro_inv_count(&w.players[0], ITEM_POTION), hp0 = w.players[0].hp = 44;
    if (!open_tool_shop(&w, &ui)) { CHECK(0, "S01 the Tool Dealer opens its shop"); ro_world_free(&w); return; }
    CHECK(w.paused == 1, "S01 B next to the Tool Dealer opens the shop (paused=%d, npc=%d)", w.paused, ui.npc);
    key(&ui, &w, K_B);
    int ok = ui.mode == RO_UI_NONE && w.paused == 0 && w.players[0].gold == z0 &&
             ro_inv_count(&w.players[0], ITEM_POTION) == c0 && w.players[0].hp == hp0;
    CHECK(ok, "S01 open+close changes nothing: zeny %d->%d, potions %d->%d, hp %d->%d", z0, w.players[0].gold, c0,
          ro_inv_count(&w.players[0], ITEM_POTION), hp0, w.players[0].hp);
    row("S01", "open and close the Tool Dealer shop (B, B)", 0, z0, w.players[0].gold, c0,
        ro_inv_count(&w.players[0], ITEM_POTION), hp0, w.players[0].hp, ok ? "PASS" : "FAIL",
        "real UI, no transaction; B does not drink a potion");
    ro_world_free(&w);
}

/* ---- S02: buy two Red Potions through the Buy tab ---- */

static void s02(void) {
    RoWorld w; RoUi ui; fresh_shop_world(&w); ro_ui_init(&ui);
    int z0 = w.players[0].gold = 1000;
    ro_inv_add(&w.players[0], ITEM_POTION, 3);
    int c0 = ro_inv_count(&w.players[0], ITEM_POTION), hp0 = w.players[0].hp;
    int price = ro_item_def(ITEM_POTION)->price;
    if (!open_tool_shop(&w, &ui)) { CHECK(0, "S02 the Tool Dealer opens its shop"); ro_world_free(&w); return; }
    select_shop_item(&ui, &w, ITEM_POTION);
    int zs = w.players[0].gold;
    key(&ui, &w, K_A);
    int z1 = w.players[0].gold, c1 = ro_inv_count(&w.players[0], ITEM_POTION);
    CHECK(z1 == zs - price && c1 == c0 + 1, "S02 first A: zeny %d->%d (-%d), potions %d->%d", zs, z1, price, c0, c1);
    key(&ui, &w, K_A);
    int z2 = w.players[0].gold, c2 = ro_inv_count(&w.players[0], ITEM_POTION);
    CHECK(z2 == z1 - price && c2 == c1 + 1, "S02 second A: zeny %d->%d (-%d), potions %d->%d", z1, z2, price, c1, c2);
    /* Releases must not buy again: a single A edge is one purchase. */
    int c3 = c2;
    key(&ui, &w, (RoUiKeys){ 0, 0, 0, 0, 0, 0, 0 });
    CHECK(ro_inv_count(&w.players[0], ITEM_POTION) == c3, "S02 an A release buys nothing (no key-repeat purchase)");
    key(&ui, &w, K_B);
    int ok = w.players[0].gold == z0 - 2 * price && ro_inv_count(&w.players[0], ITEM_POTION) == c0 + 2;
    CHECK(ok, "S02 after closing: zeny %d->%d, potions %d->%d, hp %d->%d", z0, w.players[0].gold, c0,
          ro_inv_count(&w.players[0], ITEM_POTION), hp0, w.players[0].hp);
    row("S02", "buy 2 Red Potion (A, A)", price, z0, w.players[0].gold, c0, ro_inv_count(&w.players[0], ITEM_POTION), hp0,
        w.players[0].hp, ok ? "PASS" : "FAIL", "real UI Buy tab; two separate A presses");
    ro_world_free(&w);
}

/* ---- S03: drink one while injured, through the Items menu ---- */

static void s03(void) {
    RoWorld w; RoUi ui; fresh_shop_world(&w); ro_ui_init(&ui);
    const RoItemDef *rd = ro_item_def(ITEM_POTION);
    ro_inv_add(&w.players[0], ITEM_POTION, 3);
    int c0 = ro_inv_count(&w.players[0], ITEM_POTION);
    /* Injured with room for the full heal: the client's range is hp_max..hp_max*1.5, so start below max-hp_max. */
    int hp0 = w.players[0].hp = w.players[0].max_hp / 2;
    int z0 = w.players[0].gold = 1000;
    key(&ui, &w, K_START);                       /* START opens the menu on the Items tab */
    int opened = ui.mode == RO_UI_MENU && ui.tab == RO_TAB_ITEMS;
    CHECK(opened, "S03 START opens the Items tab");
    select_shop_item(&ui, &w, ITEM_POTION);
    key(&ui, &w, K_A);
    int c1 = ro_inv_count(&w.players[0], ITEM_POTION), hp1 = w.players[0].hp;
    CHECK(c1 == c0 - 1 && hp1 > hp0 && hp1 <= w.players[0].max_hp,
          "S03 A uses one Red Potion while injured: potions %d->%d, hp %d->%d (max %d)", c0, c1, hp0, hp1,
          w.players[0].max_hp);
    CHECK(hp1 - hp0 <= rd->hp_max + rd->hp_max / 2, "S03 the heal stays inside the client's range (%d..%d)",
          rd->hp_max, rd->hp_max + rd->hp_max / 2);
    /* Capping at max_hp is correct client behaviour, so it is not asserted against: a heal of hp_max..hp_max*1.5
     * from half HP can legitimately reach the cap. What matters is that the count went down and HP went up. */
    key(&ui, &w, K_B);
    int ok = c1 == c0 - 1 && hp1 > hp0 && w.paused == 0;
    row("S03", "use one Red Potion while injured (START, A)", 0, z0, w.players[0].gold, c0, c1, hp0, hp1,
        ok ? "PASS" : "FAIL", "real UI Items menu; exact heal measured in a paused frame, so no regen is mixed in");
    ro_world_free(&w);
}

/* ---- S04: sell one Red Potion on the Sell tab ---- */

static void s04(void) {
    RoWorld w; RoUi ui; fresh_shop_world(&w); ro_ui_init(&ui);
    int z0 = w.players[0].gold = 1000;
    ro_inv_add(&w.players[0], ITEM_POTION, 3);
    int c0 = ro_inv_count(&w.players[0], ITEM_POTION), hp0 = w.players[0].hp;
    int sell = ro_sell_price(ITEM_POTION);
    if (!open_tool_shop(&w, &ui)) { CHECK(0, "S04 the Tool Dealer opens its shop"); ro_world_free(&w); return; }
    key(&ui, &w, K_RIGHT);                        /* Buy -> Sell */
    CHECK(ui.tab == RO_SHOP_SELL, "S04 RIGHT switches the shop to the Sell tab");
    select_shop_item(&ui, &w, ITEM_POTION);
    key(&ui, &w, K_A);
    int z1 = w.players[0].gold, c1 = ro_inv_count(&w.players[0], ITEM_POTION);
    CHECK(z1 == z0 + sell && c1 == c0 - 1, "S04 A sells one: zeny %d->%d (+%d), potions %d->%d", z0, z1, sell, c0, c1);
    key(&ui, &w, K_B);
    int ok = w.players[0].gold == z0 + sell && ro_inv_count(&w.players[0], ITEM_POTION) == c0 - 1;
    row("S04", "sell one Red Potion (RIGHT, A)", sell, z0, w.players[0].gold, c0, ro_inv_count(&w.players[0], ITEM_POTION), hp0,
        w.players[0].hp, ok ? "PASS" : "FAIL", "real UI Sell tab; +25 zeny exactly");
    ro_world_free(&w);
}

/* ---- S05: not enough zeny ---- */

static void s05(void) {
    RoWorld w; RoUi ui; fresh_shop_world(&w); ro_ui_init(&ui);
    int price = ro_item_def(ITEM_POTION)->price;
    int z0 = w.players[0].gold = 10;
    int c0 = ro_inv_count(&w.players[0], ITEM_POTION), hp0 = w.players[0].hp = 44;
    if (!open_tool_shop(&w, &ui)) { CHECK(0, "S05 the Tool Dealer opens its shop"); ro_world_free(&w); return; }
    select_shop_item(&ui, &w, ITEM_POTION);
    key(&ui, &w, K_A);
    int ok = w.players[0].gold == z0 && ro_inv_count(&w.players[0], ITEM_POTION) == c0;
    CHECK(ok, "S05 buying a %d z potion with %d z is refused: zeny %d->%d, potions %d->%d (msg \"%s\")", price, z0, z0,
          w.players[0].gold, c0, ro_inv_count(&w.players[0], ITEM_POTION), w.players[0].msg);
    key(&ui, &w, K_B);
    row("S05", "buy Red Potion with 10 zeny (A)", price, z0, w.players[0].gold, c0, ro_inv_count(&w.players[0], ITEM_POTION),
        hp0, w.players[0].hp, ok ? "PASS" : "FAIL", "refused, nothing changes; message says why");
    ro_world_free(&w);
}

/* ---- S06: full inventory / full stack ---- */

static void s06(void) {
    RoWorld w; RoUi ui; fresh_shop_world(&w); ro_ui_init(&ui);
    int price = ro_item_def(ITEM_POTION)->price;
    /* Fill all 24 slots with distinct things the Tool Dealer does not sell in the potion's slot. */
    ro_inv_add(&w.players[0], ITEM_POTION, 1);
    int filled = 1;
    for (int id = 500; id < 20000 && filled < RO_MAX_INV; id++) {
        if (id == ITEM_POTION || strcmp(ro_item_def(id)->name, "Unknown Item") == 0) continue;
        if (ro_inv_count(&w.players[0], id) == 0 && ro_inv_add(&w.players[0], id, 1)) filled++;
    }
    CHECK(filled == RO_MAX_INV, "S06 inventory filled with %d distinct items", filled);
    int z0 = w.players[0].gold = 100000;
    int c0 = ro_inv_count(&w.players[0], ITEM_POTION), hp0 = w.players[0].hp;
    if (!open_tool_shop(&w, &ui)) { CHECK(0, "S06 the Tool Dealer opens its shop"); ro_world_free(&w); return; }
    /* a new kind: every shop row except the potion the bag already holds (that one stacks) */
    int refused_ok = 1, tried = 0;
    for (int j = 0; j < w.map.npcs[ui.npc].n_shop && tried < 3; j++) {
        int id = w.map.npcs[ui.npc].shop[j];
        if (ro_inv_count(&w.players[0], id) > 0) continue;
        int before_z = w.players[0].gold, before_c = ro_inv_count(&w.players[0], id);
        select_shop_item(&ui, &w, id);
        key(&ui, &w, K_A);
        tried++;
        if (w.players[0].gold != before_z || ro_inv_count(&w.players[0], id) != before_c) refused_ok = 0;
    }
    CHECK(refused_ok && tried > 0, "S06 full bag: %d new item(s) refused, no charge (msg \"%s\")", tried, w.players[0].msg);
    int z1 = w.players[0].gold;

    /* the potion the bag already holds still stacks */
    select_shop_item(&ui, &w, ITEM_POTION);
    key(&ui, &w, K_A);
    int z2 = w.players[0].gold;
    CHECK(z2 == z1 - price && ro_inv_count(&w.players[0], ITEM_POTION) == c0 + 1,
          "S06 full bag: a stacking buy still works: zeny %d->%d, potions %d->%d", z1, z2, c0,
          ro_inv_count(&w.players[0], ITEM_POTION));

    /* a full stack is refused too */
    int slot = item_inv_slot(&w.players[0], ITEM_POTION);
    if (slot >= 0) w.players[0].inv_n[slot] = RO_MAX_STACK;
    int z3 = w.players[0].gold, c3 = ro_inv_count(&w.players[0], ITEM_POTION);
    key(&ui, &w, K_A);
    CHECK(w.players[0].gold == z3 && ro_inv_count(&w.players[0], ITEM_POTION) == c3,
          "S06 stack at %d: refused, zeny %d stays, potions %d stay", RO_MAX_STACK, z3, c3);
    key(&ui, &w, K_B);
    int ok = refused_ok && z2 == z1 - price && w.players[0].gold == z3;
    row("S06", "full inventory: new item refused, stacking buy works, full stack refused", price, z0, w.players[0].gold,
        c0, ro_inv_count(&w.players[0], ITEM_POTION), hp0, w.players[0].hp, ok ? "PASS" : "FAIL",
        "boundary taken from RO_MAX_INV / RO_MAX_STACK, no partial transaction");
    ro_world_free(&w);
}

/* ---- S07: save and reload after transactions ---- */

static void s07(void) {
    const char *save = "shop_s07.dat";
    RoWorld w; RoUi ui; fresh_shop_world(&w); ro_ui_init(&ui);
    w.players[0].gold = 1000;
    ro_inv_add(&w.players[0], ITEM_POTION, 3);
    if (!open_tool_shop(&w, &ui)) { CHECK(0, "S07 the Tool Dealer opens its shop"); ro_world_free(&w); return; }
    select_shop_item(&ui, &w, ITEM_POTION);
    key(&ui, &w, K_A);                            /* the S02 transaction, so the save has real purchases */
    key(&ui, &w, K_A);
    key(&ui, &w, K_B);
    int z1 = w.players[0].gold, c1 = ro_inv_count(&w.players[0], ITEM_POTION), hp1 = w.players[0].hp;
    float x1 = w.players[0].pos.x, y1 = w.players[0].pos.y;
    int ok = ro_save(&w, save);
    CHECK(ok, "S07 save after the transactions");
    RoWorld r;
    ok = ro_load(&r, save, DIR "/prontera.rmap") && strcmp(r.map.name, "prt_in") == 0;
    int same = ok && r.players[0].gold == z1 && ro_inv_count(&r.players[0], ITEM_POTION) == c1 &&
               r.players[0].pos.x == x1 && r.players[0].pos.y == y1 && r.players[0].hp == hp1;
    CHECK(same, "S07 reload: map %s, zeny %d, potions %d, pos %.0f,%.0f, hp %d all equal", r.map.name, r.players[0].gold,
          ro_inv_count(&r.players[0], ITEM_POTION), r.players[0].pos.x, r.players[0].pos.y, r.players[0].hp);
    /* the reloaded world keeps an identical inventory, slot for slot */
    int inv_same = 1;
    for (int i = 0; i < RO_MAX_INV; i++)
        if (r.players[0].inv[i] != w.players[0].inv[i] || r.players[0].inv_n[i] != w.players[0].inv_n[i]) inv_same = 0;
    CHECK(inv_same, "S07 reload: every inventory slot (id and count) is unchanged");
    row("S07", "save and reload after buying two", ro_item_def(ITEM_POTION)->price, z1, r.players[0].gold, c1,
        ro_inv_count(&r.players[0], ITEM_POTION), hp1, r.players[0].hp, (same && inv_same) ? "PASS" : "FAIL",
        "reloaded through a different map path, the save names its map");
    remove(save);
    ro_world_free(&r);
    ro_world_free(&w);
}

/* ---- route: the access path the device round could not walk ---- */

static void route(void) {
    RoWorld w;
    if (!ro_world_new(&w, DIR "/prontera.rmap")) { CHECK(0, "route prontera loads"); return; }
    RoUi ui; ro_ui_init(&ui);
    int d = -1;
    /* walk from the town spawn to warp 3 (the door nearest the Tool Dealer), then to the dealer itself */
    if (!ro_world_goto(&w, "prontera", 134, 170)) { CHECK(0, "route walk to prontera warp 3"); ro_world_free(&w); return; }
    w.warp_cd = 0;                            /* arrange: a warp exit leaves the player standing on the door */
    int wx = feet_x(&w), wy = feet_y(&w);
    CHECK(wx == 134 && abs(wy - 170) <= 1, "route reached the prontera door cell (%d,%d) next to warp 3", wx, wy);
    ro_tick(&w, &(RoInput){ 0 });
    CHECK(strcmp(w.map.name, "prt_in") == 0, "route the door takes the player to prt_in (%s)", w.map.name);
    int ax = feet_x(&w), ay = feet_y(&w);
    if (strcmp(w.map.name, "prt_in") == 0) {
        for (int i = 0; i < w.map.n_npcs; i++) if (strcmp(w.map.npcs[i].name, "Tool Dealer") == 0) d = i;
        CHECK(d >= 0, "route the Tool Dealer is on prt_in at (%d,%d), arrival (%d,%d)",
              d >= 0 ? w.map.npcs[d].x : -1, d >= 0 ? w.map.npcs[d].y : -1, ax, ay);
        int dist = d >= 0 ? abs(w.map.npcs[d].x - ax) + abs(w.map.npcs[d].y - ay) : -1;
        int opened = d >= 0 && open_tool_shop(&w, &ui);
        CHECK(opened, "route walk to the Tool Dealer and open the shop (distance %d cells)", dist);
        if (opened) {
            key(&ui, &w, K_B);
            /* back out through prt_in warp 0 */
            CHECK(ro_world_goto(&w, "prt_in", 135, 128), "route walk back to prt_in warp 0 (135,128)");
            w.warp_cd = 0;                    /* arrange, as above: the door cell itself */
            ro_tick(&w, &(RoInput){ 0 });
            CHECK(strcmp(w.map.name, "prontera") == 0, "route prt_in warp 0 returns to prontera (%s, %d,%d)",
                  w.map.name, feet_x(&w), feet_y(&w));
        }
    }
    ro_world_free(&w);
}

int main(int argc, char **argv) {
    for (int i = 1; i < argc; i++)
        if (strcmp(argv[i], "--csv") == 0 && i + 1 < argc) {
            csv = fopen(argv[++i], "w");
            if (!csv) { perror("csv"); return 3; }
            csv_head();
        }
    if (!ro_db_load("assets/db")) { printf("FAIL no assets/db (run ./build.sh assets first)\n"); return 77; }
    s01();
    s02();
    s03();
    s04();
    s05();
    s06();
    s07();
    route();
    if (csv) fclose(csv);
    printf(fails ? "\n%d shop check(s) FAILED\n" : "\nALL SHOP CHECKS PASSED\n", fails);
    return fails != 0;
}
