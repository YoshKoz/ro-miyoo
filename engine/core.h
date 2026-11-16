/* ro-miyoo engine core: pure-C fixed-timestep simulation. No SDL, no GL.
 * C99. Allocation happens only when a map is loaded (ro_world_new, warps, ro_load) and freed by ro_world_free.
 */
#ifndef RO_CORE_H
#define RO_CORE_H

#include <stdint.h>
#include "ro_jobs.h"

#define RO_SCREEN_W 640
#define RO_SCREEN_H 480
#define RO_TILE 48
#define RO_TICK_MS 25
#define RO_TICKS_PER_SEC 40
#define RO_MAX_MONSTERS 160            /* prt_fild08 spawns 140 (rAthena npc/pre-re/mobs/fields/prontera.txt) */
#define RO_MAX_GROUND_ITEMS 64
#define RO_MAX_INV 24
#define RO_MAX_LEVEL 99
#define RO_MAX_WARPS 64
#define RO_MAX_NPCS 32
#define RO_MAX_SHOP 32
#define RO_MAX_STAT 99
#define RO_MAX_DROPS 8
#define RO_MAX_MOB_DEFS 64
#define RO_MAX_ITEM_DEFS 256
#define RO_NAME_LEN 24

/* Starter weapon: Knife (id 1201), ATK 17, weapon level 1 -- rAthena db/pre-re/item_db_equip.yml */
#define RO_WEAPON_ATK 17
#define RO_WEAPON_LEVEL 1
#define RO_BASH_SP 8
#define RO_BASH_CD 60                /* ticks (1.5 s) */
#define RO_MAGNUM_SP 30
#define RO_MAGNUM_CD 80              /* ticks (2.0 s) */
#define RO_MAGNUM_BUFF_TICKS 400     /* ticks (10.0 s +20% fire weapon bonus) */
#define RO_ENDURE_SP 10
#define RO_ENDURE_TICKS 1480         /* ticks (37.0 s at Lv 9/10 baseline) */
#define RO_ENDURE_HITS 7             /* pre-renewal 7-hit flinch/defense counter */
#define RO_QUICKEN_SP 14             /* Lv 1 base SP cost (10 + 4*lv) */
#define RO_QUICKEN_TICKS 1200        /* Lv 1 base duration ticks (30s * lv) */
#define RO_HP_REGEN_TICKS 240       /* 6 s */
#define RO_SP_REGEN_TICKS 320       /* 8 s */
#define RO_MAX_STACK 999
#define RO_MAX_MAP_W 512
#define RO_MAX_MAP_H 512
#define RO_MIN_RESPAWN_MS 5000      /* spawn lines with delay 0 respawn after this */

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

/* Monster definition indices of the built-in table (used when no mobs.rdb is loaded: tests and the asset-free
 * playtest map). With a loaded db, a monster's type indexes that db instead (see ro_mon_def). */
enum {
    MON_PORING = 0,
    MON_LUNATIC,
    MON_FABRE,
    MON_BUILTIN_COUNT
};

/* Monster states */
enum {
    RO_MON_IDLE = 0,
    RO_MON_CHASE,
    RO_MON_ATTACK,
    RO_MON_DEAD
};

/* rAthena e_mode bits (src/common/mmo.hpp) the AI uses */
#define RO_MD_CANMOVE 0x1
#define RO_MD_LOOTER 0x2
#define RO_MD_AGGRESSIVE 0x4
#define RO_MD_CANATTACK 0x80

/* Items are rAthena item ids (0 = empty slot). */
#define ITEM_NONE 0
#define ITEM_POTION 501               /* Red Potion */
#define ITEM_POTION_ORANGE 502
#define ITEM_POTION_HIGH 503          /* Yellow Potion */
#define ITEM_POTION_WHITE 504
/* Pre-renewal weapons & armors (rAthena db/pre-re/item_db_equip.yml) */
#define ITEM_SWORD 1101               /* Sword: ATK 25, WLv 1 */
#define ITEM_FALCHION 1104            /* Falchion: ATK 39, WLv 1 */
#define ITEM_BLADE 1107               /* Blade: ATK 53, WLv 1 */
#define ITEM_KATANA 1116              /* Katana: ATK 60, WLv 1 (2H) */
#define ITEM_FLAMBERGE 1129           /* Flamberge: ATK 150, WLv 3 (Knight) */
#define ITEM_BASTARD_SWORD 1154       /* Bastard Sword: ATK 115, WLv 2 (2H) */
#define ITEM_TWOHAND_SWORD 1160       /* Two-Hand Sword: ATK 160, WLv 3 (2H) */
#define ITEM_CLAYMORE 1163            /* Claymore: ATK 180, WLv 3 (Knight 2H) */
#define ITEM_KNIFE 1201               /* Knife: ATK 17, WLv 1 */
#define ITEM_CUTTER 1204              /* Cutter: ATK 30, WLv 1 */
#define ITEM_MAIN_GAUCHE 1207         /* Main Gauche: ATK 43, WLv 1 */
#define ITEM_JAVELIN 1401             /* Javelin: ATK 28, WLv 1 */
#define ITEM_SPEAR 1404               /* Spear: ATK 44, WLv 1 */
#define ITEM_PIKE 1407                /* Pike: ATK 60, WLv 1 */
#define ITEM_LANCE 1410               /* Lance: ATK 185, WLv 3 (Knight 2H) */
#define ITEM_GUARD 2101               /* Guard: DEF 3 (Shield) */
#define ITEM_BUCKLER 2103             /* Buckler: DEF 4 (Shield) */
#define ITEM_SHIELD 2105              /* Shield: DEF 6 (Shield) */
#define ITEM_HAT 2220                 /* Hat: DEF 2 (Head) */
#define ITEM_CAP 2226                 /* Cap: DEF 4 (Head) */
#define ITEM_HELM 2228                /* Helm: DEF 6 (Head) */
#define ITEM_COTTON_SHIRT 2301        /* Cotton Shirt: DEF 1 */
#define ITEM_JACKET 2303              /* Jacket: DEF 2 */
#define ITEM_ADVENTURER_SUIT 2305     /* Adventurer's Suit: DEF 3 */
#define ITEM_MANTLE 2307              /* Mantle: DEF 4 */
#define ITEM_COAT 2309                /* Coat: DEF 5 */
#define ITEM_PADDED_ARMOR 2312        /* Padded Armor: DEF 6 */
#define ITEM_CHAIN_MAIL 2314          /* Chain Mail: DEF 8 */
#define ITEM_FULL_PLATE 2316          /* Full Plate: DEF 10 (Knight) */
#define ITEM_SANDALS 2401             /* Sandals: DEF 1 (Foot) */
#define ITEM_SHOES 2403               /* Shoes: DEF 2 (Foot) */
#define ITEM_BOOTS 2405               /* Boots: DEF 4 (Foot) */
#define ITEM_HOOD 2501                /* Hood: DEF 1 (Garment) */
#define ITEM_MUFFLER 2503             /* Muffler: DEF 2 (Garment) */
#define ITEM_MANTEAU 2505             /* Manteau: DEF 4 (Garment) */
#define ITEM_RING 2621                /* Ring: DEF 0 (Accessory) */
#define ITEM_BELT 2627                /* Belt: DEF 0 (Accessory) */
enum { RO_ITEM_ETC = 0, RO_ITEM_HEALING, RO_ITEM_USABLE, RO_ITEM_WEAPON, RO_ITEM_ARMOR, RO_ITEM_CARD, RO_ITEM_OTHER };
enum {
    RO_EQUIP_NONE    = 0,
    RO_EQUIP_WEAPON  = RO_ITEM_WEAPON,
    RO_EQUIP_ARMOR   = RO_ITEM_ARMOR,
    RO_EQUIP_SHIELD  = 5,
    RO_EQUIP_HEAD    = 6,
    RO_EQUIP_GARMENT = 7,
    RO_EQUIP_FOOT    = 8,
    RO_EQUIP_ACC     = 9
};
enum { RO_SIZE_SMALL = 0, RO_SIZE_MEDIUM = 1, RO_SIZE_LARGE = 2 };

typedef struct { float x, y; } RVec2;

/* Sound events the simulation raises; the platform layer (engine/audio.c) maps them to the client's wav files. */
enum { RO_SFX_SWING = 0, RO_SFX_HIT, RO_SFX_BASH, RO_SFX_MON_ATTACK, RO_SFX_MON_DAMAGE, RO_SFX_MON_DIE, RO_SFX_HEAL,
       RO_SFX_LEVELUP, RO_SFX_WARP, RO_SFX_COUNT };
#define RO_MAX_SFX 16
typedef struct { int kind; int mon_type; } RoSfx;     /* mon_type: monster definition for the RO_SFX_MON_* kinds */

typedef struct { int x, y, xs, ys; char dest[RO_NAME_LEN]; int dx, dy; } RoWarp;   /* engine cells, row 0 = north */

/* Shop NPC (rAthena npc/merchants/shops.txt). dir is rAthena's 0 N, 1 NW .. 7 NE. */
typedef struct {
    int x, y, dir;
    char name[RO_NAME_LEN];
    char sprite[RO_NAME_LEN];      /* npc sprite name, file sprites/npc_<sprite> */
    int n_shop;
    int shop[RO_MAX_SHOP];         /* item ids sold, at their db Buy price */
} RoNpc;

typedef struct {
    char name[RO_NAME_LEN];         /* file name without extension, e.g. "prt_fild08" */
    char bgm[16];                   /* BGM file name from mp3nametable.txt, "" = none */
    int w, h;
    uint8_t *tiles;                 /* w*h, tile ids */
    int spawn_x, spawn_y;           /* tile coords */
    int n_mons;
    int mon_type[RO_MAX_MONSTERS];
    int mon_tx[RO_MAX_MONSTERS];
    int mon_ty[RO_MAX_MONSTERS];
    int mon_area[RO_MAX_MONSTERS][4];   /* respawn area x, y, xs, ys; xs = ys = -1: anywhere on the map */
    int mon_delay[RO_MAX_MONSTERS][2];  /* respawn delay1, delay2 in ms */
    int n_items;
    int item_type[RO_MAX_GROUND_ITEMS];
    int item_tx[RO_MAX_GROUND_ITEMS];
    int item_ty[RO_MAX_GROUND_ITEMS];
    int n_warps;
    RoWarp warps[RO_MAX_WARPS];
    int n_npcs;
    RoNpc npcs[RO_MAX_NPCS];
} RoMap;

typedef struct {
    int id;
    int type;                       /* index into the monster definitions (ro_mon_def) */
    RVec2 pos;                     /* px, top-left of 48x48 sprite */
    int facing;                    /* 0..7: 0 down,1 right,2 up,3 left,4 dr,5 ur,6 ul,7 dl */
    int hp, max_hp;
    int atk_min, atk_max, def, agi, vit, dex, luk, mlevel;
    int exp;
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
    int type;                      /* item id */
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
    int job_id;                    /* RoJobId: RO_JOB_NOVICE (0) .. RO_JOB_ASSASSIN (12) (saved from v6) */
    int job_exp, job_exp_next;     /* pre-renewal job EXP and next threshold (saved from v6) */
    int bash_lv;                   /* 0 = default baseline, 1..10 = SM_BASH skill level (saved from v6) */
    int str, agi, vit, int_, dex, luk;
    int atk;                       /* status ATK (rAthena batk) */
    int def;                       /* soft DEF (= VIT) */
    int hit, flee;                 /* level + DEX, level + AGI */
    int cri, flee2;                /* critical / perfect flee, in 1/10 %: 10 + 10*LUK/3, LUK + 10 */
    int gold;
    int status_points;             /* unspent; gained on level up (rAthena db/pre-re/statpoint.yml) */
    int inv[RO_MAX_INV];           /* item id per slot, 0 = empty */
    int inv_n[RO_MAX_INV];         /* stack count per slot (1..RO_MAX_STACK), 0 when empty */
    int attack_cd;
    int skill_cd;                  /* ticks until Bash/skill is ready again (not saved) */
    int endure_t, endure_hits;     /* SM_ENDURE active buff ticks & remaining hit count (not saved) */
    int magnum_t;                  /* SM_MAGNUM active +20% fire bonus ticks (not saved) */
    int quicken_t;                 /* KN_TWOHANDQUICKEN active ASPD buff ticks (not saved) */
    char msg[80];
    int msg_t;                     /* ticks remaining */
    int body_pal, head_pal;        /* staged colour variant: 0 = the base sprite, 1..RO_MAX_PAL-1 = <sprite>_p<n> */
    int weapon_atk;                /* equipped weapon ATK, 0 = bare hands (saved from v5) */
    int armor_def;                 /* equipped armour hard DEF, 0 = none (saved from v5) */
    int equip_weapon;              /* equipped weapon item id, 0 = default starter knife (saved from v6) */
    int equip_armor;               /* equipped body armour item id, 0 = none (saved from v6) */
    int equip_shield;              /* equipped shield item id, 0 = none */
    int equip_head;                /* equipped headgear item id, 0 = none */
    int equip_garment;             /* equipped garment item id, 0 = none */
    int equip_foot;                /* equipped footgear item id, 0 = none */
    int equip_acc;                 /* equipped accessory item id, 0 = none */
} RoPlayer;

/* Colour variants a player sprite may be staged in (tools/ro_assets.sh --palette): the save keeps the index
 * even when the variant is not on the card, and the renderer falls back to the base sprite for a missing one. */
#define RO_MAX_PAL 8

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
    char dir[256];                 /* folder holding the map files; warps load <dir>/<dest>.rmap */
    int map_gen;                   /* bumped on every map change (renderer/audio reload) */
    int warp_cd;                   /* ticks a fresh arrival ignores warps */
    char save_map[RO_NAME_LEN];    /* respawn point after death */
    int save_x, save_y;            /* engine cells */
    int talk_npc;                  /* set by B next to an NPC: index into map.npcs for the UI, -1 none */
    int n_sfx;                     /* sound events since the caller last cleared n_sfx (extra ones are dropped) */
    RoSfx sfx[RO_MAX_SFX];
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

/* Definitions (tools/ro_db.py writes them from rAthena; a built-in table covers MON_PORING..MON_FABRE) */
typedef struct { int item, rate; } RoDrop;   /* rate per 10000 */
typedef struct {
    int id;                        /* rAthena mob id */
    char name[RO_NAME_LEN];
    char sprite[RO_NAME_LEN];      /* client sprite name (lowercase AegisName) */
    int level, hp, atk_min, atk_max, def, mdef;
    int str, agi, vit, int_, dex, luk;
    int exp, job_exp;
    int walk_ms, attack_delay_ms;
    int range, skill_range, chase_range;   /* cells */
    int mode;                      /* RO_MD_* bits */
    int n_drops;
    RoDrop drops[RO_MAX_DROPS];
} RoMonDef;

typedef struct {
    int id;
    char name[RO_NAME_LEN];
    int type;                      /* RO_ITEM_* */
    int hp_min, hp_max, sp_min, sp_max;
    int price, weight;
} RoItemDef;

/* Load <dir>/mobs.rdb and <dir>/items.rdb. Returns 1 when both parse; on failure the built-in tables stay. */
int  ro_db_load(const char *dir);
int  ro_db_parse(const uint8_t *mobs, long mobs_len, const uint8_t *items, long items_len);  /* same, from memory */
void ro_db_reset(void);                                  /* back to the built-in tables */
int  ro_mon_count(void);
const RoMonDef *ro_mon_def(int type);                    /* out-of-range types give definition 0 */
int  ro_mon_index(int mob_id);                           /* -1 when unknown */
const RoItemDef *ro_item_def(int id);                    /* unknown ids give a "Unknown Item" placeholder */
int  ro_item_known(int id);

/* Lifecycle. ro_world_new does not need an initialised RoWorld. On failure
 * the world is left zeroed (safe to pass to ro_world_free). map_path is <dir>/<name>.rmap (or a legacy ASCII
 * map); a <dir>/<name>.rinfo next to it supplies spawns, warps and the BGM name. */
int  ro_world_new(RoWorld *w, const char *map_path);
void ro_world_free(RoWorld *w);
/* Move the player to map <name> in w->dir at engine cell (x, y). Monsters and ground items are replaced by the
 * new map's. On failure (missing or bad map) nothing changes and 0 is returned. */
int  ro_world_goto(RoWorld *w, const char *name, int x, int y);
/* rAthena cell (x up from the south edge) -> engine row */
int  ro_row_from_ra(const RoWorld *w, int ra_y);

/* Inventory & Equipment */
int  ro_inv_count(const RoPlayer *p, int type);           /* total stacked count of an item */
int  ro_inv_add(RoPlayer *p, int type, int n);            /* 1 if all n fit, else 0 (nothing added) */
int  ro_inv_take(RoPlayer *p, int type);                  /* remove one; 1 on success */
/* Use item id from the inventory (healing items heal, weapons/armors equip). 1 if used/equipped. */
int  ro_use_item(RoWorld *w, int id);
int  ro_item_weapon_atk(int id);                          /* pre-renewal weapon ATK (>0 for weapons, 0 otherwise) */
int  ro_item_weapon_lv(int id);                           /* pre-renewal weapon level (1..4; 1 when id == 0) */
int  ro_item_armor_def(int id);                           /* pre-renewal armour DEF (>0 for armours, 0 otherwise) */
int  ro_item_equip_slot(int id);                          /* RO_EQUIP_WEAPON..RO_EQUIP_ACC, or RO_EQUIP_NONE */
int  ro_item_is_two_handed(int id);                       /* 1 if id is a 2H weapon (incompatible with shields) */
int  ro_job_can_equip(int job_id, int item_id);           /* 1 if job_id can equip item_id in pre-renewal */
int  ro_equip_item(RoWorld *w, int id);                   /* equip weapon/armor from inventory (swapping old one) */
int  ro_unequip_item(RoWorld *w, int slot);               /* unequip RO_EQUIP_WEAPON..RO_EQUIP_ACC to inventory */
int  ro_player_weight(const RoPlayer *p);                 /* total inventory + equipped weight in 0.1 units */
int  ro_player_max_weight(const RoPlayer *p);             /* pre-renewal max weight capacity in 0.1 units */

/* Shops: buy at the item's Buy price, sell at half of it (rAthena: Sell defaults to Buy / 2). 1 on success. */
int  ro_sell_price(int id);
int  ro_shop_buy(RoWorld *w, int id, int n);
int  ro_shop_sell(RoWorld *w, int id, int n);
/* NPC within 2 cells of the player's feet, -1 if none */
int  ro_npc_near(const RoWorld *w);
/* Target RoJobId offered by a non-shop Job Changer NPC for current_job, or -1 if not a job changer */
int  ro_npc_job_target(const RoNpc *npc, int current_job);
/* Kafra NPC detection & service (saves respawn point and restores HP/SP) */
int  ro_npc_is_kafra(const RoNpc *npc);
int  ro_kafra_use(RoWorld *w);

/* Stats: 0 STR, 1 AGI, 2 VIT, 3 INT, 4 DEX, 5 LUK. */
int  ro_stat(const RoPlayer *p, int stat);
int  ro_stat_cost(int value);                             /* points to go from value to value + 1 */
int  ro_raise_stat(RoPlayer *p, int stat);                /* 1 if raised (enough points, below 99) */
int  ro_status_points_gain(int new_level);                /* points granted on reaching new_level */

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

/* Progression, Jobs & Class Skills (rAthena pre-renewal, see ro_recalc_stats) */
int  ro_exp_next(int level);
int  ro_job_exp_next(int job_id, int job_level);
void ro_recalc_stats(RoPlayer *p);
int  ro_job_change(RoWorld *w, int target_job);           /* advance job if eligible; resets job_level=1 & refills HP/SP */
int  ro_bash_sp_cost(int bash_lv);                        /* 8 SP for Lv 0..5, 15 SP for Lv 6..10 */
int  ro_bash_atk_mult(int bash_lv);                       /* 160% at Lv 0, 100 + 30*lv% for Lv 1..10 */
int  ro_bash_hit_bonus(int bash_lv);                      /* +25 at Lv 0, +5*lv for Lv 1..10 */
int  ro_hp_recovery_lv(const RoPlayer *p);                /* SM_RECOVERY passive level (0 for Novice, 1..10 for Swordman/Knight) */
int  ro_weapon_mastery_atk(const RoPlayer *p);            /* SM_SWORD / Knight mastery flat ATK bonus */
int  ro_mon_size(int mon_type);                           /* RO_SIZE_SMALL, RO_SIZE_MEDIUM, or RO_SIZE_LARGE */
int  ro_weapon_size_mod(int weapon_id, int size);         /* pre-renewal weapon size modifier % (50, 75, or 100) */
int  ro_player_atk_cd(const RoPlayer *p);                 /* player attack cooldown in ticks (ASPD + Two-Hand Quicken) */
int  ro_cast_magnum_break(RoWorld *w, int lv);            /* SM_MAGNUM Lv 1..10: 30 SP, 5x5 AoE + 10s +20% fire bonus */
int  ro_cast_endure(RoWorld *w, int lv);                  /* SM_ENDURE Lv 1..10: 10 SP, +lv DEF & 7-hit flinch immunity */
int  ro_cast_twohand_quicken(RoWorld *w, int lv);         /* KN_TWOHANDQUICKEN Lv 1..10: Knight + 2H sword +30% ASPD */

/* RNG (xorshift32) */
uint32_t ro_rng(RoWorld *w);
int  ro_rand_range(RoWorld *w, int lo, int hi);          /* inclusive */

/* Status message */
#if defined(__GNUC__) || defined(__clang__)
void ro_msg(RoWorld *w, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
#else
void ro_msg(RoWorld *w, const char *fmt, ...);
#endif

/* Evidence trace for a hand-play session on the device: one JSON line per player-visible event, carrying
 * tick, map, position, camera step, level, HP/SP and zeny. Off until ro_trace_open succeeds, so the normal
 * build pays nothing; every line is flushed, because a device session can be switched off at any point. */
int  ro_trace_open(const char *path);                 /* 1 when the file is open and lines will be written */
void ro_trace_close(void);
void ro_trace_yaw(int yaw_step);                      /* camera step (renderer state), copied into later lines */
void ro_trace_mark(const RoWorld *w, const char *kind, const char *text);

/* Save / load (versioned, little-endian binary, independent of host layout).
 * ro_save writes to "<path>.tmp" and renames, so a crash never leaves a
 * half-written save. ro_load does not need an initialised RoWorld: on success
 * it holds the saved map plus the saved state; on failure it is zeroed and 0 is
 * returned (old or corrupt saves are rejected, never partially applied).
 * map_path gives the map folder (and, for a v2 save, the map itself: v2 had no map name). */
int  ro_save(const RoWorld *w, const char *path);
int  ro_load(RoWorld *w, const char *path, const char *map_path);

#define RO_SAVE_PATH "save.dat"
#define RO_SAVE_MAGIC "ROMS"
#define RO_SAVE_VERSION 7

#endif /* RO_CORE_H */
