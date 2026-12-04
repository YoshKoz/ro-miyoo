/* SDL2 host/device entry point: software renderer, frame presented through SDL_Renderer. Fixed 25 ms tick.
 *
 * Miyoo Mini Plus (steward-fu SDL2 key events): D-pad = arrows, A = Space (attack), X = LShift (Bash),
 * B = LCtrl (use potion; drops are picked up by walking over them), START = Return or MENU = Esc (pause),
 * SELECT = RCtrl or hold MENU (save + quit), L = Tab and R = Backspace (camera), Y = LAlt (run).
 * PC preview: WASD/arrows, J or Space = attack, K = interact, L = Bash, R = run, Esc = pause, Q = save + quit,
 * Tab/Backspace = turn the camera.
 */
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "core.h"
#include "render.h"
#include "view.h"
#include "ui.h"
#include "audio.h"
#include "net.h"

#define DEFAULT_ASSETS "assets"
#define DEFAULT_MAP "assets/maps/prontera.rmap"
#define FIELD_MAP "assets/maps/prt_fild08.rmap"
#define FALLBACK_MAP "assets/maps/playtest.txt"   /* asset-free field from tools/gen_playtest_map.py */
/* New characters and the respawn point: rAthena's default save point "prontera,156,191" (conf/char_athena.conf) */
#define START_MAP "prontera"
#define START_RA_X 156
#define START_RA_Y 191
#define DEFAULT_FONT "assets/fonts/ro_font.ttf"   /* see tools/ro_font.py: the client's Gulim stand-in */
#define PERF_LOG_MS 10000
#ifndef RO_VERSION
#define RO_VERSION "dev"
#endif

/* VmRSS / VmHWM (peak) of this process in kB, -1 if unavailable (non-Linux). */
static long proc_kb(const char *key) {
    FILE *f = fopen("/proc/self/status", "r");
    if (!f) return -1;
    char line[256];
    long v = -1;
    size_t kl = strlen(key);
    while (fgets(line, sizeof line, f))
        if (strncmp(line, key, kl) == 0) { v = strtol(line + kl, NULL, 10); break; }
    fclose(f);
    return v;
}

static long meminfo_kb(const char *key) {
    FILE *f = fopen("/proc/meminfo", "r");
    if (!f) return -1;
    char line[256];
    long v = -1;
    size_t kl = strlen(key);
    while (fgets(line, sizeof line, f))
        if (strncmp(line, key, kl) == 0) { v = strtol(line + kl, NULL, 10); break; }
    fclose(f);
    return v;
}

static long swap_used_kb(void) {
    long st = meminfo_kb("SwapTotal:"), sf = meminfo_kb("SwapFree:");
    return (st >= 0 && sf >= 0 && st >= sf) ? (st - sf) : -1;
}

static int write_shot(const char *path, const uint16_t *fb) {
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    fprintf(f, "P6\n%d %d\n255\n", RO_SCREEN_W, RO_SCREEN_H);
    for (int i = 0; i < RO_SCREEN_W * RO_SCREEN_H; i++) {
        unsigned c = fb[i];
        unsigned char rgb[3] = { (unsigned char)(((c >> 11) & 31) * 255 / 31), (unsigned char)(((c >> 5) & 63) * 255 / 63),
                                 (unsigned char)((c & 31) * 255 / 31) };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
    return 1;
}

/* The steward-fu SDL port's own "software" driver draws to a window the video driver never shows,
 * so on the device pick its "Miyoo Mini" driver (MI_GFX blitter) by name; elsewhere let SDL choose. */
static int pick_render_driver(void) {
    int n = SDL_GetNumRenderDrivers();
    for (int i = 0; i < n; i++) {
        SDL_RendererInfo info;
        if (SDL_GetRenderDriverInfo(i, &info) == 0 && info.name && strcmp(info.name, "Miyoo Mini") == 0) return i;
    }
    return -1;
}

/* Startup-gate telemetry (QA-017). tools/startgate.py reads these "startup <key>=<value>" lines back together with
 * the exit code, the log's freshness and the candidate hashes; a self-printed READY marker alone is not evidence.
 * Keep the field format stable: the gate rejects a log it cannot parse. */
static void startup_drivers(const char *label, int count, const char *(*name)(int)) {
    printf("%s", label);
    for (int i = 0; i < count; i++) printf("%s%s", i ? "," : "", name(i));
    printf("\n");
}

static void startup_telemetry(void) {
    SDL_version v;
    SDL_GetVersion(&v);
    printf("startup sdl=%d.%d.%d\n", v.major, v.minor, v.patch);
    /* The full label is one literal so the harness can prove the binary carries this telemetry at all. */
    startup_drivers("startup video_drivers=", SDL_GetNumVideoDrivers(), SDL_GetVideoDriver);
    startup_drivers("startup audio_drivers=", SDL_GetNumAudioDrivers(), SDL_GetAudioDriver);
}

/* autoplay for screenshots: walk to the nearest live monster and attack it */
static void demo_input(const RoWorld *w, RoInput *in) {
    memset(in, 0, sizeof *in);
    float best = 1e9f, dx = 0, dy = 0;
    for (int i = 0; i < w->n_mons; i++) {
        if (w->mons[i].state == RO_MON_DEAD) continue;
        float ex = w->mons[i].pos.x - RO_PL(w)->pos.x, ey = w->mons[i].pos.y - RO_PL(w)->pos.y;
        if (ex * ex + ey * ey < best) { best = ex * ex + ey * ey; dx = ex; dy = ey; }
    }
    if (best > 40.0f * 40.0f) {
        in->right = dx > 8; in->left = dx < -8;
        in->down = dy > 8; in->up = dy < -8;
    }
    in->attack = best < 60.0f * 60.0f;
}

/* Save files per character slot. Slot 0 keeps the historical single-file path, so an existing save loads untouched
 * and every script that names --save-path keeps working without knowing about slots. */
static void slot_save_path(char *out, size_t n, const char *base, int slot) {
    if (slot == 0) snprintf(out, n, "%s", base);
    else snprintf(out, n, "%s.s%d", base, slot);
}

/* Fill a slot's summary by reading its save. Parsing a map grid is not free, so the select screen only does this for
 * the slot the cursor rested on (RO_SELECT_PREVIEW_MS) rather than for every slot at startup. */
static void probe_slot(RoSlot *s, const char *map_path) {
    RoWorld probe;
    s->probed = 1;
    s->have = 0;
    s->level = s->zeny = 0;
    s->map[0] = 0;
    if (ro_load(&probe, s->path, map_path)) {
        s->have = 1;
        s->level = probe.players[0].level;
        s->zeny = probe.players[0].gold;
        snprintf(s->map, sizeof s->map, "%s", probe.map.name);
        ro_world_free(&probe);
    }
}

/* A fresh world on map_path, at the client's start cell when it is the start map. */
static int new_game_world(RoWorld *w, const char *map_path);

/* Starts a co-op session from the character in the current world. The handshake sends the local
 * player and hashes the map, so a different build or asset set is refused before play starts. */
static RoNet *coop_start(int host, int port, const char *peer_ip, RoWorld *w, const char *map_path) {
    RoNet *n = ro_net_new();
    RoPlayer me = *RO_PL(w);
    int ok = host ? ro_net_host(n, port, &me, w->map.name, map_path)
                  : ro_net_join(n, peer_ip, port, &me, map_path);
    if (!ok) {
        fprintf(stderr, "co-op: %s\n", ro_net_error(n));
        ro_net_free(n);
        return NULL;
    }
    printf("co-op: %s waiting on port %d\n", host ? "host" : "join", port);
    return n;
}

/* Both devices build the same session world from the host's map: the host's character in slot 0,
 * the partner's in slot 1. Character state carries over; world state starts fresh. */
static void coop_join_world(RoWorld *w, RoNet *n, const char *map_path) {
    RoPlayer me = w->players[0];
    RoPlayer peer = *ro_net_peer(n);
    ro_world_free(w);
    if (new_game_world(w, map_path)) {
        w->players[0] = me;
        ro_player_join(w, &peer);
        w->pl = ro_net_slot(n);
        printf("co-op: READY, %d players, local slot %d\n", w->n_players, w->pl);
    } else {
        printf("co-op: cannot load the session map\n");
    }
}

static int new_game_world(RoWorld *w, const char *map_path) {
    if (!ro_world_new(w, map_path)) return 0;
    if (strcmp(w->map.name, START_MAP) == 0) {
        int row = ro_row_from_ra(w, START_RA_Y);
        if (ro_world_goto(w, START_MAP, START_RA_X, row)) {
            w->map_gen = 0;
            snprintf(w->save_map, sizeof w->save_map, "%s", START_MAP);
            w->save_x = START_RA_X;
            w->save_y = row;
        }
    }
    return 1;
}

int main(int argc, char **argv) {
    const char *map_path = NULL;
    const char *font_path = DEFAULT_FONT;
    const char *asset_dir = DEFAULT_ASSETS;
    const char *save_path = RO_SAVE_PATH;
    const char *shot_path = NULL;
    const char *trace_path = NULL;
    int headless = 0, fresh = 0, shot_ticks = 120, demo = 0, show_perf = 1, run_ms = 0, perf_ms = PERF_LOG_MS, yaw = 0;
    int slot_arg = -1;            /* --slot N: go straight to slot N, no character select (tests/automation) */
    int coop_host = -1;           /* --host [port]: 0 = wait for one partner on RO_NET_PORT */
    int coop_port = RO_NET_PORT;  /* --join ip[:port]: the host's IPv4 address and port */
    const char *coop_join_ip = NULL;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--headless") == 0) headless = 1;
        else if (strcmp(argv[i], "--map") == 0 && i + 1 < argc) map_path = argv[++i];
        else if (strcmp(argv[i], "--font") == 0 && i + 1 < argc) font_path = argv[++i];
        else if (strcmp(argv[i], "--assets") == 0 && i + 1 < argc) asset_dir = argv[++i];
        else if (strcmp(argv[i], "--save-path") == 0 && i + 1 < argc) save_path = argv[++i];
        else if (strcmp(argv[i], "--new") == 0) fresh = 1;
        else if (strcmp(argv[i], "--demo") == 0) demo = 1;
        else if (strcmp(argv[i], "--host") == 0) {
            coop_host = 1;
            if (i + 1 < argc && argv[i + 1][0] >= '0' && argv[i + 1][0] <= '9') {
                coop_port = atoi(argv[++i]);
                if (coop_port < 1 || coop_port > 65535) coop_port = RO_NET_PORT;
            }
        }
        else if (strcmp(argv[i], "--join") == 0 && i + 1 < argc) {
            coop_join_ip = argv[++i];
            char *colon = strchr(coop_join_ip, ':');
            if (colon) {
                *colon = 0;
                int cport = atoi(colon + 1);
                if (cport >= 1 && cport <= 65535) coop_port = cport;
            }
            int a, b, c, d;
            if (sscanf(coop_join_ip, "%d.%d.%d.%d", &a, &b, &c, &d) != 4) {
                fprintf(stderr, "--join needs an IPv4 address\n");
                return 2;
            }
        }
        else if (strcmp(argv[i], "--shot") == 0 && i + 1 < argc) shot_path = argv[++i];
        else if (strcmp(argv[i], "--trace") == 0 && i + 1 < argc) trace_path = argv[++i];
        else if (strcmp(argv[i], "--shot-ticks") == 0 && i + 1 < argc) shot_ticks = atoi(argv[++i]);
        else if (strcmp(argv[i], "--no-perf") == 0) show_perf = 0;
        else if (strcmp(argv[i], "--run-ms") == 0 && i + 1 < argc) run_ms = atoi(argv[++i]);
        else if (strcmp(argv[i], "--perf-ms") == 0 && i + 1 < argc) {
            perf_ms = atoi(argv[++i]);
            if (perf_ms < 50) perf_ms = 50;   /* one window must still hold a few frames */
        }
        else if (strcmp(argv[i], "--yaw") == 0 && i + 1 < argc) yaw = atoi(argv[++i]);
        else if (strcmp(argv[i], "--slot") == 0 && i + 1 < argc) {
            slot_arg = atoi(argv[++i]);
            if (slot_arg < 0 || slot_arg >= RO_SLOTS) {
                fprintf(stderr, "--slot must be 0..%d\n", RO_SLOTS - 1);
                return 2;
            }
        }
        else if (strcmp(argv[i], "--help") == 0) {
            printf("usage: %s [--map f] [--assets dir] [--font f] [--save-path f] [--new] [--headless]\n"
                   "          [--shot out.ppm] [--shot-ticks n] [--demo] [--no-perf] [--run-ms n] [--perf-ms n]\n"
                   "          [--host [port]]   wait for one co-op partner on UDP port\n"
                   "          [--join ip[:port]]   join a co-op host (IPv4 literal)\n"
                   "          [--yaw step]   start at a given camera step (0..15)\n"
                   "          [--slot 0..%d]   skip the character-select screen (tests/automation)\n"
                   "          [--trace events.jsonl]   one JSON line per event, for device evidence\n",
                   argv[0], RO_SLOTS - 1);
            return 0;
        }
    }

    if (!map_path) {
        static const char *const maps[] = { DEFAULT_MAP, FIELD_MAP, FALLBACK_MAP };
        for (size_t i = 0; i < sizeof maps / sizeof maps[0] && !map_path; i++) {
            FILE *probe = fopen(maps[i], "rb");
            if (probe) { fclose(probe); map_path = maps[i]; }
        }
        if (!map_path) map_path = FALLBACK_MAP;
    }
    {
        char db[300];
        snprintf(db, sizeof db, "%s/db", asset_dir);
        if (ro_db_load(db)) printf("db: %d monsters from %s\n", ro_mon_count(), db);
        else printf("db: none in %s, built-in monsters and items\n", db);
    }
    setvbuf(stdout, NULL, _IOLBF, 0);   /* log.txt stays readable if the device is switched off */
    printf("ro-miyoo %s start: map=%s assets=%s MemAvailable=%ld kB\n", RO_VERSION, map_path, asset_dir,
           meminfo_kb("MemAvailable:"));
    /* Character slots: probe each save so the select screen can show a summary, and so an unreadable slot reads as
     * empty instead of as a phantom character. Slot 0 is the historical single-save path. */
    RoSlot slots[RO_SLOTS];
    for (int i = 0; i < RO_SLOTS; i++) {
        memset(&slots[i], 0, sizeof slots[i]);
        slot_save_path(slots[i].path, sizeof slots[i].path, save_path, i);
    }
    /* A screenshot decides between the select screen and the world from slot 1, so that one case reads it up front.
     * Every interactive start reads slots on demand instead, after the cursor rests. */
    if (shot_path) probe_slot(&slots[0], map_path);
    /* The select screen is an interactive screen. Screenshots, timed runs, headless runs and an explicit --slot go
     * straight to the world, so every existing harness and device script behaves exactly as it did before. */
    /* Interactive runs always start at the select screen. Timed and headless runs skip it; a screenshot skips it only
     * when the chosen slot already holds a save, so a first-run screenshot shows what a new player sees while every
     * existing scripted shot of a save keeps showing the world. */
    int want_select = slot_arg < 0 && run_ms <= 0 && !headless && (!shot_path || !slots[0].have);
    /* CLI co-op uses slot 0 and goes straight to the world, so the handshake sends that character. */
    if (coop_host >= 0 || coop_join_ip) want_select = 0;
    int chosen_slot = slot_arg >= 0 ? slot_arg : 0;
    char slot_save[300];
    slot_save_path(slot_save, sizeof slot_save, save_path, chosen_slot);
    RoWorld world;
    const double freq_ms = (double)SDL_GetPerformanceFrequency() / 1000.0;
    Uint64 boot_c0 = SDL_GetPerformanceCounter();
    if (!want_select && !fresh && ro_load(&world, slot_save, map_path)) {
        printf("loaded save %s\n", slot_save);
    } else {
        if (!want_select && !fresh) {
            /* A save that exists but does not load (old version, corrupt, or its map is missing) is moved
             * aside, never overwritten by the new game's save on exit: it may be the player's only copy. */
            FILE *probe = fopen(slot_save, "rb");
            if (probe) {
                fclose(probe);
                char kept[sizeof slot_save + 32];   /* the slot path plus ".bad-" and a timestamp */
                snprintf(kept, sizeof kept, "%s.bad-%ld", slot_save, (long)time(NULL));
                if (rename(slot_save, kept) == 0) printf("save %s not loadable, kept as %s\n", slot_save, kept);
                else { fprintf(stderr, "save %s not loadable and cannot be moved aside, not starting\n", slot_save); return 1; }
            }
            printf("no valid save at %s, starting a new game\n", slot_save);
        }
        if (!new_game_world(&world, map_path)) {
            fprintf(stderr, "cannot load map %s\n", map_path);
            return 1;
        }
    }
    double pending_core_load_ms = freq_ms > 0.0
        ? (double)(SDL_GetPerformanceCounter() - boot_c0) / freq_ms : 0.0;
    printf("map %s %dx%d, %d monsters, %d warps, bgm %s\n", world.map.name, world.map.w, world.map.h, world.n_mons,
           world.map.n_warps, world.map.bgm[0] ? world.map.bgm : "-");
    if (trace_path) {
        if (ro_trace_open(trace_path)) {
            printf("trace %s\n", trace_path);
            ro_trace_mark(&world, "start", world.map.name);
        } else fprintf(stderr, "cannot write trace %s, continuing without it\n", trace_path);
    }

    if (headless) {
        RoInput in;
        memset(&in, 0, sizeof in);
        in.right = 1;
        for (int i = 0; i < 400; i++) ro_tick(&world, &in);
        in.right = 0; in.down = 1;
        for (int i = 0; i < 200; i++) ro_tick(&world, &in);
        in.down = 0; in.attack = 1;
        for (int i = 0; i < 200; i++) ro_tick(&world, &in);
        printf("headless: map %dx%d mons=%d pos=(%.0f,%.0f) level=%d exp=%d hp=%d/%d kills=%d msg=%s\n",
               world.map.w, world.map.h, world.n_mons, world.players[0].pos.x, world.players[0].pos.y,
               world.players[0].level, world.players[0].exp, world.players[0].hp, world.players[0].max_hp,
               world.kills, world.players[0].msg);
        ro_trace_close();
        ro_world_free(&world);
        return 0;
    }

    /* --shot renders one frame to a file and needs no window. */
    SDL_Window *win = NULL;
    SDL_Renderer *ren = NULL;
    SDL_Texture *tex = NULL;
    startup_telemetry();
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        printf("startup fail video_init err=%s\n", SDL_GetError());
        ro_world_free(&world);
        return 2;
    }
    if (!shot_path || run_ms > 0) {
        win = SDL_CreateWindow("RO Miyoo", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, RO_SCREEN_W, RO_SCREEN_H, 0);
        if (win) ren = SDL_CreateRenderer(win, pick_render_driver(), 0);
        if (ren) tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, RO_SCREEN_W, RO_SCREEN_H);
        if (!tex) {
            fprintf(stderr, "video: %s\n", SDL_GetError());
            printf("startup fail video window=%d renderer=%d err=%s\n", win ? 1 : 0, ren ? 1 : 0, SDL_GetError());
            if (ren) SDL_DestroyRenderer(ren);
            if (win) SDL_DestroyWindow(win);
            SDL_Quit();
            ro_world_free(&world);
            return 2;
        }
        SDL_RendererInfo info;
        if (SDL_GetRendererInfo(ren, &info) == 0) printf("render driver: %s\n", info.name);
        printf("startup video window=1 renderer=%s texture=1\n",
               SDL_GetRendererInfo(ren, &info) == 0 ? info.name : "-");
        ro_audio_init(asset_dir);
        printf("startup backend video=%s audio=%s\n",
               SDL_GetCurrentVideoDriver() ? SDL_GetCurrentVideoDriver() : "-",
               SDL_GetCurrentAudioDriver() ? SDL_GetCurrentAudioDriver() : "-");
    }

    RoRenderer *r = ro_render_alloc();
    if (!r || !ro_render_init(r, font_path, asset_dir, map_path)) {
        fprintf(stderr, "render init failed (assets: %s, font: %s)\n", asset_dir, font_path);
        printf("startup fail render assets=%s font=%s\n", asset_dir, font_path);
        ro_render_free(r);
        if (tex) SDL_DestroyTexture(tex);
        if (ren) SDL_DestroyRenderer(ren);
        if (win) SDL_DestroyWindow(win);
        SDL_Quit();
        ro_world_free(&world);
        return 1;
    }
    printf("init done: VmRSS=%ld kB\n", proc_kb("VmRSS:"));
    for (int i = 0; i < yaw; i++) ro_render_rotate(r, +1);   /* screenshot/benchmark camera angle */
    ro_trace_yaw(ro_render_yaw(r));                          /* every later line carries the camera step */

    RoInput in;
    memset(&in, 0, sizeof in);
    RoUi ui;
    ro_ui_init(&ui);
    ro_ui_set_coop_addr(&ui, coop_join_ip ? coop_join_ip : "192.168.1.10");
    /* CLI starts the session at once; the in-game Co-op tab does the same without a command line. */
    RoNet *net = NULL;
    int coop_joined = 0;
    if (coop_host >= 0 || coop_join_ip) net = coop_start(coop_host >= 0, coop_port, coop_join_ip, &world, map_path);
    /* The select screen owns the frame until a slot is chosen (interactive runs only). An empty slot goes through
     * character creation, and the world does not tick until the player is done choosing. */
    int playing = !want_select;
    if (want_select) ro_ui_open_select(&ui, slots, RO_SLOTS, chosen_slot);
    /* Preview debounce for the select screen: the hovered slot is read only once the cursor has rested, so flicking
     * through the list never pays for a map parse. -1 = nothing hovered yet. */
    int hover_slot = -1;
    Uint64 hover_since = 0;
    /* The HUD is ro_ui_draw's Basic Info window; the renderer's own text HUD stays off. */
    ro_render_set_hud(r, 0);
    char perf_line[96] = "";
    int running = 1, quit_save = 0, startup_ok = 1, startup_frame = 0;
    Uint64 menu_quit_at = 0;
    Uint64 last = SDL_GetTicks64();
    Uint64 t_start = last, perf_t0 = last, ui_t0 = last;
    int acc = 0;
    long frames = 0, ui_frames = 0, frames_total = 0;
    int first_frame = 0;   /* startup gate: proves a frame reached present, and on which driver */
    int worst_ms = 0;
    /* per-frame cost split (perf log): logic, draw (render.c sections), copy to the
     * MI_GFX blitter, present. "busy" = logic + draw + copy; at 60 Hz a frame whose
     * busy time exceeds one refresh (16.7 ms) waits for the next one. */
    double tick_ms = 0, draw_ms = 0, copy_ms = 0, present_ms = 0, busy_max = 0;
    long busy_over = 0, ticks_run = 0;
    int logged_map_gen = -1;
    char logged_map_name[RO_NAME_LEN] = "";
    while (running) {
        SDL_Event e;
        RoUiKeys uk;
        memset(&uk, 0, sizeof uk);
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = 0;
            else if ((e.type == SDL_KEYUP && e.key.keysym.sym == SDLK_ESCAPE) ||
                     (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST)) {
                menu_quit_at = 0;
            } else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                switch (e.key.keysym.sym) {
                case SDLK_RETURN: uk.start = 1; break;
                case SDLK_ESCAPE:
                    uk.start = 1;
                    menu_quit_at = SDL_GetTicks64() + 1000;
                    break;
                case SDLK_SPACE: case SDLK_j: in.attack = 1; uk.a = 1; break;
                case SDLK_LCTRL: case SDLK_k: in.interact = 1; uk.b = 1; break;
                case SDLK_LSHIFT: case SDLK_l: in.skill = 1; break;
                case SDLK_TAB: ro_render_rotate(r, +1); ro_trace_yaw(ro_render_yaw(r)); ro_trace_mark(&world, "yaw", ""); break;   /* L: turn the camera right */
                case SDLK_BACKSPACE: ro_render_rotate(r, -1); ro_trace_yaw(ro_render_yaw(r)); ro_trace_mark(&world, "yaw", ""); break; /* R: turn the camera left */                case SDLK_UP: case SDLK_w: uk.up = 1; break;
                case SDLK_DOWN: case SDLK_s: uk.down = 1; break;
                case SDLK_LEFT: case SDLK_a: uk.left = 1; break;
                case SDLK_RIGHT: case SDLK_d: uk.right = 1; break;
                case SDLK_RCTRL: case SDLK_q: quit_save = 1; running = 0; break;
                default: break;
                }
            }
        }
        if (menu_quit_at && SDL_GetTicks64() >= menu_quit_at) {
            quit_save = 1;
            running = 0;
        }
        if (!running) break;

        /* The Co-op tab sets a request; the network object and the session world belong to this layer. */
        if (ui.coop_action) {
            int action = ui.coop_action;
            ui.coop_action = 0;
            if (action == 3 || net) {
                if (net) { ro_net_close(net); ro_net_free(net); net = NULL; }
                coop_joined = 0;
                if (world.n_players > 1) world.n_players = 1;
                world.pl = 0;
                ro_msg(&world, "Co-op session left.");
                printf("co-op: session left\n");
            } else {
                net = coop_start(action == 1, coop_port, ui.coop_addr, &world, map_path);
                coop_joined = 0;
            }
        }
        if (net) {
            int st = ro_net_pump(net);
            if (st == RO_NET_READY && !coop_joined) { coop_join_world(&world, net, map_path); coop_joined = 1; }
            else if (st < 0) {
                char msg[140];
                snprintf(msg, sizeof msg, "Co-op: %s", ro_net_error(net));
                ro_msg(&world, "%s", msg);
                printf("%s\n", msg);
                ro_net_free(net);
                net = NULL;
                coop_joined = 0;
                if (world.n_players > 1) world.n_players = 1;
                world.pl = 0;
            }
        }
        /* A frame in which a window was open (or opened or closed) gives the world no player input, so the B that
         * closes a shop does not also drink a potion. The world is paused while a window is open. */
        int ui_was_open = ro_ui_open(&ui);
        int ui_busy = ro_ui_update(&ui, &world, &uk) || ui_was_open;
        /* Read the hovered slot after the delay, once. Resetting on every change is the point: fast browsing stays
         * instant, and only the slot the player settles on is parsed. */
        if (ui.mode == RO_UI_SELECT && ui.sel != hover_slot) {
            hover_slot = ui.sel;
            hover_since = SDL_GetTicks64();
        }
        if (ui.mode == RO_UI_SELECT && hover_slot >= 0 && hover_slot < ui.n_slots &&
            !ui.slots[hover_slot].probed && SDL_GetTicks64() - hover_since >= RO_SELECT_PREVIEW_MS)
            probe_slot(&ui.slots[hover_slot], map_path);
        /* Pre-game screens: a pick either loads that slot or starts creation for an empty one. */
        if (ui.mode == RO_UI_SELECT && ui.done) {
            int s = ui.slot;
            const char *path = ui.slots[s].path;
            RoWorld loaded;
            ui.done = 0;
            Uint64 sc0 = SDL_GetPerformanceCounter();
            if (ro_load(&loaded, path, map_path)) {
                pending_core_load_ms = (double)(SDL_GetPerformanceCounter() - sc0) / freq_ms;
                ro_world_free(&world);
                world = loaded;
                logged_map_gen = -1;
                snprintf(slot_save, sizeof slot_save, "%s", path);
                ui.mode = RO_UI_NONE;
                playing = 1;
                printf("slot %d: loaded %s\n", s + 1, slot_save);
            } else {
                ro_world_free(&world);
                sc0 = SDL_GetPerformanceCounter();
                if (!new_game_world(&world, map_path)) { running = 0; break; }
                pending_core_load_ms = (double)(SDL_GetPerformanceCounter() - sc0) / freq_ms;
                logged_map_gen = -1;
                snprintf(slot_save, sizeof slot_save, "%s", path);
                ro_ui_open_create(&ui, s);
                printf("slot %d: new character (%s)\n", s + 1, slot_save);
            }
        } else if (ui.mode == RO_UI_CREATE && ui.done) {
            ui.mode = RO_UI_NONE;
            ui.done = 0;
            playing = 1;
            printf("slot %d: created, body colour %d hair colour %d of %d\n", ui.slot + 1,
                   world.players[0].body_pal + 1, world.players[0].head_pal + 1, RO_MAX_PAL);
        }
        const Uint8 *ks = SDL_GetKeyboardState(NULL);
        in.up = ks[SDL_SCANCODE_UP] || ks[SDL_SCANCODE_W];
        in.down = ks[SDL_SCANCODE_DOWN] || ks[SDL_SCANCODE_S];
        in.left = ks[SDL_SCANCODE_LEFT] || ks[SDL_SCANCODE_A];
        in.right = ks[SDL_SCANCODE_RIGHT] || ks[SDL_SCANCODE_D];
        in.run = ks[SDL_SCANCODE_LALT] || ks[SDL_SCANCODE_R];   /* Miyoo Y (LAlt), PC R: run while held */
        {   /* the D-pad is screen-relative: after a camera turn, up still walks up the screen */
            int wx, wy;
            ro_view_input(ro_render_yaw(r), in.right - in.left, in.down - in.up, &wx, &wy);
            in.left = wx < 0; in.right = wx > 0; in.up = wy < 0; in.down = wy > 0;
        }
        /* holding A keeps attacking, like RO's auto-attack */
        if (ks[SDL_SCANCODE_SPACE] || ks[SDL_SCANCODE_J]) in.attack = 1;
        if (ui_busy) memset(&in, 0, sizeof in);
        else if (demo) demo_input(&world, &in);

        if (shot_path && run_ms <= 0) {
            if (playing) {
                for (int i = 0; i < shot_ticks; i++) {
                    if (demo) demo_input(&world, &in);
                    ro_tick(&world, &in);
                }
            }
            ro_render_frame(r, &world);
            ro_render_finish_transition(r);
            ro_render_frame(r, &world);
            ro_ui_draw(&ui, &world, r);   /* a screenshot shows what the player sees, an open panel included */
            int ok = write_shot(shot_path, ro_render_pixels(r));
            printf("shot %s: %s\n", shot_path, ok ? "ok" : "failed");
            break;
        }

        Uint64 now = SDL_GetTicks64();
        int dt = (int)(now - last);
        last = now;
        if (dt > 250) dt = 250;
        acc += dt;
        if (!playing) acc = 0;      /* the select/create screens must not bank up ticks to replay afterwards */
        Uint64 c0 = SDL_GetPerformanceCounter();
        while (acc >= RO_TICK_MS) {
            ticks_run++;
            acc -= RO_TICK_MS;
            if (net && coop_joined) {
                RoInput coop_in[RO_MAX_PLAYERS];
                int steps = ro_net_step(net, (uint32_t)world.tick, &in, ro_world_checksum(&world), coop_in);
                if (steps == 1) ro_tick_players(&world, coop_in, RO_MAX_PLAYERS);
                else if (steps < 0) {
                    char msg[140];
                    snprintf(msg, sizeof msg, "Co-op: %s", ro_net_error(net));
                    ro_msg(&world, "%s", msg);
                    printf("%s\n", msg);
                    ro_net_free(net);
                    net = NULL;
                    coop_joined = 0;
                    if (world.n_players > 1) world.n_players = 1;
                    world.pl = 0;
                }
            } else if (playing) ro_tick(&world, &in);
            in.attack = 0;
            in.interact = 0;
            in.skill = 0;
            in.pause = 0;
        }
        Uint64 c1 = SDL_GetPerformanceCounter();
        ro_audio_map(&world);
        if (playing) ro_audio_events(&world);
        ro_render_frame(r, &world);
        ro_ui_draw(&ui, &world, r);
        if (perf_line[0]) ro_draw_text(r, perf_line, 470, 40, 180, 255, 180);
        Uint64 c2 = SDL_GetPerformanceCounter();
        int up = SDL_UpdateTexture(tex, NULL, ro_render_pixels(r), RO_SCREEN_W * 2);
        int cp = SDL_RenderCopy(ren, tex, NULL, NULL);
        Uint64 c3 = SDL_GetPerformanceCounter();
        if (up != 0 || cp != 0) {
            /* No frame reached the target: the gate must not see a PASS after this line. */
            printf("startup fail frame upload=%d copy=%d err=%s\n", up == 0, cp == 0, SDL_GetError());
            startup_ok = 0;
            running = 0;
        }
        SDL_RenderPresent(ren);
        if (!startup_frame && startup_ok) {
            startup_frame = 1;
            printf("startup frame upload=1 copy=1 present=1 driver=%s\n",
                   SDL_GetCurrentVideoDriver() ? SDL_GetCurrentVideoDriver() : "-");
            fflush(stdout);
        }
        Uint64 c4 = SDL_GetPerformanceCounter();
        if (playing && world.map_gen != logged_map_gen) {
            double c_ms = (logged_map_gen < 0 ? pending_core_load_ms : 0.0) + (double)(c1 - c0) / freq_ms;
            double r_ms = (double)(c2 - c1) / freq_ms;
            if (logged_map_gen < 0) {
                printf("mapload kind=initial map=%s total_ms=%.1f core_ms=%.1f render_ms=%.1f "
                       "VmRSS=%ld kB VmHWM=%ld kB VmSwap=%ld kB MemAvailable=%ld kB Cached=%ld kB SwapUsed=%ld kB\n",
                       world.map.name, c_ms + r_ms, c_ms, r_ms,
                       proc_kb("VmRSS:"), proc_kb("VmHWM:"), proc_kb("VmSwap:"),
                       meminfo_kb("MemAvailable:"), meminfo_kb("Cached:"), swap_used_kb());
            } else {
                printf("mapload kind=warp from=%s map=%s total_ms=%.1f core_ms=%.1f render_ms=%.1f "
                       "VmRSS=%ld kB VmHWM=%ld kB VmSwap=%ld kB MemAvailable=%ld kB Cached=%ld kB SwapUsed=%ld kB\n",
                       logged_map_name[0] ? logged_map_name : "-", world.map.name, c_ms + r_ms, c_ms, r_ms,
                       proc_kb("VmRSS:"), proc_kb("VmHWM:"), proc_kb("VmSwap:"),
                       meminfo_kb("MemAvailable:"), meminfo_kb("Cached:"), swap_used_kb());
            }
            fflush(stdout);
            pending_core_load_ms = 0.0;
            logged_map_gen = world.map_gen;
            snprintf(logged_map_name, sizeof logged_map_name, "%s", world.map.name);
        }
        if (!first_frame) {
            /* One line, once: the startup gate (docs/toolchain-startup-recovery.md) may not infer a
             * working video path from a driver list, so name the opened driver at the first present. */
            const char *drv = SDL_GetCurrentVideoDriver();
            first_frame = 1;
            printf("first frame: present=1 driver=%s t=%lums\n", drv ? drv : "none",
                   (unsigned long)(SDL_GetTicks64() - t_start));
        }
        tick_ms += (double)(c1 - c0) / freq_ms;
        draw_ms += (double)(c2 - c1) / freq_ms;
        copy_ms += (double)(c3 - c2) / freq_ms;
        present_ms += (double)(c4 - c3) / freq_ms;
        double busy = (double)(c3 - c0) / freq_ms;
        if (busy > busy_max) busy_max = busy;
        if (busy > 1000.0 / 60.0) busy_over++;

        /* perf: on-screen fps once per second, full line in the log every 10 s */
        frames++; ui_frames++; frames_total++;
        Uint64 t_end = SDL_GetTicks64();
        if (dt > worst_ms) worst_ms = dt;   /* time between consecutive frames */
        if (t_end - ui_t0 >= 1000) {
            char dbg[96];
            snprintf(dbg, sizeof dbg, "%.0f fps  %ld MB", ui_frames * 1000.0 / (double)(t_end - ui_t0),
                     proc_kb("VmRSS:") / 1024);
            snprintf(perf_line, sizeof perf_line, "%s", show_perf ? dbg : "");
            ui_frames = 0;
            ui_t0 = t_end;
        }
        if (t_end - perf_t0 >= (Uint64)perf_ms) {
            printf("perf t=%lus fps=%.1f worst_frame=%dms VmRSS=%ld kB VmHWM=%ld kB MemAvailable=%ld kB mons=%d map=%s yaw=%d\n",
                   (unsigned long)((t_end - t_start) / 1000), frames * 1000.0 / (double)(t_end - perf_t0), worst_ms,
                   proc_kb("VmRSS:"), proc_kb("VmHWM:"), meminfo_kb("MemAvailable:"), world.n_mons, world.map.name, ro_render_yaw(r));
            RoRenderProf rp;
            ro_render_prof_take(r, &rp);
            double nf = frames > 0 ? (double)frames : 1.0, rf = rp.frames > 0 ? (double)rp.frames : 1.0;
            printf("prof t=%lus ms/frame: tick=%.2f draw=%.2f (clear=%.2f ground=%.2f shadow=%.2f sprite=%.2f "
                   "hud=%.2f text=%.2f) copy=%.2f present=%.2f | busy_max=%.1fms busy>16.7ms=%ld/%ld "
                   "ticks/frame=%.2f text_renders=%ld cells/frame=%.0f sprites/frame=%.1f ground_submits/frame=%.1f\n",
                   (unsigned long)((t_end - t_start) / 1000), tick_ms / nf, draw_ms / nf,
                   rp.ms[RP_CLEAR] / rf, rp.ms[RP_GROUND] / rf, rp.ms[RP_SHADOW] / rf, rp.ms[RP_SPRITE] / rf,
                   rp.ms[RP_HUD] / rf, rp.ms[RP_TEXT] / rf, copy_ms / nf, present_ms / nf, busy_max, busy_over, frames,
                   (double)ticks_run / nf, rp.text_renders, (double)rp.cells / rf, (double)rp.sprites / rf,
                   (double)rp.ground_submits / rf);
            printf("sysmem t=%lus VmRSS=%ld kB VmHWM=%ld kB VmSwap=%ld kB MemFree=%ld kB MemAvailable=%ld kB "
                   "Buffers=%ld kB Cached=%ld kB SwapTotal=%ld kB SwapFree=%ld kB SwapUsed=%ld kB\n",
                   (unsigned long)((t_end - t_start) / 1000),
                   proc_kb("VmRSS:"), proc_kb("VmHWM:"), proc_kb("VmSwap:"),
                   meminfo_kb("MemFree:"), meminfo_kb("MemAvailable:"),
                   meminfo_kb("Buffers:"), meminfo_kb("Cached:"),
                   meminfo_kb("SwapTotal:"), meminfo_kb("SwapFree:"), swap_used_kb());
            fflush(stdout);
            tick_ms = draw_ms = copy_ms = present_ms = busy_max = 0;
            busy_over = ticks_run = 0;
            frames = 0;
            worst_ms = 0;
            perf_t0 = t_end;
        }
        if (run_ms > 0 && (int)(t_end - t_start) >= run_ms) running = 0;
    }
    if (shot_path && run_ms > 0) {
        /* A timed run asks for one frame after its perf windows: the same process, the same
         * steady-state renderer, so a matrix cell pairs its numbers with its pixels. */
        ro_render_finish_transition(r);
        ro_render_frame(r, &world);
        ro_ui_draw(&ui, &world, r);
        int ok = write_shot(shot_path, ro_render_pixels(r));
        printf("shot %s: %s\n", shot_path, ok ? "ok" : "failed");
    }
    {
        Uint64 t_end = SDL_GetTicks64();
        double secs = (double)(t_end - t_start) / 1000.0;
        printf("exit: %.0f s, avg fps=%.1f, peak VmHWM=%ld kB\n", secs, secs > 0 ? frames_total / secs : 0.0,
               proc_kb("VmHWM:"));
        printf("sysmem_exit VmRSS=%ld kB VmHWM=%ld kB VmSwap=%ld kB MemAvailable=%ld kB Buffers=%ld kB Cached=%ld kB SwapUsed=%ld kB\n",
               proc_kb("VmRSS:"), proc_kb("VmHWM:"), proc_kb("VmSwap:"),
               meminfo_kb("MemAvailable:"), meminfo_kb("Buffers:"), meminfo_kb("Cached:"), swap_used_kb());
    }

    int coop_at_exit = net != NULL || coop_joined;
    if (net) { ro_net_close(net); ro_net_free(net); net = NULL; }
    /* A co-op session rebuilds the world from the host's map and must not overwrite the solo save. */
    if (!coop_at_exit && playing && (quit_save || !shot_path)) {
        ro_trace_mark(&world, "quit", quit_save ? "save and quit" : "exit");
        if (ro_save(&world, slot_save)) { printf("saved %s\n", slot_save); ro_trace_mark(&world, "save", slot_save); }
        else fprintf(stderr, "save to %s FAILED\n", slot_save);
    }
    ro_trace_close();
    ro_audio_quit();
    ro_render_free(r);
    if (tex) SDL_DestroyTexture(tex);
    if (ren) SDL_DestroyRenderer(ren);
    if (win) SDL_DestroyWindow(win);
    SDL_Quit();
    ro_world_free(&world);
    printf("startup cleanup ok\n");
    return startup_ok ? 0 : 2;
}
