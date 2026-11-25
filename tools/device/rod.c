/* rod: drive the running ro_miyoo on the Miyoo for automated playtests.
 *
 * Reads the game's RoWorld live from /proc/<pid>/mem (it lives on main()'s stack), mirrors it locally so core.c's
 * own collision (ro_can_move_box) plans routes, and presses buttons through /dev/input/event0 like the hardware.
 * The game binary is not modified. One command per stdin line, one JSON line per reply:
 *
 *   st                      state snapshot
 *   go X Y [warp]           walk to cell X,Y (feet cell); "warp" allows entering warp cells (the goal itself is one)
 *   near X Y R              walk until the feet cell is within R cells (Chebyshev) of X,Y
 *   fight KILLS SECS        fight the nearest monsters until KILLS more kills or SECS pass; picks up drops
 *   loot R                  pick up ground items within R cells
 *   tap CODE [MS]           press and release one key
 *   hold MS CODE...         hold keys for MS
 *   shot NAME               copy the visible framebuffer page to /tmp/shots/NAME.raw (640x480 BGRA, rotated 180)
 *   wait MS                 sleep
 *
 * Key codes (Miyoo evdev): up 103, down 108, left 105, right 106, A 57, B 29, X 42, Y 56, START 28, MENU 1,
 * SELECT 97. */
#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <linux/input.h>
#include <math.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "core.h"

enum { K_UP = 103, K_DOWN = 108, K_LEFT = 105, K_RIGHT = 106, K_A = 57, K_B = 29, K_X = 42 };

static int g_pid = -1, g_mem = -1, g_evfd = -1;
static unsigned long g_addr;          /* remote address of the RoWorld */
static RoWorld W;                     /* local mirror */
static uint8_t g_tiles[RO_MAX_MAP_W * RO_MAX_MAP_H];
static char g_tiles_map[RO_NAME_LEN];
static int g_tiles_gen = -1;
static unsigned long g_tiles_remote;

static double now_s(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec + (double)t.tv_nsec / 1e9;
}
static void sleep_ms(int ms) { usleep((useconds_t)ms * 1000); }

/* ---------------- process memory ---------------- */

static int find_pid(void) {
    /* Never attach to the last arbitrary process with a matching name. */
    const char *want = getenv("ROD_PID"), *born = getenv("ROD_START");
    if (!want || !born || !*want || !*born) return -1;
    for (const char *p = want; *p; p++) if (*p < '0' || *p > '9') return -1;
    int pid = atoi(want);
    if (pid <= 1) return -1;
    char path[64], line[4096];
    snprintf(path, sizeof path, "/proc/%d/stat", pid);
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    int got = fgets(line, sizeof line, f) != NULL;
    fclose(f);
    char *tail = got ? strrchr(line, ')') : NULL;
    if (!tail) return -1;
    char *save = NULL, *token = strtok_r(tail + 2, " ", &save);
    for (int field = 3; token && field < 22; field++) token = strtok_r(NULL, " ", &save);
    return token && !strcmp(token, born) ? pid : -1;
}

static int rd(unsigned long addr, void *buf, size_t n) {
    return pread(g_mem, buf, n, (off_t)addr) == (ssize_t)n;
}

static int plausible(const RoWorld *w) {
    const RoMap *m = &w->map;
    if (m->name[0] < 'a' || m->name[0] > 'z') return 0;
    int len = (int)strnlen(m->name, RO_NAME_LEN);
    if (len < 3 || len >= RO_NAME_LEN) return 0;
    for (int i = 0; i < len; i++) {
        char c = m->name[i];
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return 0;
    }
    const RoPlayer *p = RO_PL(w);
    return m->w > 0 && m->w <= RO_MAX_MAP_W && m->h > 0 && m->h <= RO_MAX_MAP_H && m->tiles &&
           p->level >= 1 && p->level <= RO_MAX_LEVEL && p->max_hp > 0 && p->hp >= 0 && p->hp <= p->max_hp &&
           w->n_mons >= 0 && w->n_mons <= RO_MAX_MONSTERS && w->n_items >= 0 && w->n_items <= RO_MAX_GROUND_ITEMS &&
           m->n_warps >= 0 && m->n_warps <= RO_MAX_WARPS && m->n_npcs >= 0 && m->n_npcs <= RO_MAX_NPCS &&
           p->pos.x >= 0 && p->pos.y >= 0 && p->pos.x < m->w * RO_TILE && p->pos.y < m->h * RO_TILE;
}

/* Scan the stack mapping for the RoWorld. */
static int locate(void) {
    char path[64], line[512];
    snprintf(path, sizeof path, "/proc/%d/maps", g_pid);
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    unsigned long lo = 0, hi = 0;
    while (fgets(line, sizeof line, f))
        if (strstr(line, "[stack]")) { sscanf(line, "%lx-%lx", &lo, &hi); break; }
    fclose(f);
    if (!lo) return 0;
    size_t n = hi - lo;
    uint8_t *buf = malloc(n);
    if (!buf || !rd(lo, buf, n)) { free(buf); return 0; }
    int found = 0;
    for (size_t off = 0; off + sizeof(RoWorld) <= n; off += 4) {
        const RoWorld *w = (const RoWorld *)(buf + off);
        if (plausible(w)) { g_addr = lo + off; found = 1; break; }
    }
    free(buf);
    return found;
}

static int attach(void) {
    if (g_mem >= 0) close(g_mem);
    g_mem = -1;
    g_pid = find_pid();
    if (g_pid < 0) return 0;
    char path[64];
    snprintf(path, sizeof path, "/proc/%d/mem", g_pid);
    g_mem = open(path, O_RDONLY);
    if (g_mem < 0) return 0;
    g_tiles_gen = -1;
    return locate();
}

/* Refresh the mirror; reattach when the game restarted or the world moved. */
static int refresh(void) {
    for (int tries = 0; tries < 2; tries++) {
        if (g_mem >= 0 && rd(g_addr, &W, sizeof W) && plausible(&W)) {
            if (W.map_gen != g_tiles_gen || strcmp(W.map.name, g_tiles_map) || (unsigned long)W.map.tiles != g_tiles_remote) {
                g_tiles_remote = (unsigned long)W.map.tiles;
                if (!rd(g_tiles_remote, g_tiles, (size_t)W.map.w * (size_t)W.map.h)) continue;
                g_tiles_gen = W.map_gen;
                snprintf(g_tiles_map, sizeof g_tiles_map, "%s", W.map.name);
            }
            W.map.tiles = g_tiles;
            return 1;
        }
        if (!attach()) return 0;
    }
    return 0;
}

/* ---------------- input ---------------- */

static volatile sig_atomic_t g_down[KEY_MAX];
static int g_io_error;

static void stop_inputs(int sig) {
    for (int code = 0; code < KEY_MAX; code++) {
        if (!g_down[code]) continue;
        struct input_event ev[2] = {
            { .type = EV_KEY, .code = (unsigned short)code, .value = 0 },
            { .type = EV_SYN, .code = SYN_REPORT, .value = 0 }
        };
        (void)write(g_evfd, ev, sizeof ev);
    }
    _exit(128 + sig);
}

static void emit(int code, int value) {
    if (code < 0 || code >= KEY_MAX) { g_io_error = 1; return; }
    if (value) g_down[code] = 1;
    struct input_event ev[2];
    memset(ev, 0, sizeof ev);
    ev[0].type = EV_KEY; ev[0].code = (unsigned short)code; ev[0].value = value;
    ev[1].type = EV_SYN; ev[1].code = SYN_REPORT;
    if (write(g_evfd, ev, sizeof ev) != (ssize_t)sizeof ev) { g_io_error = 1; perror("event0 write"); }
    else if (!value) g_down[code] = 0;
}

/* Make exactly the keys in want[] held. gpio-keys-polled drops injected presses, so held keys are re-sent every
 * call (the game sees one SDL key-down edge and then a steady state). */
static void set_keys(const int *want, int n) {
    for (int c = 0; c < KEY_MAX; c++) {
        if (!g_down[c]) continue;
        int keep = 0;
        for (int i = 0; i < n; i++) keep |= want[i] == c;
        if (!keep) { emit(c, 0); g_down[c] = 0; }
    }
    for (int i = 0; i < n; i++) {
        if (want[i] < 0 || want[i] >= KEY_MAX) { g_io_error = 1; continue; }
        g_down[want[i]] = 1; emit(want[i], 1);
    }
}
/* Release every game key (not only the ones we think are held), and again 60 ms later: an injected release is
 * sometimes lost, and the game then keeps that key held until it sees another release. */
static const int GAME_KEYS[] = { 103, 108, 105, 106, 57, 29, 42, 56, 28, 1 };
static int refresh(void);
static void tap(int code, int ms);
static int g_unstuck;   /* direction taps needed so far (reported in st) */
/* The game sometimes misses the release of a held direction (seen on device: RIGHT kept moving the player after
 * every release until a fresh press+release). After releasing, watch the player for 150 ms; if it still moves,
 * tap the direction it moves in, which ends the stuck press. */
static void release_all(void) {
    set_keys(NULL, 0);
    for (int r = 0; r < 2; r++) {
        for (size_t i = 0; i < sizeof GAME_KEYS / sizeof *GAME_KEYS; i++) emit(GAME_KEYS[i], 0);
        sleep_ms(60);
    }
    for (int tries = 0; tries < 4; tries++) {
        if (!refresh() || W.paused) return;
        RVec2 a = W.players[0].pos;
        sleep_ms(150);
        if (!refresh()) return;
        float dx = W.players[0].pos.x - a.x, dy = W.players[0].pos.y - a.y;
        if (fabsf(dx) < 1 && fabsf(dy) < 1) return;
        if (dx > 1) tap(106, 60);
        if (dx < -1) tap(105, 60);
        if (dy > 1) tap(108, 60);
        if (dy < -1) tap(103, 60);
        g_unstuck++;
    }
}
/* A lost release leaves the game believing a direction is still held (up and down both held cancel out, and the
 * player stands still against nothing). A short press+release per direction clears it; the four taps move the
 * player about 6 px each, in opposing pairs. */
static void resync_keys(void) {
    static const int dirs[4] = { 103, 108, 105, 106 };
    for (int i = 0; i < 4; i++) {
        emit(dirs[i], 1);
        usleep(30000);
        emit(dirs[i], 0);
        usleep(60000);
    }
}
static void tap(int code, int ms) {
    if (code < 0 || code >= KEY_MAX || ms < 0 || ms > 60000) { g_io_error = 1; return; }
    g_down[code] = 1;
    emit(code, 1);
    sleep_ms(ms);
    emit(code, 0);
    g_down[code] = 0;
    sleep_ms(40);
}

/* ---------------- geometry and routes ---------------- */

static int feet_x(RVec2 p) { return (int)((p.x + 24) / RO_TILE); }
static int feet_y(RVec2 p) { return (int)((p.y + 40) / RO_TILE); }

static int cell_ok(int x, int y) {
    if (x < 0 || y < 0 || x >= W.map.w || y >= W.map.h) return 0;
    RVec2 p = { (float)(x * RO_TILE), (float)(y * RO_TILE) };
    return ro_can_move_box(&W, p);
}
static int g_warp_margin;   /* cells of safety around every warp zone the route must avoid, except the goal's own */
static int g_goal_x = -1, g_goal_y = -1;
static int in_warp(int x, int y) {
    for (int i = 0; i < W.map.n_warps; i++) {
        const RoWarp *wp = &W.map.warps[i];
        int m = (wp->x == g_goal_x && wp->y == g_goal_y) ? 0 : g_warp_margin;
        if (abs(x - wp->x) <= wp->xs + m && abs(y - wp->y) <= wp->ys + m) return 1;
    }
    return 0;
}

static int g_prev[RO_MAX_MAP_W * RO_MAX_MAP_H], g_q[RO_MAX_MAP_W * RO_MAX_MAP_H];
static int g_path[RO_MAX_MAP_W * RO_MAX_MAP_H], g_npath;

/* Cell the player's box sits in: positions are cell-aligned at rest, so round the top-left. */
static void player_cell(int *cx, int *cy) {
    *cx = (int)lroundf(W.players[0].pos.x / RO_TILE);
    *cy = (int)lroundf(W.players[0].pos.y / RO_TILE);
}

/* BFS from the player's cell to any cell within r (Chebyshev) of gx,gy. Warp cells are avoided unless allow_warp
 * (and the start cell never counts). Fills g_path start..goal; returns its length or 0. */
static int plan_once(int gx, int gy, int r, int allow_warp);
static int plan(int gx, int gy, int r, int allow_warp) {
    /* a step that merely grazes a door's zone triggers it, so keep one cell clear; fall back to no margin */
    g_goal_x = gx; g_goal_y = gy;
    g_warp_margin = 1;
    int n = plan_once(gx, gy, r, allow_warp);
    if (!n) { g_warp_margin = 0; n = plan_once(gx, gy, r, allow_warp); }
    g_warp_margin = 0;
    return n;
}
static int plan_once(int gx, int gy, int r, int allow_warp) {
    int W_ = W.map.w, H_ = W.map.h, sx, sy;
    player_cell(&sx, &sy);
    memset(g_prev, -1, sizeof(int) * (size_t)(W_ * H_));
    int qh = 0, qt = 0, end = -1;
    g_q[qt++] = sy * W_ + sx;
    g_prev[sy * W_ + sx] = sy * W_ + sx;
    static const int d[4][2] = { { 0, 1 }, { 0, -1 }, { 1, 0 }, { -1, 0 } };
    while (qh < qt) {
        int c = g_q[qh++], x = c % W_, y = c / W_;
        if (abs(x - gx) <= r && abs(y - gy) <= r) { end = c; break; }
        for (int k = 0; k < 4; k++) {
            int nx = x + d[k][0], ny = y + d[k][1];
            if (nx < 0 || ny < 0 || nx >= W_ || ny >= H_) continue;
            int n = ny * W_ + nx;
            if (g_prev[n] >= 0 || !cell_ok(nx, ny)) continue;
            int goal = abs(nx - gx) <= r && abs(ny - gy) <= r;
            if (!allow_warp && !goal) {
                /* the safety margin does not apply right at the start: arrivals often land inside it */
                int keep = g_warp_margin;
                if (abs(nx - sx) <= 2 && abs(ny - sy) <= 2) g_warp_margin = 0;
                int bad = in_warp(nx, ny);
                g_warp_margin = keep;
                if (bad) continue;
            }
            g_prev[n] = c;
            g_q[qt++] = n;
        }
    }
    if (end < 0) return 0;
    int n = 0;
    for (int c = end;; c = g_prev[c]) { g_q[n++] = c; if (c == sy * W_ + sx) break; }
    for (int i = 0; i < n; i++) g_path[i] = g_q[n - 1 - i];
    g_npath = n;
    return n;
}

/* ---------------- output ---------------- */

static void out(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vprintf(fmt, ap);
    va_end(ap);
    fflush(stdout);
}

static void json_state(const char *extra) {
    const RoPlayer *p = &W.players[0];
    out("{\"t\":%.2f,\"pid\":%d,\"map\":\"%s\",\"bgm\":\"%s\",\"map_gen\":%d,\"x\":%.1f,\"y\":%.1f,\"feet\":[%d,%d],"
        "\"hp\":%d,\"max_hp\":%d,\"sp\":%d,\"max_sp\":%d,\"level\":%d,\"exp\":%d,\"exp_next\":%d,\"gold\":%d,"
        "\"status_points\":%d,\"str\":%d,\"agi\":%d,\"vit\":%d,\"int\":%d,\"dex\":%d,\"luk\":%d,\"kills\":%d,"
        "\"paused\":%d,\"talk_npc\":%d,\"tick\":%d,\"attack_cd\":%d,\"skill_cd\":%d,\"unstuck\":%d,\"msg\":\"",
        now_s(), g_pid, W.map.name, W.map.bgm, W.map_gen, p->pos.x, p->pos.y, feet_x(p->pos), feet_y(p->pos),
        p->hp, p->max_hp, p->sp, p->max_sp, p->level, p->exp, p->exp_next, p->gold, p->status_points,
        p->str, p->agi, p->vit, p->int_, p->dex, p->luk, W.kills, W.paused, W.talk_npc, W.tick, p->attack_cd,
        p->skill_cd, g_unstuck);
    for (const char *c = p->msg; *c && c < p->msg + sizeof p->msg; c++) if (*c != '"' && *c != '\\') putchar(*c);
    out("\",\"msg_t\":%d,\"inv\":{", p->msg_t);
    int first = 1;
    for (int i = 0; i < RO_MAX_INV; i++) {
        if (!p->inv[i]) continue;
        out("%s\"%d\":%d", first ? "" : ",", p->inv[i], p->inv_n[i]);
        first = 0;
    }
    int alive = 0;
    for (int i = 0; i < W.n_mons; i++) alive += W.mons[i].state != RO_MON_DEAD;
    out("},\"inv_slots\":[");
    for (int i = 0; i < RO_MAX_INV; i++) out("%s%d", i ? "," : "", p->inv[i]);
    out("],\"mons_alive\":%d,\"ground_items\":%d,\"items\":[", alive, W.n_items);
    for (int i = 0; i < W.n_items; i++)
        out("%s[%d,%.0f,%.0f]", i ? "," : "", W.items[i].type, W.items[i].pos.x, W.items[i].pos.y);
    out("],\"warps\":[");
    for (int i = 0; i < W.map.n_warps; i++) {
        const RoWarp *wp = &W.map.warps[i];
        out("%s[%d,%d,%d,%d,\"%s\",%d,%d]", i ? "," : "", wp->x, wp->y, wp->xs, wp->ys, wp->dest, wp->dx, wp->dy);
    }
    out("],\"npcs\":[");
    for (int i = 0; i < W.map.n_npcs; i++) {
        const RoNpc *n = &W.map.npcs[i];
        out("%s{\"name\":\"%s\",\"x\":%d,\"y\":%d,\"shop\":[", i ? "," : "", n->name, n->x, n->y);
        for (int j = 0; j < n->n_shop; j++) out("%s%d", j ? "," : "", n->shop[j]);
        out("]}");
    }
    out("]%s%s}\n", extra && *extra ? "," : "", extra ? extra : "");
}

/* ---------------- walking ---------------- */

/* Steer toward the top-left pixel of cell (cx, cy); returns 1 once within tol px on both axes. */
static int steer(int cx, int cy, float tol) {
    float dx = (float)(cx * RO_TILE) - W.players[0].pos.x, dy = (float)(cy * RO_TILE) - W.players[0].pos.y;
    if (fabsf(dx) <= tol && fabsf(dy) <= tol) return 1;
    int horizontal = fabsf(dx) >= fabsf(dy);
    float distance = horizontal ? dx : dy;
    int key = horizontal ? (distance > 0 ? K_RIGHT : K_LEFT) : (distance > 0 ? K_DOWN : K_UP);
    /* Stop and observe after each short movement. A dropped release must not carry the player past a turn. */
    tap(key, fabsf(distance) > 18.0f ? 65 : 25);
    emit(key, 0);
    return 0;
}

/* Walk to within r of gx,gy. Returns 0 reached, 1 map changed, 2 no route, 3 timeout, 4 game lost, 5 paused. */
static int walk(int gx, int gy, int r, int allow_warp, double timeout) {
    double t0 = now_s(), moved_t = t0;
    int gen = W.map_gen, replans = 0;
    if (!plan(gx, gy, r, allow_warp)) return 2;
    int i = 1;
    RVec2 last = W.players[0].pos;
    while (1) {
        if (!refresh()) { release_all(); return 4; }
        if (W.map_gen != gen) { release_all(); return 1; }
        if (W.paused) { release_all(); return 5; }
        int fx = feet_x(W.players[0].pos), fy = feet_y(W.players[0].pos);
        if (abs(fx - gx) <= r && abs(fy - gy) <= r && i >= g_npath) { release_all(); return 0; }
        if (now_s() - t0 > timeout) { release_all(); return 3; }
        if (W.players[0].pos.x != last.x || W.players[0].pos.y != last.y) { last = W.players[0].pos; moved_t = now_s(); }
        if (i >= g_npath || now_s() - moved_t > 2.5) {
            /* arrived on the last planned cell but not within r (target moved), or stuck: replan. Injected keys reach
             * the game up to ~1 s late, so a stall is only declared after 2.5 s and the keys stay down meanwhile. */
            if (getenv("ROD_DEBUG")) fprintf(stderr, "replan %d at %.1f,%.1f cell %d,%d path[%d/%d]=%d,%d\n", replans, W.players[0].pos.x, W.players[0].pos.y, feet_x(W.players[0].pos), feet_y(W.players[0].pos), i, g_npath, i < g_npath ? g_path[i] % W.map.w : -1, i < g_npath ? g_path[i] / W.map.w : -1);
            resync_keys();
            if (++replans > 40 || !plan(gx, gy, r, allow_warp)) return 2;
            i = 1;
            moved_t = now_s();
            continue;
        }
        int c = g_path[i];
        /* tight tolerance on turns, loose on straight runs */
        int turn = i + 1 < g_npath && (g_path[i + 1] - c) != (c - g_path[i - 1]);
        if (steer(c % W.map.w, c / W.map.w, turn || i + 1 == g_npath ? 6.0f : 8.0f)) i++;
        usleep(10000);
    }
}

/* ---------------- fighting ---------------- */

static float mon_dist2(const RoMonster *m) {
    float dx = m->pos.x - W.players[0].pos.x, dy = m->pos.y - W.players[0].pos.y;
    return dx * dx + dy * dy;
}

/* Nearest live monster by walking distance: one BFS flood from the player's cell over walkable non-warp cells.
 * Monsters with no route (other side of a wall or water) are never picked. */
static int g_dist[RO_MAX_MAP_W * RO_MAX_MAP_H];
static int nearest_mon(void) {
    int W_ = W.map.w, H_ = W.map.h, sx, sy;
    player_cell(&sx, &sy);
    for (int i = 0; i < W_ * H_; i++) g_dist[i] = -1;
    int qh = 0, qt = 0;
    g_q[qt++] = sy * W_ + sx;
    g_dist[sy * W_ + sx] = 0;
    static const int d[4][2] = { { 0, 1 }, { 0, -1 }, { 1, 0 }, { -1, 0 } };
    while (qh < qt) {
        int c = g_q[qh++], x = c % W_, y = c / W_;
        if (g_dist[c] > 120) continue;              /* about 24 s of walking: far enough */
        for (int k = 0; k < 4; k++) {
            int nx = x + d[k][0], ny = y + d[k][1];
            if (nx < 0 || ny < 0 || nx >= W_ || ny >= H_) continue;
            int n = ny * W_ + nx;
            if (g_dist[n] >= 0 || !cell_ok(nx, ny) || in_warp(nx, ny)) continue;
            g_dist[n] = g_dist[c] + 1;
            g_q[qt++] = n;
        }
    }
    int best = -1, bd = 1 << 30;
    for (int i = 0; i < W.n_mons; i++) {
        if (W.mons[i].state == RO_MON_DEAD) continue;
        int mx = (int)lroundf(W.mons[i].pos.x / RO_TILE), my = (int)lroundf(W.mons[i].pos.y / RO_TILE);
        if (mx < 0 || my < 0 || mx >= W_ || my >= H_) continue;
        int dd = g_dist[my * W_ + mx];
        if (dd >= 0 && dd < bd) { bd = dd; best = i; }
    }
    return best;
}

static int nearest_item(int r) {
    int best = -1;
    float bd = 1e30f;
    for (int i = 0; i < W.n_items; i++) {
        float dx = W.items[i].pos.x - W.players[0].pos.x, dy = W.items[i].pos.y - W.players[0].pos.y;
        if (fabsf(dx) > r * RO_TILE || fabsf(dy) > r * RO_TILE) continue;
        if (dx * dx + dy * dy < bd) { bd = dx * dx + dy * dy; best = i; }
    }
    return best;
}

static int loot(int r, double timeout) {
    double t0 = now_s();
    int got = 0, tries = 0;
    while (now_s() - t0 < timeout && tries < 20) {
        if (!refresh()) return got;
        int k = nearest_item(r);
        if (k < 0) break;
        int before = W.n_items;
        RVec2 ip = W.items[k].pos;
        int cx = (int)lroundf(ip.x / RO_TILE), cy = (int)lroundf(ip.y / RO_TILE);
        double t1 = now_s();
        /* walk onto the item cell, then nudge toward its exact position until it is picked up */
        walk(feet_x(ip), feet_y(ip), 0, 0, 8.0);
        while (refresh() && W.n_items >= before && now_s() - t1 < 4.0) {
            if (steer(cx, cy, 2.0f)) {
                set_keys(NULL, 0);
                break;
            }
            sleep_ms(10);
        }
        release_all();
        sleep_ms(100);
        refresh();
        if (W.n_items < before) got++;
        tries++;
    }
    return got;
}

typedef struct { int kills, bashes, swings, potions, deaths, loot; double secs; int min_hp; } FightStats;

static void fight(int want, double secs, FightStats *fs) {
    memset(fs, 0, sizeof *fs);
    double t0 = now_s();
    refresh();
    int k0 = W.kills, gen = W.map_gen, last_skill = 0, last_cd = 0;
    fs->min_hp = W.players[0].hp;
    while (W.kills - k0 < want && now_s() - t0 < secs) {
        if (!refresh()) break;
        if (W.map_gen != gen) { fs->deaths++; break; }   /* died: respawned in town */
        if (W.players[0].hp < fs->min_hp) fs->min_hp = W.players[0].hp;
        int t = nearest_mon();
        if (t < 0) {
            /* nothing reachable nearby: walk toward the map centre to find more */
            walk(W.map.w / 2, W.map.h / 2, 8, 0, 5.0);
            continue;
        }
        RoMonster *m = &W.mons[t];
        float d2 = mon_dist2(m);
        if (d2 > 56.0f * 56.0f) {
            /* close in (the game hits up to 64 px centre to centre); walk onto the monster's cell with a short
             * timeout so a moving target is re-aimed often */
            int r = walk(feet_x(m->pos), feet_y(m->pos), 0, 0, 1.0);
            if (r == 1) { fs->deaths++; break; }
            if (r == 2) { /* unreachable: skip by stepping a bit, the nearest changes */ sleep_ms(100); }
            continue;
        }
        /* in reach: hold A, Bash when ready */
        int keys[2] = { K_A, 0 }, n = 1;
        if (W.players[0].sp >= RO_BASH_SP && W.players[0].skill_cd == 0) keys[n++] = K_X;
        set_keys(keys, n);
        sleep_ms(30);
        refresh();
        if (W.players[0].skill_cd > last_skill) fs->bashes++;
        if (W.players[0].attack_cd > last_cd + 20) fs->swings++;
        last_skill = W.players[0].skill_cd;
        last_cd = W.players[0].attack_cd;
        set_keys(keys, 1);   /* drop X so the next Bash is a fresh edge */
        if (W.players[0].hp * 100 < W.players[0].max_hp * 30) {
            /* low HP: drink with B (field, no NPC near) */
            int before = 0;
            for (int i = 0; i < RO_MAX_INV; i++) if (W.players[0].inv[i] >= 501 && W.players[0].inv[i] <= 504) before += W.players[0].inv_n[i];
            if (before) { release_all(); tap(K_B, 80); fs->potions++; }
        }
        if (W.kills - k0 > fs->kills) {
            fs->kills = W.kills - k0;
            release_all();
            fs->loot += loot(4, 10.0);
        }
    }
    release_all();
    tap(K_A, 60);
    refresh();
    if (W.map_gen == gen && W.kills - k0 > fs->kills) {   /* the last kill ended the loop before its loot */
        fs->kills = W.kills - k0;
        fs->loot += loot(4, 10.0);
    }
    fs->secs = now_s() - t0;
}

/* ---------------- screenshots ---------------- */

static int shot(const char *name) {
    mkdir("/tmp/shots", 0755);
    FILE *pf = fopen("/sys/class/graphics/fb0/pan", "r");
    int px = 0, py = 0;
    if (!pf || fscanf(pf, "%d,%d", &px, &py) != 2) { if (pf) fclose(pf); return 0; }
    fclose(pf);
    int fd = open("/dev/fb0", O_RDONLY);
    if (fd < 0) return 0;
    static uint8_t buf[640 * 480 * 4];
    ssize_t n = pread(fd, buf, sizeof buf, (off_t)py * 640 * 4);
    close(fd);
    if (n != (ssize_t)sizeof buf) return 0;
    char path[sizeof "/tmp/shots/" + 255 + sizeof ".raw"];
    snprintf(path, sizeof path, "/tmp/shots/%s.raw", name);
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    int ok = fwrite(buf, 1, sizeof buf, f) == sizeof buf;
    fclose(f);
    return ok;
}

/* ---------------- main ---------------- */

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--protocol")) { puts("ROD_OWNED_V1"); return 0; }
    const char *assets = argc > 1 ? argv[1] : "/mnt/SDCARD/App/ROMiyoo/assets";
    char db[512];
    snprintf(db, sizeof db, "%s/db", assets);
    ro_db_load(db);
    if (find_pid() < 0) { fprintf(stderr, "owned ROD_PID/ROD_START required\n"); return 2; }
    g_evfd = open("/dev/input/event0", O_WRONLY);
    if (g_evfd < 0) { perror("event0"); return 1; }
    signal(SIGTERM, stop_inputs);
    signal(SIGINT, stop_inputs);
    signal(SIGHUP, stop_inputs);
    char line[512];
    while (fgets(line, sizeof line, stdin)) {
        char cmd[32] = "";
        int a = 0, b = 0, c = 0;
        char s[256] = "";
        if (sscanf(line, "%31s", cmd) != 1) continue;
        if (!strcmp(cmd, "attach")) {
            double t0 = now_s();
            int ok = 0;
            while (!(ok = attach()) && now_s() - t0 < 30) sleep_ms(200);
            if (ok) { refresh(); json_state("\"ok\":1"); }
            else out("{\"ok\":0,\"err\":\"no ro_miyoo world\"}\n");
            continue;
        }
        if (!strcmp(cmd, "wait")) { sscanf(line, "%*s %d", &a); sleep_ms(a); out("{\"ok\":1}\n"); continue; }
        if (!strcmp(cmd, "shot")) {
            sscanf(line, "%*s %255s", s);
            out("{\"ok\":%d,\"shot\":\"%s\"}\n", shot(s), s);
            continue;
        }
        if (!strcmp(cmd, "tap")) {
            int ms = 80;
            sscanf(line, "%*s %d %d", &a, &ms);
            tap(a, ms);
            out("{\"ok\":1}\n");
            continue;
        }
        if (!strcmp(cmd, "hold")) {
            int keys[8], n = 0, off = 0, ms = 0;
            sscanf(line, "%*s %d%n", &ms, &off);
            char *q = line + off;    /* %n counts from the start of line, "hold" included */
            int v, used;
            while (n < 8 && sscanf(q, "%d%n", &v, &used) == 1) { keys[n++] = v; q += used; }
            double t0 = now_s();
            while (now_s() - t0 < ms / 1000.0) { set_keys(keys, n); usleep(10000); }
            release_all();
            out("{\"ok\":1}\n");
            continue;
        }
        if (!refresh()) { out("{\"ok\":0,\"err\":\"no ro_miyoo world\"}\n"); continue; }
        if (!strcmp(cmd, "st")) { json_state("\"ok\":1"); continue; }
        if (!strcmp(cmd, "plan")) {
            int pr = 0;
            sscanf(line, "%*s %d %d %d %d", &a, &b, &c, &pr);
            int n = plan(a, b, pr, c), sx, sy;
            player_cell(&sx, &sy);
            out("{\"ok\":%d,\"from\":[%d,%d],\"from_ok\":%d,\"goal_ok\":%d,\"goal_warp\":%d,\"len\":%d,\"path\":[", n > 0, sx, sy,
                cell_ok(sx, sy), cell_ok(a, b), in_warp(a, b), n);
            for (int i = 0; i < n; i++) out("%s[%d,%d]", i ? "," : "", g_path[i] % W.map.w, g_path[i] / W.map.w);
            out("]}\n");
            continue;
        }
        if (!strcmp(cmd, "go") || !strcmp(cmd, "near")) {
            char flag[16] = "";
            int r = 0;
            if (!strcmp(cmd, "go")) sscanf(line, "%*s %d %d %15s", &a, &b, flag);
            else sscanf(line, "%*s %d %d %d", &a, &b, &r);
            if (!strcmp(flag, "warp")) {
                /* the warp zone is |dx| <= xs, |dy| <= ys around its centre, and the centre cell itself may be a
                 * wall: any cell within min(xs, ys) of it is inside the zone */
                for (int i = 0; i < W.map.n_warps; i++)
                    if (W.map.warps[i].x == a && W.map.warps[i].y == b) {
                        r = W.map.warps[i].xs < W.map.warps[i].ys ? W.map.warps[i].xs : W.map.warps[i].ys;
                        break;
                    }
            }
            int res = walk(a, b, r, 0, 400.0);   /* only the goal zone itself may be a warp: other doors are avoided */
            refresh();
            char extra[64];
            snprintf(extra, sizeof extra, "\"ok\":%d,\"walk\":%d", res <= 1, res);
            json_state(extra);
            continue;
        }
        if (!strcmp(cmd, "loot")) {
            sscanf(line, "%*s %d", &a);
            int got = loot(a, 30.0);
            refresh();
            char extra[64];
            snprintf(extra, sizeof extra, "\"ok\":1,\"picked\":%d", got);
            json_state(extra);
            continue;
        }
        if (!strcmp(cmd, "fight")) {
            sscanf(line, "%*s %d %d", &a, &c);
            FightStats fs;
            fight(a, c, &fs);
            refresh();
            char extra[256];
            snprintf(extra, sizeof extra,
                     "\"ok\":%d,\"fight\":{\"kills\":%d,\"bashes\":%d,\"swings\":%d,\"potions\":%d,\"deaths\":%d,"
                     "\"loot\":%d,\"secs\":%.1f,\"min_hp\":%d}",
                     fs.kills >= a, fs.kills, fs.bashes, fs.swings, fs.potions, fs.deaths, fs.loot, fs.secs, fs.min_hp);
            json_state(extra);
            continue;
        }
        out("{\"ok\":0,\"err\":\"unknown command %s\"}\n", cmd);
    }
    release_all();
    return g_io_error ? 1 : 0;
}
