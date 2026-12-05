/* NPC script interpreter, end to end: tools/test_ro_npc.py --fixture writes a test map plus its scripts compiled by
 * tools/ro_npc.py; this test loads that map into a world and talks to the NPCs through the core and the UI.
 *
 *   ./ro_npcvm <fixture>/conv/maps/testmap.rmap      (build.sh test runs it) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core.h"
#include "npcvm.h"
#include "ui.h"

/* ui.c draws through the render API; these stubs keep the test SDL-free (as engine/test_ui_windows.c). */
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
static void CHECK(int ok, const char *what) {
    checks++;
    if (!ok) fails++;
    printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

#define MAP_H 20
#define ROW(ra_y) (MAP_H - 1 - (ra_y))

static int npc_named(const RoWorld *w, const char *name, int nth) {
    for (int i = 0; i < w->map.n_npcs; i++)
        if (strcmp(w->map.npcs[i].name, name) == 0 && nth-- == 0) return i;
    return -1;
}

/* Stand south of map NPC i and press B. */
static void talk(RoWorld *w, int i) {
    RO_PL(w)->pos.x = (float)(w->map.npcs[i].x * RO_TILE);
    RO_PL(w)->pos.y = (float)((w->map.npcs[i].y + 1) * RO_TILE - 40);
    RoInput in = { 0 };
    in.interact = 1;
    ro_tick(w, &in);
}

static int line_is(const RoWorld *w, int i, const char *s) { return strcmp(ro_vm_line(w->vm, i), s) == 0; }

static void clear_item(RoWorld *w, int id) { while (ro_inv_take(RO_PL(w), id)) {} }

int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: %s <testmap.rmap>\n", argv[0]); return 2; }
    static RoWorld w;
    CHECK(ro_world_new(&w, argv[1]) == 1 && w.vm != NULL, "the fixture map loads with an interpreter");

    /* placement: Broken did not compile, Trap is invisible, the duplicate shares Counter's script */
    CHECK(w.map.n_npcs == 6 && npc_named(&w, "Guide", 0) >= 0 && npc_named(&w, "Counter", 1) >= 0 &&
          npc_named(&w, "Gap", 0) >= 0 && npc_named(&w, "Broken", 0) < 0, "6 visible script NPCs placed");
    int g = npc_named(&w, "Guide", 0);
    CHECK(g >= 0 && w.map.npcs[g].x == 5 && w.map.npcs[g].y == ROW(10) && strcmp(w.map.npcs[g].sprite, "4_m_01") == 0,
          "an NPC stands on its rAthena cell (row flipped) with its sprite");
    CHECK(ro_vm_npc_count(w.vm) == 7 && ro_vm_get_int(w.vm, RO_VS_NPC, ".inits", 0) == 1, "OnInit ran once at map load");

    /* Guide: mes + next, a select, items and a permanent variable */
    clear_item(&w, ITEM_POTION);
    talk(&w, g);
    CHECK(ro_vm_state(w.vm) == RO_VM_NEXT && ro_vm_lines(w.vm) == 2 && line_is(&w, 0, "[Guide]") &&
          line_is(&w, 1, "Hello Adventurer."), "talking shows the first page and waits for Next");
    RoUi ui;
    ro_ui_init(&ui);
    RoUiKeys none = { 0 }, a = { 0 }, down = { 0 };
    a.a = 1;
    down.down = 1;
    CHECK(ro_ui_update(&ui, &w, &none) == 1 && ui.mode == RO_UI_TALK && w.paused, "the UI opens the dialog window");
    ro_ui_update(&ui, &w, &a);
    CHECK(ro_vm_state(w.vm) == RO_VM_MENU && ro_vm_choices(w.vm) == 3 && ro_vm_lines(w.vm) == 0 &&
          strcmp(ro_vm_choice(w.vm, 2), "^FF0000Quit^000000") == 0, "A on Next clears the page and shows the choices");
    ro_ui_update(&ui, &w, &a);   /* choice 1: Potion */
    CHECK(ro_vm_state(w.vm) == RO_VM_CLOSE && line_is(&w, 0, "Take two.") && ro_inv_count(&w.players[0], ITEM_POTION) == 2 &&
          ro_vm_get_int(w.vm, RO_VS_CHAR, "guide_count", 0) == 1 && ro_vm_get_int(w.vm, RO_VS_TEMP, "@menu", 0) == 1,
          "choice 1 gives 2 Red Potions, sets guide_count and @menu");
    ro_ui_update(&ui, &w, &a);
    CHECK(ro_vm_state(w.vm) == RO_VM_IDLE && ui.mode == RO_UI_NONE && !w.paused, "Close ends the script and the window");
    talk(&w, g);
    ro_vm_resume(&w, 0);
    ro_vm_resume(&w, 1);
    CHECK(ro_vm_state(w.vm) == RO_VM_CLOSE && line_is(&w, 0, "You have one.") && ro_inv_count(&w.players[0], ITEM_POTION) == 2,
          "the countitem branch: no second gift");
    ro_vm_resume(&w, 0);

    /* choice 2: close2, then the warp happens once the script ends */
    talk(&w, g);
    ro_vm_resume(&w, 0);
    ro_ui_update(&ui, &w, &none);
    ro_ui_update(&ui, &w, &down);
    ro_ui_update(&ui, &w, &a);
    CHECK(ro_vm_state(w.vm) == RO_VM_CLOSE, "close2 shows a Close button");
    ro_ui_update(&ui, &w, &a);
    int px = (int)((w.players[0].pos.x + 24) / RO_TILE), py = (int)((w.players[0].pos.y + 40) / RO_TILE);
    CHECK(ro_vm_state(w.vm) == RO_VM_IDLE && ui.mode == RO_UI_NONE && abs(px - 3) <= 1 && abs(py - ROW(3)) <= 1,
          "after close2 the script warps the player to rAthena 3,3");
    CHECK(w.map.n_npcs == 6 && ro_vm_get_int(w.vm, RO_VS_CHAR, "guide_count", 0) == 1 &&
          ro_vm_get_int(w.vm, RO_VS_NPC, ".inits", 0) == 1,
          "the warp reloads the map's NPCs: permanent variables stay, OnInit ran again on fresh NPC variables");

    /* choice 3 (cancel = B) ends the script without the text after the switch */
    talk(&w, npc_named(&w, "Guide", 0));
    ro_vm_resume(&w, 0);
    ro_vm_resume(&w, 0);
    CHECK(ro_vm_state(w.vm) == RO_VM_IDLE, "cancelling a choice ends the script");

    /* Counter: loops, arrays, a global function, a constant, string building, Zeny as a parameter */
    w.players[0].gold = 150;
    talk(&w, npc_named(&w, "Counter", 0));
    CHECK(ro_vm_state(w.vm) == RO_VM_CLOSE && line_is(&w, 0, "calls 17 4 12") &&
          line_is(&w, 1, "sum 10 size 3 last 30") && line_is(&w, 2, "f 42 c") &&
          line_is(&w, 3, "paid") && w.players[0].gold == 50, "loops, setarray, callfunc, constants and Zeny -= 100");
    ro_vm_resume(&w, 0);
    talk(&w, npc_named(&w, "Counter", 1));
    CHECK(ro_vm_state(w.vm) == RO_VM_CLOSE && ro_vm_lines(w.vm) == 3 && w.players[0].gold == 50,
          "the duplicate runs the same script (.@ variables start empty again)");
    ro_vm_resume(&w, 0);

    /* CopyArrayProbe: overlap-safe numeric and string copies, missing entries and sparse ranges */
    {
        int probe = npc_named(&w, "CopyArrayProbe", 0);
        CHECK(probe >= 0 && ro_vm_start(&w, probe, RO_EV_CLICK) == RO_VM_CLOSE,
              "copyarray fixture reaches its close dialog");
        CHECK(line_is(&w, 0, "num 20 30 idx 2"), "copyarray evaluates a dynamic index once");
        CHECK(line_is(&w, 1, "right 10 10 20 30"), "copyarray right overlap preserves original source values");
        CHECK(line_is(&w, 2, "left 10 20 30 30"), "copyarray left overlap and self copy preserve values");
        CHECK(line_is(&w, 3, "str one two three []") && line_is(&w, 4, "other two three"),
              "copyarray copies strings in both directions and defaults an unset source");
        CHECK(line_is(&w, 5, "unchanged 20 30"), "zero or negative count and negative indices are harmless");
        CHECK(line_is(&w, 6, "edge 61 0 10 2147483647"),
              "copyarray clamps the destination edge and clears a missing source at the index limit");
        CHECK(line_is(&w, 7, "sparse 0 99"), "copyarray handles huge sparse ranges without per-index work");
        ro_vm_resume(&w, 0);
    }

    /* A guild-only command is a documented no-op in the offline game; later dialogue still runs. */
    talk(&w, npc_named(&w, "Gap", 0));
    CHECK(ro_vm_state(w.vm) == RO_VM_CLOSE && ro_vm_lines(w.vm) == 2 && line_is(&w, 0, "before") &&
          line_is(&w, 1, "after"), "guild storage no-op preserves following offline dialogue");
    ro_vm_resume(&w, 0);
    CHECK(ro_vm_state(w.vm) == RO_VM_IDLE, "closing that dialog ends the script");

    /* Trap: OnTouch once per entry into its 3x3 area */
    w.players[0].pos.x = (float)(16 * RO_TILE - 24);
    w.players[0].pos.y = (float)(ROW(10) * RO_TILE + RO_TILE - 40 - 1);
    RoInput none_in = { 0 };
    ro_tick(&w, &none_in);
    CHECK(ro_vm_state(w.vm) == RO_VM_CLOSE && line_is(&w, 0, "trap!"), "walking into the touch area runs OnTouch");
    ro_vm_resume(&w, 0);
    ro_tick(&w, &none_in);
    CHECK(ro_vm_state(w.vm) == RO_VM_IDLE, "standing in the area does not run it again");

    /* permanent variables (quest state) survive save and load; per-NPC and temporary ones do not */
    {
        CHECK(ro_vm_perm_set(w.vm, RO_VS_CHAR, "__quest", 1001, 2, NULL) &&
              ro_vm_perm_set(w.vm, RO_VS_ACCOUNT, "#visits", 0, 7, NULL) &&
              ro_vm_perm_set(w.vm, RO_VS_GLOBAL, "$motd$", 0, 0, "hi ^FF0000there") &&
              ro_vm_perm_set(w.vm, RO_VS_CHAR, "route", 3, -5, NULL), "permanent variables set");
        CHECK(!ro_vm_perm_set(w.vm, RO_VS_NPC, ".x", 0, 1, NULL) && !ro_vm_perm_set(w.vm, RO_VS_CHAR, "s$", 0, 1, NULL) &&
              !ro_vm_perm_set(w.vm, RO_VS_CHAR, "bad name", 0, 1, NULL), "non-permanent or malformed ones are refused");
        static RoWorld w2;
        CHECK(ro_save(&w, "npcvm_save.dat") && ro_load(&w2, "npcvm_save.dat", argv[1]), "save and load with variables");
        int scope, idx, ival; const char *name, *str = NULL;
        int found_str = 0;
        for (int i = 0; ro_vm_perm_get(w2.vm, i, &scope, &name, &idx, &ival, &str); i++)
            if (strcmp(name, "$motd$") == 0) found_str = str && strcmp(str, "hi ^FF0000there") == 0;
        CHECK(ro_vm_get_int(w2.vm, RO_VS_CHAR, "__quest", 1001) == 2 && ro_vm_get_int(w2.vm, RO_VS_ACCOUNT, "#visits", 0) == 7 &&
              ro_vm_get_int(w2.vm, RO_VS_CHAR, "route", 3) == -5 && ro_vm_get_int(w2.vm, RO_VS_CHAR, "guide_count", 0) == 1 &&
              found_str && ro_vm_perm_count(w2.vm) == ro_vm_perm_count(w.vm),
              "quest state, ints, strings and array elements come back");
        CHECK(ro_vm_get_int(w2.vm, RO_VS_NPC, ".inits", 0) == 1, "per-NPC variables start fresh (OnInit ran once)");
        ro_world_free(&w2);
        /* a cut-off variable block is not a save we wrote */
        static uint8_t buf[1 << 20];
        FILE *f = fopen("npcvm_save.dat", "rb");
        size_t len = f ? fread(buf, 1, sizeof buf, f) : 0;
        if (f) fclose(f);
        f = fopen("npcvm_save.dat", "wb");
        CHECK(f && len > 1 && fwrite(buf, 1, len - 1, f) == len - 1, "save rewritten one byte short");
        if (f) fclose(f);
        CHECK(!ro_load(&w2, "npcvm_save.dat", argv[1]), "a truncated variable block is rejected");
        remove("npcvm_save.dat");
    }

    /* CopyCapacityProbe: a copy that would exceed VM_VARS is refused without changing the destination */
    {
        int cap = npc_named(&w, "CopyCapacityProbe", 0);
        CHECK(cap >= 0 &&
              ro_vm_perm_set(w.vm, RO_VS_CHAR, "copy_src", 0, 10, NULL) &&
              ro_vm_perm_set(w.vm, RO_VS_CHAR, "copy_src", 1, 20, NULL) &&
              ro_vm_perm_set(w.vm, RO_VS_CHAR, "copy_dst", 0, 99, NULL),
              "copyarray capacity fixture initialized");
        int fill = 0;
        while (fill < 1024 && ro_vm_perm_set(w.vm, RO_VS_CHAR, "copy_fill", fill, 1, NULL))
            fill++;
        CHECK(fill > 0 && fill < 1024, "copyarray capacity fixture fills available variable slots");
        if (cap >= 0) ro_vm_start(&w, cap, RO_EV_CLICK);
        CHECK(ro_vm_state(w.vm) == RO_VM_CLOSE &&
              strstr(ro_vm_line(w.vm, 0), "available VM variable storage") != NULL &&
              ro_vm_get_int(w.vm, RO_VS_CHAR, "copy_dst", 0) == 99 &&
              ro_vm_get_int(w.vm, RO_VS_CHAR, "copy_dst", 1) == 0,
              "copyarray reports capacity exhaustion and preserves the whole destination");
        ro_vm_resume(&w, 0);
        for (int i = 0; i < fill; i++) ro_vm_perm_set(w.vm, RO_VS_CHAR, "copy_fill", i, 0, NULL);
    }

    /* malformed programs are rejected */
    static const uint8_t bad[] = { 'R', 'N', 'P', 'C', 1, 0, 0, 0, 2, 0, 0, 0, RO_OP_JMP, 9, 0 };
    RoNpcVm *vm = ro_vm_new();
    CHECK(ro_vm_load_mem(vm, bad, sizeof bad) == 0 && ro_vm_npc_count(vm) == 0, "a truncated program is rejected");
    ro_vm_free(vm);

    /* N01 regression: menu loops whose branch wait count equals choice count (like Bartender#pront)
     * must terminate when choices cycle per menu prompt, while a real infinite loop still triggers stuck. */
    {
        CHECK(ro_world_goto(&w, "loopmap", 5, 5) == 1 && ro_vm_npc_count(w.vm) == 9,
              "loopmap loads with its loop, command and offline-limit probes");
        /* BartenderLoop: cycling by menu prompt hits Opt1 -> Opt2 -> Cancel and terminates cleanly */
        ro_vm_start(&w, 0, RO_EV_CLICK);
        int waits = 0, menus = 0;
        while (ro_vm_state(w.vm) != RO_VM_IDLE && waits < 60) {
            int c = ro_vm_choices(w.vm);
            ro_vm_resume(&w, c > 0 ? 1 + (menus++) % c : 0);
            waits++;
        }
        CHECK(ro_vm_state(w.vm) == RO_VM_IDLE && menus == 3,
              "BartenderLoop terminates cleanly after cycling 3 menu choices (no modulo resonance)");
        /* InfiniteLoop: genuine no-exit menu loop is still caught as stuck */
        ro_vm_start(&w, 1, RO_EV_CLICK);
        waits = 0; menus = 0;
        while (ro_vm_state(w.vm) != RO_VM_IDLE && waits < 60) {
            int c = ro_vm_choices(w.vm);
            ro_vm_resume(&w, c > 0 ? 1 + (menus++) % c : 0);
            waits++;
        }
        CHECK(ro_vm_state(w.vm) != RO_VM_IDLE, "genuine infinite menu loop is still detected as stuck");
        ro_vm_abort(w.vm);
        /* LongGuideMenu: >128-byte select() string keeps choice 13 ("Cancel") intact without soft-lock */
        ro_vm_start(&w, 2, RO_EV_CLICK);
        CHECK(ro_vm_state(w.vm) == RO_VM_MENU && ro_vm_choices(w.vm) == 13 &&
              strcmp(ro_vm_choice(w.vm, 12), "Cancel") == 0,
              "LongGuideMenu preserves all 13 choices in >128-byte select() string");
        ro_vm_resume(&w, 13);
        CHECK(ro_vm_state(w.vm) == RO_VM_CLOSE && line_is(&w, 0, "Bye."),
              "LongGuideMenu choice 13 exits the loop cleanly");
        ro_vm_resume(&w, 0);
        CHECK(ro_vm_state(w.vm) == RO_VM_IDLE, "LongGuideMenu returns to idle after close");

        RO_PL(&w)->job_id = RO_JOB_KNIGHT;
        ro_vm_start(&w, 3, RO_EV_CLICK);
        char map_line[128];
        int px = (int)((RO_PL(&w)->pos.x + 24) / RO_TILE);
        int py = w.map.h - 1 - (int)((RO_PL(&w)->pos.y + 40) / RO_TILE);
        snprintf(map_line, sizeof map_line, "map 0 loopmap %d %d 0 14 5 0", px, py);
        CHECK(ro_vm_state(w.vm) == RO_VM_CLOSE &&
              line_is(&w, 0, "strings b Die bar MIYOO 3") &&
              line_is(&w, 1, "counts 2 2") &&
              line_is(&w, 2, "dynamic 41 / ok:7 / A / 10 3.0 / %+s") &&
              line_is(&w, 3, "split red|blue") &&
              line_is(&w, 4, map_line) &&
              line_is(&w, 5, "quest 1") &&
              line_is(&w, 6, "party 0") &&
              line_is(&w, 7, "offline 0 1 0 0 0 0 257 258 10 9 1") &&
              line_is(&w, 8, "attach 1 1 1 1 0") &&
              line_is(&w, 9, "bash 7 cart 1 ride 1") &&
              line_is(&w, 10, "reset 0") &&
              line_is(&w, 11, "offline actions continue") &&
              RO_PL(&w)->bash_lv == 0 &&
              ro_vm_get_int(w.vm, RO_VS_CHAR, "__has_cart", 0) == 1 &&
              ro_vm_get_int(w.vm, RO_VS_CHAR, "__has_riding", 0) == 1,
              "strings, dynamic variables, offline character state and non-applicable commands run safely");
        ro_vm_resume(&w, 0);

        static const struct { int npc; const char *reason; } blocked[] = {
            { 4, "detachrid unavailable in single-player" },
            { 5, "donpcevent event dispatch unavailable offline" },
            { 6, "NPC timer system unavailable offline" },
            { 7, "NPC timer system unavailable offline" },
            { 8, "gettime calendar fields require a wall clock" },
        };
        for (size_t i = 0; i < sizeof blocked / sizeof blocked[0]; i++) {
            int state = ro_vm_start(&w, blocked[i].npc, RO_EV_CLICK);
            int lines_ok = i == 4
                ? ro_vm_lines(w.vm) == 1 && strstr(ro_vm_line(w.vm, 0), blocked[i].reason) != NULL
                : ro_vm_lines(w.vm) == 2 && line_is(&w, 0, "before") &&
                  strstr(ro_vm_line(w.vm, 1), blocked[i].reason) != NULL;
            CHECK(state == RO_VM_CLOSE && lines_ok,
                  "offline-only command reports unsupported state instead of silently continuing");
            ro_vm_resume(&w, 0);
        }
    }

    ro_world_free(&w);
    printf("%d/%d npcvm checks passed\n", checks - fails, checks);
    return fails ? 1 : 0;
}
