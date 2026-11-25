/* Real main/SDL/UI edge cases. Only fixture setup occurs before game execution. */
#define _POSIX_C_SOURCE 200809L
/* This harness provides its own entry point and calls ro_game_main directly, so SDL must not rename main() to
 * SDL_main on platforms where it thinks it owns the entry point. No effect on the Linux build. */
#ifndef SDL_MAIN_HANDLED
#define SDL_MAIN_HANDLED
#endif
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "core.h"

int ro_game_main(int, char **);
void __real_ro_tick(RoWorld *, const RoInput *);
static const char *scenario, *run;
static Uint8 keys[SDL_NUM_SCANCODES];
static SDL_Keycode pending;
static int repeat, frame = -1, failed, checks, reloaded, finished;
static Uint64 clock_ms;
static FILE *trace;
static RoPlayer before, last;
static int last_tick, start_gold;
static const char *labels[64];
static int outcomes[64];

static int is(const char *s) { return strcmp(scenario, s) == 0; }
static int slots(const RoPlayer *p) {
    int n = 0;
    for (int i = 0; i < RO_MAX_INV; i++) n += p->inv[i] != 0;
    return n;
}
static void press(SDL_Keycode k) { pending = k; repeat = 0; }
static void event(const char *label, const RoWorld *w) {
    fprintf(trace, "{\"event\":\"%s\",\"tick\":%d,\"map\":\"%s\",\"x\":%.0f,"
            "\"y\":%.0f,\"gold\":%d,\"hp\":%d,\"potions\":%d,\"slots\":%d}\n",
            label, w->tick, w->map.name, RO_PL(w)->pos.x, RO_PL(w)->pos.y,
            RO_PL(w)->gold, RO_PL(w)->hp, ro_inv_count(RO_PL(w), 501), slots(RO_PL(w)));
    fflush(trace);
}
static int check(int ok, const char *label) {
    if (checks == 64) exit(2);
    labels[checks] = label;
    outcomes[checks++] = !!ok;
    printf("%s %s\n", ok ? "PASS" : "FAIL", label);
    if (!ok) {
        failed++;
        memset(keys, 0, sizeof keys);
        press(SDLK_RCTRL);
    }
    return ok;
}
static int same_inventory(const RoPlayer *a, const RoPlayer *b) {
    return memcmp(a->inv, b->inv, sizeof a->inv) == 0 &&
           memcmp(a->inv_n, b->inv_n, sizeof a->inv_n) == 0;
}
static int same_state(const RoPlayer *a, const RoPlayer *b) {
    return a->gold == b->gold && a->hp == b->hp && a->sp == b->sp &&
           a->level == b->level && a->exp == b->exp &&
           a->pos.x == b->pos.x && a->pos.y == b->pos.y &&
           same_inventory(a, b);
}
static void complete(const RoWorld *w) {
    if (!finished) {
        finished = 1;
        event("complete", w);
        press(SDLK_RCTRL);
    }
}
/* No mutations to w; all actions are actual key edges or held states. */
static void advance(RoWorld *w) {
    RoPlayer *p = RO_PL(w);
    frame++;
    if (failed || finished) return;
    if (frame > 400) { check(0, "bounded edge scenario"); return; }
    if (frame == 0) {
        if (!check(strcmp(w->map.name, "store") == 0 &&
                   same_inventory(p, &before) && p->gold == start_gold,
                   "fixture loaded through game")) return;
        event("start", w);
        press(SDLK_LCTRL);
    }
    if (frame == 2 && !check(w->paused, "shop opens through input")) return;
    if (is("cancel")) {
        if (frame == 4) press(SDLK_LCTRL);
        if (frame == 6 && !check(!w->paused && p->hp == before.hp &&
                same_inventory(p, &before), "cancel never consumes an item")) return;
        if (frame == 8) press(SDLK_RETURN);
        if (frame == 10) {
            if (!check(w->paused, "menu pauses world")) return;
            keys[SDL_SCANCODE_RIGHT] = 1;
        }
        if (frame == 20) {
            if (!check(p->pos.x == before.pos.x && p->pos.y == before.pos.y,
                       "held movement ignored while paused")) return;
            memset(keys, 0, sizeof keys);
            press(SDLK_ESCAPE);
        }
        if (frame == 22) {
            if (!check(!w->paused && same_state(p, &before),
                       "closing menu restores control without state change")) return;
            complete(w);
        }
        return;
    }
    if (is("cycles")) {
        if (frame >= 4 && frame < 164) {
            int k = (frame - 4) % 8;
            if (k == 0) press(SDLK_SPACE);
            if (k == 2) press(SDLK_RIGHT);
            if (k == 4) press(SDLK_SPACE);
            if (k == 6) press(SDLK_LEFT);
        }
        if (frame == 164) {
            if (!check(p->gold == start_gold - 20 * 25 &&
                       same_inventory(p, &before), "twenty UI cycles balance exactly")) return;
            event("transactions", w);
            press(SDLK_LCTRL);
        }
        if (frame == 166) {
            if (!check(!w->paused, "shop closes after twenty cycles")) return;
            complete(w);
        }
        return;
    }
    if (frame == 4) {
        press(SDLK_SPACE);
        if (is("hold-buy")) keys[SDL_SCANCODE_SPACE] = 1;
    }
    if (is("poor") || is("full") || is("stack-cap")) {
        if (frame == 6) {
            if (!check(p->gold == before.gold && same_inventory(p, &before),
                       "refused purchase is atomic")) return;
            event("refused", w);
            press(SDLK_LCTRL);
        }
        if (frame == 8) {
            if (!check(!w->paused && same_inventory(p, &before),
                       "cancel after refusal preserves inventory")) return;
            complete(w);
        }
        return;
    }
    if (is("hold-buy")) {
        if (frame >= 7 && frame < 28 && frame % 2 == 1) {
            pending = SDLK_SPACE;
            repeat = 1; /* OS key-repeat must not buy again. */
        }
        if (frame == 30) {
            memset(keys, 0, sizeof keys);
            if (!check(p->gold == 950 && ro_inv_count(p, 501) == 1,
                       "held A and repeat events buy only once")) return;
            press(SDLK_LCTRL);
        }
        if (frame == 32) {
            if (!check(!w->paused && ro_inv_count(p, 501) == 1,
                       "closing held-input shop does not consume")) return;
            complete(w);
        }
        return;
    }
    if (is("exact")) {
        if (frame == 6 && !check(p->gold == 0 && ro_inv_count(p, 501) == 1,
                                "exact funds buy exactly one")) return;
        if (frame == 8) press(SDLK_SPACE);
        if (frame == 10 && !check(p->gold == 0 && ro_inv_count(p, 501) == 1,
                                 "second purchase without funds refused")) return;
        if (frame == 12) press(SDLK_RIGHT);
        if (frame == 14) press(SDLK_SPACE);
        if (frame == 16 && !check(p->gold == 25 && slots(p) == 0,
                                 "selling last item empties slot exactly")) return;
        if (frame == 18) press(SDLK_SPACE);
        if (frame == 20) {
            if (!check(p->gold == 25 && slots(p) == 0,
                       "empty sell list creates no money")) return;
            press(SDLK_LCTRL);
        }
        if (frame == 22) {
            if (!check(!w->paused, "shop closes after exact-funds case")) return;
            complete(w);
        }
        return;
    }
    if (is("stack")) {
        if (frame == 6 && !check(p->gold == 950 && slots(p) == 24 &&
                ro_inv_count(p, 501) == 2, "full inventory permits existing stack")) return;
        if (frame == 8) press(SDLK_LCTRL);
        if (frame == 10) press(SDLK_RETURN);
        if (frame == 12) press(SDLK_SPACE);
        if (frame == 14 && !check(p->hp == p->max_hp && p->gold == 950 &&
                ro_inv_count(p, 501) == 1 && slots(p) == 24,
                "menu use reduces stack without deleting slot")) return;
        if (frame == 16) press(SDLK_LCTRL);
        if (frame == 18) press(SDLK_LCTRL);
        if (frame == 20) press(SDLK_RIGHT);
        if (frame == 22) press(SDLK_SPACE);
        if (frame == 24) {
            if (!check(p->gold == 975 && slots(p) == 23 &&
                    ro_inv_count(p, 501) == 0 && ro_inv_count(p, 909) == 1,
                    "selling final stacked potion frees one slot")) return;
            event("stack-used-and-sold", w);
            press(SDLK_LCTRL);
        }
        if (frame == 26) {
            if (!check(!w->paused, "shop closes after stack case")) return;
            complete(w);
        }
    }
}

int __wrap_SDL_PollEvent(SDL_Event *e) {
    if (!pending) return 0;
    memset(e, 0, sizeof *e);
    e->type = SDL_KEYDOWN;
    e->key.state = SDL_PRESSED;
    e->key.keysym.sym = pending;
    e->key.repeat = (Uint8)repeat;
    pending = 0;
    repeat = 0;
    return 1;
}
const Uint8 *__wrap_SDL_GetKeyboardState(int *n) {
    if (n) *n = SDL_NUM_SCANCODES;
    clock_ms += RO_TICK_MS;
    return keys;
}
Uint64 __wrap_SDL_GetTicks64(void) { return clock_ms; }
void __wrap_ro_tick(RoWorld *w, const RoInput *in) {
    if (strcmp(run, "normal") != 0 && !reloaded && !failed) {
        reloaded = 1;
        if (check(strcmp(w->map.name, "store") == 0 &&
                  same_state(RO_PL(w), &before), "cold reload restores pre-tick state")) {
            event("reloaded", w);
            finished = 1;
            press(SDLK_RCTRL);
        }
    }
    __real_ro_tick(w, in);
    if (strcmp(run, "normal") == 0) advance(w);
    last = (*RO_PL(w));
    last_tick = w->tick;
}

int main(int argc, char **argv) {
    if (argc < 2 || argc > 3) return 2;
    scenario = argv[1];
    run = argc == 3 ? argv[2] : "normal";
    if (!(is("poor") || is("exact") || is("full") || is("stack") ||
          is("stack-cap") || is("hold-buy") || is("cycles") || is("cancel"))) return 2;
    if (strcmp(run, "normal") != 0 &&
        !(strncmp(run, "reload-", 7) == 0 && run[7] >= '1' && run[7] <= '5' && run[8] == 0)) return 2;
    /* Dummy SDL drivers. putenv exists in both POSIX and mingw, unlike setenv, and the literal has static storage
     * for as long as the process runs, which is what putenv requires. */
    putenv("SDL_VIDEODRIVER=dummy");
    putenv("SDL_AUDIODRIVER=dummy");
    char file[80];
    snprintf(file, sizeof file, "%s-trace.jsonl", run);
    trace = fopen(file, "w");
    if (!trace || !ro_db_load("assets/db")) return 2;
    RoWorld w;
    if (strcmp(run, "normal") == 0) {
        if (!ro_world_new(&w, "assets/maps/store.rmap")) return 2;
        /* Fixture setup only; no world writes after ro_game_main starts. */
        w.players[0].pos.x = 7 * RO_TILE;
        w.players[0].pos.y = 7 * RO_TILE;
        w.players[0].gold = is("poor") ? 49 : is("exact") ? 50 : is("cycles") ? 10000 : 1000;
        w.players[0].hp = 14;
        if (is("stack") || is("stack-cap") || is("cancel") || is("cycles"))
            if (!ro_inv_add(&w.players[0], 501, is("stack-cap") ? RO_MAX_STACK :
                            (is("cancel") || is("cycles")) ? 3 : 1)) return 2;
        if (is("full") || is("stack") || is("stack-cap")) {
            if (!ro_inv_add(&w.players[0], 909, 1)) return 2;
            for (int i = 0; slots(&w.players[0]) < RO_MAX_INV; i++)
                if (!ro_inv_add(&w.players[0], 1000 + i, 1)) return 2;
        }
        if (!ro_save(&w, "session.dat")) return 2;
    } else if (!ro_load(&w, "session.dat", "assets/maps/store.rmap")) return 2;
    before = w.players[0];
    start_gold = before.gold;
    ro_world_free(&w);
    char *args[] = { argv[0], "--no-perf", "--map", "assets/maps/store.rmap",
                     "--save-path", "session.dat", "--slot", "0", NULL };
    int rc = ro_game_main(8, args);
    check(rc == 0, "game returns success");
    check(finished, "edge scenario completes");
    if (check(ro_load(&w, "session.dat", "assets/maps/store.rmap"), "edge save loads")) {
        check(same_state(&w.players[0], &last) && w.tick == last_tick,
              "edge save matches final observed state");
        ro_world_free(&w);
    }
    fclose(trace);
    snprintf(file, sizeof file, "%s-result.json", run);
    FILE *out = fopen(file, "w");
    if (!out) return 2;
    fprintf(out, "{\"schema\":1,\"environment\":\"synthetic-host\","
            "\"case\":\"%s\",\"run\":\"%s\",\"status\":\"%s\",\"checks\":[",
            scenario, run, failed ? "FAIL" : "PASS");
    for (int i = 0; i < checks; i++)
        fprintf(out, "%s{\"name\":\"%s\",\"passed\":%s}", i ? "," : "",
                labels[i], outcomes[i] ? "true" : "false");
    fprintf(out, "]}\n");
    if (fclose(out) != 0) return 2;
    printf("EDGE %s/%s %s: %d/%d\n", scenario, run, failed ? "FAIL" : "PASS", checks - failed, checks);
    return failed ? 1 : 0;
}
