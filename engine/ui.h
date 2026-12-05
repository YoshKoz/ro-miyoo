/* In-game windows: the START menu (Items, Status, Look), NPC shops, NPC script dialogs, the Kafra storage window, the job-change
 * confirmation, and the character select/creation screens that run before a game starts. No SDL: input arrives as
 * per-frame key edges, drawing goes through the render.h drawing API, so the logic is testable on the host. While a
 * window is open the world is paused (RoWorld.paused). */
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

enum { RO_UI_NONE = 0, RO_UI_MENU, RO_UI_SHOP, RO_UI_SELECT, RO_UI_CREATE, RO_UI_CONFIRM, RO_UI_STORAGE, RO_UI_TALK };
enum { RO_TAB_ITEMS = 0, RO_TAB_STATUS, RO_TAB_LOOK, RO_TAB_PET, RO_TAB_SKILLS, RO_TAB_QUESTS, RO_TAB_COOP, RO_TAB_COUNT };
enum { RO_COOP_HOST = 0, RO_COOP_JOIN, RO_COOP_ADDRESS, RO_COOP_LEAVE, RO_COOP_ROWS };
enum {
    RO_PET_ACT_SIT = 0,
    RO_PET_ACT_FEED,
    RO_PET_ACT_RETURN,
    RO_PET_ACT_BREW_RED = 10,
    RO_PET_ACT_BREW_YELLOW,
    RO_PET_ACT_BREW_WHITE,
    RO_PET_ACT_BREW_BLUE,
    RO_PET_ACT_FORGE_SWORD = 20,
    RO_PET_ACT_FORGE_KATANA,
    RO_PET_ACT_FORGE_FIRE_KATANA,
    RO_PET_ACT_FORGE_TWOHAND
};
enum { RO_SHOP_BUY = 0, RO_SHOP_SELL };
enum { RO_CREATE_BODY = 0, RO_CREATE_HAIR, RO_CREATE_BEGIN, RO_CREATE_ROWS };
enum { RO_STORE_PANE_INV = 0, RO_STORE_PANE_STORE };

/* What a highlighted item row means: an inventory stack, or an equipped slot (RO_EQUIP_* + 1 so 0 stays "inventory"). */
#define RO_ROW_INV 0

typedef struct {
    int mode;        /* RO_UI_* */
    int tab;         /* menu tab (RO_TAB_*) or shop tab (RO_SHOP_*) */
    int sel;         /* highlighted row */
    int scroll;      /* first visible row */
    int npc;         /* shop / storage / refiner: index into map.npcs */
    int pane;        /* storage: RO_STORE_PANE_* */
    /* Character select carries the slot table; creation edits (*RO_PL(w))'s colour variants in place. */
    RoSlot slots[RO_SLOTS];
    int n_slots;
    int slot;        /* the slot the player picked, -1 until then */
    int done;        /* SELECT: a slot was picked; CREATE: the character was confirmed */
    /* Co-op tab: the four rows in RO_COOP_ROWS. main.c consumes coop_action (1 host, 2 join, 3 leave)
     * and starts or stops the session; the address is edited here so the UI layer stays SDL-free. */
    char coop_addr[16];
    int coop_octet;       /* 0 to 3: which octet of coop_addr the address row edits */
    int coop_action;
} RoUi;

#define RO_UI_ROWS 9                     /* list rows visible at once */

void ro_ui_init(RoUi *ui);
/* Sets the join address shown on the Co-op tab (main.c can pass --join on the command line). */
void ro_ui_set_coop_addr(RoUi *ui, const char *addr);
/* Open the character-select screen over `slots` (copied), highlighting `sel`. A picks one: ui->slot is set and
 * ui->done becomes 1. The mode stays RO_UI_SELECT; the caller reads the pick and moves on. */
void ro_ui_open_select(RoUi *ui, const RoSlot *slots, int n_slots, int sel);
/* Open character creation for slot `slot`. The colour rows edit (*RO_PL(w)), so the caller passes the world that will
 * be played; B moves back to the slot list with ui->done cleared. */
void ro_ui_open_create(RoUi *ui, int slot);
int  ro_ui_open(const RoUi *ui);
/* Advance the UI by one frame. Opens the menu on START, a shop or the Kafra window when the world reports a talk
 * (talk_npc), and the job-change confirmation when the world reports a pending advancement (pending_job). Returns
 * 1 when a window is open after the update: the caller then gives the world no player input this frame. */
int  ro_ui_update(RoUi *ui, RoWorld *w, const RoUiKeys *k);
void ro_ui_draw(const RoUi *ui, const RoWorld *w, RoRenderer *r);

/* Rows of the current list (inventory items, stats, shop goods); used by draw and the tests. */
int  ro_ui_rows(const RoUi *ui, const RoWorld *w, int *ids, int max);
/* Item rows with their meaning: `slots` receives RO_ROW_INV for an inventory stack, or RO_EQUIP_* + 1 for one of the
 * player's equipped items (those are not in the inventory). Equipped rows come first, so A on them means "unequip". */
int  ro_ui_item_rows(const RoUi *ui, const RoWorld *w, int *ids, int *slots, int max);

#endif
