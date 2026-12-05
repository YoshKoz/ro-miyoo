/* START menu (Items, Status, Look), NPC shops, the Kafra storage window and the job-change confirmation. See ui.h. */
#include "ui.h"
#include "npcvm.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *STAT_NAMES[6] = { "STR", "AGI", "VIT", "INT", "DEX", "LUK" };
static const char *TAB_NAMES[RO_TAB_COUNT] = { "Items", "Status", "Look", "Pet", "Skills", "Quests", "Co-op" };
static const char *ELE_NAMES[RO_ELE_COUNT] = { "Neutral", "Water", "Earth", "Fire", "Wind", "Poison", "Holy",
                                               "Shadow", "Ghost", "Undead" };

/* The seven equipment slots in the order the status strip lists them. */
static const struct { int slot; const char *label; } EQUIP_ROWS[] = {
    { RO_EQUIP_WEAPON, "W" }, { RO_EQUIP_ARMOR, "A" }, { RO_EQUIP_SHIELD, "S" }, { RO_EQUIP_HEAD, "H" },
    { RO_EQUIP_GARMENT, "G" }, { RO_EQUIP_FOOT, "F" }, { RO_EQUIP_ACC, "X" },
};
#define N_EQUIP_ROWS ((int)(sizeof EQUIP_ROWS / sizeof EQUIP_ROWS[0]))

void ro_ui_init(RoUi *ui) {
    memset(ui, 0, sizeof *ui);
    ui->npc = -1;
    ui->slot = -1;
    ro_ui_set_coop_addr(ui, "192.168.1.10");
}

void ro_ui_set_coop_addr(RoUi *ui, const char *addr) {
    snprintf(ui->coop_addr, sizeof ui->coop_addr, "%s", addr ? addr : "192.168.1.10");
    ui->coop_octet = 0;
}

int ro_ui_open(const RoUi *ui) { return ui->mode != RO_UI_NONE; }

void ro_ui_open_select(RoUi *ui, const RoSlot *slots, int n_slots, int sel) {
    int keep_slot = ui->slot;
    memset(ui, 0, sizeof *ui);
    ui->npc = -1;
    ui->slot = keep_slot;
    ui->mode = RO_UI_SELECT;
    ui->n_slots = n_slots < RO_SLOTS ? n_slots : RO_SLOTS;
    if (ui->n_slots < 1) ui->n_slots = 1;
    for (int i = 0; i < ui->n_slots; i++) ui->slots[i] = slots[i];
    ui->sel = sel >= 0 && sel < ui->n_slots ? sel : 0;
}

void ro_ui_open_create(RoUi *ui, int slot) {
    ui->mode = RO_UI_CREATE;
    ui->slot = slot;
    ui->sel = RO_CREATE_BODY;
    ui->tab = 0;
    ui->scroll = 0;
    ui->done = 0;
}

int ro_ui_rows(const RoUi *ui, const RoWorld *w, int *ids, int max) {
    int n = 0;
    const RoPlayer *p = RO_PL(w);
    if (ui->mode == RO_UI_MENU && ui->tab == RO_TAB_STATUS) {
        for (int i = 0; i < 6 && n < max; i++) ids[n++] = i;
    } else if (ui->mode == RO_UI_MENU && ui->tab == RO_TAB_LOOK) {
        for (int i = 0; i < 2 && n < max; i++) ids[n++] = i;
    } else if (ui->mode == RO_UI_MENU && ui->tab == RO_TAB_PET) {
        if (n < max) ids[n++] = RO_PET_ACT_SIT;
        if (p->pet_egg > 0) {
            if (n < max) ids[n++] = RO_PET_ACT_FEED;
            if (n < max) ids[n++] = RO_PET_ACT_RETURN;
        }
        if (p->job_id == RO_JOB_ALCHEMIST || p->job_id == RO_JOB_CREATOR) {
            static const int BREW[4] = { RO_PET_ACT_BREW_RED, RO_PET_ACT_BREW_YELLOW,
                                         RO_PET_ACT_BREW_WHITE, RO_PET_ACT_BREW_BLUE };
            for (int i = 0; i < 4 && n < max; i++) ids[n++] = BREW[i];
        }
        if (p->job_id == RO_JOB_BLACKSMITH || p->job_id == RO_JOB_WHITESMITH) {
            static const int FORGE[4] = { RO_PET_ACT_FORGE_SWORD, RO_PET_ACT_FORGE_KATANA,
                                          RO_PET_ACT_FORGE_FIRE_KATANA, RO_PET_ACT_FORGE_TWOHAND };
            for (int i = 0; i < 4 && n < max; i++) ids[n++] = FORGE[i];
        }
    } else if (ui->mode == RO_UI_MENU && ui->tab == RO_TAB_SKILLS) {
        n = ro_player_skills(p, ids, max);
    } else if (ui->mode == RO_UI_MENU && ui->tab == RO_TAB_QUESTS) {
        if (max <= 0) return 0;
        if (p->quest_state > 0) ids[n++] = -1;  /* Culvert uses the fixed save fields. */
        n += ro_vm_quests(w->vm, 0, ids + n, max - n);
        if (n > max) n = max;
    } else if (ui->mode == RO_UI_MENU && ui->tab == RO_TAB_COOP) {
        for (int i = 0; i < RO_COOP_ROWS && n < max; i++) ids[n++] = i;
    } else if (ui->mode == RO_UI_SHOP && ui->tab == RO_SHOP_BUY) {
        if (ui->npc >= 0 && ui->npc < w->map.n_npcs)
            for (int i = 0; i < w->map.npcs[ui->npc].n_shop && n < max; i++) ids[n++] = w->map.npcs[ui->npc].shop[i];
    } else if (ui->mode == RO_UI_STORAGE && ui->pane == RO_STORE_PANE_STORE) {
        for (int i = 0; i < RO_MAX_STORAGE && n < max; i++)
            if (p->storage[i] != ITEM_NONE) ids[n++] = p->storage[i];
    } else if (ui->mode != RO_UI_NONE) {
        /* inventory slots in order; the shop's sell tab lists only what has a price */
        for (int i = 0; i < RO_MAX_INV && n < max; i++) {
            if (p->inv[i] == ITEM_NONE) continue;
            if (ui->mode == RO_UI_SHOP && ro_sell_price(p->inv[i]) <= 0) continue;
            ids[n++] = p->inv[i];
        }
    }
    return n;
}

int ro_ui_item_rows(const RoUi *ui, const RoWorld *w, int *ids, int *slots, int max) {
    int n = 0;
    const RoPlayer *p = RO_PL(w);
    if (ui->mode == RO_UI_MENU && ui->tab == RO_TAB_ITEMS) {
        /* Equipped items are not in the inventory, so they are listed first with their slot: A unequips them. */
        for (int i = 0; i < N_EQUIP_ROWS && n < max; i++) {
            int id = ro_equip_id(p, EQUIP_ROWS[i].slot);
            if (id > 0) { ids[n] = id; slots[n] = EQUIP_ROWS[i].slot + 1; n++; }
        }
    }
    int inv_ids[RO_MAX_INV];
    int k = ro_ui_rows(ui, w, inv_ids, RO_MAX_INV < max - n ? RO_MAX_INV : (max - n));
    for (int i = 0; i < k; i++) { ids[n] = inv_ids[i]; slots[n] = RO_ROW_INV; n++; }
    return n;
}

static void close_ui(RoUi *ui, RoWorld *w) {
    ui->mode = RO_UI_NONE;
    ui->npc = -1;
    w->paused = 0;
}

static void open_ui(RoUi *ui, RoWorld *w, int mode, int npc) {
    ui->mode = mode;
    ui->tab = 0;
    ui->sel = 0;
    ui->scroll = 0;
    ui->pane = RO_STORE_PANE_INV;
    ui->npc = npc;
    w->paused = 1;
}

static void select_row(RoUi *ui, int n) {
    if (ui->sel >= n) ui->sel = n > 0 ? n - 1 : 0;
    if (ui->sel < 0) ui->sel = 0;
    if (ui->sel < ui->scroll) ui->scroll = ui->sel;
    if (ui->sel >= ui->scroll + RO_UI_ROWS) ui->scroll = ui->sel - RO_UI_ROWS + 1;
}

int ro_ui_update(RoUi *ui, RoWorld *w, const RoUiKeys *k) {
    if (ui->mode == RO_UI_NONE) {
        if (ro_vm_state(w->vm) != RO_VM_IDLE) {
            /* an NPC script waits for the player (talking, or an OnTouch area): show its dialog */
            open_ui(ui, w, RO_UI_TALK, -1);
            w->talk_npc = -1;
        } else if (ro_vm_take_storage(w->vm)) {
            open_ui(ui, w, RO_UI_STORAGE, -1);
            w->talk_npc = -1;
        } else if (w->pending_job >= 0) {
            /* A job-changer NPC offered an advancement: ask before resetting job_level/job_exp. */
            open_ui(ui, w, RO_UI_CONFIRM, -1);
            ui->slot = w->pending_job;
        } else if (w->talk_npc >= 0 && w->talk_npc < w->map.n_npcs) {
            int npc = w->talk_npc;
            w->talk_npc = -1;
            if (w->map.npcs[npc].n_shop > 0) open_ui(ui, w, RO_UI_SHOP, npc);
            else if (ro_npc_is_kafra(&w->map.npcs[npc])) open_ui(ui, w, RO_UI_STORAGE, npc);
            else ro_msg(w, "%s has nothing to sell.", w->map.npcs[npc].name);
        } else if (k->start) {
            open_ui(ui, w, RO_UI_MENU, -1);
        }
        return ro_ui_open(ui);
    }
    /* The pre-game screens own B: closing them with B would skip the choice the player came here to make. */
    if (ui->mode == RO_UI_SELECT) {
        w->talk_npc = -1;
        if (k->up) ui->sel = (ui->sel + ui->n_slots - 1) % ui->n_slots;
        if (k->down) ui->sel = (ui->sel + 1) % ui->n_slots;
        if (k->a) { ui->slot = ui->sel; ui->done = 1; }
        return 1;
    }
    if (ui->mode == RO_UI_CREATE) {
        w->talk_npc = -1;
        RoPlayer *p = RO_PL(w);
        int *pal = ui->sel == RO_CREATE_BODY ? &p->body_pal
                 : ui->sel == RO_CREATE_HAIR ? &p->head_pal : NULL;
        if (k->up) ui->sel = (ui->sel + RO_CREATE_ROWS - 1) % RO_CREATE_ROWS;
        if (k->down) ui->sel = (ui->sel + 1) % RO_CREATE_ROWS;
        if (pal) {
            /* A cycles forward like the Look tab, so both menus answer to the same button; </> steps either way. */
            if (k->a || k->right) *pal = (*pal + 1) % RO_MAX_PAL;
            else if (k->left) *pal = (*pal + RO_MAX_PAL - 1) % RO_MAX_PAL;
        } else if (k->a) {
            ui->done = 1;
        }
        if (k->b) {   /* back to the slot list, keeping the highlighted slot */
            ui->sel = ui->slot >= 0 && ui->slot < ui->n_slots ? ui->slot : 0;
            ui->done = 0;
            ui->mode = RO_UI_SELECT;
        }
        return 1;
    }
    if (ui->mode == RO_UI_CONFIRM) {
        int target = ui->slot;
        ui->slot = -1;
        if (k->a) {
            /* Advance at once, then show the result the world reports (job name, refilled HP/SP). */
            ro_job_change(w, target);
            w->pending_job = -1;
            close_ui(ui, w);
            return 0;
        }
        if (k->b || k->start) {
            w->pending_job = -1;
            ro_msg(w, "Job change cancelled.");
            close_ui(ui, w);
            return 0;
        }
        return 1;
    }
    w->talk_npc = -1;
    if (ui->mode == RO_UI_TALK) {
        /* A: next / close / pick the highlighted choice. B: next and close answer to it too; in a choice list it
         * cancels, which ends the script as in the client. */
        int st = ro_vm_state(w->vm), n = ro_vm_choices(w->vm);
        if (st == RO_VM_MENU) {
            if (n > 0 && k->up) ui->sel = (ui->sel + n - 1) % n;
            if (n > 0 && k->down) ui->sel = (ui->sel + 1) % n;
            if (k->a) { ro_vm_resume(w, ui->sel + 1); ui->sel = 0; }
            else if (k->b) ro_vm_resume(w, 0);
        } else if (st != RO_VM_IDLE && (k->a || k->b)) {
            ro_vm_resume(w, 0);
        }
        if (ro_vm_state(w->vm) == RO_VM_IDLE) {
            if (ro_vm_take_storage(w->vm)) { open_ui(ui, w, RO_UI_STORAGE, -1); return 1; }
            close_ui(ui, w);
            return 0;
        }
        return 1;
    }
    if (k->start || k->b) { close_ui(ui, w); return 0; }

    /* On the Co-op tab left/right edit the address octet. B or START closes the menu; reopening it
     * starts on Items, so every tab stays reachable without a second navigation key. */
    if (ui->mode == RO_UI_MENU && ui->tab == RO_TAB_COOP) {
        int ids[RO_COOP_ROWS];
        ro_ui_rows(ui, w, ids, RO_COOP_ROWS);
        if (ui->sel < 0 || ui->sel >= RO_COOP_ROWS) ui->sel = 0;
        int id = ids[ui->sel];
        if (id == RO_COOP_ADDRESS) {
            int octet[4] = { 0, 0, 0, 0 };
            sscanf(ui->coop_addr, "%d.%d.%d.%d", &octet[0], &octet[1], &octet[2], &octet[3]);
            for (int i = 0; i < 4; i++) { if (octet[i] < 0) octet[i] = 0; if (octet[i] > 255) octet[i] = 255; }
            if (k->left) ui->coop_octet = (ui->coop_octet + 3) % 4;
            if (k->right) ui->coop_octet = (ui->coop_octet + 1) % 4;
            if (k->up || k->a) octet[ui->coop_octet] = (octet[ui->coop_octet] + 1) % 256;
            if (k->down) octet[ui->coop_octet] = (octet[ui->coop_octet] + 255) % 256;
            snprintf(ui->coop_addr, sizeof ui->coop_addr, "%d.%d.%d.%d", octet[0], octet[1], octet[2], octet[3]);
        } else if (k->a) {
            ui->coop_action = id == RO_COOP_HOST ? 1 : id == RO_COOP_JOIN ? 2 : 3;
            if (id != RO_COOP_LEAVE) close_ui(ui, w);   /* the caller now owns the session */
        }
        return ro_ui_open(ui);
    }

    if (ui->mode == RO_UI_STORAGE) {
        if (k->left || k->right) {
            ui->pane = ui->pane == RO_STORE_PANE_INV ? RO_STORE_PANE_STORE : RO_STORE_PANE_INV;
            ui->sel = ui->scroll = 0;
        }
        int sids[RO_MAX_INV];
        int n = ro_ui_rows(ui, w, sids, RO_MAX_INV);
        if (k->up) ui->sel--;
        if (k->down) ui->sel++;
        select_row(ui, n);
        if (k->a && n > 0) {
            int id = sids[ui->sel];
            if (ui->pane == RO_STORE_PANE_INV) ro_storage_put(w, id, 1);
            else ro_storage_take(w, id, 1);
            n = ro_ui_rows(ui, w, sids, RO_MAX_INV);
            select_row(ui, n);
        }
        return 1;
    }

    int tabs = ui->mode == RO_UI_MENU ? RO_TAB_COUNT : 2;
    if (k->left || k->right) {
        ui->tab = (ui->tab + (k->right ? 1 : tabs - 1)) % tabs;
        ui->sel = ui->scroll = 0;
    }
    int ids[64], rows[64];
    if (ui->mode == RO_UI_MENU && ui->tab == RO_TAB_QUESTS) {
        if (k->up) ui->sel--;
        if (k->down) ui->sel++;
        select_row(ui, (RO_PL(w)->quest_state > 0) + ro_vm_quests(w->vm, 0, NULL, 0));
        return 1;
    }
    int items_tab = ui->mode == RO_UI_MENU && ui->tab == RO_TAB_ITEMS;
    int n;
    if (items_tab) n = ro_ui_item_rows(ui, w, ids, rows, 64);
    else { n = ro_ui_rows(ui, w, ids, 64); memset(rows, 0, sizeof rows); }
    if (k->up) ui->sel--;
    if (k->down) ui->sel++;
    select_row(ui, n);
    if (k->a && n > 0) {
        int id = ids[ui->sel];
        if (ui->mode == RO_UI_MENU && ui->tab == RO_TAB_LOOK) {
            /* A cycles the highlighted row's colour; the renderer falls back to the base sprite when the
             * staged variant is not on the card, so the index is kept even without converted art. */
            int *pal = id == 0 ? &RO_PL(w)->body_pal : &RO_PL(w)->head_pal;
            *pal = (*pal + 1) % RO_MAX_PAL;
            ro_msg(w, "%s colour %d of %d.", id == 0 ? "Body" : "Hair", *pal + 1, RO_MAX_PAL);
        } else if (ui->mode == RO_UI_MENU && ui->tab == RO_TAB_STATUS) {
            int cost = ro_stat_cost(ro_stat(RO_PL(w), id));
            if (ro_raise_stat(RO_PL(w), id)) ro_msg(w, "%s raised to %d.", STAT_NAMES[id], ro_stat(RO_PL(w), id));
            else if (ro_stat(RO_PL(w), id) >= RO_MAX_STAT) ro_msg(w, "%s is at its maximum.", STAT_NAMES[id]);
            else ro_msg(w, "Need %d status points for %s.", cost, STAT_NAMES[id]);
        } else if (ui->mode == RO_UI_MENU && ui->tab == RO_TAB_PET) {
            if (id == RO_PET_ACT_SIT) {
                ro_toggle_sit(w);
            } else if (id == RO_PET_ACT_FEED) {
                const RoPlayer *pl = RO_PL(w);
                static const int FOODS[5] = { ITEM_PET_FOOD, ITEM_APPLE_JUICE, ITEM_CARROT_JUICE,
                                              ITEM_RED_HERB, ITEM_YELLOW_HERB };
                int fed = 0;
                for (int f = 0; f < 5 && !fed; f++)
                    if (ro_inv_count(pl, FOODS[f]) > 0) fed = ro_pet_feed(w, FOODS[f]);
                if (!fed) ro_msg(w, "No pet food in inventory.");
            } else if (id == RO_PET_ACT_RETURN) {
                ro_pet_return_egg(w);
            } else if (id == RO_PET_ACT_BREW_RED) {
                ro_craft_potion(w, ITEM_POTION);
            } else if (id == RO_PET_ACT_BREW_YELLOW) {
                ro_craft_potion(w, ITEM_POTION_HIGH);
            } else if (id == RO_PET_ACT_BREW_WHITE) {
                ro_craft_potion(w, ITEM_POTION_WHITE);
            } else if (id == RO_PET_ACT_BREW_BLUE) {
                ro_craft_potion(w, ITEM_BLUE_POTION);
            } else if (id == RO_PET_ACT_FORGE_SWORD) {
                ro_craft_weapon(w, ITEM_SWORD, 0);
            } else if (id == RO_PET_ACT_FORGE_KATANA) {
                ro_craft_weapon(w, ITEM_KATANA, 0);
            } else if (id == RO_PET_ACT_FORGE_FIRE_KATANA) {
                ro_craft_weapon(w, ITEM_KATANA, ITEM_FLAME_HEART);
            } else if (id == RO_PET_ACT_FORGE_TWOHAND) {
                ro_craft_weapon(w, ITEM_TWOHAND_SWORD, 0);
            }
        } else if (ui->mode == RO_UI_MENU && ui->tab == RO_TAB_SKILLS) {
            ro_player_set_skill(w, (RoSkillId)id);
        } else if (ui->mode == RO_UI_MENU && rows[ui->sel] != RO_ROW_INV) {
            /* An equipped row: A takes it off and puts it back in the inventory. */
            ro_unequip_item(w, rows[ui->sel] - 1);
        } else if (ui->mode == RO_UI_MENU) {
            if (!ro_use_item(w, id)) ro_msg(w, "%s cannot be used.", ro_item_def(id)->name);
        } else if (ui->tab == RO_SHOP_BUY) {
            ro_shop_buy(w, id, 1);
        } else {
            ro_shop_sell(w, id, 1);
        }
        n = items_tab ? ro_ui_item_rows(ui, w, ids, rows, 64) : ro_ui_rows(ui, w, ids, 64);
        select_row(ui, n);
    }
    return 1;
}

/* ---- drawing ---- */

#define PX 70
#define PY 60
#define PW 500
#define PH 360
#define ROW_H 28

/* The client's own chrome (data/texture/유저인터페이스/basic_interface): menu_icon\bt_* for the tabs and the
 * tab/button slices for their frames. Everything falls back to the plain rectangles when the bitmaps are not
 * installed, so the menu still works without converted assets. */
static const char *MENU_TAB_ICONS[RO_TAB_COUNT] = { "menu_icon/bt_item", "menu_icon/bt_status", NULL, NULL, "menu_icon/bt_skill", NULL, NULL };
static const char *SHOP_TAB_ICONS[2] = { "menu_icon/bt_shop", "menu_icon/bt_item" };

/* The client's list area: a white inset under a 1 px rule, so rows and 24 px icons sit on light ground the way they
 * do in its inventory and status windows instead of floating on the window body. */
#define LIST_Y (PY + 52)
#define LIST_H (PH - 100)
static void draw_list_bg(RoRenderer *r, int x, int y, int w, int h) {
    ro_draw_rect(r, x, y, w, h, 0, 0, 0, 32);                    /* the client's thin dark frame */
    ro_draw_rect(r, x + 1, y + 1, w - 2, h - 2, 255, 255, 255, 32);
}

static void draw_tabs(RoRenderer *r, const char *const *names, const char *const *icons, int n, int cur) {
    int x = PX + 10;
    for (int i = 0; i < n; i++) {
        int w = ro_text_width(r, names[i]) + 32;
        int h = ro_draw_ui3(r, i == cur ? "tab_a_l" : "tab_l", i == cur ? "tab_a_m" : "tab_m",
                            i == cur ? "tab_a_r" : "tab_r", x, PY + 28, w);
        if (!h) {
            ro_draw_rect(r, x, PY + 28, w, 22, i == cur ? 98 : 200, i == cur ? 128 : 206, i == cur ? 196 : 222, 32);
            h = 20;
        }
        int tx = x + 8;
        if (icons && icons[i] && ro_draw_ui_icon(r, icons[i], x + 4, PY + 28 + (h - 21) / 2, 20, 21)) tx += 20;
        ro_draw_text(r, names[i], tx + 4, PY + 28 + (h - 12) / 2, i == cur ? 255 : 40, i == cur ? 255 : 48, i == cur ? 255 : 70);
        x += w + 4;
    }
    ro_draw_rect(r, PX + 6, PY + 50, PW - 12, 1, 98, 128, 196, 32);
}

/* A client-styled button (btn_out_left/mid/right, blank in the client so the label is ours). */
static void draw_button(RoRenderer *r, int x, int y, int w, const char *label) {
    int h = ro_draw_ui3(r, "btn_out_left", "btn_out_mid", "btn_out_right", x, y, w);
    if (h) ro_draw_text(r, label, x + (w - ro_text_width(r, label)) / 2, y + (h - 12) / 2, 40, 44, 70);
    else ro_draw_text(r, label, x, y, 70, 76, 100);
}

/* The client's own close key (basic_interface\btn_close, 42x20, a rounded light key with 닫기 baked in), drawn at
 * its native size; the drawn text button stays as the fallback for an asset-free build. */
static void draw_close_button(RoRenderer *r, int x, int y) {
    if (ro_draw_ui_icon(r, "btn_close", x, y, 42, 20)) return;
    draw_button(r, x, y, 72, "Close");
}

static void draw_row_bg(RoRenderer *r, int row, int selected) {
    int y = PY + 56 + row * ROW_H;
    if (selected) ro_draw_rect(r, PX + 9, y, PW - 18, ROW_H - 2, 255, 226, 150, 32);
    else if (row & 1) ro_draw_rect(r, PX + 9, y, PW - 18, ROW_H - 2, 238, 244, 252, 32);
}

/* kind: 0 inventory xN, 1 shop price, 2 shop sell price xN, 3 storage xN, 4 equipped ([E], refine) */
static void draw_item_rows(const RoUi *ui, const RoWorld *w, RoRenderer *r, const int *ids, const int *rows,
                           int n, int kind) {
    char line[96];
    for (int row = 0; row < RO_UI_ROWS && ui->scroll + row < n; row++) {
        int i = ui->scroll + row, id = ids[i];
        const RoItemDef *d = ro_item_def(id);
        int y = PY + 56 + row * ROW_H;
        draw_row_bg(r, row, i == ui->sel);
        ro_draw_icon(r, id, PX + 14, y + 1);
        int equipped = rows && rows[i] != RO_ROW_INV;
        if (equipped) ro_draw_text(r, "[E]", PX + 42, y + 4, 40, 120, 40);
        ro_draw_text(r, d->name, equipped ? PX + 72 : PX + 46, y + 4, 30, 34, 50);
        if (kind == 1) snprintf(line, sizeof line, "%d z", ro_buy_price(RO_PL(w), id));
        else if (kind == 2) snprintf(line, sizeof line, "%d z  x%d", ro_sell_price_for(RO_PL(w), id), ro_inv_count(RO_PL(w), id));
        else if (kind == 3) snprintf(line, sizeof line, "x %d", ro_storage_count(RO_PL(w), id));
        else if (kind == 4) {
            int ref = -1;
            if (rows[i] - 1 == RO_EQUIP_WEAPON) ref = RO_PL(w)->refine_weapon;
            else if (rows[i] - 1 == RO_EQUIP_ARMOR) ref = RO_PL(w)->refine_armor;
            if (ref > 0) snprintf(line, sizeof line, "+%d", ref);
            else snprintf(line, sizeof line, "%d", ro_item_def(id)->price);
        } else snprintf(line, sizeof line, "x %d", ro_inv_count(RO_PL(w), id));
        ro_draw_text(r, line, PX + PW - 20 - ro_text_width(r, line), y + 4, 60, 64, 90);
    }
    /* scroll affordance: a track with a handle sized to the visible share, in the client's window colours */
    if (n > RO_UI_ROWS) {
        int track = RO_UI_ROWS * ROW_H - 4, ty = PY + 56 + 2;
        int hh = track * RO_UI_ROWS / n;
        if (hh < 12) hh = 12;
        int max = n - RO_UI_ROWS, hp = ty + (track - hh) * (max > 0 ? ui->scroll : 0) / (max > 0 ? max : 1);
        ro_draw_rect(r, PX + PW - 9, ty, 7, track, 0xD6, 0xDD, 0xE8, 32);
        ro_draw_rect(r, PX + PW - 8, hp, 5, hh, 0x9E, 0xB6, 0xE4, 32);
    }
    if (n == 0) ro_draw_text(r, "(nothing)", PX + 20, PY + 62, 120, 120, 140);
    if (n > RO_UI_ROWS) {
        snprintf(line, sizeof line, "%d-%d of %d", ui->scroll + 1, ui->scroll + RO_UI_ROWS < n ? ui->scroll + RO_UI_ROWS : n, n);
        ro_draw_text(r, line, PX + PW - 20 - ro_text_width(r, line), PY + 30, 60, 64, 90);
    }
}

/* "Class, Job Lv, cards, endow, ailments, sitting" as one compact line: the status tab has no room for a panel. */
static void status_effects_line(const RoWorld *w, char *out, size_t n) {
    const RoPlayer *p = RO_PL(w);
    char ail[64] = "";
    if (p->status_poison_t > 0) strncat(ail, " Poison", sizeof ail - strlen(ail) - 1);
    if (p->status_stun_t > 0) strncat(ail, " Stun", sizeof ail - strlen(ail) - 1);
    if (p->status_blind_t > 0) strncat(ail, " Blind", sizeof ail - strlen(ail) - 1);
    if (p->status_curse_t > 0) strncat(ail, " Curse", sizeof ail - strlen(ail) - 1);
    if (p->sitting) strncat(ail, " Sitting", sizeof ail - strlen(ail) - 1);
    snprintf(out, n, "%s  %s%s%s", ro_job_name((RoJobId)p->job_id), ail[0] ? ail : " -",
             p->weapon_ele != RO_ELE_NEUTRAL ? "  endow:" : "",
             p->weapon_ele != RO_ELE_NEUTRAL ? ELE_NAMES[p->weapon_ele] : "");
}

static void draw_status(const RoUi *ui, const RoWorld *w, RoRenderer *r) {
    const RoPlayer *p = RO_PL(w);
    RoJobStatBonus jb=ro_job_bonus_stats((RoJobId)p->job_id,p->job_level);
    const int job_bonus[6]={jb.str,jb.agi,jb.vit,jb.intel,jb.dex,jb.luk};
    char line[128];
    for (int i = 0; i < 6; i++) {
        int y = PY + 56 + i * ROW_H;
        draw_row_bg(r, i, i == ui->sel);
        int v = ro_stat(p, i);
        snprintf(line, sizeof line, "%s", STAT_NAMES[i]);
        ro_draw_text(r, line, PX + 20, y + 4, 30, 34, 50);
        if (job_bonus[i]) snprintf(line, sizeof line, "%d (+%d)", v, job_bonus[i]);
        else snprintf(line, sizeof line, "%d", v);
        ro_draw_text(r, line, PX + 80, y + 4, 30, 34, 50);
        if (v < RO_MAX_STAT) {
            int cost = ro_stat_cost(v), ok = p->status_points >= cost;
            snprintf(line, sizeof line, "+  (%d)", cost);
            ro_draw_text(r, line, PX + (job_bonus[i] ? 180 : 120), y + 4, ok ? 30 : 150, ok ? 110 : 150, ok ? 40 : 160);
        }
    }
    int x = PX + 260, y = PY + 60;
    const char *fmt[] = { "Lv %d   Exp %d%%", "Job %s", "Job Lv %d (%d%%)", "HP %d / %d", "SP %d / %d",
                          "ATK %d + %d", "DEF %d", "HIT %d  FLEE %d", "CRIT %d.%d%%", "Zeny %d" };
    int expct = p->exp_next ? (int)((long)p->exp * 100 / p->exp_next) : 0;
    int jexpct = p->job_exp_next ? (int)((long)p->job_exp * 100 / p->job_exp_next) : 0;
    snprintf(line, sizeof line, fmt[0], p->level, expct); ro_draw_text(r, line, x, y, 30, 34, 50); y += 22;
    snprintf(line, sizeof line, fmt[1], ro_job_name((RoJobId)p->job_id)); ro_draw_text(r, line, x, y, 30, 34, 50); y += 22;
    snprintf(line, sizeof line, fmt[2], p->job_level, jexpct); ro_draw_text(r, line, x, y, 30, 34, 50); y += 22;
    snprintf(line, sizeof line, fmt[3], p->hp, p->max_hp); ro_draw_text(r, line, x, y, 30, 34, 50); y += 22;
    snprintf(line, sizeof line, fmt[4], p->sp, p->max_sp); ro_draw_text(r, line, x, y, 30, 34, 50); y += 22;
    snprintf(line, sizeof line, fmt[5], p->atk, p->weapon_atk); ro_draw_text(r, line, x, y, 30, 34, 50); y += 22;
    snprintf(line, sizeof line, fmt[6], p->def); ro_draw_text(r, line, x, y, 30, 34, 50); y += 22;
    snprintf(line, sizeof line, fmt[7], p->hit, p->flee); ro_draw_text(r, line, x, y, 30, 34, 50); y += 22;
    snprintf(line, sizeof line, fmt[8], p->cri / 10, p->cri % 10); ro_draw_text(r, line, x, y, 30, 34, 50); y += 22;
    snprintf(line, sizeof line, fmt[9], p->gold); ro_draw_text(r, line, x, y, 30, 34, 50);

    /* Equipped items, one row each, under the stat list: the client's status window shows them the same way. */
    int ey = PY + 236;
    for (int i = 0; i < N_EQUIP_ROWS; i++) {
        int id = ro_equip_id(p, EQUIP_ROWS[i].slot);
        if (id <= 0) continue;
        int ref = EQUIP_ROWS[i].slot == RO_EQUIP_WEAPON ? p->refine_weapon
                : EQUIP_ROWS[i].slot == RO_EQUIP_ARMOR ? p->refine_armor : 0;
        if (ref > 0) snprintf(line, sizeof line, "%s %s +%d", EQUIP_ROWS[i].label, ro_item_def(id)->name, ref);
        else snprintf(line, sizeof line, "%s %s", EQUIP_ROWS[i].label, ro_item_def(id)->name);
        ro_draw_text(r, line, PX + 20 + (i % 2) * 220, ey + (i / 2) * 16, 30, 34, 50);
    }
    /* Cards, class and status effects, then the status points line: all 12 px, two rows above the hint. */
    char cards[64] = "";
    if (p->card_weapon) { snprintf(cards, sizeof cards, "W:%s", ro_item_def(p->card_weapon)->name); }
    if (p->card_armor) {
        snprintf(cards + strlen(cards), sizeof cards - strlen(cards), "%sA:%s",
                 cards[0] ? "  " : "", ro_item_def(p->card_armor)->name);
    }
    if (cards[0]) { snprintf(line, sizeof line, "Cards  %s", cards); ro_draw_text(r, line, PX + 20, ey + 64, 60, 64, 90); }
    status_effects_line(w, line, sizeof line);
    ro_draw_text(r, line, PX + 20, ey + 80, 60, 64, 90);
    snprintf(line, sizeof line, "Status points: %d", p->status_points);
    ro_draw_text(r, line, x, y + 24, p->status_points ? 200 : 60, p->status_points ? 90 : 64, p->status_points ? 20 : 90);
}

/* Body and hair colour: the client's own dye slots (data/palette), selected here because the device has no
 * other way to reach them. A missing variant draws the base sprite, so the row stays usable without art. */
static void draw_look(const RoUi *ui, const RoWorld *w, RoRenderer *r) {
    static const char *const what[2] = { "Body colour", "Hair colour" };
    const int pal[2] = { RO_PL(w)->body_pal, RO_PL(w)->head_pal };
    char line[96];
    for (int i = 0; i < 2; i++) {
        int y = PY + 56 + i * ROW_H;
        draw_row_bg(r, i, i == ui->sel);
        ro_draw_text(r, what[i], PX + 20, y + 4, 30, 34, 50);
        if (pal[i] == 0) snprintf(line, sizeof line, "default (%d of %d)", 1, RO_MAX_PAL);
        else snprintf(line, sizeof line, "%d of %d", pal[i] + 1, RO_MAX_PAL);
        ro_draw_text(r, line, PX + 160, y + 4, 30, 34, 50);
    }
    int x = PX + 260, y = PY + 60;
    ro_draw_text(r, "Staged with", x, y, 60, 64, 90); y += 24;
    ro_draw_text(r, "tools/ro_assets.sh --palette", x, y, 60, 64, 90); y += 34;
    ro_draw_text(r, "from your own legally obtained data.grf.", x, y, 60, 64, 90);
    snprintf(line, sizeof line, "%d variants on the card", RO_MAX_PAL);
    ro_draw_text(r, line, x, y + 26, 60, 64, 90);
}

static void draw_pet_craft(const RoUi *ui, const RoWorld *w, RoRenderer *r, const int *ids, int n) {
    const RoPlayer *p = RO_PL(w);
    char line[128];
    if (p->pet_egg > 0) {
        snprintf(line, sizeof line, "Pet: %s   %s (%d)   Hunger %d%%",
                 ro_item_def(p->pet_egg)->name, ro_pet_intimacy_name(p->pet_intimacy),
                 p->pet_intimacy, p->pet_hunger);
    } else {
        snprintf(line, sizeof line, "No active pet (use Taming Item or Egg in Items)");
    }
    ro_draw_text(r, line, PX + 16, PY + 56, 40, 52, 80);
    for (int row = 0; row < RO_UI_ROWS - 1 && ui->scroll + row < n; row++) {
        int i = ui->scroll + row;
        int act = ids[i];
        int y = PY + 82 + row * ROW_H;
        draw_row_bg(r, row + 1, i == ui->sel);
        const char *label = "Action";
        const char *note = "";
        switch (act) {
        case RO_PET_ACT_SIT:
            label = p->sitting ? "Stand up" : "Sit down";
            note = p->sitting ? "Sitting (2x regen)" : "2x HP/SP regen";
            break;
        case RO_PET_ACT_FEED:
            label = "Feed Pet";
            note = "Pet Food / Juice";
            break;
        case RO_PET_ACT_RETURN:
            label = "Return Pet to Egg";
            note = "Store in inventory";
            break;
        case RO_PET_ACT_BREW_RED:    label = "Brew Red Potion";    note = "Bowl+Bottle+Red Herb"; break;
        case RO_PET_ACT_BREW_YELLOW: label = "Brew Yellow Potion"; note = "Bowl+Bottle+Yel Herb"; break;
        case RO_PET_ACT_BREW_WHITE:  label = "Brew White Potion";  note = "Bowl+Bottle+Wht Herb"; break;
        case RO_PET_ACT_BREW_BLUE:   label = "Brew Blue Potion";   note = "Bowl+Bottle+Blue Herb"; break;
        case RO_PET_ACT_FORGE_SWORD:       label = "Forge Sword";       note = "2x Iron"; break;
        case RO_PET_ACT_FORGE_KATANA:      label = "Forge Katana";      note = "3x Steel"; break;
        case RO_PET_ACT_FORGE_FIRE_KATANA: label = "Forge Fire Katana"; note = "3x Steel + Flame Heart"; break;
        case RO_PET_ACT_FORGE_TWOHAND:     label = "Forge 2H Sword";    note = "5x Steel"; break;
        }
        ro_draw_text(r, label, PX + 20, y + 4, 30, 34, 50);
        if (note[0]) ro_draw_text(r, note, PX + PW - 24 - ro_text_width(r, note), y + 4, 60, 64, 90);
    }
}

static void draw_skills(const RoUi *ui, const RoWorld *w, RoRenderer *r, const int *ids, int n) {
    const RoPlayer *p = RO_PL(w);
    RoSkillId active = ro_player_active_skill(p);
    char line[96];
    for (int row = 0; row < RO_UI_ROWS && ui->scroll + row < n; row++) {
        int i = ui->scroll + row;
        RoSkillId id = (RoSkillId)ids[i];
        int y = PY + 56 + row * ROW_H;
        draw_row_bg(r, row, i == ui->sel);
        if (id == active) ro_draw_text(r, "[X]", PX + 18, y + 4, 40, 120, 40);
        ro_draw_text(r, ro_skill_name(id), PX + 52, y + 4, 30, 34, 50);
        int lv = ro_skill_level(p, id);
        int sp = ro_skill_sp_cost(p, id);
        if (id == RO_SKILL_ASURA_STRIKE) snprintf(line, sizeof line, "Lv %d   All SP", lv);
        else if (id == RO_SKILL_MAMMONITE) snprintf(line, sizeof line, "Lv %d   %d SP + %dz", lv, sp, 100 * lv);
        else if (id == RO_SKILL_CART_TERMINATION) snprintf(line, sizeof line, "Lv %d   %d SP + %dz", lv, sp, 500 + 100 * lv);
        else if (id == RO_SKILL_BASH && lv == 0) snprintf(line, sizeof line, "Base   %d SP", sp);
        else snprintf(line, sizeof line, "Lv %d   %d SP", lv, sp);
        ro_draw_text(r, line, PX + PW - 24 - ro_text_width(r, line), y + 4, 60, 64, 90);
    }
}

/* "Become a Knight? This resets Job Level to 1." — A advances, B cancels. */
/* The Co-op tab: two actions, the editable host address and Leave. The editor uses the same
 * up/down and left/right edges as character creation; no extra input path is needed on the Miyoo. */
static void draw_coop(const RoUi *ui, RoRenderer *r) {
    char line[96];
    for (int i = 0; i < RO_COOP_ROWS; i++) {
        int on = i == ui->sel;
        if (i == RO_COOP_ADDRESS)
            snprintf(line, sizeof line, "Address [%d]: %s", ui->coop_octet + 1, ui->coop_addr);
        else {
            static const char *const names[RO_COOP_ROWS] = { "Host game", "Join game", "", "Leave session" };
            snprintf(line, sizeof line, "%s", names[i]);
        }
        ro_draw_text(r, line, PX + 20, LIST_Y + 10 + i * ROW_H, on ? 255 : 40, on ? 230 : 52, on ? 80 : 80);
    }
    ro_draw_text(r, "Join a host with the same build and map set.", PX + 20, LIST_Y + 10 + RO_COOP_ROWS * ROW_H,
                 40, 52, 80);
}

static void draw_confirm(const RoUi *ui, const RoWorld *w, RoRenderer *r) {
    char line[128];
    int job = ui->slot;
    ro_draw_panel(r, PX + 60, PY + 110, PW - 120, 140, "Job change");
    snprintf(line, sizeof line, "Become a %s?", job >= 0 ? ro_job_name((RoJobId)job) : "?");
    ro_draw_text(r, line, PX + 60 + (PW - 120 - ro_text_width(r, line)) / 2, PY + 150, 30, 34, 50);
    ro_draw_text(r, "Job Level and Job EXP start again at 1.", PX + 80, PY + 178, 60, 64, 90);
    snprintf(line, sizeof line, "Now: %s, Job Lv %d", ro_job_name((RoJobId)RO_PL(w)->job_id), RO_PL(w)->job_level);
    ro_draw_text(r, line, PX + 80, PY + 196, 60, 64, 90);
    ro_draw_text(r, "A yes    B no", PX + 80, PY + 220, 40, 52, 80);
}

/* NPC script dialog: the client's message window (name, text, a Next/Close hint) and a choice list above it.
 * rAthena colour codes (^RRGGBB) set the colour of the text after them. */
static void draw_talk_line(RoRenderer *r, const char *s, int x, int y) {
    int cr = 30, cg = 34, cb = 50;
    char seg[RO_VM_STR];
    while (*s) {
        int n = 0;
        while (s[n] && !(s[n] == '^' && strspn(s + n + 1, "0123456789abcdefABCDEF") >= 6)) n++;
        if (n) {
            snprintf(seg, sizeof seg, "%.*s", n, s);
            ro_draw_text(r, seg, x, y, cr, cg, cb);
            x += ro_text_width(r, seg);
            s += n;
        }
        if (*s == '^') {
            unsigned v = (unsigned)strtoul((char[7]){ s[1], s[2], s[3], s[4], s[5], s[6], 0 }, NULL, 16);
            cr = (int)(v >> 16 & 255); cg = (int)(v >> 8 & 255); cb = (int)(v & 255);
            if (cr + cg + cb == 0) { cr = 30; cg = 34; cb = 50; }   /* ^000000 = back to the default ink */
            s += 7;
        }
    }
}

/* Width of a dialog line without its ^RRGGBB colour codes. */
static int talk_width(RoRenderer *r, const char *s, int n) {
    char plain[RO_VM_STR];
    int k = 0;
    for (int i = 0; i < n && k < RO_VM_STR - 1; i++) {
        if (s[i] == '^' && i + 6 < n && strspn(s + i + 1, "0123456789abcdefABCDEF") >= 6) { i += 6; continue; }
        plain[k++] = s[i];
    }
    plain[k] = 0;
    return ro_text_width(r, plain);
}

/* Word-wraps one script line to max_w px into out[] (at most max_out lines; returns how many). A line that starts
 * after a break gets the colour code that was active there, so a coloured phrase keeps its colour across lines.
 * The client's message window is wider than ours, so rAthena's own line breaks are not enough. */
enum { TALK_MAX_VIS = 25 };
static int talk_wrap(RoRenderer *r, const char *s, int max_w, char out[][RO_VM_STR + 8], int max_out) {
    int n_out = 0;
    char colour[8] = "";
    while (*s && n_out < max_out) {
        int len = (int)strlen(s), cut = len;
        if (talk_width(r, s, len) > max_w) {
            cut = 0;
            for (int i = 1; i <= len; i++)
                if ((s[i] == ' ' || s[i] == 0) && talk_width(r, s, i) <= max_w) cut = i;
            if (cut == 0) {                        /* one word wider than the window: break it */
                cut = 1;
                while (cut < len && talk_width(r, s, cut + 1) <= max_w) cut++;
            }
        }
        snprintf(out[n_out++], RO_VM_STR + 8, "%s%.*s", colour, cut, s);
        for (int i = 0; i + 6 < cut; i++)           /* the last colour code in this piece carries over */
            if (s[i] == '^' && strspn(s + i + 1, "0123456789abcdefABCDEF") >= 6) snprintf(colour, sizeof colour, "%.7s", s + i);
        s += cut;
        while (*s == ' ') s++;
    }
    return n_out;
}

static void draw_talk(const RoUi *ui, const RoWorld *w, RoRenderer *r) {
    const RoNpcVm *vm = w->vm;
    int talker = ro_vm_talker(vm);
    char name[RO_NAME_LEN] = "";
    for (int i = 0; i < w->map.n_npcs; i++)
        if (talker >= 0 && w->map.npcs[i].script == talker + 1) snprintf(name, sizeof name, "%s", w->map.npcs[i].name);
    static char vis[RO_VM_LINES * 4][RO_VM_STR + 8];
    int n_vis = 0;
    for (int i = 0; i < ro_vm_lines(vm) && n_vis < RO_VM_LINES * 4; i++) {
        const char *line = ro_vm_line(vm, i);
        if (!*line) { vis[n_vis++][0] = 0; continue; }
        n_vis += talk_wrap(r, line, PW - 28, vis + n_vis, RO_VM_LINES * 4 - n_vis);
    }
    int first = n_vis > TALK_MAX_VIS ? n_vis - TALK_MAX_VIS : 0;   /* the newest lines stay, like the client */
    int shown = n_vis - first, rows = shown > 3 ? shown : 3;
    const int x = PX, h = 56 + rows * 16, y = RO_SCREEN_H - h - 8;   /* + a row for the next/close hint */
    ro_draw_panel(r, x, y, PW, h, name[0] ? name : "...");
    for (int i = 0; i < shown; i++) draw_talk_line(r, vis[first + i], x + 14, y + 26 + i * 16);
    int st = ro_vm_state(vm), n = ro_vm_choices(vm);
    if (st == RO_VM_NEXT) ro_draw_text(r, "A next", x + PW - 70, y + h - 20, 40, 52, 80);
    else if (st == RO_VM_CLOSE) ro_draw_text(r, "A close", x + PW - 76, y + h - 20, 40, 52, 80);
    if (st == RO_VM_MENU && n > 0) {
        int max_rows = (y - 44) / ROW_H;
        if (max_rows < 3) max_rows = 3;
        int vis_n = n < max_rows ? n : max_rows;
        int top = 0;
        if (ui->sel >= vis_n) top = ui->sel - vis_n + 1;
        if (top + vis_n > n) top = n - vis_n;
        int mh = 34 + vis_n * ROW_H, my = y - mh - 6;
        if (my < 4) my = 4;
        ro_draw_panel(r, x + 60, my, PW - 120, mh, "Choose");
        for (int i = 0; i < vis_n; i++) {
            int ci = top + i;
            int ry = my + 26 + i * ROW_H;
            if (ci == ui->sel) ro_draw_rect(r, x + 68, ry, PW - 136, ROW_H - 2, 160, 190, 230, 24);
            draw_talk_line(r, ro_vm_choice(vm, ci), x + 76, ry + 6);
        }
    }
}

/* Kafra storage: the inventory on the left, the storage on the right, A moves one item between them. */
static void draw_storage(const RoUi *ui, const RoWorld *w, RoRenderer *r, const int *ids, int n) {
    char line[128];
    int used = 0;
    for (int i = 0; i < RO_MAX_STORAGE; i++) if (RO_PL(w)->storage[i] != ITEM_NONE) used++;
    const char *title = (ui->npc >= 0 && ui->npc < w->map.n_npcs) ? w->map.npcs[ui->npc].name : "Kafra Storage";
    ro_draw_panel(r, PX, PY, PW, PH, title);
    snprintf(line, sizeof line, "%s%s     %d / %d slots used",
             ui->pane == RO_STORE_PANE_INV ? "> Inventory" : "Inventory",
             ui->pane == RO_STORE_PANE_STORE ? " > Storage" : "  Storage",
             used, RO_MAX_STORAGE);
    ro_draw_text(r, line, PX + 14, PY + 26, 40, 52, 80);
    draw_list_bg(r, PX + 8, LIST_Y, PW - 16, LIST_H);
    draw_item_rows(ui, w, r, ids, NULL, n, ui->pane == RO_STORE_PANE_STORE ? 3 : 0);
    ro_draw_text(r, "</> pane   A move 1   B close", PX + 12, PY + PH - 24, 40, 52, 80);
    draw_close_button(r, PX + PW - 56, PY + PH - 30);
}

/* ---- the gameplay HUD: the client's Basic Info window, its item shortcut bar and a chat box ----
 * basic_interface\basewin_bg (280x120) is the Basic Info window with its slots baked in: two gauge troughs at
 * x 110..194 (HP y 22..30, SP y 43..51), a grey level box at x 6..196 y 72..96, the weight/zeny strip under the
 * rule at y 99, and a button column from x 200. shortitem_bg (280x34) is the F1 shortcut bar: nine 24x24 wells on
 * a 29 px pitch starting at (5, 5). Offsets are measured from the bitmaps. Without them the same layout is drawn
 * from rectangles, so an asset-free build keeps every number. The renderer caches at most 32 UI bitmaps and never
 * evicts, so the HUD adds six (window, bar, four buttons) and leaves headroom. */
#define BW_X 2
#define BW_Y 2
#define BW_W 280
#define BW_H 120
#define SC_X (RO_SCREEN_W - 282)
#define SC_Y 2
#define SC_W 280
#define SC_H 34

/* A gauge in one of basewin's troughs: the client's blue fill, red once HP drops under a quarter. */
static void draw_gauge(RoRenderer *r, int x, int y, int w, int h, int cur, int max, int low_red) {
    if (max <= 0) max = 1;
    if (cur < 0) cur = 0;
    if (cur > max) cur = max;
    int fw = (int)((long)(w - 2) * cur / max);
    int red = low_red && cur * 4 < max;
    if (fw > 0) {
        ro_draw_rect(r, x + 1, y + 1, fw, h - 2, red ? 0xE0 : 0x5A, red ? 0x30 : 0x86, red ? 0x30 : 0xE8, 32);
        ro_draw_rect(r, x + 1, y + 1, fw, 2, red ? 0xFF : 0xB4, red ? 0x9C : 0xCE, red ? 0x9C : 0xFF, 32);  /* gloss */
    }
}

static void draw_basic_info(const RoUi *ui, const RoWorld *w, RoRenderer *r) {
    const RoPlayer *p = RO_PL(w);
    const int x = BW_X, y = BW_Y;
    char line[64];
    if (!ro_draw_ui_icon(r, "basewin_bg", x, y, BW_W, BW_H)) {
        ro_draw_panel(r, x, y, BW_W, BW_H, NULL);
        ro_draw_rect(r, x + 110, y + 22, 85, 9, 0xA2, 0xA6, 0xAA, 32);
        ro_draw_rect(r, x + 110, y + 43, 85, 9, 0xA2, 0xA6, 0xAA, 32);
        ro_draw_rect(r, x + 6, y + 72, 191, 25, 0xE5, 0xE7, 0xEA, 32);
        ro_draw_rect(r, x + 2, y + 99, 198, 1, 0xC0, 0xC0, 0xC0, 32);
        ro_draw_rect(r, x + 200, y + 17, 1, BW_H - 18, 0xC0, 0xC0, 0xC0, 32);
    }
    /* Title bar: the job, white on the gloss with the client's one-pixel shadow. */
    const char *job = ro_job_name((RoJobId)p->job_id);
    ro_draw_text(r, job, x + 7, y + 1, 0x1E, 0x28, 0x3C);
    ro_draw_text(r, job, x + 6, y + 0, 255, 255, 255);
    /* Status tags under the gauges (the -25% HIT/ATK of an ailment must be visible without a window). */
    char tags[32] = "";
    if (p->sitting) strncat(tags, "Sit ", sizeof tags - strlen(tags) - 1);
    if (p->status_poison_t > 0) strncat(tags, "Psn ", sizeof tags - strlen(tags) - 1);
    if (p->status_stun_t > 0) strncat(tags, "Stn ", sizeof tags - strlen(tags) - 1);
    if (p->status_blind_t > 0) strncat(tags, "Bld ", sizeof tags - strlen(tags) - 1);
    if (p->status_curse_t > 0) strncat(tags, "Crs ", sizeof tags - strlen(tags) - 1);
    if (tags[0]) ro_draw_text(r, tags, x + 8, y + 56, 0xC0, 0x20, 0x20);
    /* HP / SP: "HP cur / max" right-aligned against the trough. The client prints the numbers under the gauge in a
     * 9 px face; the 12 px TTF here does not fit between the two troughs, so they sit on the gauge's own line. */
    snprintf(line, sizeof line, "HP %d / %d", p->hp, p->max_hp);
    ro_draw_text(r, line, x + 105 - ro_text_width(r, line), y + 20, 0, 0, 0);
    draw_gauge(r, x + 110, y + 22, 85, 9, p->hp, p->max_hp, 1);
    snprintf(line, sizeof line, "SP %d / %d", p->sp, p->max_sp);
    ro_draw_text(r, line, x + 105 - ro_text_width(r, line), y + 41, 0, 0, 0);
    draw_gauge(r, x + 110, y + 43, 85, 9, p->sp, p->max_sp, 0);
    /* Grey box: Base Lv and Job Lv side by side, each over its EXP bar (two stacked lines do not fit in 25 px). */
    snprintf(line, sizeof line, "Base Lv. %d", p->level);
    ro_draw_text(r, line, x + 12, y + 72, 0, 0, 0);
    ro_draw_rect(r, x + 12, y + 88, 84, 5, 0xB6, 0xB6, 0xB6, 32);
    draw_gauge(r, x + 12, y + 88, 84, 5, p->exp, p->exp_next, 0);
    snprintf(line, sizeof line, "Job Lv. %d", p->job_level);
    ro_draw_text(r, line, x + 106, y + 72, 0, 0, 0);
    ro_draw_rect(r, x + 106, y + 88, 84, 5, 0xB6, 0xB6, 0xB6, 32);
    draw_gauge(r, x + 106, y + 88, 84, 5, p->job_exp, p->job_exp_next, 0);
    /* Strip: weight (red from half capacity, where natural regeneration stops) and zeny. */
    int wt = ro_player_weight(p) / 10, wmax = ro_player_max_weight(p) / 10;
    char zeny[32];
    snprintf(zeny, sizeof zeny, "Zeny : %d", p->gold);
    int zeny_x = x + 196 - ro_text_width(r, zeny);
    int zeny_y = y + 102;
    snprintf(line, sizeof line, "Weight : %d / %d", wt, wmax);
    if (x + 8 + ro_text_width(r, line) + 8 > zeny_x) {
        ro_draw_rect(r, x, y + BW_H, BW_W, 18, 0xF2, 0xF2, 0xF2, 32);
        zeny_x = x + 8;
        zeny_y = y + BW_H;
    }
    int heavy = wmax > 0 && wt * 2 >= wmax;
    ro_draw_text(r, line, x + 8, y + 102, heavy ? 0xC0 : 0, heavy ? 0x20 : 0, heavy ? 0x20 : 0);
    ro_draw_text(r, zeny, zeny_x, zeny_y, 0, 0, 0);
    /* Button column: the client's own keys, the one for the open menu tab drawn pressed. START opens the menu. */
    static const char *const btn[4][2] = { { "btn_status_off", "btn_status_on" }, { "btn_items_off", "btn_items_on" },
                                           { "btn_equip_off", "btn_equip_on" }, { "btn_option_off", "btn_option_on" } };
    int open_btn = ui->mode != RO_UI_MENU ? -1 : ui->tab == RO_TAB_STATUS ? 0 : ui->tab == RO_TAB_ITEMS ? 1 : -1;
    for (int i = 0; i < 4; i++) {
        int bx = x + 207 + (i % 2) * 34, by = y + 22 + (i / 2) * 24;
        ro_draw_ui_icon(r, btn[i][i == open_btn], bx, by, 30, 20);   /* no bitmap, no key: the labels are baked in */
    }
    if (p->status_points > 0) {   /* the client shows the points only in its Status window: point at it */
        snprintf(line, sizeof line, "Pts %d", p->status_points);
        ro_draw_text(r, line, x + 207, y + 72, 0xC0, 0x60, 0x10);
        ro_draw_text(r, "START", x + 207, y + 84, 0xC0, 0x60, 0x10);
    }
}

/* The shortcut bar: the potions the player carries, in the first wells, with the stack count in the corner. */
static void draw_shortcut_bar(const RoWorld *w, RoRenderer *r) {
    static const int item[2] = { ITEM_POTION, ITEM_POTION_HIGH };
    if (!ro_draw_ui_icon(r, "shortitem_bg", SC_X, SC_Y, SC_W, SC_H)) {
        ro_draw_rect(r, SC_X, SC_Y, SC_W, SC_H, 0xC2, 0xC2, 0xC2, 32);
        ro_draw_rect(r, SC_X + 1, SC_Y + 1, SC_W - 2, SC_H - 2, 255, 255, 255, 32);
        for (int i = 0; i < 9; i++) ro_draw_rect(r, SC_X + 4 + 29 * i, SC_Y + 4, 26, 26, 0xC2, 0xC2, 0xC2, 32);
    }
    char line[16];
    for (int i = 0; i < 2; i++) {
        int n = ro_inv_count(RO_PL(w), item[i]);
        int sx = SC_X + 5 + 29 * i, sy = SC_Y + 5;
        if (n <= 0) continue;
        ro_draw_icon(r, item[i], sx, sy);
        snprintf(line, sizeof line, "%d", n);
        int tx = sx + 24 - ro_text_width(r, line);
        ro_draw_text(r, line, tx + 1, sy + 12, 255, 255, 255);   /* white halo so the count reads on any icon */
        ro_draw_text(r, line, tx, sy + 11, 0, 0, 0);
    }
}

/* The chat box: the client's translucent dark pane, bottom left, with the last game message and the NPC prompt. */
static void draw_chat_box(const RoWorld *w, RoRenderer *r) {
    int near = ro_npc_near(w);
    int talk = near >= 0 && !w->paused;
    if (RO_PL(w)->msg_t <= 0 && !talk) return;
    const int x = 2, h = 46, y = RO_SCREEN_H - h - 2, cw = 380;
    ro_draw_rect(r, x, y, cw, h, 0, 0, 0, 14);
    ro_draw_rect(r, x, y, cw, 1, 0x80, 0x80, 0x80, 20);
    if (RO_PL(w)->msg_t > 0) ro_draw_text(r, RO_PL(w)->msg, x + 6, y + 6, 255, 255, 255);
    if (talk) {
        char line[96];
        snprintf(line, sizeof line, "B: talk to %s", w->map.npcs[near].name);
        ro_draw_text(r, line, x + 6, y + 26, 0xA0, 0xD8, 0xFF);
    }
}

static void draw_quests(const RoUi *ui, const RoWorld *w, RoRenderer *r) {
    const RoPlayer *p = RO_PL(w);
    int has_culvert = p->quest_state > 0;
    int show_culvert = has_culvert && ui->scroll == 0;
    int ids[RO_UI_ROWS];
    int first_script = ui->scroll > 0 ? ui->scroll - has_culvert : 0;
    int n = ro_vm_quests(w->vm, first_script, ids, RO_UI_ROWS - show_culvert) + has_culvert;
    if (n == 0) {
        ro_draw_text(r, "No active or completed quests yet.", PX + 20, PY + 64, 90, 96, 116);
        return;
    }
    for (int row = 0; row < RO_UI_ROWS && ui->scroll + row < n; row++) {
        int y = PY + 56 + row * ROW_H;
        int st;
        char line[96];
        draw_row_bg(r, row, ui->scroll + row == ui->sel);
        if (show_culvert && row == 0) {
            st = p->quest_state;
            if (st == 1) {
                int kills = p->quest_kills < RO_QUEST_PORING_TARGET ? p->quest_kills : RO_QUEST_PORING_TARGET;
                snprintf(line, sizeof line, "Culvert Guard: %d/%d Porings", kills, RO_QUEST_PORING_TARGET);
            } else {
                snprintf(line, sizeof line, "Culvert Guard");
            }
        } else {
            int qid = ids[row - show_culvert];
            st = ro_vm_get_int(w->vm, RO_VS_CHAR, "__quest", qid);
            snprintf(line, sizeof line, "Quest #%d", qid);
        }
        ro_draw_text(r, line, PX + 20, y + 4, 30, 34, 50);
        if (st >= 2)
            ro_draw_text(r, "[Complete]", PX + PW - 110, y + 4, 30, 120, 45);
        else
            ro_draw_text(r, "[Active]", PX + PW - 110, y + 4, 40, 80, 180);
    }
}

/* Append one compact buff timer entry into a stack buffer (0 heap allocs). */
static void append_buff(char *buf, size_t sz, size_t *pos, const char *tag, int ticks) {
    if (ticks <= 0 || *pos + 12 >= sz) return;
    int sec = 1 + (ticks - 1) / RO_TICKS_PER_SEC;
    int w = snprintf(buf + *pos, sz - *pos, "%s%s %ds", *pos ? "  " : "", tag, sec);
    if (w > 0) {
        size_t uw = (size_t)w;
        *pos = (*pos + uw < sz) ? (*pos + uw) : (sz - 1);
    }
}

/* Gameplay HUD polish (AG-NM-04): active buff timers + nearest warp compass (0 heap allocs). */
static void draw_hud_buffs_and_compass(const RoWorld *w, RoRenderer *r) {
    const RoPlayer *p = RO_PL(w);
    char bbuf[128];
    size_t bp = 0;
    bbuf[0] = 0;
    append_buff(bbuf, sizeof bbuf, &bp, "Bles", p->blessing_t);
    append_buff(bbuf, sizeof bbuf, &bp, "AGI",  p->inc_agi_t);
    append_buff(bbuf, sizeof bbuf, &bp, "Kyrie", p->kyrie_t);
    append_buff(bbuf, sizeof bbuf, &bp, "Endr", p->endure_t);
    append_buff(bbuf, sizeof bbuf, &bp, "Assm", p->assumptio_t);
    append_buff(bbuf, sizeof bbuf, &bp, "MagB", p->magnum_t);
    append_buff(bbuf, sizeof bbuf, &bp, "Quik", p->quicken_t);
    append_buff(bbuf, sizeof bbuf, &bp, "Glor", p->gloria_t);
    append_buff(bbuf, sizeof bbuf, &bp, "MaxP", p->maximize_t);
    append_buff(bbuf, sizeof bbuf, &bp, "Magn", p->magnificat_t);
    if (bp > 0) {
        int bw = ro_text_width(r, bbuf) + 12;
        if (bw > RO_SCREEN_W - 20) bw = RO_SCREEN_W - 20;
        ro_draw_rect(r, 8, 126, bw, 18, 14, 20, 34, 24);
        ro_draw_text(r, bbuf, 14, 128, 160, 235, 255);
    }

    if (w->map.n_warps > 0) {
        int px = (int)(p->pos.x / RO_TILE), py = (int)(p->pos.y / RO_TILE);
        int best = -1, best_d2 = 0x7FFFFFFF;
        for (int i = 0; i < w->map.n_warps; i++) {
            int dx = w->map.warps[i].x - px, dy = w->map.warps[i].y - py;
            int d2 = dx * dx + dy * dy;
            if (d2 < best_d2) { best_d2 = d2; best = i; }
        }
        if (best >= 0) {
            const RoWarp *wp = &w->map.warps[best];
            int dx = wp->x - px, dy = wp->y - py;
            int adx = dx < 0 ? -dx : dx, ady = dy < 0 ? -dy : dy;
            int dist = adx > ady ? adx : ady;
            const char *dir = "HERE";
            if (dist > 0) {
                if (ady * 2 < adx) dir = dx > 0 ? "E" : "W";
                else if (adx * 2 < ady) dir = dy > 0 ? "S" : "N";
                else if (dx > 0 && dy < 0) dir = "NE";
                else if (dx > 0 && dy > 0) dir = "SE";
                else if (dx < 0 && dy > 0) dir = "SW";
                else dir = "NW";
            }
            char cbuf[64];
            snprintf(cbuf, sizeof cbuf, "Warp %s %dt -> %.16s", dir, dist, wp->dest);
            int cw = ro_text_width(r, cbuf) + 12;
            ro_draw_rect(r, RO_SCREEN_W - cw - 8, 8, cw, 18, 14, 20, 34, 24);
            ro_draw_text(r, cbuf, RO_SCREEN_W - cw - 2, 10, 255, 230, 140);
        }
    }
}

void ro_ui_draw(const RoUi *ui, const RoWorld *w, RoRenderer *r) {
    int game = ui->mode != RO_UI_SELECT && ui->mode != RO_UI_CREATE;   /* the pre-game screens have no HUD */
    if (ui->mode != RO_UI_NONE) ro_draw_rect(r, 0, 0, RO_SCREEN_W, RO_SCREEN_H, 0, 0, 0, 12);
    if (game) {   /* the HUD windows stay undimmed under an open window, as in the client */
        draw_basic_info(ui, w, r);
        draw_shortcut_bar(w, r);
        if (ui->mode == RO_UI_NONE) { draw_chat_box(w, r); draw_hud_buffs_and_compass(w, r); }
    }
    if (ui->mode == RO_UI_NONE) return;
    int ids[64], rows[64];
    int n = ui->mode == RO_UI_MENU && ui->tab == RO_TAB_QUESTS ? 0 : ro_ui_rows(ui, w, ids, 64);
    if (ui->mode == RO_UI_SELECT) {
        char line[96];
        ro_draw_panel(r, PX, PY, PW, PH, "Character select");
        draw_list_bg(r, PX + 8, LIST_Y, PW - 16, LIST_H);
        for (int i = 0; i < ui->n_slots; i++) {
            int y = PY + 56 + i * ROW_H;
            draw_row_bg(r, i, i == ui->sel);
            snprintf(line, sizeof line, "Slot %d", i + 1);
            ro_draw_text(r, line, PX + 20, y + 4, 30, 34, 50);
            if (!ui->slots[i].probed) {
                /* Not read yet: the caller loads a slot only after the cursor rests (RO_SELECT_PREVIEW_MS). */
                ro_draw_text(r, i == ui->sel ? "reading..." : "...", PX + 120, y + 4, 70, 74, 96);
            } else if (ui->slots[i].have) {
                snprintf(line, sizeof line, "Lv %d   %s   %d z", ui->slots[i].level,
                         ui->slots[i].map[0] ? ui->slots[i].map : "-", ui->slots[i].zeny);
                ro_draw_text(r, line, PX + 120, y + 4, 30, 34, 50);
            } else {
                ro_draw_text(r, "- empty -   A to create", PX + 120, y + 4, 70, 74, 96);
            }
        }
        ro_draw_text(r, "A select   up/down move   SELECT quit", PX + 12, PY + PH - 24, 40, 52, 80);
        return;
    }
    if (ui->mode == RO_UI_CREATE) {
        static const char *const what[2] = { "Body colour", "Hair colour" };
        char line[96];
        ro_draw_panel(r, PX, PY, PW, PH, "New character");
        draw_list_bg(r, PX + 8, LIST_Y, PW - 16, LIST_H);
        const int pal[2] = { RO_PL(w)->body_pal, RO_PL(w)->head_pal };
        for (int i = 0; i < RO_CREATE_ROWS; i++) {
            int y = PY + 56 + i * ROW_H;
            draw_row_bg(r, i, i == ui->sel);
            if (i < RO_CREATE_BEGIN) {
                ro_draw_text(r, what[i], PX + 20, y + 4, 30, 34, 50);
                if (pal[i] == 0) snprintf(line, sizeof line, "default (%d of %d)", 1, RO_MAX_PAL);
                else snprintf(line, sizeof line, "%d of %d", pal[i] + 1, RO_MAX_PAL);
                ro_draw_text(r, line, PX + 160, y + 4, 30, 34, 50);
            } else {
                ro_draw_text(r, "Begin", PX + 20, y + 4, 30, 110, 40);
            }
        }
        /* Live preview: the colour rows change this sprite as they change the saved variants. */
        ro_draw_player_preview(r, PX + PW - 88, PY + PH - 64, RO_PL(w)->body_pal, RO_PL(w)->head_pal);
        ro_draw_text(r, "A change   </> change   B back   SELECT quit", PX + 12, PY + PH - 24, 40, 52, 80);
        return;
    }
    if (ui->mode == RO_UI_CONFIRM) {
        draw_confirm(ui, w, r);
        return;
    }
    if (ui->mode == RO_UI_TALK) {
        draw_talk(ui, w, r);
        return;
    }
    if (ui->mode == RO_UI_STORAGE) {
        draw_storage(ui, w, r, ids, n);
        return;
    }
    if (ui->mode == RO_UI_MENU) {
        ro_draw_panel(r, PX, PY, PW, PH, "Menu");
        draw_tabs(r, TAB_NAMES, MENU_TAB_ICONS, RO_TAB_COUNT, ui->tab);
        draw_list_bg(r, PX + 8, LIST_Y, PW - 16, LIST_H);
        if (ui->tab == RO_TAB_STATUS) draw_status(ui, w, r);
        else if (ui->tab == RO_TAB_LOOK) draw_look(ui, w, r);
        else if (ui->tab == RO_TAB_PET) draw_pet_craft(ui, w, r, ids, n);
        else if (ui->tab == RO_TAB_SKILLS) draw_skills(ui, w, r, ids, n);
        else if (ui->tab == RO_TAB_QUESTS) draw_quests(ui, w, r);
        else if (ui->tab == RO_TAB_COOP) draw_coop(ui, r);
        else {
            n = ro_ui_item_rows(ui, w, ids, rows, 64);
            draw_item_rows(ui, w, r, ids, rows, n, 4);
        }
        const char *hint = ui->tab == RO_TAB_STATUS ? "A raise   </> tab   B close   SELECT save + quit"
                         : ui->tab == RO_TAB_LOOK   ? "A change colour   </> tab   B close   SELECT save + quit"
                         : ui->tab == RO_TAB_PET    ? "A act / craft   </> tab   B close   SELECT save + quit"
                         : ui->tab == RO_TAB_SKILLS ? "A bind to X   </> tab   B close   SELECT save + quit"
                         : ui->tab == RO_TAB_QUESTS ? "</> tab   up/down scroll   B close   SELECT save + quit"
                         : ui->tab == RO_TAB_COOP   ? "A host / join / edit address   </> octet   B close"
                                                    : "A use / take off   </> tab   B close   SELECT save + quit";
        ro_draw_text(r, hint, PX + 12, PY + PH - 24, 40, 52, 80);
        draw_close_button(r, PX + PW - 56, PY + PH - 30);
    } else {
        const RoNpc *np = &w->map.npcs[ui->npc];
        ro_draw_panel(r, PX, PY, PW, PH, np->name);
        static const char *const shop_tabs[2] = { "Buy", "Sell" };
        draw_tabs(r, shop_tabs, SHOP_TAB_ICONS, 2, ui->tab);
        draw_list_bg(r, PX + 8, LIST_Y, PW - 16, LIST_H);
        draw_item_rows(ui, w, r, ids, NULL, n, ui->tab == RO_SHOP_BUY ? 1 : 2);
        ro_draw_text(r, ui->tab == RO_SHOP_BUY ? "A buy 1   </> sell   B close" : "A sell 1   </> buy   B close",
                     PX + 12, PY + PH - 24, 40, 52, 80);
        /* The window covers the Basic Info window's Zeny line, so the footer carries the purse, as the client's does. */
        char zeny[32];
        snprintf(zeny, sizeof zeny, "Zeny : %d", RO_PL(w)->gold);
        ro_draw_text(r, zeny, PX + PW - 70 - ro_text_width(r, zeny), PY + PH - 24, 30, 34, 50);
        draw_close_button(r, PX + PW - 56, PY + PH - 30);
    }
}
