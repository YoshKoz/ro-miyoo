/* START menu (Items, Status, Look), NPC shops, the Kafra storage window and the job-change confirmation. See ui.h. */
#include "ui.h"

#include <stdio.h>
#include <string.h>

static const char *STAT_NAMES[6] = { "STR", "AGI", "VIT", "INT", "DEX", "LUK" };
static const char *TAB_NAMES[RO_TAB_COUNT] = { "Items", "Status", "Look" };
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
    const RoPlayer *p = &w->player;
    if (ui->mode == RO_UI_MENU && ui->tab == RO_TAB_STATUS) {
        for (int i = 0; i < 6 && n < max; i++) ids[n++] = i;
    } else if (ui->mode == RO_UI_MENU && ui->tab == RO_TAB_LOOK) {
        for (int i = 0; i < 2 && n < max; i++) ids[n++] = i;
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
    const RoPlayer *p = &w->player;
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
        if (w->pending_job >= 0) {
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
        RoPlayer *p = &w->player;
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
    if (k->start || k->b) { close_ui(ui, w); return 0; }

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
            int *pal = id == 0 ? &w->player.body_pal : &w->player.head_pal;
            *pal = (*pal + 1) % RO_MAX_PAL;
            ro_msg(w, "%s colour %d of %d.", id == 0 ? "Body" : "Hair", *pal + 1, RO_MAX_PAL);
        } else if (ui->mode == RO_UI_MENU && ui->tab == RO_TAB_STATUS) {
            int cost = ro_stat_cost(ro_stat(&w->player, id));
            if (ro_raise_stat(&w->player, id)) ro_msg(w, "%s raised to %d.", STAT_NAMES[id], ro_stat(&w->player, id));
            else if (ro_stat(&w->player, id) >= RO_MAX_STAT) ro_msg(w, "%s is at its maximum.", STAT_NAMES[id]);
            else ro_msg(w, "Need %d status points for %s.", cost, STAT_NAMES[id]);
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
static const char *MENU_TAB_ICONS[RO_TAB_COUNT] = { "menu_icon/bt_item", "menu_icon/bt_status", NULL };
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
        if (kind == 1) snprintf(line, sizeof line, "%d z", d->price);
        else if (kind == 2) snprintf(line, sizeof line, "%d z  x%d", ro_sell_price(id), ro_inv_count(&w->player, id));
        else if (kind == 3) snprintf(line, sizeof line, "x %d", ro_storage_count(&w->player, id));
        else if (kind == 4) {
            int ref = -1;
            if (rows[i] - 1 == RO_EQUIP_WEAPON) ref = w->player.refine_weapon;
            else if (rows[i] - 1 == RO_EQUIP_ARMOR) ref = w->player.refine_armor;
            if (ref > 0) snprintf(line, sizeof line, "+%d", ref);
            else snprintf(line, sizeof line, "%d", ro_item_def(id)->price);
        } else snprintf(line, sizeof line, "x %d", ro_inv_count(&w->player, id));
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
    const RoPlayer *p = &w->player;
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
    const RoPlayer *p = &w->player;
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
    const int pal[2] = { w->player.body_pal, w->player.head_pal };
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
    ro_draw_text(r, "from your own data.grf.", x, y, 60, 64, 90);
    snprintf(line, sizeof line, "%d variants on the card", RO_MAX_PAL);
    ro_draw_text(r, line, x, y + 26, 60, 64, 90);
}

/* "Become a Knight? This resets Job Level to 1." — A advances, B cancels. */
static void draw_confirm(const RoUi *ui, const RoWorld *w, RoRenderer *r) {
    char line[128];
    int job = ui->slot;
    ro_draw_panel(r, PX + 60, PY + 110, PW - 120, 140, "Job change");
    snprintf(line, sizeof line, "Become a %s?", job >= 0 ? ro_job_name((RoJobId)job) : "?");
    ro_draw_text(r, line, PX + 60 + (PW - 120 - ro_text_width(r, line)) / 2, PY + 150, 30, 34, 50);
    ro_draw_text(r, "Job Level and Job EXP start again at 1.", PX + 80, PY + 178, 60, 64, 90);
    snprintf(line, sizeof line, "Now: %s, Job Lv %d", ro_job_name((RoJobId)w->player.job_id), w->player.job_level);
    ro_draw_text(r, line, PX + 80, PY + 196, 60, 64, 90);
    ro_draw_text(r, "A yes    B no", PX + 80, PY + 220, 40, 52, 80);
}

/* Kafra storage: the inventory on the left, the storage on the right, A moves one item between them. */
static void draw_storage(const RoUi *ui, const RoWorld *w, RoRenderer *r, const int *ids, int n) {
    char line[128];
    int used = 0;
    for (int i = 0; i < RO_MAX_STORAGE; i++) if (w->player.storage[i] != ITEM_NONE) used++;
    ro_draw_panel(r, PX, PY, PW, PH, w->map.npcs[ui->npc].name);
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

void ro_ui_draw(const RoUi *ui, const RoWorld *w, RoRenderer *r) {
    if (ui->mode == RO_UI_NONE) return;
    int ids[64], rows[64];
    int n = ro_ui_rows(ui, w, ids, 64);
    ro_draw_rect(r, 0, 0, RO_SCREEN_W, RO_SCREEN_H, 0, 0, 0, 12);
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
        const int pal[2] = { w->player.body_pal, w->player.head_pal };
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
        ro_draw_player_preview(r, PX + PW - 88, PY + PH - 64, w->player.body_pal, w->player.head_pal);
        ro_draw_text(r, "A change   </> change   B back   SELECT quit", PX + 12, PY + PH - 24, 40, 52, 80);
        return;
    }
    if (ui->mode == RO_UI_CONFIRM) {
        draw_confirm(ui, w, r);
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
        else {
            n = ro_ui_item_rows(ui, w, ids, rows, 64);
            draw_item_rows(ui, w, r, ids, rows, n, 4);
        }
        const char *hint = ui->tab == RO_TAB_STATUS ? "A raise   </> tab   B close   SELECT save + quit"
                         : ui->tab == RO_TAB_LOOK   ? "A change colour   </> tab   B close   SELECT save + quit"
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
        /* no Zeny line here: the HUD already carries it, and the row would sit on the list panel's edge */
        ro_draw_text(r, ui->tab == RO_SHOP_BUY ? "A buy 1   </> sell   B close" : "A sell 1   </> buy   B close",
                     PX + 12, PY + PH - 24, 40, 52, 80);
        draw_close_button(r, PX + PW - 56, PY + PH - 30);
    }
}
