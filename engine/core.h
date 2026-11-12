/* ro-miyoo engine core: pure-C fixed-timestep simulation. No SDL, no GL.
 * C99. All allocation happens in ro_world_new / ro_world_free only.
 */
#ifndef RO_CORE_H
#define RO_CORE_H

#include <stdint.h>

#define RO_SCREEN_W 640
#define RO_SCREEN_H 480
#define RO_TILE 48
#define RO_TICK_MS 25
#define RO_TICKS_PER_SEC 40

#define RO_MAX_MONSTERS 32
#define RO_MAX_GROUND_ITEMS 32
#define RO_MAX_INV 24
#define RO_MAX_LEVEL 99
/* Starter weapon: Knife (id 1201), ATK 17, weapon level 1 -- rAthena db/pre-re/item_db_equip.yml */
#define RO_WEAPON_ATK 17
#define RO_WEAPON_LEVEL 1
#define RO_BASH_SP 8
#define RO_BASH_CD 60                /* ticks (1.5 s) */
#define RO_HP_REGEN_TICKS 240       /* 6 s */
#define RO_SP_REGEN_TICKS 320       /* 8 s */
#define RO_MAX_STACK 999
#define RO_MAX_MAP_W 512
#define RO_MAX_MAP_H 512

/* Tile ids */
enum {
    TILE_GRASS = 0,
    TILE_GRASS2,
    TILE_DIRT,
    TILE_WATER,
    TILE_TREE,
    TILE_WALL,
    TILE_FLOOR,
    TILE_ROAD,
    TILE_COUNT
};

/* Monster types */
enum {
    MON_PORING = 0,
    MON_LUNATIC,
    MON_FABRE,
    MON_COUNT
};

/* Monster states */
enum {
    RO_MON_IDLE = 0,
    RO_MON_CHASE,
    RO_MON_ATTACK,
    RO_MON_DEAD
};

/* Item types (0 = empty) */
enum {
    ITEM_NONE = 0,
    ITEM_POTION,
    ITEM_POTION_HIGH,
    ITEM_COUNT
};

typedef struct { float x, y; } RVec2;

typedef struct {
    int w, h;
    uint8_t *tiles;                 /* w*h, tile ids */
    int spawn_x, spawn_y;           /* tile coords */
    int n_mons;
    int mon_type[RO_MAX_MONSTERS];
    int mon_tx[RO_MAX_MONSTERS];
    int mon_ty[RO_MAX_MONSTERS];
    int n_items;
    int item_type[RO_MAX_GROUND_ITEMS];
    int item_tx[RO_MAX_GROUND_ITEMS];
    int item_ty[RO_MAX_GROUND_ITEMS];
} RoMap;

typedef struct {
    int id;
    int type;                       /* MON_* */
    RVec2 pos;                     /* px, top-left of 48x48 sprite */
    int facing;                    /* 0..7: 0 down,1 right,2 up,3 left,4 dr,5 ur,6 ul,7 dl */
    int hp, max_hp;
    int atk_min, atk_max, def, agi, vit, dex, luk, mlevel;
    int exp, sp;
    int state;                     /* RO_MON_* */
    int attack_cd;                 /* ticks */
    int respawn_cd;                /* ticks until respawn */
    int spawn_tx, spawn_ty;        /* tile coords */
    int anim_t;
    int anim_frame;
    int wander_t;
    int wander_dir;
    int path_t;                    /* ticks until the chase path is recomputed (not saved) */
    int wp_ok, wp_x, wp_y;         /* next waypoint tile from the last A* (not saved) */
} RoMonster;

typedef struct {
    int id;
    int type;                      /* ITEM_* */
    RVec2 pos;
    int bob_t;
} RoGroundItem;

typedef struct {
    RVec2 pos;                    /* px, top-left of 48x48 sprite */
    int facing;
    int anim_frame, anim_t;
    int hp, max_hp, sp, max_sp;
    int level, job_level;
    int exp, exp_next;
    int str, agi, vit, int_, dex, luk;
    int atk;                       /* status ATK (rAthena batk) */
    int def;                       /* soft DEF (= VIT) */
    int hit, flee;                 /* level + DEX, level + AGI */
    int cri, flee2;                /* critical / perfect flee, in 1/10 %: 10 + 10*LUK/3, LUK + 10 */
    int gold;
    int inv[RO_MAX_INV];           /* ITEM_* per slot, 0 = empty */
    int inv_n[RO_MAX_INV];         /* stack count per slot (1..RO_MAX_STACK), 0 when empty */
    int attack_cd;
    int skill_cd;                  /* ticks until Bash is ready again (not saved) */
    char msg[80];
    int msg_t;                     /* ticks remaining */
} RoPlayer;

typedef struct {
    RoMap map;
    RoPlayer player;
    RoMonster mons[RO_MAX_MONSTERS];
    int n_mons;
    RoGroundItem items[RO_MAX_GROUND_ITEMS];
    int n_items;
    int tick;
    uint32_t rng;
    int paused;
    int kills;
} RoWorld;

/* Input fed to the core once per tick. Held flags are level; action flags
 * are edges (pressed during this tick). */
typedef struct {
    int up, down, left, right;
    int attack;
    int interact;
    int skill;                     /* Bash */
    int pause;
} RoInput;

/* Definitions */
typedef struct {
    const char *name;
    int level;
    int hp;
    int atk_min, atk_max, def;
    int str, agi, vit, int_, dex, luk;
    int exp, sp;
    int drop_item;                 /* ITEM_* */
    int drop_chance;               /* 0..100 */
} RoMonDef;

typedef struct {
    const char *name;
    int heal;
    int price;
} RoItemDef;

const RoMonDef *ro_mon_def(int type);
const RoItemDef *ro_item_def(int type);

/* Lifecycle. ro_world_new does not need an initialised RoWorld. On failure
 * the world is left zeroed (safe to pass to ro_world_free). */
int  ro_world_new(RoWorld *w, const char *map_path);
void ro_world_free(RoWorld *w);

/* Inventory */
int  ro_inv_count(const RoPlayer *p, int type);           /* total stacked count of an item */
int  ro_inv_add(RoPlayer *p, int type, int n);            /* 1 if all n fit, else 0 (nothing added) */
int  ro_inv_take(RoPlayer *p, int type);                  /* remove one; 1 on success */

/* Simulation */
void ro_tick(RoWorld *w, const RoInput *in);

/* Map queries */
int  ro_map_tile(const RoWorld *w, int tx, int ty);      /* -1 out of range */
int  ro_map_walkable(const RoWorld *w, int tx, int ty);
int  ro_can_move_box(const RoWorld *w, RVec2 pos);       /* 24x24 hitbox, bottom half of sprite */

/* Bounded A* on the tile grid: 8-way, no corner cutting, searched inside a window of
 * +-RO_PATH_R tiles around (sx, sy). Writes the first tile of the path to (*nx, *ny).
 * Returns 1 if a path exists, 0 if none, the goal is outside the window or start == goal. */
#define RO_PATH_R 12
int  ro_path_next(const RoWorld *w, int sx, int sy, int gx, int gy, int *nx, int *ny);

/* Camera, px top-left of screen, clamped to map */
void ro_camera(const RoWorld *w, int *cam_x, int *cam_y);

/* Progression (placeholder pre-renewal formulas; exact rAthena port in stage E) */
int  ro_exp_next(int level);
void ro_recalc_stats(RoPlayer *p);

/* RNG (xorshift32) */
uint32_t ro_rng(RoWorld *w);
int  ro_rand_range(RoWorld *w, int lo, int hi);          /* inclusive */

/* Status message */
#if defined(__GNUC__) || defined(__clang__)
void ro_msg(RoWorld *w, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
#else
void ro_msg(RoWorld *w, const char *fmt, ...);
#endif

/* Save / load (versioned, little-endian binary, independent of host layout).
 * ro_save writes to "<path>.tmp" and renames, so a crash never leaves a
 * half-written save. ro_load does not need an initialised RoWorld: on success
 * it holds the map plus the saved state; on failure it is zeroed and 0 is
 * returned (old or corrupt saves are rejected, never partially applied). */
int  ro_save(const RoWorld *w, const char *path);
int  ro_load(RoWorld *w, const char *path, const char *map_path);

#define RO_SAVE_PATH "save.dat"
#define RO_SAVE_MAGIC "ROMS"
#define RO_SAVE_VERSION 2

#endif /* RO_CORE_H */
