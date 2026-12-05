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
#define RO_MAX_MONSTERS 384            /* busiest pre-re map spawns 332 (lhz_dun02, catalog/world.json) */
#define RO_MAX_GROUND_ITEMS 64
#define RO_MAX_INV 24
#define RO_MAX_LEVEL 99
#define RO_MAX_WARPS 128   /* rAthena pre-re: at most 62 on one map (prt_maze01) */
#define RO_MAX_NPCS 128          /* shops + visible script NPCs; prontera has 84 script NPCs (tools/ro_npc.py) */
#define RO_MAX_SHOP 32
#define RO_MAX_STAT 99
#define RO_MAX_DROPS 8
#define RO_MAX_MOB_DEFS 1024    /* full pre-renewal world has 526 spawned species (~1004 in mob_db.yml) */
#define RO_MAX_ITEM_DEFS 8192   /* full pre-renewal item_db fits with headroom (~5000-6000 items) */
#define RO_NAME_LEN 24

/* Starter weapon: Knife (id 1201), ATK 17, weapon level 1 -- rAthena db/pre-re/item_db_equip.yml */
#define RO_WEAPON_ATK 17
#define RO_WEAPON_LEVEL 1
#define RO_BASH_SP 8
#define RO_BASH_CD 60                /* ticks (1.5 s) */
#define RO_BASH_FLASH_TICKS 16       /* ticks (0.4 s) */
#define RO_MAX_DMG_POPS 8            /* floating damage numbers alive at once */
#define RO_DMG_POP_TICKS 36          /* ticks (0.9 s) */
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
#define RO_MD_ASSIST 0x8
#define RO_MD_NORANDOMWALK 0x20
#define RO_MD_NOCAST 0x40
#define RO_MD_CANATTACK 0x80
#define RO_MD_MVP 0x80000
#define RO_MD_STATUSIMMUNE 0x4000000

/* Items are rAthena item ids (0 = empty slot). */
#define ITEM_NONE 0
#define ITEM_POTION 501               /* Red Potion */
#define ITEM_POTION_ORANGE 502
#define ITEM_POTION_HIGH 503          /* Yellow Potion */
#define ITEM_POTION_WHITE 504
#define ITEM_BLUE_POTION 505          /* Blue Potion (+40..60 SP) */
#define ITEM_GREEN_POTION 506         /* Green Potion (cures Poison/Blind) */
#define ITEM_RED_HERB 507             /* Red Herb (Alchemist brewing) */
#define ITEM_YELLOW_HERB 508          /* Yellow Herb (Alchemist brewing) */
#define ITEM_WHITE_HERB 509           /* White Herb (Alchemist brewing) */
#define ITEM_BLUE_HERB 510            /* Blue Herb (Alchemist brewing) */
#define ITEM_HOLY_WATER 523           /* Holy Water (cures Curse) */
#define ITEM_PANACEA 525              /* Panacea (cures Poison/Blind/Curse/Stun) */
#define ITEM_ROYAL_JELLY 526          /* Royal Jelly (HP/SP + cures ailments) */
#define ITEM_FLY_WING 601             /* Fly Wing (random teleport on current map) */
#define ITEM_BUTTERFLY_WING 602       /* Butterfly Wing (warp to save_map) */
#define ITEM_YGGDRASIL_BERRY 607      /* Yggdrasil Berry (100% HP/SP) */
#define ITEM_YGGDRASIL_SEED 608       /* Yggdrasil Seed (50% HP/SP) */
#define ITEM_CONCENTRATION_POTION 645 /* Concentration Potion (-10% atk cd) */
#define ITEM_AWAKENING_POTION 656     /* Awakening Potion (Lv 40+, -15% atk cd) */
#define ITEM_BERSERK_POTION 657       /* Berserk Potion (Lv 85+, -20% atk cd) */
/* Crafting materials & Elemental Converters (#166) */
#define ITEM_ORIDECON 984             /* Oridecon (Lv 3/4 weapon refining & MVP drop) */
#define ITEM_ELUNIUM 985              /* Elunium (armor refining & MVP drop) */
#define ITEM_FLAME_HEART 994          /* Fire elemental stone */
#define ITEM_MYSTIC_FROZEN 995        /* Water elemental stone */
#define ITEM_ROUGH_WIND 996           /* Wind elemental stone */
#define ITEM_GREAT_NATURE 997         /* Earth elemental stone */
#define ITEM_IRON 998                 /* Blacksmith forging ore */
#define ITEM_STEEL 999                /* Blacksmith forging steel */
#define ITEM_EMPTY_POTION_BOTTLE 1093 /* Alchemist brewing bottle */
#define ITEM_MEDICINE_BOWL 7134       /* Alchemist brewing bowl */
#define ITEM_CURSED_WATER 12020       /* Cursed Water (Shadow/Dark weapon endow) */
#define ITEM_CONV_FIRE 12114          /* Fire Elemental Converter */
#define ITEM_CONV_WATER 12115         /* Water Elemental Converter */
#define ITEM_CONV_EARTH 12116         /* Earth Elemental Converter */
#define ITEM_CONV_WIND 12117          /* Wind Elemental Converter */
/* Pre-renewal Pet Food, Taming Items & Pet Eggs (db/pre-re/pet_db.yml, #166) */
#define ITEM_APPLE_JUICE 531          /* Apple Juice (Poring pet food) */
#define ITEM_CARROT_JUICE 534         /* Carrot Juice (Lunatic pet food) */
#define ITEM_PET_FOOD 537             /* Pet Food (universal pet food) */
#define ITEM_UNRIPE_APPLE 619         /* Tames Poring -> Poring Egg */
#define ITEM_ORANGE_JUICE 620         /* Tames Drops -> Drops Egg */
#define ITEM_RAINBOW_CARROT 622       /* Tames Lunatic -> Lunatic Egg */
#define ITEM_EARTHWORM_THE_DUDE 623   /* Tames Picky -> Picky Egg */
#define ITEM_ROTTEN_FISH 624          /* Tames Chonchon -> Chonchon Egg */
#define ITEM_SWEET_MILK 627           /* Tames Savage Babe -> Savage Babe Egg */
#define ITEM_WELL_BAKED_COOKIE 628    /* Tames Desert Wolf Baby -> Desert Wolf Egg */
#define ITEM_ARMLET_OF_OBEDIENCE 636  /* Tames Isis -> Isis Egg */
#define ITEM_PORING_EGG 9001          /* Poring Egg (+2 LUK, +1 CRI when Cordial/Loyal) */
#define ITEM_DROPS_EGG 9002           /* Drops Egg (+3 HIT, +3 ATK when Cordial/Loyal) */
#define ITEM_CHONCHON_EGG 9004        /* Chonchon Egg (+1 AGI, +2 FLEE when Cordial/Loyal) */
#define ITEM_LUNATIC_EGG 9006         /* Lunatic Egg (+2 CRI, +2 ATK when Cordial/Loyal) */
#define ITEM_PICKY_EGG 9007           /* Picky Egg (+1 STR, +5 ATK when Cordial/Loyal) */
#define ITEM_SAVAGE_BABE_EGG 9012     /* Savage Babe Egg (+1 VIT, +50 MaxHP when Cordial/Loyal) */
#define ITEM_DESERT_WOLF_EGG 9013     /* Desert Wolf Egg (+1 INT, +50 MaxSP when Cordial/Loyal) */
#define ITEM_ISIS_EGG 9021            /* Isis Egg (+1 INT, +3% MATK when Cordial/Loyal) */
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
#define ITEM_JUR 1250                 /* Jur: ATK 90, WLv 2 (Assassin 2H Katar) */
#define ITEM_KATAR 1252               /* Katar: ATK 125, WLv 3 (Assassin 2H Katar) */
#define ITEM_JAMADHAR 1254            /* Jamadhar: ATK 165, WLv 3 (Assassin 2H Katar) */
#define ITEM_AXE 1301                 /* Axe: ATK 38, WLv 1 */
#define ITEM_BATTLE_AXE 1351          /* Battle Axe: ATK 80, WLv 1 (2H) */
#define ITEM_HAMMER 1354              /* Hammer: ATK 120, WLv 2 (2H) */
#define ITEM_BUSTER 1357              /* Buster: ATK 155, WLv 3 (2H) */
#define ITEM_TWOHAND_AXE 1360         /* Two-Handed Axe: ATK 185, WLv 3 (2H) */
#define ITEM_JAVELIN 1401             /* Javelin: ATK 28, WLv 1 */
#define ITEM_SPEAR 1404               /* Spear: ATK 44, WLv 1 */
#define ITEM_PIKE 1407                /* Pike: ATK 60, WLv 1 */
#define ITEM_LANCE 1410               /* Lance: ATK 185, WLv 3 (Knight/Crusader 2H) */
#define ITEM_CLUB 1501                /* Club: ATK 23, WLv 1 (Mace) */
#define ITEM_MACE 1504                /* Mace: ATK 37, WLv 1 (Mace) */
#define ITEM_FLAIL 1507               /* Flail: ATK 69, WLv 2 (Mace) */
#define ITEM_CHAIN 1510               /* Chain: ATK 84, WLv 2 (Mace) */
#define ITEM_SWORD_MACE 1516          /* Sword Mace: ATK 130, WLv 3 (Mace) */
#define ITEM_BOOK 1550                /* Book: ATK 85, WLv 2 (Priest/Sage) */
#define ITEM_BIBLE 1551               /* Bible: ATK 115, WLv 3 (Priest/Sage) */
#define ITEM_TABLET 1552              /* Tablet: ATK 125, WLv 3 (Priest/Sage) */
#define ITEM_ROD 1601                 /* Rod: ATK 15, +15% MATK, WLv 1 */
#define ITEM_WAND 1604                /* Wand: ATK 25, +15% MATK, WLv 2 */
#define ITEM_STAFF 1607               /* Staff: ATK 40, +15% MATK, WLv 2 */
#define ITEM_ARC_WAND 1610            /* Arc Wand: ATK 60, +15% MATK, WLv 3 */
#define ITEM_BOW 1701                 /* Bow: ATK 15, WLv 1 (2H) */
#define ITEM_COMPOSITE_BOW 1704       /* Composite Bow: ATK 29, WLv 1 (2H) */
#define ITEM_GREAT_BOW 1707           /* Great Bow: ATK 50, WLv 2 (2H) */
#define ITEM_CROSSBOW 1710            /* Crossbow: ATK 65, WLv 2 (2H) */
#define ITEM_ARBALEST 1713            /* Arbalest: ATK 90, WLv 3 (2H) */
#define ITEM_HUNTER_BOW 1718          /* Hunter Bow: ATK 125, WLv 3 (Hunter 2H) */
#define ITEM_WAGHNAK 1801             /* Waghnak: ATK 30, WLv 1 (Monk/Priest Knuckle) */
#define ITEM_KNUCKLE_DUSTER 1803      /* Knuckle Duster: ATK 50, WLv 2 (Knuckle) */
#define ITEM_FIST 1807                /* Fist: ATK 115, WLv 3 (Monk Knuckle) */
#define ITEM_VIOLIN 1901              /* Violin: ATK 50, WLv 1 (Bard Instrument) */
#define ITEM_MANDOLIN 1903            /* Mandolin: ATK 70, WLv 2 (Bard Instrument) */
#define ITEM_LUTE 1905                /* Lute: ATK 85, WLv 2 (Bard Instrument) */
#define ITEM_GUITAR 1907              /* Guitar: ATK 102, WLv 3 (Bard Instrument) */
#define ITEM_ROPE 1950                /* Rope: ATK 45, WLv 1 (Dancer Whip) */
#define ITEM_WHIP 1952                /* Whip: ATK 65, WLv 2 (Dancer Whip) */
#define ITEM_WIRE_WHIP 1954           /* Wire Whip: ATK 80, WLv 2 (Dancer Whip) */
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
#define ITEM_FULL_PLATE 2316          /* Full Plate: DEF 10 (Knight/Crusader) */
#define ITEM_SANDALS 2401             /* Sandals: DEF 1 (Foot) */
#define ITEM_SHOES 2403               /* Shoes: DEF 2 (Foot) */
#define ITEM_BOOTS 2405               /* Boots: DEF 4 (Foot) */
#define ITEM_HOOD 2501                /* Hood: DEF 1 (Garment) */
#define ITEM_MUFFLER 2503             /* Muffler: DEF 2 (Garment) */
#define ITEM_MANTEAU 2505             /* Manteau: DEF 4 (Garment) */
#define ITEM_CLIP 2607                /* Clip: DEF 0, +10 MaxSP (Accessory) */
#define ITEM_RING 2621                /* Ring: DEF 0, +2 STR (Accessory) */
#define ITEM_GLOVE 2622               /* Glove: DEF 0, +2 DEX (Accessory) */
#define ITEM_NECKLACE 2623            /* Necklace: DEF 0, +2 VIT (Accessory) */
#define ITEM_EARRING 2624             /* Earring: DEF 0, +2 INT (Accessory) */
#define ITEM_BROOCH 2625              /* Brooch: DEF 0, +2 AGI (Accessory) */
#define ITEM_ROSARY 2626              /* Rosary: DEF 0, +2 LUK (Accessory) */
#define ITEM_BELT 2627                /* Belt: DEF 0 (Accessory) */
/* Pre-renewal Monster Cards (WP-A41..WP-A45, #166) */
#define ITEM_PORING_CARD 4001         /* Armor: +2 LUK, +1 Perfect Dodge */
#define ITEM_FABRE_CARD 4002          /* Weapon: +1 VIT, +100 MaxHP */
#define ITEM_PUPA_CARD 4003           /* Armor: +700 MaxHP */
#define ITEM_DROPS_CARD 4004          /* Weapon: +1 DEX, +3 HIT */
#define ITEM_LUNATIC_CARD 4006        /* Weapon: +1 LUK, +1 CRI, +1 Perfect Dodge */
#define ITEM_WILLOW_CARD 4010         /* Armor: +80 MaxSP */
#define ITEM_PICKY_CARD 4011          /* Armor: +1 STR, +10 ATK */
#define ITEM_ROCKER_CARD 4013         /* Armor: +1 DEX, +5 ATK */
#define ITEM_SPORE_CARD 4014          /* Armor: +2 VIT */
#define ITEM_THIEF_BUG_CARD 4016      /* Armor: +1 AGI */
#define ITEM_ANDRE_CARD 4023          /* Weapon: +20 ATK */
#define ITEM_HYDRA_CARD 4035          /* Weapon: +20% damage vs Demi-Human */
#define ITEM_MANDRAGORA_CARD 4050     /* Weapon: +20% damage vs Wind element */
#define ITEM_VADON_CARD 4058          /* Weapon: +20% damage vs Fire element */
#define ITEM_DRAINLIAR_CARD 4059      /* Weapon: +20% damage vs Water element */
#define ITEM_KAHO_CARD 4067           /* Weapon: +20% damage vs Earth element */
#define ITEM_SKEL_WORKER_CARD 4092    /* Weapon: +15% damage vs Medium, +5 ATK */
#define ITEM_DESERT_WOLF_CARD 4106    /* Weapon: +15% damage vs Small, +5 ATK */
#define ITEM_PECO_PECO_CARD 4119      /* Armor: +10% MaxHP */
#define ITEM_MINOROUS_CARD 4126       /* Weapon: +15% damage vs Large, +5 ATK */

#define RO_MAX_STORAGE 32
#define RO_MAX_REFINE 10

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

/* Pre-renewal 10 Elements (db/pre-re/attr_fix.yml) */
enum {
    RO_ELE_NEUTRAL = 0,
    RO_ELE_WATER   = 1,
    RO_ELE_EARTH   = 2,
    RO_ELE_FIRE    = 3,
    RO_ELE_WIND    = 4,
    RO_ELE_POISON  = 5,
    RO_ELE_HOLY    = 6,
    RO_ELE_SHADOW  = 7,
    RO_ELE_GHOST   = 8,
    RO_ELE_UNDEAD  = 9,
    RO_ELE_COUNT   = 10
};

/* Pre-renewal 10 Monster Races (db/pre-re/mob_db.yml) */
enum {
    RO_RACE_FORMLESS  = 0,
    RO_RACE_UNDEAD    = 1,
    RO_RACE_BRUTE     = 2,
    RO_RACE_PLANT     = 3,
    RO_RACE_INSECT    = 4,
    RO_RACE_FISH      = 5,
    RO_RACE_DEMON     = 6,
    RO_RACE_DEMIHUMAN = 7,
    RO_RACE_ANGEL     = 8,
    RO_RACE_DRAGON    = 9,
    RO_RACE_COUNT     = 10
};

typedef struct { float x, y; } RVec2;
/* A floating damage number. kind: 0 monster takes damage, 1 critical, 2 miss, 3 player takes damage. */
typedef struct { RVec2 pos; int value, kind, t; } RoDmgPop;

/* Sound events the simulation raises; the platform layer (engine/audio.c) maps them to the client's wav files. */
enum { RO_SFX_SWING = 0, RO_SFX_HIT, RO_SFX_BASH, RO_SFX_MON_ATTACK, RO_SFX_MON_DAMAGE, RO_SFX_MON_DIE, RO_SFX_HEAL,
       RO_SFX_LEVELUP, RO_SFX_WARP, RO_SFX_JOBCHANGE, RO_SFX_REFINE_OK, RO_SFX_REFINE_FAIL,
       RO_SFX_CARD, RO_SFX_SKILL_CAST, RO_SFX_SKILL_BUFF, RO_SFX_PICKUP, RO_SFX_COUNT };
#define RO_MAX_SFX 16
typedef struct { int kind; int mon_type; } RoSfx;     /* mon_type: monster definition for the RO_SFX_MON_* kinds */

/* Engine cells, row 0 = north. dy_ra = 1: dy is still rAthena's row (counted from the south) because the
 * destination was not converted with this map; the row is flipped once the destination is loaded. */
typedef struct { int x, y, xs, ys; char dest[RO_NAME_LEN]; int dx, dy, dy_ra; } RoWarp;

/* Shop NPC (rAthena npc/merchants/shops.txt). dir is rAthena's 0 N, 1 NW .. 7 NE. */
#define RO_NPC_TALK_RANGE 3   /* Chebyshev cell radius for ro_npc_near(): covers counters and jail bars (e.g. prt_castle) */
typedef struct {
    int x, y, dir;
    char name[RO_NAME_LEN];
    char sprite[RO_NAME_LEN];      /* npc sprite name, file sprites/npc_<sprite> */
    int n_shop;
    int shop[RO_MAX_SHOP];         /* item ids sold, at their db Buy price */
    int script;                    /* 1 + index into the map's script NPCs (engine/npcvm.h); 0 = no script */
    int hidden;                    /* disablenpc / hideonnpc: not drawn, cannot be talked to */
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
    int status_poison_t;           /* poison ticks remaining on monster (not saved) */
    int status_stun_t;             /* stun ticks remaining on monster (not saved) */
    int loot_item;                 /* item id swallowed by RO_MD_LOOTER monster, dropped on death */
    int skill_cd;                  /* ticks until next boss/monster skill (not saved) */
    int slave_summoned;            /* 1 once a boss has summoned minions this life (not saved) */
    int is_slave;                  /* 1 if dynamically summoned by a boss (never respawns, not saved) */
    int master_idx;                /* monster index of boss master, or -1 (not saved) */
    int lex_aeterna;               /* 1 when PR_LEXAETERNA debuff active: next damage doubled (not saved) */
    int stolen;                    /* 1 once TF_STEAL succeeded on this monster (not saved) */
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
    int step_dx, step_dy;          /* transient: direction of the current D-pad step */
    float step_px;                 /* transient: px walked in it; a tap finishes one cell (RO_TILE) */
    int running;                   /* transient: moved at run speed this tick (renderer: faster steps) */
    int hp, max_hp, sp, max_sp;
    int level, job_level;
    int exp, exp_next;
    int job_id;                    /* RoJobId: RO_JOB_NOVICE (0) .. RO_JOB_SUPERNOVICE (20) (saved from v6) */
    int job_exp, job_exp_next;     /* pre-renewal job EXP and next threshold (saved from v6) */
    int bash_lv;                   /* 0 = default baseline, 1..10 = SM_BASH skill level (saved from v6) */
    int str, agi, vit, int_, dex, luk;
    int atk;                       /* status ATK (rAthena batk) */
    int def;                       /* soft DEF (= VIT) */
    int matk_min, matk_max;        /* pre-renewal magic ATK min/max: INT + (INT/7)^2 .. INT + (INT/5)^2 */
    int mdef;                      /* pre-renewal soft MDEF: INT + VIT/2 */
    int hit, flee;                 /* level + DEX, level + AGI */
    int cri, flee2;                /* critical / perfect flee, in 1/10 %: 10 + 10*LUK/3, LUK + 10 */
    int gold;
    int status_points;             /* unspent; gained on level up (rAthena db/pre-re/statpoint.yml) */
    int inv[RO_MAX_INV];           /* item id per slot, 0 = empty */
    int inv_n[RO_MAX_INV];         /* stack count per slot (1..RO_MAX_STACK), 0 when empty */
    int storage[RO_MAX_STORAGE];   /* Kafra storage item id per slot, 0 = empty */
    int storage_n[RO_MAX_STORAGE]; /* Kafra storage stack count per slot */
    int attack_cd;
    int skill_cd;                  /* ticks until Bash/skill is ready again (not saved) */
    int active_skill;              /* RoSkillId bound to X (0 = RO_SKILL_AUTO, job's default skill; restored from a v11 SKILLS chunk) */
    int endure_t, endure_hits;     /* SM_ENDURE active buff ticks & remaining hit count (not saved) */
    int magnum_t;                  /* SM_MAGNUM active +20% fire bonus ticks (not saved) */
    int quicken_t;                 /* KN_TWOHANDQUICKEN / BS_ADRENALINE active ASPD buff ticks (not saved) */
    int blessing_t, blessing_lv;   /* AL_BLESSING active buff ticks & skill level (+lv STR/INT/DEX) */
    int inc_agi_t, inc_agi_lv;     /* AL_INCAGI active buff ticks & skill level (+2+lv AGI, +25% move speed) */
    int kyrie_t, kyrie_hp, kyrie_hits; /* PR_KYRIE barrier ticks, remaining HP and hit count */
    int assumptio_t;               /* HP_ASSUMPTIO active damage-halving buff ticks (not saved) */
    int gloria_t;                  /* PR_GLORIA active +30 LUK buff ticks (not saved) */
    int maximize_t;                /* BS_MAXIMIZE active max-weapon-damage buff ticks (not saved) */
    int magnificat_t;              /* PR_MAGNIFICAT active 2x SP regen buff ticks */
    int impositio_t, impositio_atk; /* PR_IMPOSITIO temporary weapon ATK */
    int aspd_buff_t, aspd_buff_pct;/* Concentration/Awakening/Berserk potion buff ticks & % cooldown reduction */
    int status_poison_t;           /* Poison ailment ticks remaining */
    int status_stun_t;             /* Stun ailment ticks remaining */
    int status_blind_t;            /* Blind ailment ticks remaining (-25% HIT/FLEE) */
    int status_curse_t;            /* Curse ailment ticks remaining (-25% ATK, LUK=0) */
    int sitting;                   /* 1 when sitting (2x HP/SP regen speed), 0 when standing */
    int weapon_ele;                /* Elemental endow on weapon (RO_ELE_NEUTRAL..RO_ELE_UNDEAD) */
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
    int refine_weapon;             /* weapon refinement level 0..RO_MAX_REFINE (+0..+10) */
    int refine_armor;              /* body armor refinement level 0..RO_MAX_REFINE (+0..+10) */
    int card_weapon;               /* compounded weapon card item id (4001..4099), 0 = none */
    int card_armor;                /* compounded armor card item id (4001..4099), 0 = none */
    int pet_egg;                   /* active hatched pet egg item id (9001..), 0 = none (saved via v9 vars) */
    int pet_intimacy;              /* 0..1000 (>=750 Cordial, >=910 Loyal grants passive pet stat bonuses) */
    int pet_hunger;                /* 0..100 (0 = starving, 100 = stuffed; optimal feed <=75) */
    int quest_state;               /* 0 = not started, 1 = in progress, 2 = completed (saved from v9) */
    int quest_kills;               /* Poring kills accumulated for the active quest (saved from v9) */

} RoPlayer;

/* Colour variants a player sprite may be staged in (tools/ro_assets.sh --palette): the save keeps the index
 * even when the variant is not on the card, and the renderer falls back to the base sprite for a missing one. */
#define RO_MAX_PAL 8

/* Player speed in px per 25 ms tick: walking is 75% faster than the original 6 px, running (Y) 1.6x walking. */
#define RO_WALK_PX 10.5f
#define RO_RUN_PX 16.8f
#define RO_MAX_PLAYERS 2
/* The player the engine acts for: the local one for the UI, camera and save, each in turn inside ro_tick. */
#define RO_PL(w) (&(w)->players[(w)->pl])

typedef struct {
    RoMap map;
    RoPlayer players[RO_MAX_PLAYERS]; /* [0] is this device's character until a join adds a partner (#153) */
    int n_players;                 /* 1..RO_MAX_PLAYERS */
    int pl;                        /* acting player: RO_PL(w). Callers set it to the local player; ro_tick
                                    * moves it while each player acts and restores it before returning */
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
    struct RoNpcVm *vm;            /* NPC script interpreter + the current map's scripts (engine/npcvm.h) */
    int touch_npc;                 /* 1 + script NPC whose OnTouch area the player stands in; 0 none */
    int pending_job;               /* a job-changer NPC offered this RoJobId; the UI confirms, -1 = nothing pending */
    int n_sfx;                     /* sound events since the caller last cleared n_sfx (extra ones are dropped) */
    RoSfx sfx[RO_MAX_SFX];
    RVec2 bash_flash_pos;
    int bash_flash_t;              /* transient hit effect, in ticks */
    RoDmgPop pops[RO_MAX_DMG_POPS]; /* transient, never saved */
} RoWorld;

/* Input fed to the core once per tick. Held flags are level; action flags
 * are edges (pressed during this tick). */
typedef struct {
    int up, down, left, right;
    int attack;
    int interact;
    int skill;                     /* Bash */
    int run;                       /* held: run instead of walk (Miyoo Y) */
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
    /* Straight from db/pre-re/mob_db.yml via mobs.rdb (or the built-in row): the engine must not re-derive these
     * from the monster id. `element_level` is 0 only for a definition written by hand. */
    int size;                      /* RO_SIZE_SMALL..RO_SIZE_LARGE */
    int race;                      /* RO_RACE_* */
    int element;                   /* RO_ELE_* */
    int element_level;             /* 1..4 */
} RoMonDef;

typedef struct {
    int id;
    char name[RO_NAME_LEN];
    int type;                      /* RO_ITEM_* */
    int hp_min, hp_max, sp_min, sp_max;
    int price, weight;
} RoItemDef;

/* RIT2 extended item flags (AG-OM-01: full data-driven equipment & card DB in items.rdb). */
#define RO_IFLAG_EQUIP       0x01u /* item carries data-driven equipment spec from RIT2 */
#define RO_IFLAG_TWO_HANDED  0x02u /* 2H weapon (incompatible with shields) */
#define RO_IFLAG_REFINEABLE  0x04u /* refineable equipment */
#define RO_IFLAG_CARD        0x08u /* item carries data-driven card spec from RIT2 */
#define RO_IFLAG_CARD_WEAPON 0x10u /* card compounds into weapon (else armor/other slot) */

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
/* Same, with rAthena coordinates (y counted from the south edge); 0,0 = a random walkable cell, as rAthena. */
int  ro_world_goto_ra(RoWorld *w, const char *name, int x, int y);
/* Height of map <name> in w->dir (the current map's without a file read); 0 when it is not converted. */
int  ro_map_height(const RoWorld *w, const char *name);
/* rAthena cell (x up from the south edge) -> engine row */
int  ro_row_from_ra(const RoWorld *w, int ra_y);

/* Inventory, Storage, Equipment, Refinement & Cards */
int  ro_inv_count(const RoPlayer *p, int type);           /* total stacked count of an item */
int  ro_inv_add(RoPlayer *p, int type, int n);            /* 1 if all n fit, else 0 (nothing added) */
int  ro_inv_take(RoPlayer *p, int type);                  /* remove one; 1 on success */
int  ro_storage_count(const RoPlayer *p, int type);       /* total stacked count in Kafra storage */
int  ro_storage_put(RoWorld *w, int type, int n);         /* move n items from inventory to Kafra storage */
int  ro_storage_take(RoWorld *w, int type, int n);        /* withdraw n items from Kafra storage to inventory */
/* Use item id from the inventory (healing/usable items, wings, potions, cards, weapons/armors). 1 if used. */
int  ro_use_item(RoWorld *w, int id);
int  ro_item_weapon_atk(int id);                          /* pre-renewal weapon ATK (>0 for weapons, 0 otherwise) */
int  ro_item_weapon_lv(int id);                           /* pre-renewal weapon level (1..4; 1 when id == 0) */
int  ro_item_weapon_matk_pct(int id);                     /* weapon MATK bonus % (15 for Rods/Staves, 0 otherwise) */
int  ro_item_armor_def(int id);                           /* pre-renewal armour DEF (>0 for armours, 0 otherwise) */
int  ro_item_equip_slot(int id);                          /* RO_EQUIP_WEAPON..RO_EQUIP_ACC, or RO_EQUIP_NONE */
int  ro_item_is_two_handed(int id);                       /* 1 if id is a 2H weapon (incompatible with shields) */
int  ro_item_view_id(int id);                             /* rAthena View sprite ID (0 if none; headgear/weapon overlay) */
int  ro_item_slots(int id);                               /* card slots (0..4) from RIT2, or 0 */
int  ro_item_weapon_class(int id);                        /* WC_* weapon class (0..14) */
int  ro_item_db_version(void);                            /* 0 = built-in, 1 = RITM v1, 2 = RIT2 v2 */
RoJobStatBonus ro_item_stat_bonus(int id);                /* stat bonuses granted by accessory/equipment item id */
int  ro_job_can_equip(int job_id, int item_id);           /* 1 if job_id can equip item_id in pre-renewal */
int  ro_equip_item(RoWorld *w, int id);                   /* equip weapon/armor from inventory (swapping old one) */
/* Item id equipped in RO_EQUIP_* slot (0 = empty); the UI lists equipped items with it. */
int  ro_equip_id(const RoPlayer *p, int slot);
int  ro_unequip_item(RoWorld *w, int slot);               /* unequip RO_EQUIP_WEAPON..RO_EQUIP_ACC to inventory */
int  ro_player_weight(const RoPlayer *p);                 /* total inventory + equipped weight in 0.1 units */
int  ro_player_max_weight(const RoPlayer *p);             /* pre-renewal max weight capacity in 0.1 units */
int  ro_refine_weapon_atk(int weapon_lv, int refine);     /* flat refine ATK: +2/+3/+5/+7 per refine level */
int  ro_refine_overupgrade_max(int weapon_lv, int refine);/* max bonus ATK over safe limit (+7/+6/+5/+4) */
int  ro_refine_armor_def(int refine);                     /* hard DEF bonus from armor refinement */
int  ro_refine_success_rate(int weapon_lv, int next_ref); /* pre-renewal Hollgrehenn refine success % (10..100) */
int  ro_refine_equip(RoWorld *w, int slot);               /* refine equipped weapon or armor (+1..+10) */
int  ro_compound_card(RoWorld *w, int card_id);           /* compound a monster card into equipped weapon or armor */
int  ro_mon_card_id(int mon_type);                        /* monster's signature pre-renewal card item id, or 0 */
/* Pre-renewal crafting (#166): Alchemist pharmacy potion brewing & Blacksmith weapon forging.
 * Returns 1 on craft success, -1 on craft failure (materials consumed), 0 if job/materials/recipe invalid. */
int  ro_craft_potion(RoWorld *w, int target_potion);
int  ro_craft_weapon(RoWorld *w, int weapon_id, int elem_stone);
/* Pre-renewal pet companion system (db/pre-re/pet_db.yml, #166). */
int  ro_pet_tame(RoWorld *w, int tame_item_id);           /* 1 tamed -> egg, -1 failed (item used), 0 invalid */
int  ro_pet_hatch(RoWorld *w, int egg_id);                /* 1 hatched, 0 invalid or pet already active */
int  ro_pet_feed(RoWorld *w, int food_id);                /* 1 fed, 0 invalid/no pet */
int  ro_pet_return_egg(RoWorld *w);                       /* 1 returned to inventory egg, 0 no pet/full inv */
const char *ro_pet_intimacy_name(int intimacy);           /* Awkward / Shy / Neutral / Cordial / Loyal */

/* Shops & NPCs: buy at the item's Buy price (with MC_DISCOUNT), sell at half (with MC_OVERCHARGE). 1 on success. */
int  ro_sell_price(int id);
int  ro_buy_price(const RoPlayer *p, int id);
int  ro_sell_price_for(const RoPlayer *p, int id);
int  ro_discount_pct(const RoPlayer *p);
int  ro_overcharge_pct(const RoPlayer *p);
int  ro_shop_buy(RoWorld *w, int id, int n);
int  ro_shop_sell(RoWorld *w, int id, int n);
/* NPC within 2 cells of the player's feet, -1 if none */
int  ro_npc_near(const RoWorld *w);
/* Target RoJobId offered by a non-shop Job Changer NPC for current_job, or -1 if not a job changer */
int  ro_npc_job_target(const RoNpc *npc, int current_job);
/* Monster a normal attack would hit now (nearest live one within 64 px), -1 none; the renderer marks it. */
int  ro_attack_target(const RoWorld *w);
/* Kafra, Refiner, Healer & Culvert Guard NPC detection & services */
typedef struct { const char *name; const char *map; int ra_x, ra_y, fee; } RoKafraDest;
int  ro_npc_is_kafra(const RoNpc *npc);
int  ro_kafra_use(RoWorld *w);
int  ro_kafra_warp(RoWorld *w, const char *dest_map, int x, int y, int fee);
int  ro_kafra_dest_count(void);
const RoKafraDest *ro_kafra_dest(int idx);
int  ro_kafra_warp_town(RoWorld *w, int idx);
int  ro_npc_is_refiner(const RoNpc *npc);
int  ro_npc_is_healer(const RoNpc *npc);
int  ro_npc_is_culvert_guard(const RoNpc *npc);

/* Stats: 0 STR, 1 AGI, 2 VIT, 3 INT, 4 DEX, 5 LUK. */
int  ro_stat(const RoPlayer *p, int stat);
int  ro_stat_cost(int value);                             /* points to go from value to value + 1 */
int  ro_raise_stat(RoPlayer *p, int stat);                /* 1 if raised (enough points, below 99) */
int  ro_status_points_gain(int new_level);                /* points granted on reaching new_level */

/* Simulation */
void ro_tick(RoWorld *w, const RoInput *in);               /* one player: ro_tick_players(w, in, 1) */
/* One tick for every player: in[i] drives players[i]; players without an input (i >= n) stand still. Each player
 * acts, then the monsters (each targets the nearest live player), then each player picks up, talks and warps. */
void ro_tick_players(RoWorld *w, const RoInput *in, int n);
/* Adds a partner next to players[0] (#153). Returns its index, or -1 when the world is full. */
int  ro_player_join(RoWorld *w, const RoPlayer *p);
/* FNV-1a over the simulated state (tick, rng, map, players, monsters, ground items), for lockstep desync checks
 * (#153). Leaves out render-only state (damage pops, Bash flash, sound events), the acting-player index and the
 * map file buffers. */
uint32_t ro_world_checksum(const RoWorld *w);
int  ro_toggle_sit(RoWorld *w);                           /* toggle sitting (2x HP/SP regen speed) */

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

/* Progression, Jobs, Elements, Races & Class Skills (rAthena pre-renewal, see ro_recalc_stats) */
int  ro_exp_next(int level);
int  ro_job_exp_next(int job_id, int job_level);
void ro_recalc_stats(RoPlayer *p);
void ro_gain_exp(RoWorld *w, int bexp, int jexp);         /* add base/job EXP and apply the level-ups it reaches */
int  ro_job_change(RoWorld *w, int target_job);           /* advance job if eligible; resets job_level=1 & refills HP/SP */
int  ro_bash_sp_cost(int bash_lv);                        /* 8 SP for Lv 0..5, 15 SP for Lv 6..10 */
int  ro_bash_atk_mult(int bash_lv);                       /* 160% at Lv 0, 100 + 30*lv% for Lv 1..10 */
int  ro_bash_hit_bonus(int bash_lv);                      /* percent of hit rate: 25 at Lv 0, 5*lv at Lv 1..10 */
int  ro_hp_recovery_lv(const RoPlayer *p);                /* SM_RECOVERY passive level (0 for Novice, 1..10 for Swordman/Knight/Crusader) */
int  ro_sp_recovery_lv(const RoPlayer *p);                /* MG_SRECOVERY passive level (Mage/Wizard/Sage/Priest) */
int  ro_weapon_mastery_atk(const RoPlayer *p);            /* SM_SWORD / weapon mastery flat ATK bonus */
int  ro_double_attack_chance(const RoPlayer *p);          /* TF_DOUBLE % chance with Dagger (0..50) */
int  ro_improve_dodge_bonus(const RoPlayer *p);           /* TF_MISS flat FLEE bonus */
int  ro_auto_guard_chance(const RoPlayer *p);             /* CR_AUTOGUARD Shield block % chance */
int  ro_mon_size(int mon_type);                           /* RO_SIZE_SMALL, RO_SIZE_MEDIUM, or RO_SIZE_LARGE */
int  ro_mon_element(int mon_type);                        /* RO_ELE_NEUTRAL .. RO_ELE_UNDEAD */
int  ro_mon_race(int mon_type);                           /* RO_RACE_FORMLESS .. RO_RACE_DRAGON */
int  ro_mon_is_boss(int mon_type);                        /* 1 if MVP boss (Osiris, Baphomet), 0 otherwise */
int  ro_mon_apply_status(RoMonster *m, int poison_t, int stun_t); /* apply Poison/Stun (bosses and status-immune mobs are immune) */
int  ro_spawn_quest_mob(RoWorld *w, int mob_id, int tx, int ty, int count); /* NPC `monster` command (#163) */
int  ro_clear_quest_mobs(RoWorld *w);                     /* NPC `killmonster` command (#163) */
int  ro_count_quest_mobs(const RoWorld *w);               /* NPC `mobcount` command (#163) */
int  ro_ele_mod(int atk_ele, int def_ele);                /* pre-renewal elemental modifier % (0..200) */
int  ro_weapon_size_mod(int weapon_id, int size);         /* pre-renewal weapon size modifier % (50, 75, or 100) */
int  ro_player_atk_cd(const RoPlayer *p);                 /* player attack cooldown in ticks (ASPD + Quicken + Potions) */
int  ro_cast_magnum_break(RoWorld *w, int lv);            /* SM_MAGNUM Lv 1..10: 30 SP, 5x5 AoE + 10s +20% fire bonus */
int  ro_cast_endure(RoWorld *w, int lv);                  /* SM_ENDURE Lv 1..10: 10 SP, +5 DEF & 7-hit flinch immunity */
int  ro_cast_twohand_quicken(RoWorld *w, int lv);         /* KN_TWOHANDQUICKEN Lv 1..10: Knight + 2H sword +30% ASPD */
int  ro_cast_bolt(RoWorld *w, int target, int ele, int lv);/* MG_FIREBOLT / COLDBOLT / LIGHTNINGBOLT Lv 1..10 */
int  ro_cast_heal(RoWorld *w, int lv);                    /* AL_HEAL Lv 1..10 */
int  ro_cast_blessing(RoWorld *w, int lv);                /* AL_BLESSING Lv 1..10 (+lv STR/INT/DEX, cures Curse) */
int  ro_cast_inc_agi(RoWorld *w, int lv);                 /* AL_INCAGI Lv 1..10 (+2+lv AGI, +25% move speed) */
int  ro_cast_double_strafe(RoWorld *w, int target, int lv);/* AC_DOUBLE Lv 1..10 (Bow 2-hit ranged attack) */
int  ro_cast_envenom(RoWorld *w, int target, int lv);     /* TF_POISON Lv 1..10 (Poison attack + poison DoT) */
int  ro_cast_mammonite(RoWorld *w, int target, int lv);   /* MC_MAMMONITE Lv 1..10 (5 SP + 100*lv Zeny, up to 600% ATK) */
int  ro_cast_bowling_bash(RoWorld *w, int target, int lv);/* KN_BOWLINGBASH Lv 1..10 (2-hit AoE) */
int  ro_cast_pierce(RoWorld *w, int target, int lv);      /* KN_PIERCE Lv 1..10 (Spear 1/2/3 hits vs S/M/L) */
int  ro_cast_holy_cross(RoWorld *w, int target, int lv);  /* CR_HOLYCROSS Lv 1..10 (Crusader 2-hit Holy) */
int  ro_cast_jupitel_thunder(RoWorld *w, int target, int lv);/* WZ_JUPITEL Lv 1..10 (Wizard/Sage multi-hit Wind) */
int  ro_cast_storm_gust(RoWorld *w, int lv);              /* WZ_STORMGUST Lv 1..10 (Wizard 9x9 Water AoE) */
int  ro_cast_blitz_beat(RoWorld *w, int target, int lv);  /* HT_BLITZBEAT Lv 1..5 (Hunter Falcon DEF-ignoring AoE) */
int  ro_cast_kyrie(RoWorld *w, int lv);                   /* PR_KYRIE Lv 1..10 (Priest protective barrier) */
int  ro_cast_magnificat(RoWorld *w, int lv);              /* PR_MAGNIFICAT Lv 1..5 (Priest 2x SP regen speed) */
int  ro_cast_asura_strike(RoWorld *w, int target, int lv);/* MO_EXTREMITYFIST Lv 1..5 (Monk all-SP finisher) */
int  ro_cast_adrenaline_rush(RoWorld *w, int lv);         /* BS_ADRENALINE Lv 1..5 (Blacksmith Axe/Mace +30% ASPD) */
int  ro_cast_sonic_blow(RoWorld *w, int target, int lv);  /* AS_SONICBLOW Lv 1..10 (Assassin Katar 8-hit) */
int  ro_cast_backstab(RoWorld *w, int target, int lv);    /* RG_BACKSTAP Lv 1..10 (Rogue never-miss attack) */
/* Iconic 2nd, Transcendent & Expanded class active skills (#165) */
int  ro_cast_heavens_drive(RoWorld *w, int lv);                  /* WZ_HEAVENDRIVE Lv 1..5 (5x5 Earth MATK AoE) */
int  ro_cast_acid_terror(RoWorld *w, int target, int lv);        /* AM_ACIDTERROR Lv 1..5 (ranged DEF-ignoring) */
int  ro_cast_musical_strike(RoWorld *w, int target, int lv);     /* BA_MUSICALSTRIKE Lv 1..5 (Bard ranged) */
int  ro_cast_throw_arrow(RoWorld *w, int target, int lv);        /* DC_THROWARROW Lv 1..5 (Dancer ranged) */
int  ro_cast_spiral_pierce(RoWorld *w, int target, int lv);      /* LK_SPIRALPIERCE Lv 1..5 (Lord Knight 5-hit) */
int  ro_cast_napalm_vulcan(RoWorld *w, int target, int lv);      /* HW_NAPALMVULCAN Lv 1..5 (High Wizard Ghost AoE) */
int  ro_cast_sharpshooting(RoWorld *w, int target, int lv);      /* SN_SHARPSHOOTING Lv 1..5 (Sniper high-crit ranged) */
int  ro_cast_assumptio(RoWorld *w, int lv);                      /* HP_ASSUMPTIO Lv 1..5 (High Priest 50% dmg taken) */
int  ro_cast_cart_termination(RoWorld *w, int target, int lv);   /* WS_CARTTERMINATION Lv 1..10 (Whitesmith stun smash) */
int  ro_cast_meteor_assault(RoWorld *w, int lv);                 /* ASC_METEORASSAULT Lv 1..10 (Assassin Cross 5x5 AoE) */
int  ro_cast_shield_chain(RoWorld *w, int target, int lv);       /* PA_SHIELDCHAIN Lv 1..5 (Paladin Shield 5-hit) */
int  ro_cast_palm_push_strike(RoWorld *w, int target, int lv);   /* CH_PALMSTRIKE Lv 1..5 (Champion melee burst) */
int  ro_cast_soul_burn(RoWorld *w, int target, int lv);          /* PF_SOULBURN Lv 1..5 (Professor magic + SP gain) */
int  ro_cast_raid(RoWorld *w, int lv);                           /* RG_RAID Lv 1..5 (Rogue/Stalker 5x5 AoE + Stun) */
int  ro_cast_acid_demonstration(RoWorld *w, int target, int lv); /* CR_ACIDDEMONSTRATION Lv 1..10 (Creator VIT nuke) */
int  ro_cast_arrow_vulcan(RoWorld *w, int target, int lv);       /* CG_ARROWVULCAN Lv 1..10 (Clown/Gypsy 9-hit) */
int  ro_cast_flying_kick(RoWorld *w, int target, int lv);        /* TK_JUMPKICK Lv 1..7 (Taekwon gap-closing leap) */
int  ro_cast_solar_heat(RoWorld *w, int lv);                     /* SG_SUN_WARM Lv 1..3 (Star Gladiator Fire AoE) */
int  ro_cast_esma(RoWorld *w, int target, int lv);               /* SL_SMA Lv 1..10 (Soul Linker 10-hit magic) */
int  ro_cast_throw_kunai(RoWorld *w, int target, int lv);        /* NJ_KUNAI Lv 1..5 (Ninja 3-hit ranged) */
int  ro_cast_crimson_fire(RoWorld *w, int target, int lv);       /* NJ_KOUENKA Lv 1..10 (Ninja Fire magic) */
int  ro_cast_desperado(RoWorld *w, int lv);                      /* GS_DESPERADO Lv 1..10 (Gunslinger 7x7 AoE) */
int  ro_cast_tracking(RoWorld *w, int target, int lv);           /* GS_TRACKING Lv 1..10 (Gunslinger sniper shot) */
/* Additional iconic pre-renewal class skills (#165) */
int  ro_cast_meteor_storm(RoWorld *w, int lv);                   /* WZ_METEOR Lv 1..10 (9x9 Fire AoE + Stun) */
int  ro_cast_lord_of_vermilion(RoWorld *w, int lv);              /* WZ_VERMILION Lv 1..10 (9x9 Wind AoE) */
int  ro_cast_frost_diver(RoWorld *w, int target, int lv);        /* MG_FROSTDIVER Lv 1..10 (Water magic + Freeze/Stun) */
int  ro_cast_lex_aeterna(RoWorld *w, int target);                /* PR_LEXAETERNA Lv 1 (next damage 2x) */
int  ro_cast_gloria(RoWorld *w, int lv);                         /* PR_GLORIA Lv 1..5 (+30 LUK buff) */
int  ro_cast_turn_undead(RoWorld *w, int target, int lv);        /* PR_TURNUNDEAD Lv 1..10 (Holy burst vs Undead) */
int  ro_cast_occult_impaction(RoWorld *w, int target, int lv);   /* MO_INVESTIGATE Lv 1..5 (DEF-scaling melee) */
int  ro_cast_finger_offensive(RoWorld *w, int target, int lv);   /* MO_FINGEROFFENSIVE Lv 1..5 (ranged 5-sphere) */
int  ro_cast_brandish_spear(RoWorld *w, int lv);                 /* KN_BRANDISHSPEAR Lv 1..10 (5x5 Spear AoE) */
int  ro_cast_grand_cross(RoWorld *w, int lv);                    /* CR_GRANDCROSS Lv 1..10 (Crusader Holy AoE) */
int  ro_cast_shield_boomerang(RoWorld *w, int target, int lv);   /* CR_SHIELDBOOMERANG Lv 1..5 (ranged Shield) */
int  ro_cast_arrow_shower(RoWorld *w, int lv);                   /* AC_ARROWSHOWER Lv 1..10 (ranged 5x5 AoE) */
int  ro_cast_grimtooth(RoWorld *w, int lv);                      /* AS_GRIMTOOTH Lv 1..5 (ranged Katar AoE) */
int  ro_cast_steal(RoWorld *w, int target, int lv);              /* TF_STEAL Lv 1..10 (steal monster drop item) */
int  ro_cast_hammer_fall(RoWorld *w, int lv);                    /* BS_HAMMERFALL Lv 1..5 (5x5 AoE Stun) */
int  ro_cast_maximize_power(RoWorld *w, int lv);                 /* BS_MAXIMIZE Lv 1..5 (max weapon ATK roll) */

/* Active skills playable via X (in.skill) and selectable in the Skills menu tab. */
typedef enum {
    RO_SKILL_AUTO = 0,
    RO_SKILL_BASH,
    RO_SKILL_MAGNUM_BREAK,
    RO_SKILL_ENDURE,
    RO_SKILL_TWOHAND_QUICKEN,
    RO_SKILL_BOWLING_BASH,
    RO_SKILL_PIERCE,
    RO_SKILL_HOLY_CROSS,
    RO_SKILL_FIRE_BOLT,
    RO_SKILL_COLD_BOLT,
    RO_SKILL_LIGHTNING_BOLT,
    RO_SKILL_JUPITEL_THUNDER,
    RO_SKILL_STORM_GUST,
    RO_SKILL_HEAL,
    RO_SKILL_BLESSING,
    RO_SKILL_INC_AGI,
    RO_SKILL_KYRIE,
    RO_SKILL_MAGNIFICAT,
    RO_SKILL_ASURA_STRIKE,
    RO_SKILL_DOUBLE_STRAFE,
    RO_SKILL_BLITZ_BEAT,
    RO_SKILL_ENVENOM,
    RO_SKILL_SONIC_BLOW,
    RO_SKILL_BACKSTAB,
    RO_SKILL_MAMMONITE,
    RO_SKILL_ADRENALINE_RUSH,
    RO_SKILL_HEAVENS_DRIVE,
    RO_SKILL_ACID_TERROR,
    RO_SKILL_MUSICAL_STRIKE,
    RO_SKILL_THROW_ARROW,
    RO_SKILL_SPIRAL_PIERCE,
    RO_SKILL_NAPALM_VULCAN,
    RO_SKILL_SHARPSHOOTING,
    RO_SKILL_ASSUMPTIO,
    RO_SKILL_CART_TERMINATION,
    RO_SKILL_METEOR_ASSAULT,
    RO_SKILL_SHIELD_CHAIN,
    RO_SKILL_PALM_PUSH_STRIKE,
    RO_SKILL_SOUL_BURN,
    RO_SKILL_RAID,
    RO_SKILL_ACID_DEMONSTRATION,
    RO_SKILL_ARROW_VULCAN,
    RO_SKILL_FLYING_KICK,
    RO_SKILL_SOLAR_HEAT,
    RO_SKILL_ESMA,
    RO_SKILL_THROW_KUNAI,
    RO_SKILL_CRIMSON_FIRE,
    RO_SKILL_DESPERADO,
    RO_SKILL_TRACKING,
    RO_SKILL_METEOR_STORM,
    RO_SKILL_LORD_OF_VERMILION,
    RO_SKILL_FROST_DIVER,
    RO_SKILL_LEX_AETERNA,
    RO_SKILL_GLORIA,
    RO_SKILL_TURN_UNDEAD,
    RO_SKILL_OCCULT_IMPACTION,
    RO_SKILL_FINGER_OFFENSIVE,
    RO_SKILL_BRANDISH_SPEAR,
    RO_SKILL_GRAND_CROSS,
    RO_SKILL_SHIELD_BOOMERANG,
    RO_SKILL_ARROW_SHOWER,
    RO_SKILL_GRIMTOOTH,
    RO_SKILL_STEAL,
    RO_SKILL_HAMMER_FALL,
    RO_SKILL_MAXIMIZE_POWER,
    RO_SKILL_IMPOSITIO_MANUS,
    RO_SKILL_COUNT
} RoSkillId;

const char *ro_skill_name(RoSkillId id);
int  ro_skill_max_level(RoSkillId id);
int  ro_job_can_use_skill(int job_id, RoSkillId id);
RoSkillId ro_job_default_skill(int job_id);
RoSkillId ro_player_active_skill(const RoPlayer *p);
int  ro_skill_level(const RoPlayer *p, RoSkillId id);
int  ro_skill_sp_cost(const RoPlayer *p, RoSkillId id);
int  ro_player_skills(const RoPlayer *p, int *out_ids, int max);
int  ro_player_set_skill(RoWorld *w, RoSkillId id);
int  ro_cast_active_skill(RoWorld *w);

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
#define RO_SAVE_VERSION 10          /* the version ro_save() writes */
#define RO_SAVE_READ_VERSION 11     /* the newest version ro_load() accepts */

/* Version 11 = the version 10 layout plus a trailer after the NPC variables:
 *   u16 chunk_count, then chunk_count x (u16 tag, u32 payload_length, payload)
 * Lengths and counts are checked before use, an unknown tag is skipped and of two
 * chunks with one tag the first wins. See docs/save-migration.md. */
#define RO_SAVE_MAX_CHUNKS 32       /* most chunks in one trailer */
#define RO_SAVE_MAX_CHUNK_LEN 65536u  /* most payload bytes in one chunk */
#define RO_SAVE_EQUIP_CARDS 4       /* v11 CARDS chunk: card slots per item */
#define RO_SAVE_TAG_SKILLS 0x0001u  /* u16 skill_points, u16 active_skill, u16 count, count x (u16 id, u8 level) */
#define RO_SAVE_TAG_CARDS  0x0002u  /* 4 x u16 weapon cards, then 4 x u16 armour cards */
#define RO_SAVE_TAG_PET    0x0003u  /* u16 pet egg, u16 intimacy, u16 hunger */

/* Early-game quest (v10): kill RO_QUEST_PORING_TARGET Porings for the Culvert Guard in Prontera. */
#define RO_QUEST_PORING_TARGET 10

#endif /* RO_CORE_H */
