/* Asset-free continuous integration through the REAL main/SDL/UI/core/render loop.
 * Only input/time are wrapped. After the initial saved fixture no world, inventory,
 * map, HP, position or RNG is patched. Not a Miyoo or real-RO-content test. */
#define _POSIX_C_SOURCE 200809L
/* This harness provides its own entry point and calls ro_game_main directly, so SDL must not rename main() to
 * SDL_main on platforms where it thinks it owns the entry point. No effect on the Linux build. */
#ifndef SDL_MAIN_HANDLED
#define SDL_MAIN_HANDLED
#endif
#include <SDL2/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core.h"

int ro_game_main(int argc, char **argv);
void __real_ro_tick(RoWorld *, const RoInput *);

static Uint8 keys[SDL_NUM_SCANCODES];
static SDL_Keycode pending;
static Uint64 clock_ms;
static int phase_ticks, frames, fails, checks, reload_mode, reload_seen;
static const char *fault;
static FILE *trace;
static RoPlayer saved_player;
static int saved_tick;
static RVec2 loot_pos;
static int hp_before;
static const char *labels[64];
static int passed[64];

enum {
    INITIAL, TO_FIELD, FIGHT, LOOT, TO_TOWN, TO_STORE, OPEN_BUY, BUY,
    BACK_TOWN, USE_POTION, TO_STORE_AGAIN, OPEN_SELL, SELL, FINAL_TOWN,
    SAVE_QUIT, ABORT
};
static int phase;

static void press(SDL_Keycode key) { pending = key; }
static void release(void) { memset(keys, 0, sizeof keys); }

static void evidence(const char *event, const RoWorld *w) {
    fprintf(trace, "{\"event\":\"%s\",\"phase\":%d,\"tick\":%d,\"map\":\"%s\","
            "\"x\":%.0f,\"y\":%.0f,\"hp\":%d,\"gold\":%d,\"potions\":%d,"
            "\"loot\":%d,\"exp\":%d,\"kills\":%d}\n",
            event, phase, w->tick, w->map.name, RO_PL(w)->pos.x, RO_PL(w)->pos.y,
            RO_PL(w)->hp, RO_PL(w)->gold, ro_inv_count(RO_PL(w), 501),
            ro_inv_count(RO_PL(w), 909), RO_PL(w)->exp, w->kills);
    fflush(trace);
}

static int require(int ok, const char *label) {
    if (checks >= 64) { fprintf(stderr, "too many assertions\n"); exit(2); }
    labels[checks] = label;
    passed[checks++] = !!ok;
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    if (!ok) {
        fails++;
        release();
        phase = ABORT;
        press(SDLK_RCTRL);
    }
    return ok;
}

static void advance(RoWorld *w) {
    evidence("checkpoint", w);
    release();
    phase++;
    phase_ticks = -1;
}

/* Steer by observed coordinates; never assign to game state or call goto. */
static int walk(RoWorld *w, float x, float y) {
    release();
    float dx = x - RO_PL(w)->pos.x, dy = y - RO_PL(w)->pos.y;
    keys[SDL_SCANCODE_RIGHT] = dx > 3;
    keys[SDL_SCANCODE_LEFT] = dx < -3;
    keys[SDL_SCANCODE_DOWN] = dy > 3;
    keys[SDL_SCANCODE_UP] = dy < -3;
    return fabsf(dx) <= 3 && fabsf(dy) <= 3;
}

static int same_player(const RoPlayer *a, const RoPlayer *b) {
    return a->gold == b->gold && a->hp == b->hp && a->sp == b->sp &&
        a->level == b->level && a->job_level == b->job_level &&
        a->exp == b->exp && a->str == b->str && a->agi == b->agi &&
        a->vit == b->vit && a->int_ == b->int_ && a->dex == b->dex &&
        a->luk == b->luk && a->status_points == b->status_points &&
        a->pos.x == b->pos.x && a->pos.y == b->pos.y &&
        memcmp(a->inv, b->inv, sizeof a->inv) == 0 &&
        memcmp(a->inv_n, b->inv_n, sizeof a->inv_n) == 0;
}

static void script(RoWorld *w) {
    RoPlayer *p = RO_PL(w);
    phase_ticks++;
    if (phase == ABORT) return;
    if (++frames > 4000 || phase_ticks > 500) {
        evidence("timeout", w);
        require(0, "bounded scenario completed");
        return;
    }
    if (reload_mode) {
        if (!reload_seen) {
            reload_seen = 1;
            require(strcmp(w->map.name, "town") == 0 &&
                    same_player(p, &saved_player), "actual game relaunch restores state");
            evidence("reloaded", w);
            press(SDLK_RCTRL);
        }
        return;
    }
    switch (phase) {
    case INITIAL:
        if (!require(strcmp(w->map.name, "town") == 0 && p->gold == 1000 &&
                     ro_inv_count(p, 501) == 0 && p->hp < p->max_hp,
                     "initial synthetic save loaded")) return;
        advance(w);
        break;
    case TO_FIELD:
        if (strcmp(w->map.name, "field") == 0) {
            if (!require(w->map_gen == 1 && w->n_mons == 1, "walked town to field warp")) return;
            advance(w);
        } else walk(w, 16 * RO_TILE, 7 * RO_TILE);
        break;
    case FIGHT:
        if (w->kills == 1) {
            loot_pos = w->mons[0].pos;
            if (!require(p->exp == 2 && w->mons[0].state == RO_MON_DEAD,
                         "real combat awards EXP and defeats creature")) return;
            if (!require(w->n_items == 1 || ro_inv_count(p, 909) == 1,
                         "combat creates guaranteed fixture drop")) return;
            advance(w);
        } else {
            walk(w, w->mons[0].pos.x - 36, w->mons[0].pos.y);
            keys[SDL_SCANCODE_SPACE] = 1;
        }
        break;
    case LOOT:
        if (ro_inv_count(p, 909) == 1) {
            if (!require(w->n_items == 0, "walking collects drop exactly once")) return;
            advance(w);
        } else walk(w, loot_pos.x, loot_pos.y);
        break;
    case TO_TOWN:
        if (strcmp(w->map.name, "town") == 0) {
            if (!require(w->map_gen == 2 && ro_inv_count(p, 909) == 1 &&
                         p->exp == 2, "field return preserves loot and progress")) return;
            advance(w);
        } else walk(w, 2 * RO_TILE, 7 * RO_TILE);
        break;
    case TO_STORE:
    case TO_STORE_AGAIN:
        if (strcmp(w->map.name, "store") == 0) {
            if (!require(w->map.n_npcs == 1 && w->map.npcs[0].n_shop == 1,
                         phase == TO_STORE ? "walked into fixture store" :
                                             "walked back to store")) return;
            advance(w);
        } else walk(w, 4 * RO_TILE, 7 * RO_TILE);
        break;
    case OPEN_BUY:
    case OPEN_SELL:
        if (phase_ticks == 0 || !w->paused) {
            if (walk(w, 7 * RO_TILE, 7 * RO_TILE)) {
                release();
                press(SDLK_LCTRL);
            }
        } else {
            if (!require(w->paused && ro_npc_near(w) == 0,
                         phase == OPEN_BUY ? "B opens shop through game input" :
                                              "B reopens shop through game input")) return;
            advance(w);
        }
        break;
    case BUY:
        if (phase_ticks == 0 || phase_ticks == 2) {
            if (strcmp(fault, "skip-buy") != 0) press(SDLK_SPACE);
        }
        if (phase_ticks == 4) {
            if (!require(p->gold == 900 && ro_inv_count(p, 501) == 2 &&
                         ro_inv_count(p, 909) == 1, "two UI purchases debit exactly 100")) return;
            press(SDLK_LCTRL);
        }
        if (phase_ticks == 6) {
            if (!require(!w->paused && ro_inv_count(p, 501) == 2,
                         "closing shop does not drink potion")) return;
            advance(w);
        }
        break;
    case BACK_TOWN:
        if (strcmp(w->map.name, "town") == 0) {
            if (!require(p->gold == 900 && ro_inv_count(p, 501) == 2,
                         "walked home with purchases")) return;
            hp_before = p->hp;
            advance(w);
        } else walk(w, 2 * RO_TILE, 7 * RO_TILE);
        break;
    case USE_POTION:
        if (phase_ticks == 0) {
            if (!require(p->hp < p->max_hp, "potion tested while injured")) return;
            press(SDLK_LCTRL);
        }
        if (phase_ticks == 2) {
            if (!require(p->hp > hp_before && p->hp == p->max_hp &&
                         ro_inv_count(p, 501) == 1 && p->gold == 900,
                         "B heals and consumes exactly one potion")) return;
            advance(w);
        }
        break;
    case SELL:
        if (phase_ticks == 0) press(SDLK_RIGHT); /* Sell tab: loot then potion. */
        if (phase_ticks == 2) press(SDLK_DOWN);
        if (phase_ticks == 4) press(SDLK_SPACE);
        if (phase_ticks == 6) {
            if (!require(p->gold == 925 && ro_inv_count(p, 501) == 0 &&
                         ro_inv_count(p, 909) == 1, "UI sale returns exactly 25 and retains loot")) return;
            press(SDLK_LCTRL);
        }
        if (phase_ticks == 8) {
            if (!require(!w->paused, "shop closes after sale")) return;
            advance(w);
        }
        break;
    case FINAL_TOWN:
        if (strcmp(w->map.name, "town") == 0) {
            if (!require(w->map_gen == 6 && p->gold == 925 && p->exp == 2 &&
                         ro_inv_count(p, 909) == 1 && ro_inv_count(p, 501) == 0,
                         "six actual warps complete the economic route")) return;
            advance(w);
        } else walk(w, 2 * RO_TILE, 7 * RO_TILE);
        break;
    case SAVE_QUIT:
        press(SDLK_RCTRL);
        break;
    default: require(0, "known scenario phase"); break;
    }
}

int __wrap_SDL_PollEvent(SDL_Event *e) {
    if (!pending) return 0; /* Deterministic event stream, not game/state replacement. */
    memset(e, 0, sizeof *e);
    e->type = SDL_KEYDOWN;
    e->key.state = SDL_PRESSED;
    e->key.keysym.sym = pending;
    pending = 0;
    return 1;
}
const Uint8 *__wrap_SDL_GetKeyboardState(int *n) {
    if (n) *n = SDL_NUM_SCANCODES;
    clock_ms += RO_TICK_MS;
    return keys;
}
Uint64 __wrap_SDL_GetTicks64(void) { return clock_ms; }
void __wrap_ro_tick(RoWorld *w, const RoInput *in) {
    __real_ro_tick(w, in);
    script(w);
    saved_player = (*RO_PL(w));
    saved_tick = w->tick;
}

static int finish(void) {
    fclose(trace);
    FILE *out = fopen(reload_mode ? "reload-result.json" : "result.json", "w");
    if (!out) return 2;
    fprintf(out, "{\"schema\":1,\"environment\":\"synthetic-host\","
            "\"status\":\"%s\",\"checks\":[", fails ? "FAIL" : "PASS");
    for (int i = 0; i < checks; i++)
        fprintf(out, "%s{\"name\":\"%s\",\"passed\":%s}", i ? "," : "",
                labels[i], passed[i] ? "true" : "false");
    fprintf(out, "]}\n");
    if (fclose(out) != 0) return 2;
    printf("HOST LOOP %s: %d/%d checks passed\n", fails ? "FAIL" : "PASS", checks - fails, checks);
    return fails ? 1 : 0;
}

int main(int argc, char **argv) {
    if (argc != 2) { fprintf(stderr, "usage: ro_host_loop <fault-or-none>\n"); return 2; }
    fault = argv[1];
    reload_mode = strcmp(fault, "verify-reload") == 0;
    /* Dummy SDL drivers. putenv exists in both POSIX and mingw, unlike setenv, and the literal has static storage
     * for as long as the process runs, which is what putenv requires. */
    putenv("SDL_VIDEODRIVER=dummy");
    putenv("SDL_AUDIODRIVER=dummy");
    trace = fopen(reload_mode ? "reload-trace.jsonl" : "trace.jsonl", "w");
    if (!trace) return 2;
    if (!ro_db_load("assets/db")) { fclose(trace); return 2; }
    RoWorld initial;
    if (reload_mode) {
        if (!ro_load(&initial, "session.dat", "assets/maps/town.rmap")) {
            fclose(trace); return 2;
        }
        saved_player = initial.players[0];
        require(strcmp(initial.map.name, "town") == 0 && initial.players[0].gold == 925 &&
                initial.players[0].exp == 2 && ro_inv_count(&initial.players[0], 501) == 0 &&
                ro_inv_count(&initial.players[0], 909) == 1,
                "cold reload source is the completed route");
        ro_world_free(&initial);
        if (fails) return finish();
    } else {
        if (!ro_world_new(&initial, "assets/maps/town.rmap")) { fclose(trace); return 2; }
        /* Test fixture setup, before execution. No mutations once the game starts. */
        initial.players[0].gold = 1000;
        initial.players[0].hp = 14;
        int seeded = ro_save(&initial, "session.dat");
        ro_world_free(&initial);
        if (!seeded) { fclose(trace); return 2; }
    }
    char *args[] = { argv[0], "--no-perf", "--map", "assets/maps/town.rmap",
                     "--save-path", "session.dat", "--slot", "0", NULL };
    int rc = ro_game_main(8, args);
    if (reload_mode) {
        require(rc == 0 && reload_seen, "cold process reload completes");
        return finish();
    }
    require(rc == 0, "first game invocation returns success");
    require(phase == SAVE_QUIT, "scenario reached final save checkpoint");
    if (strcmp(fault, "missing-save") == 0) remove("session.dat");
    RoWorld loaded;
    if (require(ro_load(&loaded, "session.dat", "assets/maps/town.rmap"),
                "result save exists and loads")) {
        require(strcmp(loaded.map.name, "town") == 0 &&
                same_player(&loaded.players[0], &saved_player) &&
                loaded.tick == saved_tick,
                "saved map player and tick match final game state");
        ro_world_free(&loaded);
    }
    return finish();
}
