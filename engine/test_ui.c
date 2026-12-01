/* Offline button + HUD test: runs the real game (main.c, render, soft_gfx, core) on SDL's dummy video
 * driver and plays a scripted session through the exact keys the Miyoo SDL port sends.
 *
 * Link with -Dmain=ro_game_main for main.c and
 *   -Wl,--wrap=SDL_PollEvent,--wrap=SDL_GetKeyboardState,--wrap=SDL_GetTicks64,--wrap=SDL_UpdateTexture,--wrap=ro_tick
 * The wraps inject key events and held keys, run a virtual clock (one 25 ms tick per frame), read the
 * world after every tick and dump chosen frames as PPM. Nothing in main.c is changed or stubbed.
 *
 * Miyoo Mini Plus buttons (gpio_keys evdev, mapped 1:1 to SDLK by steward-fu SDL2 SDL_event_mini.c):
 *   D-pad = arrows, A = KEY_SPACE, B = KEY_LEFTCTRL, X = KEY_LEFTSHIFT,
 *   START = KEY_ENTER, SELECT = KEY_RIGHTCTRL, MENU = KEY_ESC.
 *
 * Usage: ro_ui <save path> [shot dir]   (run from the folder holding assets/). Exit code = failed checks.
 */
/* setenv() is POSIX, not ISO C99; expose its declaration on strict hosts. */
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#include <SDL2/SDL.h>
#include <glob.h>
#if defined(_WIN32) || defined(__MINGW32__)
#include <windows.h>
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core.h"

int ro_game_main(int argc, char **argv);
int __real_SDL_PollEvent(SDL_Event *e);
int __real_SDL_UpdateTexture(SDL_Texture *t, const SDL_Rect *rect, const void *pixels, int pitch);
void __real_ro_tick(RoWorld *w, const RoInput *in);

static Uint8 keys[SDL_NUM_SCANCODES];   /* held state the game reads through SDL_GetKeyboardState */
static struct { SDL_Keycode key; Uint32 type; } pending[8];
static int n_pending;
static Uint64 vclock;
static const char *shot_dir;
static char shot_name[64];
static int fails, checks;
static RoPlayer last_p;                 /* player after the last tick, compared with the reloaded save */
static char last_map[RO_NAME_LEN];      /* map after the last tick */
static int ticks_seen;
static enum { SELECTOR_INACTIVE, SELECTOR_LOAD, SELECTOR_QUIT } selector_test;
static int selector_frames, selector_gold;
/* Mean luminance of the last presented frame, and the first frame after a map change: the client fades a new map
 * in from black, so that frame must be darker than the settled one. */
static double frame_luma, fade_dark;
static int want_dark, last_warp_tick;
/* Real converted content staged (prontera in assets/): the frames draw converted maps and torches, so the
 * synthetic-map golden baselines do not apply. */
static int real_content;

static void check(int ok, const char *what, const char *fmt, ...) {
    char buf[200];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    checks++;
    if (!ok) fails++;
    printf("%s %-34s %s\n", ok ? "PASS" : "FAIL", what, buf);
}

static void queue_key(SDL_Keycode key, Uint32 type) {
    if (n_pending == 8) return;
    pending[n_pending].key = key;
    pending[n_pending++].type = type;
}
static void press(SDL_Keycode k) { queue_key(k, SDL_KEYDOWN); }
static void tap_menu(void) {
    press(SDLK_ESCAPE);
    queue_key(SDLK_ESCAPE, SDL_KEYUP);
}
static void hold(SDL_Scancode s, int on) { keys[s] = (Uint8)on; }
static void release_all(void) { memset(keys, 0, sizeof keys); }
static void shot(const char *name) { snprintf(shot_name, sizeof shot_name, "%s", name); }

/* Golden frames: a 16x8 grid of mean green levels per shot. Comparing block means instead of pixels keeps a
 * baseline valid across compilers and FreeType versions (text hinting shifts single pixels, not 30x34 means),
 * while still catching a missing sprite, a wrong camera angle, a lost decor placement or a black gap. */
#define GOLD_W 16
#define GOLD_H 8
#define GOLD_N (GOLD_W * GOLD_H)
#define GOLD_TOL 8          /* levels, of the 64 a green channel carries */
#define GOLD_BLOCKS 6       /* blocks allowed to differ, of 128: text and dither live on block edges */
#include "test_ui_golden.h"

static int golden_matches(const char *name, const unsigned char *sig) {
    for (size_t i = 0; i < sizeof GOLD_FRAMES / sizeof GOLD_FRAMES[0]; i++) {
        if (strcmp(GOLD_FRAMES[i].name, name) != 0) continue;
        int over = 0, worst = 0;
        for (int b = 0; b < GOLD_N; b++) {
            int d = (int)sig[b] - (int)GOLD_FRAMES[i].lvl[b];
            if (d < 0) d = -d;
            if (d > worst) worst = d;
            if (d > GOLD_TOL) over++;
        }
        check(over <= GOLD_BLOCKS, "golden frame", "%s %d/%d blocks over %d (worst %d)",
              name, over, GOLD_N, GOLD_TOL, worst);
        return 1;
    }
    printf("SKIP golden frame %-24s no baseline (RO_GOLDEN_UPDATE=1 ./build/ro_ui ... prints one)\n", name);
    return 0;
}

static void golden_print(const char *name, const unsigned char *sig) {
    printf("    { \"%s\", {", name);
    for (int b = 0; b < GOLD_N; b++)
        printf("%s%u", b % GOLD_W ? "," : (b ? ",\n        " : "\n        "), (unsigned)sig[b]);
    printf("\n    } },\n");
}

int __wrap_SDL_PollEvent(SDL_Event *e) {
    if (n_pending > 0) {
        memset(e, 0, sizeof *e);
        e->type = pending[0].type;
        e->key.state = e->type == SDL_KEYDOWN ? SDL_PRESSED : SDL_RELEASED;
        e->key.keysym.sym = pending[0].key;
        e->key.keysym.scancode = SDL_GetScancodeFromKey(pending[0].key);
        memmove(pending, pending + 1, (size_t)--n_pending * sizeof pending[0]);
        return 1;
    }
    return __real_SDL_PollEvent(e);
}

/* main.c reads the keyboard once per frame, after the event loop and before the ticks */
const Uint8 *__wrap_SDL_GetKeyboardState(int *numkeys) {
    if (numkeys) *numkeys = SDL_NUM_SCANCODES;
    vclock += RO_TICK_MS;
    if (selector_test != SELECTOR_INACTIVE) {
        selector_frames++;
        if (selector_frames == 1 && selector_test == SELECTOR_LOAD) press(SDLK_SPACE);
        if (selector_frames == 6) press(SDLK_RCTRL);
    }
    return keys;
}

Uint64 __wrap_SDL_GetTicks64(void) { return vclock; }

int __wrap_SDL_UpdateTexture(SDL_Texture *t, const SDL_Rect *rect, const void *pixels, int pitch) {
    {   /* green carries most of the luminance and needs no colour maths */
        double g = 0;
        for (int y = 0; y < RO_SCREEN_H; y++) {
            const uint16_t *row = (const uint16_t *)((const char *)pixels + (size_t)y * (size_t)pitch);
            for (int x = 0; x < RO_SCREEN_W; x++) g += (double)((row[x] >> 5) & 63);
        }
        frame_luma = g / ((double)RO_SCREEN_W * (double)RO_SCREEN_H * 63.0);
        if (want_dark) { fade_dark = frame_luma; want_dark = 0; }
    }
    if (shot_name[0] && shot_dir) {
        char path[512];
        unsigned char sig[GOLD_N];
        memset(sig, 0, sizeof sig);
        snprintf(path, sizeof path, "%s/%s.ppm", shot_dir, shot_name);
        FILE *f = fopen(path, "wb");
        if (f) {
            fprintf(f, "P6\n%d %d\n255\n", RO_SCREEN_W, RO_SCREEN_H);
            /* Block means in the same pass as the PPM: 30x34 px blocks on a 480x272 frame. */
            unsigned int sum[GOLD_N] = { 0 };
            for (int y = 0; y < RO_SCREEN_H; y++) {
                const uint16_t *row = (const uint16_t *)((const char *)pixels + (size_t)y * (size_t)pitch);
                for (int x = 0; x < RO_SCREEN_W; x++) {
                    unsigned c = row[x];
                    sum[(y * GOLD_H / RO_SCREEN_H) * GOLD_W + (x * GOLD_W / RO_SCREEN_W)] += (c >> 5) & 63;
                    unsigned char rgb[3] = { (unsigned char)(((c >> 11) & 31) * 255 / 31),
                                             (unsigned char)(((c >> 5) & 63) * 255 / 63),
                                             (unsigned char)((c & 31) * 255 / 31) };
                    fwrite(rgb, 1, 3, f);
                }
            }
            for (int b = 0; b < GOLD_N; b++) {
                int cells = (RO_SCREEN_W / GOLD_W) * (RO_SCREEN_H / GOLD_H);
                sig[b] = (unsigned char)((sum[b] + (unsigned)cells / 2) / (unsigned)cells);
            }
            fclose(f);
            if (getenv("RO_GOLDEN_UPDATE")) golden_print(shot_name, sig);
            else if (!real_content) golden_matches(shot_name, sig);
        }
        shot_name[0] = 0;
    }
    return __real_SDL_UpdateTexture(t, rect, pixels, pitch);
}

/* ---- scripted session: one step function per phase, t = ticks since the phase started ---- */

enum { WALK, PAUSE, ATTACK, BASH, POTION, PICKUP, MENU_STATUS, MENU_ITEMS, SHOP, TRAVEL, SAVE, DONE };
static int phase, t = -1;
static RVec2 p0;
static int mon_hp0, sp0, cnt0, hp0, attacks;
static char msg0[80];

static void next_phase(void) { phase++; t = -1; release_all(); }

/* Park every monster as dead (the save must keep the map's spawn table, so n_mons never changes);
 * 1200 ticks is the longest respawn a save may hold, far longer than the session. */
static void park_monsters(RoWorld *w) {
    for (int i = 0; i < w->n_mons; i++) { w->mons[i].state = RO_MON_DEAD; w->mons[i].respawn_cd = 1200; }
}

/* one live, tough monster dx px right of the player; everything else parked */
static void put_monster(RoWorld *w, float dx) {
    RoMonster *m = &w->mons[0];
    park_monsters(w);
    if (w->n_mons == 0) {                    /* a town has no spawns: add one (the save then respawns fresh) */
        memset(m, 0, sizeof *m);
        w->n_mons = 1;
    }
    m->type = 0;
    m->pos.x = RO_PL(w)->pos.x + dx;
    m->pos.y = RO_PL(w)->pos.y;
    m->hp = m->max_hp = 5000;
    m->state = RO_MON_IDLE;
    m->respawn_cd = 0;
}

static const struct { SDL_Scancode sc; int dx, dy, facing; const char *name; } dirs[4] = {
    { SDL_SCANCODE_RIGHT, 1, 0, 1, "D-pad RIGHT moves + faces right" },
    { SDL_SCANCODE_DOWN, 0, 1, 0, "D-pad DOWN moves + faces down" },
    { SDL_SCANCODE_LEFT, -1, 0, 3, "D-pad LEFT moves + faces left" },
    { SDL_SCANCODE_UP, 0, -1, 2, "D-pad UP moves + faces up" },
};

static void step(RoWorld *w) {
    RoPlayer *p = RO_PL(w);
    t++;
    switch (phase) {
    case WALK: {
        int d = t / 25, k = t % 25;      /* 20 ticks held, 5 idle, per direction */
        if (d >= 4) { next_phase(); break; }
        if (k == 0) { p0 = p->pos; hold(dirs[d].sc, 1); }
        if (k == 20) {
            hold(dirs[d].sc, 0);
            float moved = (p->pos.x - p0.x) * (float)dirs[d].dx + (p->pos.y - p0.y) * (float)dirs[d].dy;
            RVec2 nx = { p0.x + 6.0f * (float)dirs[d].dx, p0.y + 6.0f * (float)dirs[d].dy };
            int blocked = !ro_can_move_box(w, nx);
            check((moved > 0 || blocked) && p->facing == dirs[d].facing, dirs[d].name,
                  "moved %.0f px%s, facing %d", moved, blocked && moved <= 0 ? " (wall)" : "", p->facing);
            if (d == 0) shot("01_walk");
        }
        break;
    }
    case PAUSE:
        if (t == 0) { put_monster(w, 400); p0 = p->pos; press(SDLK_RETURN); hold(SDL_SCANCODE_RIGHT, 1); }
        if (t == 1) check(w->paused == 1, "START pauses", "paused=%d", w->paused);
        if (t == 12) {
            check(p->pos.x == p0.x && p->pos.y == p0.y, "D-pad ignored while paused", "dx=%.0f", p->pos.x - p0.x);
            shot("02_menu");
            hold(SDL_SCANCODE_RIGHT, 0);
            tap_menu();
        }
        if (t == 13) { check(w->paused == 0, "MENU resumes", "paused=%d", w->paused); next_phase(); }
        break;
    case ATTACK:
        if (t == 0) { put_monster(w, 40); p->attack_cd = 0; }
        p->hp = p->max_hp;               /* the test monster must not kill the player */
        if (t == 2) { mon_hp0 = w->mons[0].hp; snprintf(msg0, sizeof msg0, "%s", p->msg); press(SDLK_SPACE); }
        if (t == 3) {
            check(p->attack_cd == 40 && (w->mons[0].hp < mon_hp0 || strcmp(p->msg, msg0) != 0),
                  "A attacks nearest monster", "cd=%d mon hp %d->%d msg=\"%s\"", p->attack_cd, mon_hp0, w->mons[0].hp, p->msg);
            shot("03_attack");
        }
        if (t == 50) { hold(SDL_SCANCODE_SPACE, 1); attacks = 0; }
        if (t > 50 && t <= 180 && p->attack_cd == 40) attacks++;
        if (t == 180) {
            hold(SDL_SCANCODE_SPACE, 0);
            check(attacks >= 3, "holding A keeps attacking", "%d attacks in 130 ticks (1 s cooldown)", attacks);
            w->mons[0].pos.x = p->pos.x + 400;
            w->mons[0].state = RO_MON_IDLE;
        }
        if (t == 230) press(SDLK_SPACE);
        if (t == 231) {
            check(strcmp(p->msg, "Nothing to attack nearby.") == 0, "A with no target", "msg=\"%s\"", p->msg);
            next_phase();
        }
        break;
    case BASH:
        p->hp = p->max_hp;               /* the test monster must not kill the player */
        if (t == 0) {
            put_monster(w, 40);
            RoMonster *m = &w->mons[0];
            m->mlevel = 0; m->agi = 0; m->def = 0; m->vit = 0; m->luk = 1000; m->attack_cd = 100;
            p->sp = p->max_sp; p->skill_cd = 0;
        }
        if (t == 2) { sp0 = p->sp; mon_hp0 = w->mons[0].hp; press(SDLK_LSHIFT); }
        if (t == 3) {
            check(p->sp == sp0 - RO_BASH_SP && p->skill_cd == RO_BASH_CD &&
                  w->mons[0].hp < mon_hp0 && strncmp(p->msg, "Bash hit", 8) == 0,
                  "X casts Bash (hit, -8 SP)", "sp %d->%d cd=%d mon hp %d->%d msg=\"%s\"", sp0, p->sp,
                  p->skill_cd, mon_hp0, w->mons[0].hp, p->msg);
            shot("04_bash");
            sp0 = p->sp;
            press(SDLK_LSHIFT);
        }
        if (t == 4) check(p->sp == sp0, "X ignored during cooldown", "sp %d->%d cd=%d", sp0, p->sp, p->skill_cd);
        if (t == 10) { p->sp = RO_BASH_SP - 1; sp0 = p->sp; p->skill_cd = 0; mon_hp0 = w->mons[0].hp; press(SDLK_LSHIFT); }
        if (t == 11) {
            check(strncmp(p->msg, "Not enough SP", 13) == 0 && p->sp == sp0 && w->mons[0].hp == mon_hp0,
                  "X without SP", "sp=%d mon hp=%d msg=\"%s\"", p->sp, w->mons[0].hp, p->msg);
            put_monster(w, 40);
            RoMonster *m = &w->mons[0];
            m->mlevel = 1000; m->agi = 0; m->def = 0; m->vit = 0; m->luk = 1000; m->attack_cd = 100;
            p->sp = p->max_sp; p->skill_cd = 0;
        }
        if (t == 13) { w->rng = 1; sp0 = p->sp; mon_hp0 = w->mons[0].hp; press(SDLK_LSHIFT); }
        if (t == 14) {
            check(p->sp == sp0 - RO_BASH_SP && p->skill_cd == RO_BASH_CD &&
                  w->mons[0].hp == mon_hp0 && strncmp(p->msg, "You missed", 10) == 0,
                  "X casts Bash (miss, -8 SP)", "sp %d->%d cd=%d mon hp %d msg=\"%s\"", sp0, p->sp,
                  p->skill_cd, w->mons[0].hp, p->msg);
            next_phase();
        }
        break;
    case POTION:
        if (t == 0) {
            park_monsters(w);
            while (ro_inv_take(p, ITEM_POTION) || ro_inv_take(p, ITEM_POTION_HIGH)) {}
            ro_inv_add(p, ITEM_POTION, 2);
            p->hp = p->max_hp / 4;
            hp0 = p->hp;
            press(SDLK_LCTRL);
        }
        if (t == 1) {
            check(p->hp > hp0 && ro_inv_count(p, ITEM_POTION) == 1 && strncmp(p->msg, "Used", 4) == 0,
                  "B drinks a potion", "hp %d->%d potions 2->%d msg=\"%s\"", hp0, p->hp, ro_inv_count(p, ITEM_POTION), p->msg);
            shot("05_potion");
            ro_inv_take(p, ITEM_POTION);
            press(SDLK_LCTRL);
        }
        if (t == 2) {
            check(strcmp(p->msg, "No potions left.") == 0, "B with no potions", "msg=\"%s\"", p->msg);
            next_phase();
        }
        break;
    case PICKUP:
        if (t == 0) {
            cnt0 = ro_inv_count(p, ITEM_POTION_HIGH);
            w->n_items = 1;
            w->items[0].id = 999;
            w->items[0].type = ITEM_POTION_HIGH;
            w->items[0].pos = p->pos;
            w->items[0].bob_t = 0;
        }
        if (t == 1) {
            check(w->n_items == 0 && ro_inv_count(p, ITEM_POTION_HIGH) == cnt0 + 1, "walking onto a drop picks it up",
                  "items left=%d yellow %d->%d msg=\"%s\" (no button)", w->n_items, cnt0, ro_inv_count(p, ITEM_POTION_HIGH), p->msg);
            shot("06_pickup");
            next_phase();
        }
        break;
    case MENU_STATUS:                    /* START menu -> Status tab -> A raises the highlighted stat (STR) */
        if (t == 0) { park_monsters(w); p->status_points = 10; cnt0 = p->str; press(SDLK_RETURN); }
        if (t == 2) { check(w->paused == 1, "START opens the menu (world paused)", "paused=%d", w->paused); press(SDLK_RIGHT); }
        if (t == 4) press(SDLK_SPACE);
        if (t == 6) {
            check(p->str == cnt0 + 1 && p->status_points == 10 - ro_stat_cost(cnt0), "menu Status: A raises STR",
                  "STR %d->%d points 10->%d msg=\"%s\"", cnt0, p->str, p->status_points, p->msg);
            shot("07_menu_status");
            press(SDLK_RIGHT);           /* Status -> Look, the colour tab */
        }
        if (t == 8) { cnt0 = p->body_pal; press(SDLK_SPACE); }
        if (t == 10) {
            check(p->body_pal == (cnt0 + 1) % RO_MAX_PAL && strncmp(p->msg, "Body colour", 11) == 0,
                  "menu Look: A cycles the body colour", "body %d->%d msg=\"%s\"", cnt0, p->body_pal, p->msg);
            press(SDLK_LCTRL);
        }
        if (t == 12) { check(w->paused == 0, "B closes the menu", "paused=%d", w->paused); next_phase(); }
        break;
    case MENU_ITEMS:                     /* START menu (Items tab) -> A uses the first item, a Red Potion */
        if (t == 0) {
            for (int i = 0; i < RO_MAX_INV; i++) { p->inv[i] = 0; p->inv_n[i] = 0; }
            ro_inv_add(p, ITEM_POTION, 3);
            ro_inv_add(p, 909, 2);           /* Jellopy (rAthena 909): shows an etc item in the list */
            p->hp = 5; hp0 = p->hp;
            press(SDLK_RETURN);
        }
        if (t == 2) { shot("08_menu_items"); press(SDLK_SPACE); }
        if (t == 4) {
            check(p->hp > hp0 && ro_inv_count(p, ITEM_POTION) == 2, "menu Items: A uses the Red Potion",
                  "hp %d->%d potions 3->%d", hp0, p->hp, ro_inv_count(p, ITEM_POTION));
            tap_menu();
        }
        if (t == 6) { check(w->paused == 0, "MENU closes the menu", "paused=%d", w->paused); next_phase(); }
        break;
    case SHOP: {                         /* B next to a shop NPC opens the shop; buy one, sell one, close with B */
        if (w->map.n_npcs == 0) {
            if (t == 0) check(0, "shop NPC on the start map", "map %s has no NPCs (assets not converted?)", w->map.name);
            next_phase();
            break;
        }
        const RoNpc *np = &w->map.npcs[0];
        if (t == 0) {
            p->pos.x = (float)(np->x * RO_TILE); p->pos.y = (float)((np->y + 1) * RO_TILE) - 40.0f;
            p->gold = 5000; cnt0 = ro_inv_count(p, np->shop[0]); hp0 = ro_inv_count(p, ITEM_POTION);
            press(SDLK_LCTRL);
        }
        if (t == 3) {
            check(w->paused == 1, "B next to a shop NPC opens its shop", "npc \"%s\" paused=%d", np->name, w->paused);
            press(SDLK_SPACE);
        }
        if (t == 5) {
            check(ro_inv_count(p, np->shop[0]) == cnt0 + 1 && p->gold == 5000 - ro_item_def(np->shop[0])->price,
                  "shop Buy: A buys one", "%s x%d->x%d zeny 5000->%d", ro_item_def(np->shop[0])->name, cnt0,
                  ro_inv_count(p, np->shop[0]), p->gold);
            shot("09_shop_buy");
            press(SDLK_RIGHT);
        }
        if (t == 7) { mon_hp0 = p->gold; press(SDLK_SPACE); }
        if (t == 9) {
            check(p->gold > mon_hp0, "shop Sell: A sells one", "zeny %d->%d", mon_hp0, p->gold);
            shot("10_shop_sell");
            hp0 = ro_inv_count(p, ITEM_POTION);
            press(SDLK_LCTRL);
        }
        if (t == 12) {
            check(w->paused == 0 && ro_inv_count(p, ITEM_POTION) == hp0, "B closes the shop without drinking a potion",
                  "paused=%d potions %d->%d", w->paused, hp0, ro_inv_count(p, ITEM_POTION));
            next_phase();
        }
        break;
    }
    case TRAVEL: {                       /* 20 x town -> field -> town -> interior -> town, a rendered frame between */
        static const struct { const char *map; int x, y; } route[4] = {   /* the warps' arrival cells */
            { "prt_fild08", 170, 24 }, { "prontera", 156, 365 }, { "prt_in", 131, 128 }, { "prontera", 136, 172 } };
        if (t == 0) { mon_hp0 = w->map_gen; cnt0 = 0; snprintf(msg0, sizeof msg0, "%s", w->map.name); press(SDLK_TAB); press(SDLK_TAB); }
        if (t == 2) { press(SDLK_BACKSPACE); press(SDLK_BACKSPACE); }   /* camera turned and turned back while travelling */
        if (strcmp(msg0, "prontera") != 0) {   /* asset-free playtest map: nothing to travel between */
            check(0, "20 travel cycles (real maps)", "start map %s is not prontera (assets not converted?)", msg0);
            next_phase();
            break;
        }
        if (t % 4 == 1 && cnt0 < 80) {
            if (ro_world_goto(w, route[cnt0 % 4].map, route[cnt0 % 4].x, route[cnt0 % 4].y)) {
                cnt0++;
                if (cnt0 == 80) { want_dark = 1; last_warp_tick = t; }
            }
            else { check(0, "20 travel cycles (real maps)", "goto %s failed at step %d", route[cnt0 % 4].map, cnt0); next_phase(); }
        }
        if (cnt0 == 80 && t == last_warp_tick + 20) {
            check(w->map_gen - mon_hp0 == 80 && strcmp(w->map.name, "prontera") == 0, "20 travel cycles (real maps)",
                  "80 map changes rendered, map_gen +%d, now %s", w->map_gen - mon_hp0, w->map.name);
            check(fade_dark >= 0 && frame_luma > 0.01 && fade_dark < frame_luma * 0.75, "warp fade",
                  "first frame after the warp at %.2f of the settled frame (%.2f vs %.2f)", 
                  frame_luma > 0 ? fade_dark / frame_luma : 0.0, fade_dark, frame_luma);
            next_phase();
        }
        break;
    }
    case SAVE:
        if (t == 0) { p->gold = 1234; press(SDLK_RCTRL); }
        break;
    default:
        break;
    }
}

void __wrap_ro_tick(RoWorld *w, const RoInput *in) {
    __real_ro_tick(w, in);
    if (selector_test != SELECTOR_INACTIVE) {
        selector_gold = RO_PL(w)->gold;
        return;
    }
    ticks_seen++;
    if (ticks_seen > 5000 && phase != DONE) {   /* never hang: force save + quit */
        check(0, "script finished", "stuck in phase %d", phase);
        phase = DONE;
        press(SDLK_RCTRL);
    }
    step(w);
    last_p = (*RO_PL(w));
    memcpy(last_map, w->map.name, sizeof last_map);
}

/* bytes of a save the game cannot load (wrong magic): the game must move it aside, not overwrite it */
static const char CORRUPT[] = "XXXX not a ro-miyoo save";

static int file_has(const char *path, const char *want, size_t n) {
    char buf[64] = { 0 };
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    size_t got = fread(buf, 1, sizeof buf, f);
    fclose(f);
    return got == n && memcmp(buf, want, n) == 0;
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: %s <save path> [shot dir]\n", argv[0]); return 2; }
    shot_dir = argc > 2 ? argv[2] : NULL;
    {
        FILE *rc = fopen("assets/maps/prontera.rmap", "rb");
        real_content = rc != NULL;
        if (rc) fclose(rc);
        if (real_content) printf("golden frames: SKIP (real converted maps staged)\n");
    }
    setenv("SDL_VIDEODRIVER", "dummy", 1);
    setenv("SDL_AUDIODRIVER", "dummy", 1);
    /* Start like the launcher does (no --new) on a corrupt save: the game must start fresh and keep the file. */
    FILE *cf = fopen(argv[1], "wb");
    if (!cf || fwrite(CORRUPT, 1, sizeof CORRUPT - 1, cf) != sizeof CORRUPT - 1) { perror(argv[1]); return 2; }
    fclose(cf);
    char *gargv[] = { argv[0], "--no-perf", "--save-path", argv[1], "--slot", "0", NULL };
    int rc = ro_game_main(6, gargv);
    check(rc == 0, "game exits cleanly", "rc=%d", rc);
    check(phase == SAVE, "SELECT saves and quits", "quit in phase %d after %d ticks", phase, ticks_seen);
    {
        char pat[300];
        glob_t g;
        snprintf(pat, sizeof pat, "%s.bad-*", argv[1]);
        int found = glob(pat, 0, NULL, &g) == 0 && g.gl_pathc == 1;
        check(found && file_has(g.gl_pathv[0], CORRUPT, sizeof CORRUPT - 1), "unloadable save kept, not overwritten",
              "%s", found ? g.gl_pathv[0] : "no single .bad-* copy");
        if (found) remove(g.gl_pathv[0]);
        globfree(&g);
    }

    RoWorld w;
    if (ro_load(&w, argv[1], "assets/maps/prt_fild08.rmap") || ro_load(&w, argv[1], "assets/maps/playtest.txt")) {
        const RoPlayer *q = &w.players[0];
        int inv_same = memcmp(q->inv, last_p.inv, sizeof q->inv) == 0 && memcmp(q->inv_n, last_p.inv_n, sizeof q->inv_n) == 0;
        int stats_same = q->str == last_p.str && q->agi == last_p.agi && q->vit == last_p.vit && q->int_ == last_p.int_ &&
                         q->dex == last_p.dex && q->luk == last_p.luk && q->status_points == last_p.status_points;
        check(strcmp(w.map.name, last_map) == 0 && q->level == last_p.level && q->exp == last_p.exp &&
                  q->gold == last_p.gold && q->hp == last_p.hp && q->sp == last_p.sp && inv_same && stats_same &&
                  q->pos.x == last_p.pos.x && q->pos.y == last_p.pos.y,
              "restart restores the save", "map %s level %d exp %d zeny %d hp %d sp %d inv %s stats %s pos (%.0f,%.0f)",
              w.map.name, q->level, q->exp, q->gold, q->hp, q->sp, inv_same ? "same" : "DIFFERS",
              stats_same ? "same" : "DIFFER", q->pos.x, q->pos.y);
        ro_world_free(&w);
    } else {
        check(0, "restart restores the save", "ro_load failed");
    }
    char *select_argv[] = { argv[0], "--no-perf", "--save-path", argv[1], NULL };
    selector_test = SELECTOR_QUIT;
    selector_frames = 0;
    rc = ro_game_main(4, select_argv);
    check(rc == 0, "quit from character selector", "rc=%d", rc);
    selector_test = SELECTOR_LOAD;
    selector_frames = 0;
    selector_gold = -1;
    rc = ro_game_main(4, select_argv);
    check(rc == 0 && selector_gold == 1234, "character selector loads saved player after quit",
          "rc=%d zeny=%d expected=1234", rc, selector_gold);
    printf("%s: %d/%d checks passed\n", fails ? "UI TEST FAILED" : "ALL UI CHECKS PASSED", checks - fails, checks);
    return fails;
}
