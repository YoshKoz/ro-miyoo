/* In-game windows: the START menu (Items, Status, Look), NPC shops, and the character select/creation screens that
 * run before a game starts. No SDL: input arrives as per-frame key edges, drawing goes through the render.h drawing
 * API, so the logic is testable on the host. While a window is open the world is paused (RoWorld.paused). */
#ifndef RO_UI_H
#define RO_UI_H

#include "core.h"
#include "render.h"

/* Key presses this frame (edges). On the Miyoo: D-pad, A, B, START (or MENU), SELECT. */
typedef struct { int up, down, left, right, a, b, start; } RoUiKeys;

/* Save slots on the character-select screen. The paths come from the caller (main.c) so this layer never touches the
 * filesystem; have/level/zeny/map are the summary the caller read out of each slot. */
#define RO_SLOTS 3

typedef struct {
    char path[300];          /* the save file this slot reads and writes */
    int probed;              /* 1 = the caller has read this slot; 0 = not looked at yet */
    int have;                /* 1 = a loadable save is present (meaningful only when probed) */
    int level;               /* summary, meaningful only when probed and have */
    int zeny;
    char map[RO_NAME_LEN];   /* the map the save names */
} RoSlot;

/* How long the cursor must rest on a slot before its summary is loaded. Reading a save parses a whole map grid, so
 * browsing the list must not trigger it: with the delay, flicking through slots stays instant and only the slot the
 * player actually stops on costs a load. */
#define RO_SELECT_PREVIEW_MS 1500

enum { RO_UI_NONE = 0, RO_UI_MENU, RO_UI_SHOP, RO_UI_SELECT, RO_UI_CREATE };
enum { RO_TAB_ITEMS = 0, RO_TAB_STATUS, RO_TAB_LOOK, RO_TAB_COUNT };
enum { RO_SHOP_BUY = 0, RO_SHOP_SELL };
enum { RO_CREATE_BODY = 0, RO_CREATE_HAIR, RO_CREATE_BEGIN, RO_CREATE_ROWS };

typedef struct {
    int mode;        /* RO_UI_* */
    int tab;         /* menu tab (RO_TAB_*) or shop tab (RO_SHOP_*) */
    int sel;         /* highlighted row */
    int scroll;      /* first visible row */
    int npc;         /* shop: index into map.npcs */
    /* Character select carries the slot table; creation edits w->player's colour variants in place. */
    RoSlot slots[RO_SLOTS];
    int n_slots;
    int slot;        /* the slot the player picked, -1 until then */
    int done;        /* SELECT: a slot was picked; CREATE: the character was confirmed */
} RoUi;

#define RO_UI_ROWS 9                     /* list rows visible at once */

void ro_ui_init(RoUi *ui);
/* Open the character-select screen over `slots` (copied), highlighting `sel`. A picks one: ui->slot is set and
 * ui->done becomes 1. The mode stays RO_UI_SELECT; the caller reads the pick and moves on. */
void ro_ui_open_select(RoUi *ui, const RoSlot *slots, int n_slots, int sel);
/* Open character creation for slot `slot`. The colour rows edit w->player, so the caller passes the world that will
 * be played; B moves back to the slot list with ui->done cleared. */
void ro_ui_open_create(RoUi *ui, int slot);
int  ro_ui_open(const RoUi *ui);
/* Advance the UI by one frame. Opens the menu on START and a shop when the world reports a talk (talk_npc). Returns
 * 1 when a window is open after the update: the caller then gives the world no player input this frame. */
int  ro_ui_update(RoUi *ui, RoWorld *w, const RoUiKeys *k);
void ro_ui_draw(const RoUi *ui, const RoWorld *w, RoRenderer *r);

/* Rows of the current list (inventory items, stats, shop goods); used by draw and the tests. */
int  ro_ui_rows(const RoUi *ui, const RoWorld *w, int *ids, int max);

#endif
