/* ENG-008: does held input survive a map change, and does a lost release leave it stuck?
 *
 * The game reads movement from SDL_GetKeyboardState (level state, engine/main.c), so a key that is never released -
 * the injector killed between press and release - cannot be told apart from a genuinely held button. This probe
 * drives the REAL main/SDL/UI/core loop through the same wrapper seam as test_host_edges.c and records what happens:
 *
 *   1. hold RIGHT, walk into the town warp cell            -> the map changes to the field
 *   2. keep holding, never release (a dead injector)       -> the player keeps walking in the new map (reproducer)
 *   3. release afterwards                                 -> movement stops (control)
 *
 * Only input and time are wrapped; no world, save or map state is patched after ro_game_main starts.
 * Usage: test_input_hold (run inside a fixture directory, see tools/hostcheck.sh); writes input-hold-result.json.
 */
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

#define START_CELL_X 12          /* four cells west of the town warp cell (16,7) */
#define HOLD_TICKS 20            /* long enough to leave the arrival cell behind */
#define SETTLE_TICKS 20

static Uint8 keys[SDL_NUM_SCANCODES];
static SDL_Keycode pending;
static Uint64 clock_ms;
static int frame, failed, checks, finished;
static const char *labels[16];
static int outcomes[16];
static FILE *trace;
static int warped, released, warp_tick;
static float arrival_x, arrival_y;
static float after_hold_x, after_hold_y;
static float after_release_x, after_release_y;

static void press(SDL_Keycode key) { pending = key; }

static int check(int ok, const char *label) {
    if (checks == 16) exit(2);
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

static void note(const char *what, const RoWorld *w) {
    fprintf(trace, "{\"event\":\"%s\",\"frame\":%d,\"tick\":%d,\"map\":\"%s\",\"x\":%.1f,\"y\":%.1f}\n",
            what, frame, w->tick, w->map.name, RO_PL(w)->pos.x, RO_PL(w)->pos.y);
    fflush(trace);
}

/* Input policy per frame, applied after the real tick so the next frame observes it. */
static void drive(RoWorld *w) {
    frame++;
    if (failed || finished) return;
    if (frame > 600) { check(0, "bounded hold scenario"); return; }
    if (!warped) {
        keys[SDL_SCANCODE_RIGHT] = 1;                 /* the injector presses and keeps holding */
        if (strcmp(w->map.name, "field") == 0) {
            warped = 1;
            warp_tick = w->tick;
            arrival_x = RO_PL(w)->pos.x;
            arrival_y = RO_PL(w)->pos.y;
            note("warped", w);
        }
        return;
    }
    /* The injector is gone: no KEYUP ever arrives, exactly like a SIGKILLed keytap/rod. */
    if (!released && w->tick - warp_tick >= HOLD_TICKS) {
        after_hold_x = RO_PL(w)->pos.x;
        after_hold_y = RO_PL(w)->pos.y;
        note("held-without-release", w);
        released = 1;
        memset(keys, 0, sizeof keys);                 /* the control: a real release does arrive */
        return;
    }
    if (released && w->tick - warp_tick >= HOLD_TICKS + SETTLE_TICKS) {
        after_release_x = RO_PL(w)->pos.x;
        after_release_y = RO_PL(w)->pos.y;
        note("released", w);
        finished = 1;
        press(SDLK_RCTRL);
    }
}

int __wrap_SDL_PollEvent(SDL_Event *e) {
    if (!pending) return 0;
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
    drive(w);
}

int main(void) {
    /* Dummy SDL drivers. putenv exists in both POSIX and mingw, unlike setenv, and the literal below has static
     * storage for as long as the process runs, which is what putenv requires. */
    putenv("SDL_VIDEODRIVER=dummy");
    putenv("SDL_AUDIODRIVER=dummy");
    trace = fopen("input-hold-trace.jsonl", "w");
    if (!trace || !ro_db_load("assets/db")) return 2;
    RoWorld w;
    if (!ro_world_new(&w, "assets/maps/town.rmap")) return 2;
    /* Fixture setup only: a player standing west of the town warp cell. */
    w.players[0].pos.x = START_CELL_X * RO_TILE;
    w.players[0].pos.y = 7 * RO_TILE;
    w.players[0].hp = 14;
    w.players[0].gold = 1000;
    if (!ro_save(&w, "session.dat")) return 2;
    ro_world_free(&w);
    char *args[] = { "ro_miyoo", "--no-perf", "--map", "assets/maps/town.rmap",
                     "--save-path", "session.dat", "--slot", "0", NULL };
    int rc = ro_game_main(8, args);

    check(rc == 0, "game returns success");
    check(warped, "held right walked into the town warp and changed map");
    check(finished, "hold scenario completes");
    /* The reproducer: the arrival cell is left behind although nothing was released. */
    double walk = after_hold_x - arrival_x;
    double drift = after_release_y - after_hold_y;
    double stop = after_release_x - after_hold_x;
    printf("OBSERVED arrival=(%.1f,%.1f) after-hold=(%.1f,%.1f) after-release=(%.1f,%.1f)\n",
           (double)arrival_x, (double)arrival_y, (double)after_hold_x, (double)after_hold_y,
           (double)after_release_x, (double)after_release_y);
    if (walk > 0.0)
        printf("REPRODUCED held key without release kept walking: %.0f px in %d ticks (map %s)\n",
               walk, HOLD_TICKS, "field");
    else
        printf("NOT REPRODUCED held key without release did not move the player (%.0f px)\n", walk);
    check(walk > (double)RO_TILE, "reproduced: a lost release keeps the player walking");
    check(stop == 0.0 && drift == 0.0, "control: a real release stops the movement");

    fclose(trace);
    FILE *out = fopen("input-hold-result.json", "w");
    if (!out) return 2;
    fprintf(out, "{\"schema\":1,\"case\":\"eng-008-hold\",\"status\":\"%s\","
            "\"reproduced\":%s,\"walked_px\":%.1f,\"moved_after_release_px\":%.1f,\"checks\":[",
            failed ? "FAIL" : "PASS", walk > (double)RO_TILE ? "true" : "false", walk, stop);
    for (int i = 0; i < checks; i++)
        fprintf(out, "%s{\"name\":\"%s\",\"passed\":%s}", i ? "," : "", labels[i],
                outcomes[i] ? "true" : "false");
    fprintf(out, "]}\n");
    if (fclose(out) != 0) return 2;
    printf("RESULT %s checks=%d/%d reproduced=%d\n", failed ? "FAIL" : "PASS", checks - failed, checks,
           walk > (double)RO_TILE);
    return failed ? 1 : 0;
}
