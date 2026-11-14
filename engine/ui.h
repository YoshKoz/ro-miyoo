/* In-game windows: the START menu (Items, Status, Look) and NPC shops. No SDL: input arrives as per-frame key edges,
 * drawing goes through the render.h drawing API, so the logic is testable on the host. While a window is open the
 * world is paused (RoWorld.paused). */
#ifndef RO_UI_H
#define RO_UI_H

#include "core.h"
#include "render.h"

/* Key presses this frame (edges). On the Miyoo: D-pad, A, B, START (or MENU), SELECT. */
typedef struct { int up, down, left, right, a, b, start; } RoUiKeys;

enum { RO_UI_NONE = 0, RO_UI_MENU, RO_UI_SHOP };
enum { RO_TAB_ITEMS = 0, RO_TAB_STATUS, RO_TAB_LOOK, RO_TAB_COUNT };
enum { RO_SHOP_BUY = 0, RO_SHOP_SELL };

typedef struct {
    int mode;        /* RO_UI_* */
    int tab;         /* menu tab (RO_TAB_*) or shop tab (RO_SHOP_*) */
    int sel;         /* highlighted row */
    int scroll;      /* first visible row */
    int npc;         /* shop: index into map.npcs */
} RoUi;

#define RO_UI_ROWS 9                     /* list rows visible at once */

void ro_ui_init(RoUi *ui);
int  ro_ui_open(const RoUi *ui);
/* Advance the UI by one frame. Opens the menu on START and a shop when the world reports a talk (talk_npc). Returns
 * 1 when a window is open after the update: the caller then gives the world no player input this frame. */
int  ro_ui_update(RoUi *ui, RoWorld *w, const RoUiKeys *k);
void ro_ui_draw(const RoUi *ui, const RoWorld *w, RoRenderer *r);

/* Rows of the current list (inventory items, stats, shop goods); used by draw and the tests. */
int  ro_ui_rows(const RoUi *ui, const RoWorld *w, int *ids, int max);

#endif
