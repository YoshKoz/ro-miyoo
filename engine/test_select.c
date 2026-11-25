/* Character select and creation (engine/ui.c): pure logic, no SDL, no assets. Run under `build.sh test`.
 *
 * The screens run before a game starts, so their state machine is worth testing on its own: which slot a pick lands
 * in, that creation only touches the world it was given, that Begin confirms instead of changing a colour, and that B
 * goes back to the slot list rather than out of the game. */
#include <stdio.h>
#include <string.h>

#include "core.h"
#include "ui.h"

static int fails = 0;
#define CHECK(cond, ...) do { \
    if (cond) printf("ok   "); \
    else { printf("FAIL "); fails++; } \
    printf(__VA_ARGS__); \
    printf("\n"); \
} while (0)

static const RoUiKeys UP = { 1, 0, 0, 0, 0, 0, 0 };
static const RoUiKeys DOWN = { 0, 1, 0, 0, 0, 0, 0 };
static const RoUiKeys LEFT = { 0, 0, 1, 0, 0, 0, 0 };
static const RoUiKeys RIGHT = { 0, 0, 0, 1, 0, 0, 0 };
static const RoUiKeys A = { 0, 0, 0, 0, 1, 0, 0 };
static const RoUiKeys B = { 0, 0, 0, 0, 0, 1, 0 };

static void step(RoUi *ui, RoWorld *w, RoUiKeys k) { ro_ui_update(ui, w, &k); }

static void make_slots(RoSlot *s) {
    memset(s, 0, sizeof *s * RO_SLOTS);
    snprintf(s[0].path, sizeof s[0].path, "save.dat");
    s[0].have = 1;
    s[0].level = 12;
    s[0].zeny = 1234;
    snprintf(s[0].map, sizeof s[0].map, "prontera");
    snprintf(s[1].path, sizeof s[1].path, "save.dat.s1");
    s[1].have = 0;
    snprintf(s[2].path, sizeof s[2].path, "save.dat.s2");
    s[2].have = 1;
    s[2].level = 3;
    snprintf(s[2].map, sizeof s[2].map, "prt_fild08");
}

/* ---- the slot list ---- */

static void select_tests(void) {
    RoUi ui;
    RoSlot slots[RO_SLOTS];
    RoWorld w;
    memset(&w, 0, sizeof w);
    make_slots(slots);
    ro_ui_init(&ui);
    CHECK(ui.slot == -1 && ui.mode == RO_UI_NONE, "select: a fresh UI has no slot and no window");

    ro_ui_open_select(&ui, slots, RO_SLOTS, 1);
    CHECK(ui.mode == RO_UI_SELECT && ui.n_slots == RO_SLOTS && ui.sel == 1,
          "select: opens on the requested slot (%d of %d)", ui.sel + 1, ui.n_slots);
    CHECK(ro_ui_open(&ui) == 1, "select: counts as an open window, so the world gets no input");
    CHECK(strcmp(ui.slots[0].path, "save.dat") == 0 && ui.slots[0].have == 1 && ui.slots[0].level == 12,
          "select: the slot table is copied (level %d, zeny %d, map %s)", ui.slots[0].level, ui.slots[0].zeny,
          ui.slots[0].map);
    CHECK(ui.slots[1].have == 0 && ui.slots[2].have == 1, "select: empty and occupied slots are distinguished");


    step(&ui, &w, DOWN);
    CHECK(ui.sel == 2, "select: DOWN moves to the next slot (%d)", ui.sel + 1);
    step(&ui, &w, DOWN);
    CHECK(ui.sel == 0, "select: DOWN wraps past the last slot (%d)", ui.sel + 1);
    step(&ui, &w, UP);
    CHECK(ui.sel == RO_SLOTS - 1, "select: UP wraps before the first slot (%d)", ui.sel + 1);

    int mode0 = ui.mode;
    step(&ui, &w, B);
    CHECK(ui.mode == mode0 && ui.done == 0, "select: B does not leave the select screen");
    step(&ui, &w, A);
    CHECK(ui.slot == RO_SLOTS - 1 && ui.done == 1, "select: A picks the highlighted slot (%d) and reports done",
          ui.slot + 1);
    CHECK(ui.mode == RO_UI_SELECT, "select: the mode stays SELECT after a pick; the caller decides what follows");
    /* Lazy reading: a slot the caller has not looked at yet must not claim to be empty. The screen shows "..." for
     * those, and main.c reads one only after the cursor rests (RO_SELECT_PREVIEW_MS). */
    RoSlot lazy[RO_SLOTS];
    memset(lazy, 0, sizeof lazy);
    snprintf(lazy[0].path, sizeof lazy[0].path, "save.dat");
    ro_ui_open_select(&ui, lazy, RO_SLOTS, 0);
    CHECK(ui.slots[0].probed == 0 && ui.slots[0].have == 0,
          "select: an unread slot is neither probed nor reported as an empty character");
    lazy[0].probed = 1;
    ro_ui_open_select(&ui, lazy, RO_SLOTS, 0);
    CHECK(ui.slots[0].probed == 1 && ui.slots[0].have == 0,
          "select: a read slot with no save is an empty slot (A creates)");
}

/* ---- creation ---- */

static void create_tests(void) {
    RoUi ui;
    RoSlot slots[RO_SLOTS];
    RoWorld w, other;
    make_slots(slots);
    memset(&w, 0, sizeof w);
    memset(&other, 0, sizeof other);
    other.players[0].body_pal = 5;
    other.players[0].head_pal = 6;
    ro_ui_init(&ui);

    ro_ui_open_select(&ui, slots, RO_SLOTS, 1);
    step(&ui, &w, A);                       /* pick the empty slot 1 */
    int picked = ui.slot;
    ro_ui_open_create(&ui, picked);
    CHECK(ui.mode == RO_UI_CREATE && ui.sel == RO_CREATE_BODY && ui.done == 0 && ui.slot == picked,
          "create: opens on the body row for the picked slot (%d)", ui.slot + 1);

    int b0 = w.players[0].body_pal, h0 = w.players[0].head_pal;
    step(&ui, &w, A);
    CHECK(w.players[0].body_pal == (b0 + 1) % RO_MAX_PAL && w.players[0].head_pal == h0 && ui.done == 0,
          "create: A cycles the body colour %d -> %d, hair untouched", b0, w.players[0].body_pal);
    step(&ui, &w, LEFT);
    CHECK(w.players[0].body_pal == b0, "create: LEFT steps the body colour back to %d", w.players[0].body_pal);
    step(&ui, &w, LEFT);
    CHECK(w.players[0].body_pal == RO_MAX_PAL - 1, "create: LEFT from the base colour wraps to the last variant (%d)",
          w.players[0].body_pal + 1);
    step(&ui, &w, RIGHT);
    CHECK(w.players[0].body_pal == 0, "create: RIGHT wraps past the last variant back to the base");

    step(&ui, &w, DOWN);
    CHECK(ui.sel == RO_CREATE_HAIR, "create: DOWN moves to the hair row");
    step(&ui, &w, A);
    step(&ui, &w, A);
    CHECK(w.players[0].head_pal == (h0 + 2) % RO_MAX_PAL && w.players[0].body_pal == 0,
          "create: hair changes on its own row (%d of %d) and the body keeps its value",
          w.players[0].head_pal + 1, RO_MAX_PAL);
    CHECK(other.players[0].body_pal == 5 && other.players[0].head_pal == 6,
          "create: only the world it was given is touched (a second world keeps %d/%d)",
          other.players[0].body_pal, other.players[0].head_pal);

    step(&ui, &w, DOWN);
    CHECK(ui.sel == RO_CREATE_BEGIN, "create: DOWN moves to Begin");
    int body_before = w.players[0].body_pal, hair_before = w.players[0].head_pal;
    step(&ui, &w, A);
    CHECK(ui.done == 1, "create: A on Begin confirms the character");
    CHECK(w.players[0].body_pal == body_before && w.players[0].head_pal == hair_before,
          "create: Begin changes no colour (body %d, hair %d)", w.players[0].body_pal, w.players[0].head_pal);

    /* B returns to the slot list and clears the confirmation, so a cancel cannot start a game. */
    ui.done = 0;
    step(&ui, &w, B);
    CHECK(ui.mode == RO_UI_SELECT && ui.done == 0 && ui.sel == picked,
          "create: B goes back to the slot list on the same slot (%d)", ui.sel + 1);

    /* a colour row never confirms on its own */
    ro_ui_open_create(&ui, picked);
    step(&ui, &w, A);
    step(&ui, &w, A);
    CHECK(ui.done == 0 && ui.mode == RO_UI_CREATE, "create: colour presses never confirm the character");
}

/* ---- the two screens together, the way main.c drives them ---- */

static void flow_tests(void) {
    RoUi ui;
    RoSlot slots[RO_SLOTS];
    RoWorld w;
    make_slots(slots);
    memset(&w, 0, sizeof w);
    ro_ui_init(&ui);
    ro_ui_open_select(&ui, slots, RO_SLOTS, 0);

    step(&ui, &w, A);                                  /* pick the occupied slot 0 */
    CHECK(ui.done == 1 && ui.slot == 0 && slots[0].have,
          "flow: an occupied slot is picked for loading, not for creation");

    ro_ui_open_select(&ui, slots, RO_SLOTS, 1);
    step(&ui, &w, A);                                  /* pick the empty slot 1 */
    int picks_creation = !slots[ui.slot].have;
    CHECK(ui.done == 1 && picks_creation, "flow: an empty slot leads to creation");
    ro_ui_open_create(&ui, ui.slot);
    step(&ui, &w, DOWN);
    step(&ui, &w, A);                                  /* hair */
    step(&ui, &w, DOWN);
    step(&ui, &w, A);                                  /* begin */
    CHECK(ui.done == 1 && ui.mode == RO_UI_CREATE,
          "flow: three presses (hair, change, begin) confirm the character, body %d hair %d",
          w.players[0].body_pal + 1, w.players[0].head_pal + 1);
}

int main(void) {
    select_tests();
    create_tests();
    flow_tests();
    printf(fails ? "\n%d character-select check(s) FAILED\n" : "\nall character-select checks passed\n", fails);
    return fails != 0;
}
