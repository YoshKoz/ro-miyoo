/* ro-miyoo engine core implementation. */
#include "core.h"
#include "npcvm.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdarg.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>   /* MoveFileExA: replace an existing save */
#endif

/* ro_jobs.c and npcvm.c are their own translation units: build.sh (and tools/hostcheck.sh, tools/devtest.py,
 * tools/test_device_harness.py) link them next to this file. Never #include it here — a target that
 * listed both this file and ro_jobs.c would then define every ro_job_* symbol twice. */

/* ---------------- definitions ---------------- */

/* Built-in monsters, used until ro_db_load succeeds (tests, asset-free playtest map). Stats from rAthena
 * db/pre-re/mob_db.yml @ 1ca3e77009 (Level, Hp, Attack/Attack2, Defense, Agi/Vit/Dex/Luk, BaseExp, WalkSpeed,
 * AttackDelay, Ai 02 = 0x83 / 01 = 0x81); unlisted Str/Agi/Vit/Int default to 1. The drops are this game's
 * placeholder loot, not RO's (the real tables come from mobs.rdb). */
static const RoMonDef MON_BUILTIN[MON_BUILTIN_COUNT] = {
    { 1002, "Poring", "poring", 1, 50, 7, 10, 0, 5, 1, 1, 1, 0, 6, 30, 2, 1, 400, 1872, 1, 10, 12, 0x83,
      1, { { ITEM_POTION, 3000 } }, RO_SIZE_MEDIUM, RO_RACE_PLANT, RO_ELE_WATER, 1 },
    { 1063, "Lunatic", "lunatic", 3, 60, 9, 12, 0, 20, 1, 1, 1, 1, 8, 60, 6, 2, 200, 1456, 1, 10, 12, 0x81,
      1, { { ITEM_POTION, 2000 } }, RO_SIZE_SMALL, RO_RACE_BRUTE, RO_ELE_NEUTRAL, 3 },
    { 1007, "Fabre", "fabre", 2, 63, 8, 11, 0, 0, 1, 2, 4, 1, 7, 5, 3, 2, 400, 1672, 1, 10, 12, 0x81,
      1, { { ITEM_POTION_HIGH, 1500 } }, RO_SIZE_SMALL, RO_RACE_INSECT, RO_ELE_EARTH, 1 },
};

/* Built-in healing, usable, card & equipment items: rAthena db/pre-re/item_db_*.yml @ 1ca3e77009. */
static const RoItemDef ITEM_BUILTIN[] = {
    { ITEM_POTION, "Red Potion", RO_ITEM_HEALING, 45, 65, 0, 0, 50, 70 },
    { ITEM_POTION_ORANGE, "Orange Potion", RO_ITEM_HEALING, 105, 145, 0, 0, 200, 100 },
    { ITEM_POTION_HIGH, "Yellow Potion", RO_ITEM_HEALING, 175, 235, 0, 0, 550, 130 },
    { ITEM_POTION_WHITE, "White Potion", RO_ITEM_HEALING, 325, 405, 0, 0, 1200, 150 },
    { ITEM_BLUE_POTION, "Blue Potion", RO_ITEM_HEALING, 0, 0, 40, 60, 5000, 150 },
    { ITEM_GREEN_POTION, "Green Potion", RO_ITEM_HEALING, 0, 0, 0, 0, 40, 70 },
    { ITEM_RED_HERB, "Red Herb", RO_ITEM_HEALING, 18, 28, 0, 0, 18, 30 },
    { ITEM_YELLOW_HERB, "Yellow Herb", RO_ITEM_HEALING, 38, 58, 0, 0, 40, 50 },
    { ITEM_WHITE_HERB, "White Herb", RO_ITEM_HEALING, 75, 115, 0, 0, 120, 70 },
    { ITEM_BLUE_HERB, "Blue Herb", RO_ITEM_HEALING, 0, 0, 15, 30, 60, 70 },
    { ITEM_HOLY_WATER, "Holy Water", RO_ITEM_USABLE, 0, 0, 0, 0, 20, 30 },
    { ITEM_PANACEA, "Panacea", RO_ITEM_HEALING, 0, 0, 0, 0, 500, 100 },
    { ITEM_ROYAL_JELLY, "Royal Jelly", RO_ITEM_HEALING, 325, 405, 40, 60, 7000, 150 },
    { ITEM_FLY_WING, "Fly Wing", RO_ITEM_USABLE, 0, 0, 0, 0, 60, 50 },
    { ITEM_BUTTERFLY_WING, "Butterfly Wing", RO_ITEM_USABLE, 0, 0, 0, 0, 300, 50 },
    { ITEM_YGGDRASIL_BERRY, "Yggdrasil Berry", RO_ITEM_HEALING, 9999, 9999, 9999, 9999, 5000, 300 },
    { ITEM_YGGDRASIL_SEED, "Yggdrasil Seed", RO_ITEM_HEALING, 4999, 4999, 4999, 4999, 3000, 300 },
    { ITEM_CONCENTRATION_POTION, "Concentration Potion", RO_ITEM_USABLE, 0, 0, 0, 0, 800, 100 },
    { ITEM_AWAKENING_POTION, "Awakening Potion", RO_ITEM_USABLE, 0, 0, 0, 0, 1500, 150 },
    { ITEM_BERSERK_POTION, "Berserk Potion", RO_ITEM_USABLE, 0, 0, 0, 0, 3000, 200 },
    { ITEM_FLAME_HEART, "Flame Heart", RO_ITEM_ETC, 0, 0, 0, 0, 3000, 300 },
    { ITEM_MYSTIC_FROZEN, "Mystic Frozen", RO_ITEM_ETC, 0, 0, 0, 0, 3000, 300 },
    { ITEM_ROUGH_WIND, "Rough Wind", RO_ITEM_ETC, 0, 0, 0, 0, 3000, 300 },
    { ITEM_GREAT_NATURE, "Great Nature", RO_ITEM_ETC, 0, 0, 0, 0, 3000, 300 },
    { ITEM_IRON, "Iron", RO_ITEM_ETC, 0, 0, 0, 0, 100, 50 },
    { ITEM_STEEL, "Steel", RO_ITEM_ETC, 0, 0, 0, 0, 1000, 100 },
    { ITEM_EMPTY_POTION_BOTTLE, "Empty Potion Bottle", RO_ITEM_ETC, 0, 0, 0, 0, 10, 10 },
    { ITEM_MEDICINE_BOWL, "Medicine Bowl", RO_ITEM_ETC, 0, 0, 0, 0, 8, 10 },
    { ITEM_CURSED_WATER, "Cursed Water", RO_ITEM_USABLE, 0, 0, 0, 0, 20, 30 },
    { ITEM_CONV_FIRE, "Fire Converter", RO_ITEM_USABLE, 0, 0, 0, 0, 20, 10 },
    { ITEM_CONV_WATER, "Water Converter", RO_ITEM_USABLE, 0, 0, 0, 0, 20, 10 },
    { ITEM_CONV_EARTH, "Earth Converter", RO_ITEM_USABLE, 0, 0, 0, 0, 20, 10 },
    { ITEM_CONV_WIND, "Wind Converter", RO_ITEM_USABLE, 0, 0, 0, 0, 20, 10 },
    { ITEM_KNIFE, "Knife", RO_ITEM_WEAPON, 0, 0, 0, 0, 50, 400 },
    { ITEM_CUTTER, "Cutter", RO_ITEM_WEAPON, 0, 0, 0, 0, 1250, 500 },
    { ITEM_MAIN_GAUCHE, "Main Gauche", RO_ITEM_WEAPON, 0, 0, 0, 0, 2400, 600 },
    { ITEM_JUR, "Jur", RO_ITEM_WEAPON, 0, 0, 0, 0, 19500, 800 },
    { ITEM_KATAR, "Katar", RO_ITEM_WEAPON, 0, 0, 0, 0, 41000, 1200 },
    { ITEM_JAMADHAR, "Jamadhar", RO_ITEM_WEAPON, 0, 0, 0, 0, 37200, 1500 },
    { ITEM_AXE, "Axe", RO_ITEM_WEAPON, 0, 0, 0, 0, 500, 800 },
    { ITEM_BATTLE_AXE, "Battle Axe", RO_ITEM_WEAPON, 0, 0, 0, 0, 5400, 1500 },
    { ITEM_HAMMER, "Hammer", RO_ITEM_WEAPON, 0, 0, 0, 0, 15500, 2000 },
    { ITEM_BUSTER, "Buster", RO_ITEM_WEAPON, 0, 0, 0, 0, 34000, 2200 },
    { ITEM_TWOHAND_AXE, "Two-Handed Axe", RO_ITEM_WEAPON, 0, 0, 0, 0, 55000, 3000 },
    { ITEM_SWORD, "Sword", RO_ITEM_WEAPON, 0, 0, 0, 0, 100, 500 },
    { ITEM_FALCHION, "Falchion", RO_ITEM_WEAPON, 0, 0, 0, 0, 1500, 600 },
    { ITEM_BLADE, "Blade", RO_ITEM_WEAPON, 0, 0, 0, 0, 2900, 700 },
    { ITEM_KATANA, "Katana", RO_ITEM_WEAPON, 0, 0, 0, 0, 2000, 1000 },
    { ITEM_FLAMBERGE, "Flamberge", RO_ITEM_WEAPON, 0, 0, 0, 0, 60000, 1500 },
    { ITEM_BASTARD_SWORD, "Bastard Sword", RO_ITEM_WEAPON, 0, 0, 0, 0, 22500, 1300 },
    { ITEM_TWOHAND_SWORD, "Two-Hand Sword", RO_ITEM_WEAPON, 0, 0, 0, 0, 60000, 2200 },
    { ITEM_CLAYMORE, "Claymore", RO_ITEM_WEAPON, 0, 0, 0, 0, 74000, 2500 },
    { ITEM_JAVELIN, "Javelin", RO_ITEM_WEAPON, 0, 0, 0, 0, 150, 700 },
    { ITEM_SPEAR, "Spear", RO_ITEM_WEAPON, 0, 0, 0, 0, 1700, 850 },
    { ITEM_PIKE, "Pike", RO_ITEM_WEAPON, 0, 0, 0, 0, 3450, 1000 },
    { ITEM_LANCE, "Lance", RO_ITEM_WEAPON, 0, 0, 0, 0, 60000, 2500 },
    { ITEM_CLUB, "Club", RO_ITEM_WEAPON, 0, 0, 0, 0, 120, 700 },
    { ITEM_MACE, "Mace", RO_ITEM_WEAPON, 0, 0, 0, 0, 1600, 800 },
    { ITEM_FLAIL, "Flail", RO_ITEM_WEAPON, 0, 0, 0, 0, 16000, 900 },
    { ITEM_CHAIN, "Chain", RO_ITEM_WEAPON, 0, 0, 0, 0, 23000, 800 },
    { ITEM_SWORD_MACE, "Sword Mace", RO_ITEM_WEAPON, 0, 0, 0, 0, 50000, 1200 },
    { ITEM_BOOK, "Book", RO_ITEM_WEAPON, 0, 0, 0, 0, 30000, 600 },
    { ITEM_BIBLE, "Bible", RO_ITEM_WEAPON, 0, 0, 0, 0, 60000, 1000 },
    { ITEM_TABLET, "Tablet", RO_ITEM_WEAPON, 0, 0, 0, 0, 51000, 800 },
    { ITEM_ROD, "Rod", RO_ITEM_WEAPON, 0, 0, 0, 0, 50, 400 },
    { ITEM_WAND, "Wand", RO_ITEM_WEAPON, 0, 0, 0, 0, 2500, 400 },
    { ITEM_STAFF, "Staff", RO_ITEM_WEAPON, 0, 0, 0, 0, 9500, 400 },
    { ITEM_ARC_WAND, "Arc Wand", RO_ITEM_WEAPON, 0, 0, 0, 0, 45000, 400 },
    { ITEM_BOW, "Bow", RO_ITEM_WEAPON, 0, 0, 0, 0, 1000, 500 },
    { ITEM_COMPOSITE_BOW, "Composite Bow", RO_ITEM_WEAPON, 0, 0, 0, 0, 2500, 600 },
    { ITEM_GREAT_BOW, "Great Bow", RO_ITEM_WEAPON, 0, 0, 0, 0, 10000, 1000 },
    { ITEM_CROSSBOW, "Crossbow", RO_ITEM_WEAPON, 0, 0, 0, 0, 17000, 900 },
    { ITEM_ARBALEST, "Arbalest", RO_ITEM_WEAPON, 0, 0, 0, 0, 48000, 1000 },
    { ITEM_HUNTER_BOW, "Hunter Bow", RO_ITEM_WEAPON, 0, 0, 0, 0, 64000, 1500 },
    { ITEM_WAGHNAK, "Waghnak", RO_ITEM_WEAPON, 0, 0, 0, 0, 8000, 400 },
    { ITEM_KNUCKLE_DUSTER, "Knuckle Duster", RO_ITEM_WEAPON, 0, 0, 0, 0, 25000, 450 },
    { ITEM_FIST, "Fist", RO_ITEM_WEAPON, 0, 0, 0, 0, 53000, 650 },
    { ITEM_VIOLIN, "Violin", RO_ITEM_WEAPON, 0, 0, 0, 0, 4000, 700 },
    { ITEM_MANDOLIN, "Mandolin", RO_ITEM_WEAPON, 0, 0, 0, 0, 18000, 400 },
    { ITEM_LUTE, "Lute", RO_ITEM_WEAPON, 0, 0, 0, 0, 24500, 500 },
    { ITEM_GUITAR, "Guitar", RO_ITEM_WEAPON, 0, 0, 0, 0, 47000, 900 },
    { ITEM_ROPE, "Rope", RO_ITEM_WEAPON, 0, 0, 0, 0, 2500, 400 },
    { ITEM_WHIP, "Whip", RO_ITEM_WEAPON, 0, 0, 0, 0, 12000, 300 },
    { ITEM_WIRE_WHIP, "Wire Whip", RO_ITEM_WEAPON, 0, 0, 0, 0, 25000, 1000 },
    { ITEM_GUARD, "Guard", RO_ITEM_ARMOR, 0, 0, 0, 0, 500, 300 },
    { ITEM_BUCKLER, "Buckler", RO_ITEM_ARMOR, 0, 0, 0, 0, 14000, 600 },
    { ITEM_SHIELD, "Shield", RO_ITEM_ARMOR, 0, 0, 0, 0, 56000, 1300 },
    { ITEM_HAT, "Hat", RO_ITEM_ARMOR, 0, 0, 0, 0, 1000, 200 },
    { ITEM_CAP, "Cap", RO_ITEM_ARMOR, 0, 0, 0, 0, 12000, 400 },
    { ITEM_HELM, "Helm", RO_ITEM_ARMOR, 0, 0, 0, 0, 44000, 600 },
    { ITEM_COTTON_SHIRT, "Cotton Shirt", RO_ITEM_ARMOR, 0, 0, 0, 0, 10, 100 },
    { ITEM_JACKET, "Jacket", RO_ITEM_ARMOR, 0, 0, 0, 0, 200, 200 },
    { ITEM_ADVENTURER_SUIT, "Adventurer's Suit", RO_ITEM_ARMOR, 0, 0, 0, 0, 1000, 300 },
    { ITEM_MANTLE, "Mantle", RO_ITEM_ARMOR, 0, 0, 0, 0, 10000, 600 },
    { ITEM_COAT, "Coat", RO_ITEM_ARMOR, 0, 0, 0, 0, 22000, 1200 },
    { ITEM_PADDED_ARMOR, "Padded Armor", RO_ITEM_ARMOR, 0, 0, 0, 0, 48000, 2800 },
    { ITEM_CHAIN_MAIL, "Chain Mail", RO_ITEM_ARMOR, 0, 0, 0, 0, 65000, 3300 },
    { ITEM_FULL_PLATE, "Full Plate", RO_ITEM_ARMOR, 0, 0, 0, 0, 80000, 5500 },
    { ITEM_SANDALS, "Sandals", RO_ITEM_ARMOR, 0, 0, 0, 0, 400, 200 },
    { ITEM_SHOES, "Shoes", RO_ITEM_ARMOR, 0, 0, 0, 0, 3500, 400 },
    { ITEM_BOOTS, "Boots", RO_ITEM_ARMOR, 0, 0, 0, 0, 18000, 600 },
    { ITEM_HOOD, "Hood", RO_ITEM_ARMOR, 0, 0, 0, 0, 1000, 200 },
    { ITEM_MUFFLER, "Muffler", RO_ITEM_ARMOR, 0, 0, 0, 0, 5000, 400 },
    { ITEM_MANTEAU, "Manteau", RO_ITEM_ARMOR, 0, 0, 0, 0, 32000, 600 },
    { ITEM_CLIP, "Clip", RO_ITEM_ARMOR, 0, 0, 0, 0, 10000, 100 },
    { ITEM_RING, "Ring", RO_ITEM_ARMOR, 0, 0, 0, 0, 30000, 100 },
    { ITEM_GLOVE, "Glove", RO_ITEM_ARMOR, 0, 0, 0, 0, 30000, 100 },
    { ITEM_NECKLACE, "Necklace", RO_ITEM_ARMOR, 0, 0, 0, 0, 30000, 100 },
    { ITEM_EARRING, "Earring", RO_ITEM_ARMOR, 0, 0, 0, 0, 30000, 100 },
    { ITEM_BROOCH, "Brooch", RO_ITEM_ARMOR, 0, 0, 0, 0, 30000, 100 },
    { ITEM_ROSARY, "Rosary", RO_ITEM_ARMOR, 0, 0, 0, 0, 15000, 100 },
    { ITEM_BELT, "Belt", RO_ITEM_ARMOR, 0, 0, 0, 0, 20000, 1200 },
    { ITEM_PORING_CARD, "Poring Card", RO_ITEM_CARD, 0, 0, 0, 0, 20, 10 },
    { ITEM_FABRE_CARD, "Fabre Card", RO_ITEM_CARD, 0, 0, 0, 0, 20, 10 },
    { ITEM_PUPA_CARD, "Pupa Card", RO_ITEM_CARD, 0, 0, 0, 0, 20, 10 },
    { ITEM_DROPS_CARD, "Drops Card", RO_ITEM_CARD, 0, 0, 0, 0, 20, 10 },
    { ITEM_LUNATIC_CARD, "Lunatic Card", RO_ITEM_CARD, 0, 0, 0, 0, 20, 10 },
    { ITEM_WILLOW_CARD, "Willow Card", RO_ITEM_CARD, 0, 0, 0, 0, 20, 10 },
    { ITEM_PICKY_CARD, "Picky Card", RO_ITEM_CARD, 0, 0, 0, 0, 20, 10 },
    { ITEM_ROCKER_CARD, "Rocker Card", RO_ITEM_CARD, 0, 0, 0, 0, 20, 10 },
    { ITEM_SPORE_CARD, "Spore Card", RO_ITEM_CARD, 0, 0, 0, 0, 20, 10 },
    { ITEM_THIEF_BUG_CARD, "Thief Bug Card", RO_ITEM_CARD, 0, 0, 0, 0, 20, 10 },
    { ITEM_ANDRE_CARD, "Andre Card", RO_ITEM_CARD, 0, 0, 0, 0, 20, 10 },
    { ITEM_HYDRA_CARD, "Hydra Card", RO_ITEM_CARD, 0, 0, 0, 0, 20, 10 },
    { ITEM_MANDRAGORA_CARD, "Mandragora Card", RO_ITEM_CARD, 0, 0, 0, 0, 20, 10 },
    { ITEM_VADON_CARD, "Vadon Card", RO_ITEM_CARD, 0, 0, 0, 0, 20, 10 },
    { ITEM_DRAINLIAR_CARD, "Drainliar Card", RO_ITEM_CARD, 0, 0, 0, 0, 20, 10 },
    { ITEM_KAHO_CARD, "Kaho Card", RO_ITEM_CARD, 0, 0, 0, 0, 20, 10 },
    { ITEM_SKEL_WORKER_CARD, "Skeleton Worker Card", RO_ITEM_CARD, 0, 0, 0, 0, 20, 10 },
    { ITEM_DESERT_WOLF_CARD, "Desert Wolf Card", RO_ITEM_CARD, 0, 0, 0, 0, 20, 10 },
    { ITEM_PECO_PECO_CARD, "Peco Peco Card", RO_ITEM_CARD, 0, 0, 0, 0, 20, 10 },
    { ITEM_MINOROUS_CARD, "Minorous Card", RO_ITEM_CARD, 0, 0, 0, 0, 20, 10 },
    /* Pre-renewal Pet Food, Taming Items & Pet Eggs (#166) */
    { ITEM_APPLE_JUICE, "Apple Juice", RO_ITEM_HEALING, 25, 35, 0, 0, 20, 40 },
    { ITEM_CARROT_JUICE, "Carrot Juice", RO_ITEM_HEALING, 25, 35, 0, 0, 20, 40 },
    { ITEM_PET_FOOD, "Pet Food", RO_ITEM_USABLE, 0, 0, 0, 0, 1000, 10 },
    { ITEM_UNRIPE_APPLE, "Unripe Apple", RO_ITEM_USABLE, 0, 0, 0, 0, 1000, 50 },
    { ITEM_ORANGE_JUICE, "Orange Juice", RO_ITEM_USABLE, 0, 0, 0, 0, 1500, 50 },
    { ITEM_RAINBOW_CARROT, "Rainbow Carrot", RO_ITEM_USABLE, 0, 0, 0, 0, 1500, 50 },
    { ITEM_EARTHWORM_THE_DUDE, "Earthworm the Dude", RO_ITEM_USABLE, 0, 0, 0, 0, 1500, 50 },
    { ITEM_ROTTEN_FISH, "Rotten Fish", RO_ITEM_USABLE, 0, 0, 0, 0, 1500, 50 },
    { ITEM_SWEET_MILK, "Sweet Milk", RO_ITEM_USABLE, 0, 0, 0, 0, 2000, 50 },
    { ITEM_WELL_BAKED_COOKIE, "Well-Baked Cookie", RO_ITEM_USABLE, 0, 0, 0, 0, 2000, 50 },
    { ITEM_ARMLET_OF_OBEDIENCE, "Armlet of Obedience", RO_ITEM_USABLE, 0, 0, 0, 0, 3000, 50 },
    { ITEM_PORING_EGG, "Poring Egg", RO_ITEM_USABLE, 0, 0, 0, 0, 20, 10 },
    { ITEM_DROPS_EGG, "Drops Egg", RO_ITEM_USABLE, 0, 0, 0, 0, 20, 10 },
    { ITEM_CHONCHON_EGG, "Chonchon Egg", RO_ITEM_USABLE, 0, 0, 0, 0, 20, 10 },
    { ITEM_LUNATIC_EGG, "Lunatic Egg", RO_ITEM_USABLE, 0, 0, 0, 0, 20, 10 },
    { ITEM_PICKY_EGG, "Picky Egg", RO_ITEM_USABLE, 0, 0, 0, 0, 20, 10 },
    { ITEM_SAVAGE_BABE_EGG, "Savage Babe Egg", RO_ITEM_USABLE, 0, 0, 0, 0, 20, 10 },
    { ITEM_DESERT_WOLF_EGG, "Desert Wolf Egg", RO_ITEM_USABLE, 0, 0, 0, 0, 20, 10 },
    { ITEM_ISIS_EGG, "Isis Egg", RO_ITEM_USABLE, 0, 0, 0, 0, 20, 10 },
};
static const RoItemDef ITEM_UNKNOWN = { 0, "Unknown Item", RO_ITEM_OTHER, 0, 0, 0, 0, 0, 0 };

/* Pre-renewal pet table (rAthena db/pre-re/pet_db.yml, #166). */
typedef struct {
    int mob_id, tame_item, egg_item, food_item, base_rate;
    const char *name;
    int str, agi, vit, intel, dex, luk;
    int max_hp, max_sp, atk, matk_pct, hit, flee, cri;
} RoPetSpec;

static const RoPetSpec PET_SPECS[] = {
    { 1002, ITEM_UNRIPE_APPLE,       ITEM_PORING_EGG,      ITEM_APPLE_JUICE,  45, "Poring",           0,0,0,0,0,2,  0,  0, 0, 0, 0, 0, 10 },
    { 1113, ITEM_ORANGE_JUICE,       ITEM_DROPS_EGG,       ITEM_YELLOW_HERB,  40, "Drops",            0,0,0,0,0,0,  0,  0, 3, 0, 3, 0,  0 },
    { 1063, ITEM_RAINBOW_CARROT,     ITEM_LUNATIC_EGG,     ITEM_CARROT_JUICE, 40, "Lunatic",          0,0,0,0,0,0,  0,  0, 2, 0, 0, 0, 20 },
    { 1011, ITEM_ROTTEN_FISH,        ITEM_CHONCHON_EGG,    ITEM_PET_FOOD,     35, "Chonchon",         0,1,0,0,0,0,  0,  0, 0, 0, 0, 2,  0 },
    { 1049, ITEM_EARTHWORM_THE_DUDE, ITEM_PICKY_EGG,       ITEM_RED_HERB,     40, "Picky",            1,0,0,0,0,0,  0,  0, 5, 0, 0, 0,  0 },
    { 1167, ITEM_SWEET_MILK,         ITEM_SAVAGE_BABE_EGG, ITEM_PET_FOOD,     35, "Savage Babe",      0,0,1,0,0,0, 50,  0, 0, 0, 0, 0,  0 },
    { 1107, ITEM_WELL_BAKED_COOKIE,  ITEM_DESERT_WOLF_EGG, ITEM_PET_FOOD,     30, "Desert Wolf Baby", 0,0,0,1,0,0,  0, 50, 0, 0, 0, 0,  0 },
    { 1029, ITEM_ARMLET_OF_OBEDIENCE,ITEM_ISIS_EGG,        ITEM_PET_FOOD,     25, "Isis",             0,0,0,1,0,0,  0,  0, 0, 3, 0, 0,  0 },
};

static const RoPetSpec *find_pet_by_egg(int egg_id) {
    for (size_t i = 0; i < sizeof PET_SPECS / sizeof PET_SPECS[0]; i++)
        if (PET_SPECS[i].egg_item == egg_id) return &PET_SPECS[i];
    return NULL;
}

static const RoPetSpec *find_pet_by_tame(int tame_id) {
    for (size_t i = 0; i < sizeof PET_SPECS / sizeof PET_SPECS[0]; i++)
        if (PET_SPECS[i].tame_item == tame_id) return &PET_SPECS[i];
    return NULL;
}

/* Pre-renewal equipment table (rAthena db/pre-re/item_db_equip.yml & size_fix.yml @ 1ca3e77009).
 * job_mask bit j = (UINT64_C(1) << RO_JOB_*) covering all 39 pre-renewal classes. */
#define JB(j) (UINT64_C(1) << (j))
#define JM_NOV (JB(RO_JOB_NOVICE) | JB(RO_JOB_SUPERNOVICE))
#define JM_SWO JB(RO_JOB_SWORDMAN)
#define JM_MAG (JB(RO_JOB_MAGE) | JB(RO_JOB_WIZARD) | JB(RO_JOB_SAGE) | JB(RO_JOB_HIGH_WIZARD) | JB(RO_JOB_PROFESSOR))
#define JM_ARC (JB(RO_JOB_ARCHER) | JB(RO_JOB_HUNTER) | JB(RO_JOB_BARD) | JB(RO_JOB_DANCER) | \
                JB(RO_JOB_SNIPER) | JB(RO_JOB_CLOWN) | JB(RO_JOB_GYPSY))
#define JM_ACO (JB(RO_JOB_ACOLYTE) | JB(RO_JOB_PRIEST) | JB(RO_JOB_MONK) | JB(RO_JOB_HIGH_PRIEST) | JB(RO_JOB_CHAMPION))
#define JM_MER (JB(RO_JOB_MERCHANT) | JB(RO_JOB_BLACKSMITH) | JB(RO_JOB_ALCHEMIST) | \
                JB(RO_JOB_WHITESMITH) | JB(RO_JOB_CREATOR))
#define JM_THI (JB(RO_JOB_THIEF) | JB(RO_JOB_ASSASSIN) | JB(RO_JOB_ROGUE) | \
                JB(RO_JOB_ASSASSIN_CROSS) | JB(RO_JOB_STALKER))
#define JM_KNI (JB(RO_JOB_KNIGHT) | JB(RO_JOB_CRUSADER) | JB(RO_JOB_LORD_KNIGHT) | JB(RO_JOB_PALADIN))
#define JM_EXP (JB(RO_JOB_TAEKWON) | JB(RO_JOB_STAR_GLADIATOR) | JB(RO_JOB_SOUL_LINKER) | \
                JB(RO_JOB_NINJA) | JB(RO_JOB_GUNSLINGER))
#define JM_ASS (JB(RO_JOB_ASSASSIN) | JB(RO_JOB_ASSASSIN_CROSS))
#define JM_HUN (JB(RO_JOB_HUNTER) | JB(RO_JOB_SNIPER))
#define JM_MNK (JB(RO_JOB_PRIEST) | JB(RO_JOB_MONK) | JB(RO_JOB_HIGH_PRIEST) | JB(RO_JOB_CHAMPION))
#define JM_MNK_ONLY (JB(RO_JOB_MONK) | JB(RO_JOB_CHAMPION))
#define JM_BOOK (JB(RO_JOB_PRIEST) | JB(RO_JOB_SAGE) | JB(RO_JOB_HIGH_PRIEST) | \
                 JB(RO_JOB_PROFESSOR) | JB(RO_JOB_STAR_GLADIATOR))
#define JM_BRD (JB(RO_JOB_BARD) | JB(RO_JOB_CLOWN))
#define JM_DNC (JB(RO_JOB_DANCER) | JB(RO_JOB_GYPSY))
#define JM_ALL (JM_NOV | JM_SWO | JM_MAG | JM_ARC | JM_ACO | JM_MER | JM_THI | JM_KNI | JM_EXP)
#define JM_NONOV (JM_ALL & ~JB(RO_JOB_NOVICE))
#define JM_DAGGER (JM_NOV | JM_SWO | JM_MAG | JM_ARC | JM_MER | JM_THI | JM_KNI | JB(RO_JOB_NINJA) | JB(RO_JOB_SOUL_LINKER))
#define JM_1HSWORD (JM_NOV | JM_SWO | JM_MER | JM_THI | JM_KNI)
#define JM_SWO_KNI (JM_SWO | JM_KNI)
#define JM_HEAVY (JM_SWO | JM_MER | JM_THI | JM_KNI | JM_ACO)
#define JM_MACE (JM_NOV | JM_SWO | JM_ACO | JM_MER | JM_KNI)
#define JM_AXE (JM_NOV | JM_SWO | JM_MER | JM_KNI)

enum {
    WC_NONE = 0,
    WC_DAGGER = 1,
    WC_1HSWORD = 2,
    WC_2HSWORD = 3,
    WC_1HSPEAR = 4,
    WC_2HSPEAR = 5,
    WC_AXE = 6,
    WC_ROD = 7,
    WC_BOW = 8,
    WC_KATAR = 9,
    WC_MACE = 10,
    WC_BOOK = 11,
    WC_KNUCKLE = 12,
    WC_INSTRUMENT = 13,
    WC_WHIP = 14,
    WC_COUNT = 15
};

typedef struct {
    uint16_t id;
    uint8_t kind;        /* RO_ITEM_WEAPON or RO_ITEM_ARMOR */
    uint8_t slot;        /* RO_EQUIP_WEAPON .. RO_EQUIP_ACC */
    uint8_t wlv;         /* WeaponLevel 1..4 (0 for armors) */
    uint8_t two_handed;  /* 1 for 2H weapons (incompatible with shields) */
    uint8_t wclass;      /* WC_* weapon class for pre-renewal size modifiers */
    uint16_t val;        /* Attack for weapons, Defense for armors */
    uint64_t job_mask;   /* bitmask of allowed RoJobId (0..38) */
} RoEquipSpec;

static const RoEquipSpec EQUIP_SPECS[] = {
    /* Daggers (1H) */
    { 1201, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 1, 0, WC_DAGGER,  17, JM_DAGGER },  /* Knife */
    { 1202, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 1, 0, WC_DAGGER,  17, JM_DAGGER },  /* Knife [4] */
    { 1204, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 1, 0, WC_DAGGER,  30, JM_DAGGER },  /* Cutter */
    { 1207, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 1, 0, WC_DAGGER,  43, JM_DAGGER },  /* Main Gauche */
    { 1245, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 0, WC_DAGGER,  70, JM_THI },     /* Cinquedea */
    /* Katars (Assassin 2H, WP-A32) */
    { 1250, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 2, 1, WC_KATAR,   90, JM_ASS },     /* Jur */
    { 1252, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 1, WC_KATAR,  125, JM_ASS },     /* Katar */
    { 1254, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 1, WC_KATAR,  165, JM_ASS },     /* Jamadhar */
    /* 1H Swords */
    { 1101, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 1, 0, WC_1HSWORD,  25, JM_1HSWORD }, /* Sword */
    { 1104, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 1, 0, WC_1HSWORD,  39, JM_1HSWORD }, /* Falchion */
    { 1107, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 1, 0, WC_1HSWORD,  53, JM_1HSWORD }, /* Blade */
    { 1110, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 2, 0, WC_1HSWORD,  70, JM_1HSWORD }, /* Rapier */
    { 1113, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 2, 0, WC_1HSWORD,  85, JM_1HSWORD }, /* Scimitar */
    { 1119, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 0, WC_1HSWORD, 130, JM_1HSWORD }, /* Tsurugi */
    { 1122, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 2, 0, WC_1HSWORD, 100, JM_1HSWORD }, /* Ring Pommel Saber */
    { 1123, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 0, WC_1HSWORD, 120, JM_1HSWORD }, /* Haedonggum */
    { 1126, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 0, WC_1HSWORD, 115, JM_1HSWORD }, /* Saber */
    { 1129, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 0, WC_1HSWORD, 150, JM_KNI },     /* Flamberge (Knight/Crusader) */
    { 1146, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 0, WC_1HSWORD, 100, JM_1HSWORD }, /* Town Sword */
    /* 2H Swords */
    { 1116, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 1, 1, WC_2HSWORD,  60, JM_SWO_KNI }, /* Katana */
    { 1151, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 2, 1, WC_2HSWORD,  90, JM_SWO_KNI }, /* Slayer */
    { 1154, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 2, 1, WC_2HSWORD, 115, JM_SWO_KNI }, /* Bastard Sword */
    { 1157, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 1, WC_2HSWORD, 140, JM_SWO_KNI }, /* Broad Sword */
    { 1160, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 1, WC_2HSWORD, 160, JM_SWO_KNI }, /* Two-Hand Sword */
    { 1163, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 1, WC_2HSWORD, 180, JM_KNI },     /* Claymore (Knight/Crusader) */
    /* Spears (1H & 2H) */
    { 1401, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 1, 0, WC_1HSPEAR,  28, JM_SWO_KNI }, /* Javelin */
    { 1404, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 1, 0, WC_1HSPEAR,  44, JM_SWO_KNI }, /* Spear */
    { 1407, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 1, 0, WC_1HSPEAR,  60, JM_SWO_KNI }, /* Pike */
    { 1410, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 1, WC_2HSPEAR, 185, JM_SWO_KNI }, /* Lance (2H) */
    { 1451, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 2, 1, WC_2HSPEAR,  84, JM_SWO_KNI }, /* Guisarme */
    { 1454, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 2, 1, WC_2HSPEAR, 104, JM_SWO_KNI }, /* Glaive */
    { 1457, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 2, 1, WC_2HSPEAR, 124, JM_SWO_KNI }, /* Partizan */
    { 1460, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 1, WC_2HSPEAR, 150, JM_SWO_KNI }, /* Trident */
    { 1463, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 1, WC_2HSPEAR, 165, JM_SWO_KNI }, /* Halberd */
    /* Axes (1H & 2H, WP-A34) */
    { 1301, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 1, 0, WC_AXE,      38, JM_AXE },     /* Axe */
    { 1351, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 1, 1, WC_AXE,      80, JM_AXE },     /* Battle Axe (2H) */
    { 1354, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 2, 1, WC_AXE,     120, JM_AXE },     /* Hammer (2H) */
    { 1357, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 1, WC_AXE,     155, JM_AXE },     /* Buster (2H) */
    { 1360, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 1, WC_AXE,     185, JM_AXE },     /* Two-Handed Axe (2H) */
    /* Maces (WP-A32) */
    { 1501, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 1, 0, WC_MACE,     23, JM_MACE },    /* Club */
    { 1504, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 1, 0, WC_MACE,     37, JM_MACE },    /* Mace */
    { 1507, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 2, 0, WC_MACE,     69, JM_MACE },    /* Flail */
    { 1510, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 2, 0, WC_MACE,     84, JM_MACE },    /* Chain */
    { 1516, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 0, WC_MACE,    130, JM_MACE },    /* Sword Mace */
    /* Books (Priest/Sage, WP-A33) */
    { 1550, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 2, 0, WC_BOOK,     85, JM_BOOK },    /* Book */
    { 1551, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 0, WC_BOOK,    115, JM_BOOK },    /* Bible */
    { 1552, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 0, WC_BOOK,    125, JM_BOOK },    /* Tablet */
    /* Rods & Staves (+15% MATK, WP-A33) */
    { 1601, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 1, 0, WC_ROD,      15, JM_NOV | JM_MAG | JM_ACO }, /* Rod */
    { 1602, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 1, 0, WC_ROD,      15, JM_NOV | JM_MAG | JM_ACO }, /* Rod [4] */
    { 1604, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 2, 0, WC_ROD,      25, JM_NOV | JM_MAG | JM_ACO }, /* Wand */
    { 1607, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 2, 0, WC_ROD,      40, JM_NOV | JM_MAG | JM_ACO }, /* Staff */
    { 1610, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 0, WC_ROD,      60, JM_MAG | JM_ACO },          /* Arc Wand */
    /* Bows (2H, WP-A33) */
    { 1701, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 1, 1, WC_BOW,      15, JM_ARC | JM_THI },          /* Bow */
    { 1704, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 1, 1, WC_BOW,      29, JM_ARC | JM_THI },          /* Composite Bow */
    { 1707, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 2, 1, WC_BOW,      50, JM_ARC | JM_THI },          /* Great Bow */
    { 1710, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 2, 1, WC_BOW,      65, JM_ARC | JM_THI },          /* Crossbow */
    { 1713, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 1, WC_BOW,      90, JM_ARC | JM_THI },          /* Arbalest */
    { 1718, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 1, WC_BOW,     125, JM_HUN },    /* Hunter Bow */
    /* Knuckles (Priest/Monk, WP-A32) */
    { 1801, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 1, 0, WC_KNUCKLE,  30, JM_MNK },     /* Waghnak */
    { 1803, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 2, 0, WC_KNUCKLE,  50, JM_MNK },     /* Knuckle Duster */
    { 1807, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 0, WC_KNUCKLE, 115, JM_MNK_ONLY }, /* Fist */
    /* Instruments (Bard, WP-A34) & Whips (Dancer, WP-A34) */
    { 1901, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 1, 0, WC_INSTRUMENT,  50, JM_BRD },  /* Violin */
    { 1903, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 2, 0, WC_INSTRUMENT,  70, JM_BRD },  /* Mandolin */
    { 1905, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 2, 0, WC_INSTRUMENT,  85, JM_BRD },  /* Lute */
    { 1907, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 3, 0, WC_INSTRUMENT, 102, JM_BRD },  /* Guitar */
    { 1950, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 1, 0, WC_WHIP,        45, JM_DNC },  /* Rope */
    { 1952, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 2, 0, WC_WHIP,        65, JM_DNC },  /* Whip */
    { 1954, RO_ITEM_WEAPON, RO_EQUIP_WEAPON, 2, 0, WC_WHIP,        80, JM_DNC },  /* Wire Whip */
    /* Shields */
    { 2101, RO_ITEM_ARMOR,  RO_EQUIP_SHIELD,  0, 0, WC_NONE,  3, JM_ALL },     /* Guard */
    { 2102, RO_ITEM_ARMOR,  RO_EQUIP_SHIELD,  0, 0, WC_NONE,  3, JM_ALL },     /* Guard [1] */
    { 2103, RO_ITEM_ARMOR,  RO_EQUIP_SHIELD,  0, 0, WC_NONE,  4, JM_HEAVY },   /* Buckler */
    { 2105, RO_ITEM_ARMOR,  RO_EQUIP_SHIELD,  0, 0, WC_NONE,  6, JM_SWO_KNI }, /* Shield */
    /* Headgear */
    { 2206, RO_ITEM_ARMOR,  RO_EQUIP_HEAD,    0, 0, WC_NONE,  0, JM_ALL },     /* Wedding Veil */
    { 2220, RO_ITEM_ARMOR,  RO_EQUIP_HEAD,    0, 0, WC_NONE,  2, JM_ALL },     /* Hat */
    { 2226, RO_ITEM_ARMOR,  RO_EQUIP_HEAD,    0, 0, WC_NONE,  4, JM_NONOV },   /* Cap */
    { 2228, RO_ITEM_ARMOR,  RO_EQUIP_HEAD,    0, 0, WC_NONE,  6, JM_SWO_KNI }, /* Helm */
    { 2239, RO_ITEM_ARMOR,  RO_EQUIP_HEAD,    0, 0, WC_NONE,  0, JM_ALL },     /* Monocle */
    { 2262, RO_ITEM_ARMOR,  RO_EQUIP_HEAD,    0, 0, WC_NONE,  0, JM_ALL },     /* Clown Nose */
    /* Body Armors */
    { 2301, RO_ITEM_ARMOR,  RO_EQUIP_ARMOR,   0, 0, WC_NONE,  1, JM_ALL },     /* Cotton Shirt */
    { 2303, RO_ITEM_ARMOR,  RO_EQUIP_ARMOR,   0, 0, WC_NONE,  2, JM_ALL },     /* Jacket */
    { 2305, RO_ITEM_ARMOR,  RO_EQUIP_ARMOR,   0, 0, WC_NONE,  3, JM_ALL },     /* Adventurer's Suit */
    { 2307, RO_ITEM_ARMOR,  RO_EQUIP_ARMOR,   0, 0, WC_NONE,  4, JM_NONOV },   /* Mantle */
    { 2309, RO_ITEM_ARMOR,  RO_EQUIP_ARMOR,   0, 0, WC_NONE,  5, JM_NONOV },   /* Coat */
    { 2312, RO_ITEM_ARMOR,  RO_EQUIP_ARMOR,   0, 0, WC_NONE,  6, JM_HEAVY },   /* Padded Armor */
    { 2314, RO_ITEM_ARMOR,  RO_EQUIP_ARMOR,   0, 0, WC_NONE,  8, JM_HEAVY },   /* Chain Mail */
    { 2316, RO_ITEM_ARMOR,  RO_EQUIP_ARMOR,   0, 0, WC_NONE, 10, JM_KNI },     /* Full Plate */
    { 2328, RO_ITEM_ARMOR,  RO_EQUIP_ARMOR,   0, 0, WC_NONE,  4, JM_SWO_KNI | JM_MER }, /* Wooden Mail */
    { 2338, RO_ITEM_ARMOR,  RO_EQUIP_ARMOR,   0, 0, WC_NONE,  0, JM_ALL },     /* Wedding Dress */
    /* Footgear */
    { 2401, RO_ITEM_ARMOR,  RO_EQUIP_FOOT,    0, 0, WC_NONE,  1, JM_ALL },     /* Sandals */
    { 2403, RO_ITEM_ARMOR,  RO_EQUIP_FOOT,    0, 0, WC_NONE,  2, JM_NONOV },   /* Shoes */
    { 2405, RO_ITEM_ARMOR,  RO_EQUIP_FOOT,    0, 0, WC_NONE,  4, JM_SWO_KNI | JM_MER | JM_THI | JM_ARC }, /* Boots */
    /* Garments */
    { 2501, RO_ITEM_ARMOR,  RO_EQUIP_GARMENT, 0, 0, WC_NONE,  1, JM_ALL },     /* Hood */
    { 2503, RO_ITEM_ARMOR,  RO_EQUIP_GARMENT, 0, 0, WC_NONE,  2, JM_NONOV },   /* Muffler */
    { 2505, RO_ITEM_ARMOR,  RO_EQUIP_GARMENT, 0, 0, WC_NONE,  4, JM_HEAVY },   /* Manteau */
    /* Accessories (WP-A35) */
    { 2607, RO_ITEM_ARMOR,  RO_EQUIP_ACC,     0, 0, WC_NONE,  0, JM_ALL },     /* Clip (+10 MaxSP) */
    { 2621, RO_ITEM_ARMOR,  RO_EQUIP_ACC,     0, 0, WC_NONE,  0, JM_NONOV },   /* Ring (+2 STR) */
    { 2622, RO_ITEM_ARMOR,  RO_EQUIP_ACC,     0, 0, WC_NONE,  0, JM_NONOV },   /* Glove (+2 DEX) */
    { 2623, RO_ITEM_ARMOR,  RO_EQUIP_ACC,     0, 0, WC_NONE,  0, JM_NONOV },   /* Necklace (+2 VIT) */
    { 2624, RO_ITEM_ARMOR,  RO_EQUIP_ACC,     0, 0, WC_NONE,  0, JM_NONOV },   /* Earring (+2 INT) */
    { 2625, RO_ITEM_ARMOR,  RO_EQUIP_ACC,     0, 0, WC_NONE,  0, JM_NONOV },   /* Brooch (+2 AGI) */
    { 2626, RO_ITEM_ARMOR,  RO_EQUIP_ACC,     0, 0, WC_NONE,  0, JM_NONOV },   /* Rosary (+2 LUK) */
    { 2627, RO_ITEM_ARMOR,  RO_EQUIP_ACC,     0, 0, WC_NONE,  0, JM_NONOV },   /* Belt */
    { 2628, RO_ITEM_ARMOR,  RO_EQUIP_ACC,     0, 0, WC_NONE,  0, JM_NOV },     /* Novice Armlet */
};

static const RoEquipSpec *find_equip_spec(int id) {
    for (size_t i = 0; i < sizeof EQUIP_SPECS / sizeof EQUIP_SPECS[0]; i++)
        if ((int)EQUIP_SPECS[i].id == id) return &EQUIP_SPECS[i];
    return NULL;
}

static RoMonDef g_mon[RO_MAX_MOB_DEFS];
static int16_t g_mon_lut[65536];           /* mob_id -> index in g_mon, or -1 */
static int g_nmon = -1;                    /* -1 = built-in tables */
/* Parallel compact O(1) RIT2 extension table (AG-OM-01: 8192 x 48 B = 384 KB;
 * combined with g_item[8192] = 768 KB < 1 MB RAM budget). */
typedef struct {
    uint64_t job_mask;             /* allowed RoJobId bitmask (0..38) */
    uint16_t view_id;              /* rAthena View sprite ID */
    int16_t atk_def;               /* Weapon Attack, Armor Defense, or Card ATK bonus */
    int16_t flat_atk, flat_matk;   /* flat ATK / MATK bonus from scripts */
    int16_t b_hp, b_sp;            /* flat MaxHP / MaxSP bonus */
    uint8_t flags;                 /* RO_IFLAG_* */
    uint8_t equip_slot;            /* RO_EQUIP_NONE .. RO_EQUIP_ACC */
    uint8_t weapon_lv;             /* WeaponLevel 0..4 */
    uint8_t weapon_class;          /* WC_NONE .. WC_WHIP */
    uint8_t slots;                 /* card slots 0..4 */
    uint8_t matk_pct;              /* MATK % bonus */
    int8_t b_str, b_agi, b_vit, b_int, b_dex, b_luk;
    int8_t b_hp_pct, b_sp_pct;
    int8_t b_hit, b_flee, b_cri, b_def, b_mdef;
    int8_t card_race, card_ele, card_size; /* -1 = none */
    int8_t card_bonus_pct;
} RoItemExt;

static RoItemDef g_item[RO_MAX_ITEM_DEFS];
static RoItemExt *g_item_ext;
static int16_t g_item_lut[65536];          /* item_id -> index in g_item, or -1 */
static int g_nitem = -1;
static int g_item_db_ver = 0;

void ro_db_reset(void) {
    free(g_item_ext);
    g_item_ext = NULL;
    g_nmon = -1;
    g_nitem = -1;
    g_item_db_ver = 0;
}
int ro_item_db_version(void) { return g_item_db_ver; }

static const RoItemExt *find_item_ext(int id) {
    if (!g_item_ext || id <= 0 || id > 65535) return NULL;
    int idx = (int)g_item_lut[id];
    if (idx < 0 || g_item_ext[idx].flags == 0) return NULL;
    return &g_item_ext[idx];
}

/* Prefer the established card rules for the legacy IDs. */
static int is_legacy_weapon_card(int card_id) {
    return card_id == ITEM_FABRE_CARD || card_id == ITEM_DROPS_CARD || card_id == ITEM_LUNATIC_CARD ||
           card_id == ITEM_ANDRE_CARD || card_id == ITEM_HYDRA_CARD || card_id == ITEM_MANDRAGORA_CARD ||
           card_id == ITEM_VADON_CARD || card_id == ITEM_DRAINLIAR_CARD || card_id == ITEM_KAHO_CARD ||
           card_id == ITEM_SKEL_WORKER_CARD || card_id == ITEM_DESERT_WOLF_CARD || card_id == ITEM_MINOROUS_CARD;
}

static int is_legacy_armor_card(int card_id) {
    return card_id == ITEM_PORING_CARD || card_id == ITEM_PUPA_CARD || card_id == ITEM_WILLOW_CARD ||
           card_id == ITEM_PICKY_CARD || card_id == ITEM_ROCKER_CARD || card_id == ITEM_SPORE_CARD ||
           card_id == ITEM_THIEF_BUG_CARD || card_id == ITEM_PECO_PECO_CARD;
}

static const RoItemExt *find_additional_card(int id) {
    if (is_legacy_weapon_card(id) || is_legacy_armor_card(id)) return NULL;
    const RoItemExt *ext = find_item_ext(id);
    return ext && (ext->flags & RO_IFLAG_CARD) ? ext : NULL;
}

int ro_mon_count(void) { return g_nmon < 0 ? MON_BUILTIN_COUNT : g_nmon; }

const RoMonDef *ro_mon_def(int type) {
    const RoMonDef *t = g_nmon < 0 ? MON_BUILTIN : g_mon;
    return (type >= 0 && type < ro_mon_count()) ? &t[type] : &t[0];
}

int ro_mon_index(int mob_id) {
    if (mob_id <= 0 || mob_id > 65535) return -1;
    if (g_nmon >= 0) return (int)g_mon_lut[mob_id];
    for (int i = 0; i < MON_BUILTIN_COUNT; i++)
        if (MON_BUILTIN[i].id == mob_id) return i;
    return -1;
}

const RoItemDef *ro_item_def(int id) {
    if (id <= 0 || id > 65535) return &ITEM_UNKNOWN;
    if (g_nitem >= 0) {
        int idx = (int)g_item_lut[id];
        return idx >= 0 ? &g_item[idx] : &ITEM_UNKNOWN;
    }
    int n = (int)(sizeof ITEM_BUILTIN / sizeof ITEM_BUILTIN[0]);
    for (int i = 0; i < n; i++)
        if (ITEM_BUILTIN[i].id == id) return &ITEM_BUILTIN[i];
    return &ITEM_UNKNOWN;
}

int ro_item_known(int id) { return id > 0 && ro_item_def(id) != &ITEM_UNKNOWN; }

int ro_item_weapon_class(int id) {
    const RoItemExt *ext = find_item_ext(id);
    if (ext && (ext->flags & RO_IFLAG_EQUIP)) return (int)ext->weapon_class;
    const RoEquipSpec *es = find_equip_spec(id);
    return es ? (int)es->wclass : WC_NONE;
}

int ro_item_view_id(int id) {
    const RoItemExt *ext = find_item_ext(id);
    if (ext && (ext->flags & RO_IFLAG_EQUIP)) return (int)ext->view_id;
    return 0;
}

int ro_item_slots(int id) {
    const RoItemExt *ext = find_item_ext(id);
    if (ext && (ext->flags & RO_IFLAG_EQUIP)) return (int)ext->slots;
    return 0;
}

int ro_item_weapon_atk(int id) {
    const RoItemDef *d = ro_item_def(id);
    const RoItemExt *ext = find_item_ext(id);
    if (ext && (ext->flags & RO_IFLAG_EQUIP) && d->type == RO_ITEM_WEAPON)
        return ext->atk_def > 0 ? (int)ext->atk_def : 0;
    const RoEquipSpec *es = find_equip_spec(id);
    if (es && es->kind == RO_ITEM_WEAPON) return (int)es->val;
    if (d->type == RO_ITEM_WEAPON) return RO_WEAPON_ATK;   /* un-specced weapon: the pre-v5 constant */
    return 0;
}

int ro_item_weapon_lv(int id) {
    if (id <= 0) return RO_WEAPON_LEVEL;
    const RoItemDef *d = ro_item_def(id);
    const RoItemExt *ext = find_item_ext(id);
    if (ext && (ext->flags & RO_IFLAG_EQUIP) && d->type == RO_ITEM_WEAPON && ext->weapon_lv >= 1)
        return (int)ext->weapon_lv;
    const RoEquipSpec *es = find_equip_spec(id);
    if (es && es->kind == RO_ITEM_WEAPON && es->wlv >= 1) return (int)es->wlv;
    return RO_WEAPON_LEVEL;
}

int ro_item_weapon_matk_pct(int id) {
    const RoItemDef *d = ro_item_def(id);
    const RoItemExt *ext = find_item_ext(id);
    if (ext && (ext->flags & RO_IFLAG_EQUIP) && d->type == RO_ITEM_WEAPON) {
        if (ext->matk_pct > 0) return (int)ext->matk_pct;
        return ext->weapon_class == WC_ROD ? 15 : 0;
    }
    const RoEquipSpec *es = find_equip_spec(id);
    return (es && es->kind == RO_ITEM_WEAPON && es->wclass == WC_ROD) ? 15 : 0;
}

int ro_item_armor_def(int id) {
    const RoItemDef *d = ro_item_def(id);
    const RoItemExt *ext = find_item_ext(id);
    if (ext && (ext->flags & RO_IFLAG_EQUIP) && d->type == RO_ITEM_ARMOR)
        return ext->atk_def > 0 ? (int)ext->atk_def : 0;
    const RoEquipSpec *es = find_equip_spec(id);
    if (es && es->kind == RO_ITEM_ARMOR) return (int)es->val;
    if (d->type == RO_ITEM_ARMOR) return 1;                /* un-specced armour: the minimum DEF */
    return 0;
}

int ro_item_equip_slot(int id) {
    const RoItemExt *ext = find_item_ext(id);
    if (ext && (ext->flags & RO_IFLAG_EQUIP) && ext->equip_slot != RO_EQUIP_NONE)
        return (int)ext->equip_slot;
    const RoEquipSpec *es = find_equip_spec(id);
    if (es) return (int)es->slot;
    const RoItemDef *d = ro_item_def(id);
    if (d->type == RO_ITEM_WEAPON) return RO_EQUIP_WEAPON;
    if (d->type == RO_ITEM_ARMOR) return RO_EQUIP_ARMOR;
    return RO_EQUIP_NONE;
}

int ro_item_is_two_handed(int id) {
    const RoItemExt *ext = find_item_ext(id);
    if (ext && (ext->flags & RO_IFLAG_EQUIP))
        return (ext->flags & RO_IFLAG_TWO_HANDED) ? 1 : 0;
    const RoEquipSpec *es = find_equip_spec(id);
    return (es && es->two_handed) ? 1 : 0;
}

RoJobStatBonus ro_item_stat_bonus(int id) {
    RoJobStatBonus b = { 0, 0, 0, 0, 0, 0 };
    const RoItemExt *ext = find_item_ext(id);
    if (ext && (ext->flags & RO_IFLAG_EQUIP)) {
        b.str = ext->b_str; b.agi = ext->b_agi; b.vit = ext->b_vit;
        b.intel = ext->b_int; b.dex = ext->b_dex; b.luk = ext->b_luk;
        return b;
    }
    switch (id) {
    case ITEM_RING:     b.str = 2; break;
    case ITEM_GLOVE:    b.dex = 2; break;
    case ITEM_NECKLACE: b.vit = 2; break;
    case ITEM_EARRING:  b.intel = 2; break;
    case ITEM_BROOCH:   b.agi = 2; break;
    case ITEM_ROSARY:   b.luk = 2; break;
    default:            break;
    }
    return b;
}

int ro_mon_card_id(int mon_type) {
    int id = ro_mon_def(mon_type)->id;
    switch (id) {
    case 1002: return ITEM_PORING_CARD;
    case 1007: return ITEM_FABRE_CARD;
    case 1008: return ITEM_PUPA_CARD;
    case 1010: return ITEM_WILLOW_CARD;
    case 1014: return ITEM_SPORE_CARD;
    case 1019: return ITEM_PECO_PECO_CARD;
    case 1020: return ITEM_MANDRAGORA_CARD;
    case 1049: return ITEM_PICKY_CARD;
    case 1051:
    case 1053:
    case 1054: return ITEM_THIEF_BUG_CARD;
    case 1052: return ITEM_ROCKER_CARD;
    case 1063: return ITEM_LUNATIC_CARD;
    case 1066: return ITEM_VADON_CARD;
    case 1072: return ITEM_KAHO_CARD;
    case 1106: return ITEM_DESERT_WOLF_CARD;
    case 1111: return ITEM_DRAINLIAR_CARD;
    case 1113: return ITEM_DROPS_CARD;
    case 1149: return ITEM_MINOROUS_CARD;
    default:   return 0;
    }
}

int ro_job_can_equip(int job_id, int item_id) {
    if (!ro_job_is_valid(job_id) || !ro_item_known(item_id)) return 0;
    const RoItemExt *ext = find_item_ext(item_id);
    if (ext && (ext->flags & RO_IFLAG_EQUIP)) return (ext->job_mask & JB(job_id)) != 0;
    const RoEquipSpec *es = find_equip_spec(item_id);
    if (es) return (es->job_mask & JB(job_id)) != 0;
    const RoItemDef *d = ro_item_def(item_id);
    return d->type == RO_ITEM_WEAPON || d->type == RO_ITEM_ARMOR;
}

static unsigned rd16(const uint8_t *p) { return (unsigned)p[0] | ((unsigned)p[1] << 8); }
static uint32_t rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

/* Fixed-size string field: NUL-terminated inside the field and made only of the allowed characters.
 * mode: NAME_DISPLAY allows printable ASCII, NAME_RESOURCE allows lowercase alnum and underscore,
 * NAME_MAP allows NAME_RESOURCE plus '-' and '@'. */
enum {
    NAME_DISPLAY,
    NAME_RESOURCE,
    NAME_MAP
};

static int get_name(char *dst, const uint8_t *src, int n, int mode) {
    int len = 0;
    while (len < n && src[len]) len++;
    if (len == 0 || len >= n) return 0;
    for (int i = 0; i < len; i++) {
        unsigned c = src[i];
        int ok = (mode == NAME_DISPLAY) ? (c >= 0x20 && c < 0x7F) :
                 (mode == NAME_RESOURCE) ? ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_') :
                 ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '@');
        if (!ok) return 0;
    }
    memcpy(dst, src, (size_t)len);
    dst[len] = 0;
    return 1;
}

static uint64_t rd64(const uint8_t *p) {
    return (uint64_t)rd32(p) | ((uint64_t)rd32(p + 4) << 32);
}

#define MOB_REC 130
#define ITEM_REC 41
#define ITEM_REC_V2 84

int ro_db_parse(const uint8_t *mb, long ml, const uint8_t *ib, long il) {
    if (!mb || !ib || ml < 6 || il < 6 || memcmp(mb, "RMOB", 4) != 0) return 0;
    int item_ver = 0, item_rec = 0;
    if (memcmp(ib, "RITM", 4) == 0) { item_ver = 1; item_rec = ITEM_REC; }
    else if (memcmp(ib, "RIT2", 4) == 0) { item_ver = 2; item_rec = ITEM_REC_V2; }
    else return 0;
    int nm = (int)rd16(mb + 4), ni = (int)rd16(ib + 4);
    if (nm < 1 || nm > RO_MAX_MOB_DEFS || ni < 1 || ni > RO_MAX_ITEM_DEFS) return 0;
    if (ml != 6 + (long)nm * MOB_REC || il != 6 + (long)ni * item_rec) return 0;
    /* Staging buffers allocated only at startup/DB load so failed parses keep the active DB intact
     * without doubling permanent static BSS on 128 MB handhelds. */
    RoMonDef *mon = (RoMonDef *)malloc((size_t)nm * sizeof *mon);
    RoItemDef *item = (RoItemDef *)malloc((size_t)ni * sizeof *item);
    RoItemExt *item_ext = item_ver == 2 ? calloc((size_t)ni, sizeof *item_ext) : NULL;
    int16_t *item_lut = (int16_t *)malloc(65536 * sizeof *item_lut);
    int16_t *mon_lut = (int16_t *)malloc(65536 * sizeof *mon_lut);
    if (!mon || !item || (item_ver == 2 && !item_ext) || !item_lut || !mon_lut) {
        free(mon); free(item); free(item_ext); free(item_lut); free(mon_lut);
        return 0;
    }
    memset(item_lut, -1, 65536 * sizeof *item_lut);
    memset(mon_lut, -1, 65536 * sizeof *mon_lut);
    int ok = 1;
    for (int i = 0; i < ni && ok; i++) {
        const uint8_t *q = ib + 6 + (size_t)i * (size_t)item_rec;
        RoItemDef *d = &item[i];
        d->id = (int)rd16(q);
        if (d->id == 0 || !get_name(d->name, q + 2, RO_NAME_LEN, NAME_DISPLAY)) { ok = 0; break; }
        d->type = q[26];
        d->hp_min = (int)rd16(q + 27); d->hp_max = (int)rd16(q + 29);
        d->sp_min = (int)rd16(q + 31); d->sp_max = (int)rd16(q + 33);
        uint32_t price = rd32(q + 35);
        d->weight = (int)rd16(q + 39);
        if (d->type > RO_ITEM_OTHER || d->hp_min > d->hp_max || d->sp_min > d->sp_max || price > 100000000u) {
            ok = 0; break;
        }
        d->price = (int)price;
        if (item_ver == 2) {
            RoItemExt *e = &item_ext[i];
            e->flags = q[41];
            e->equip_slot = q[42];
            e->weapon_lv = q[43];
            e->weapon_class = q[44];
            e->slots = q[45];
            e->matk_pct = q[46];
            e->atk_def = (int16_t)rd16(q + 47);
            e->view_id = (uint16_t)rd16(q + 49);
            e->b_str = (int8_t)q[51]; e->b_agi = (int8_t)q[52]; e->b_vit = (int8_t)q[53];
            e->b_int = (int8_t)q[54]; e->b_dex = (int8_t)q[55]; e->b_luk = (int8_t)q[56];
            e->b_hp = (int16_t)rd16(q + 57);
            e->b_sp = (int16_t)rd16(q + 59);
            e->job_mask = rd64(q + 61);
            e->b_hp_pct = (int8_t)q[69];
            e->b_sp_pct = (int8_t)q[70];
            e->b_hit = (int8_t)q[71];
            e->b_flee = (int8_t)q[72];
            e->b_cri = (int8_t)q[73];
            e->b_def = (int8_t)q[74];
            e->b_mdef = (int8_t)q[75];
            e->card_race = (int8_t)q[76];
            e->card_ele = (int8_t)q[77];
            e->card_size = (int8_t)q[78];
            e->card_bonus_pct = (int8_t)q[79];
            e->flat_atk = (int16_t)rd16(q + 80);
            e->flat_matk = (int16_t)rd16(q + 82);
            if ((e->equip_slot != RO_EQUIP_NONE && (e->equip_slot < RO_EQUIP_WEAPON || e->equip_slot > RO_EQUIP_ACC)) || e->weapon_lv > 4 || e->weapon_class >= WC_COUNT ||
                e->slots > 4 || e->card_race < -1 || e->card_race >= RO_RACE_COUNT ||
                e->card_ele < -1 || e->card_ele >= RO_ELE_COUNT ||
                e->card_size < -1 || e->card_size > RO_SIZE_LARGE) {
                ok = 0; break;
            }
        }
        if (item_lut[d->id] >= 0) { ok = 0; break; }
        item_lut[d->id] = (int16_t)i;
    }
    for (int i = 0; i < nm && ok; i++) {
        const uint8_t *q = mb + 6 + (size_t)i * MOB_REC;
        RoMonDef *d = &mon[i];
        memset(d, 0, sizeof *d);
        d->id = (int)rd16(q);
        if (d->id == 0 || !get_name(d->name, q + 2, RO_NAME_LEN, NAME_DISPLAY) || !get_name(d->sprite, q + 26, RO_NAME_LEN, NAME_RESOURCE)) {
            ok = 0; break;
        }
        d->level = (int)rd16(q + 50);
        uint32_t hp = rd32(q + 52);
        d->atk_min = (int)rd16(q + 56); d->atk_max = (int)rd16(q + 58);
        d->def = (int)rd16(q + 60); d->mdef = (int)rd16(q + 62);
        d->str = q[64]; d->agi = q[65]; d->vit = q[66]; d->int_ = q[67]; d->dex = q[68]; d->luk = q[69];
        uint32_t bexp = rd32(q + 70), jexp = rd32(q + 74);
        d->walk_ms = (int)rd16(q + 78); d->attack_delay_ms = (int)rd16(q + 80);
        d->range = q[86]; d->skill_range = q[87]; d->chase_range = q[88];
        /* mob_db.yml Size/Race/Element/ElementLevel travel in the record: the engine reads them from the
         * definition instead of re-deriving them from the monster id. */
        d->size = q[89]; d->race = q[90]; d->element = q[91]; d->element_level = q[92];
        d->mode = (int)rd32(q + 93);
        d->n_drops = q[97];
        if (d->level < 1 || d->level > 999 || hp < 1 || hp > 100000000u || d->atk_min > d->atk_max ||
            bexp > 100000000u || jexp > 100000000u || d->walk_ms < 20 || d->walk_ms > 5000 || d->range > 30 ||
            d->skill_range > 30 || d->chase_range > 30 || d->n_drops > RO_MAX_DROPS || d->def > 1000 ||
            d->size > RO_SIZE_LARGE || d->race >= RO_RACE_COUNT || d->element >= RO_ELE_COUNT || d->element_level > 4) {
            ok = 0; break;
        }
        d->hp = (int)hp; d->exp = (int)bexp; d->job_exp = (int)jexp;
        for (int k = 0; k < d->n_drops; k++) {
            d->drops[k].item = (int)rd16(q + 98 + k * 4);
            d->drops[k].rate = (int)rd16(q + 100 + k * 4);
            if (d->drops[k].item == 0 || item_lut[d->drops[k].item] < 0 || d->drops[k].rate > 10000) {
                ok = 0; break;
            }
        }
        if (!ok || mon_lut[d->id] >= 0) { ok = 0; break; }
        mon_lut[d->id] = (int16_t)i;
    }
    if (ok) {
        memcpy(g_mon, mon, (size_t)nm * sizeof *mon);
        memcpy(g_item, item, (size_t)ni * sizeof *item);
        free(g_item_ext);
        g_item_ext = item_ext;
        item_ext = NULL;
        memcpy(g_mon_lut, mon_lut, 65536 * sizeof *mon_lut);
        memcpy(g_item_lut, item_lut, 65536 * sizeof *item_lut);
        g_nmon = nm;
        g_nitem = ni;
        g_item_db_ver = item_ver;
    }
    free(mon);
    free(item);
    free(item_ext);
    free(item_lut);
    free(mon_lut);
    return ok;
}

static void *slurp(const char *path, long *len) {
    *len = 0;
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long n = ftell(f);
    if (n <= 0 || n > 4L * 1024 * 1024 || fseek(f, 0, SEEK_SET) != 0) { fclose(f); return NULL; }
    void *b = malloc((size_t)n);
    if (b && fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); b = NULL; }
    fclose(f);
    if (b) *len = n;
    return b;
}

int ro_db_load(const char *dir) {
    char p1[512], p2[512];
    snprintf(p1, sizeof p1, "%s/mobs.rdb", dir);
    snprintf(p2, sizeof p2, "%s/items.rdb", dir);
    long l1, l2;
    uint8_t *b1 = (uint8_t *)slurp(p1, &l1), *b2 = (uint8_t *)slurp(p2, &l2);
    int ok = ro_db_parse(b1, l1, b2, l2);
    free(b1);
    free(b2);
    return ok;
}

/* ---------------- rng ---------------- */

uint32_t ro_rng(RoWorld *w) {
    uint32_t x = w->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    w->rng = x;
    return x;
}

int ro_rand_range(RoWorld *w, int lo, int hi) {
    if (hi < lo) hi = lo;
    return lo + (int)(ro_rng(w) % (uint32_t)(hi - lo + 1));
}

/* ---------------- map ---------------- */

static int tile_walkable(int t) {
    switch (t) {
    case TILE_GRASS: case TILE_GRASS2: case TILE_DIRT:
    case TILE_FLOOR: case TILE_ROAD:
        return 1;
    default:
        return 0;
    }
}

int ro_map_tile(const RoWorld *w, int tx, int ty) {
    if (tx < 0 || ty < 0 || tx >= w->map.w || ty >= w->map.h) return -1;
    return w->map.tiles[ty * w->map.w + tx];
}

int ro_map_walkable(const RoWorld *w, int tx, int ty) {
    int t = ro_map_tile(w, tx, ty);
    return t >= 0 && tile_walkable(t);
}

/* 24x24 hitbox: x in [pos.x+12, pos.x+36], y in [pos.y+24, pos.y+48]. */
int ro_can_move_box(const RoWorld *w, RVec2 pos) {
    float x0 = pos.x + 12.0f, x1 = pos.x + 36.0f;
    float y0 = pos.y + 24.0f, y1 = pos.y + 48.0f;
    int tx0 = (int)(x0 / RO_TILE), tx1 = (int)((x1 - 0.001f) / RO_TILE);
    int ty0 = (int)(y0 / RO_TILE), ty1 = (int)((y1 - 0.001f) / RO_TILE);
    for (int ty = ty0; ty <= ty1; ty++)
        for (int tx = tx0; tx <= tx1; tx++)
            if (!ro_map_walkable(w, tx, ty))
                return 0;
    return 1;
}

void ro_camera(const RoWorld *w, int *cam_x, int *cam_y) {
    float cx = RO_PL(w)->pos.x + 24.0f - RO_SCREEN_W / 2.0f;
    float cy = RO_PL(w)->pos.y + 24.0f - RO_SCREEN_H / 2.0f;
    int mw = w->map.w * RO_TILE, mh = w->map.h * RO_TILE;
    if (cx < 0) cx = 0;
    if (cy < 0) cy = 0;
    if (cx > mw - RO_SCREEN_W) cx = (mw > RO_SCREEN_W) ? mw - RO_SCREEN_W : 0;
    if (cy > mh - RO_SCREEN_H) cy = (mh > RO_SCREEN_H) ? mh - RO_SCREEN_H : 0;
    *cam_x = (int)cx;
    *cam_y = (int)cy;
}

int ro_row_from_ra(const RoWorld *w, int ra_y) { return w->map.h - 1 - ra_y; }

/* Release a map and reset it to the empty state. */
static void map_reset(RoMap *m) {
    uint8_t *t = m->tiles;
    m->tiles = NULL;
    free(t);
    memset(m, 0, sizeof *m);
}

static int map_cell_walkable(const RoMap *m, int x, int y) {
    return x >= 0 && y >= 0 && x < m->w && y < m->h && tile_walkable(m->tiles[y * m->w + x]);
}

static uint32_t xs32(uint32_t *s) {
    uint32_t x = *s;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return *s = x;
}

/* Random walkable cell in the area (x +- xs, y +- ys), or anywhere when xs < 0. 0 if none found. */
static int pick_cell(const RoMap *m, const int area[4], uint32_t *s, int *ox, int *oy) {
    for (int tries = 0; tries < 400; tries++) {
        int x, y;
        if (area[2] < 0) {
            x = (int)(xs32(s) % (uint32_t)m->w);
            y = (int)(xs32(s) % (uint32_t)m->h);
        } else {
            x = area[0] - area[2] + (int)(xs32(s) % (uint32_t)(2 * area[2] + 1));
            y = area[1] - area[3] + (int)(xs32(s) % (uint32_t)(2 * area[3] + 1));
        }
        if (map_cell_walkable(m, x, y)) { *ox = x; *oy = y; return 1; }
    }
    return 0;
}

/* .rinfo from tools/ro_db.py: BGM name, spawn lines, warps (format in its header). Spawn lines naming monsters the
 * loaded db does not have are skipped; warps into folders other than this map's are impossible (dest is a bare,
 * file-safe map name). A missing file is fine (no spawns, no warps); a corrupt one rejects the map. */
static int parse_rinfo(RoMap *m, const char *path) {
    long len;
    uint8_t *b = (uint8_t *)slurp(path, &len);
    if (!b) return 2;
    int ok = len >= 22 && memcmp(b, "RINF", 4) == 0;
    long p = 4;
    if (ok) {
        if (b[4]) ok = get_name(m->bgm, b + 4, 16, NAME_DISPLAY);
        p = 20;
    }
    int ns = ok ? (int)rd16(b + p) : 0;
    p += 2;
    uint32_t seed = 0x9E3779B9u;
    for (const char *c = m->name; *c; c++) seed = seed * 31u + (uint8_t)*c;
    for (int i = 0; ok && i < ns; i++, p += 20) {
        if (p + 20 > len) { ok = 0; break; }
        int mob = (int)rd16(b + p), count = (int)rd16(b + p + 2);
        int area[4] = { (int)rd16(b + p + 4), (int)rd16(b + p + 6), (int)rd16(b + p + 8), (int)rd16(b + p + 10) };
        uint32_t d1 = rd32(b + p + 12), d2 = rd32(b + p + 16);
        if (d1 > 86400000u || d2 > 86400000u || count > RO_MAX_MONSTERS) { ok = 0; break; }
        if (area[0] == 0 && area[1] == 0) { area[2] = area[3] = -1; }
        else if (area[0] >= m->w || area[1] >= m->h || area[2] > m->w || area[3] > m->h) { ok = 0; break; }
        int type = ro_mon_index(mob);
        if (type < 0) continue;
        for (int k = 0; k < count && m->n_mons < RO_MAX_MONSTERS; k++) {
            int x, y;
            if (!pick_cell(m, area, &seed, &x, &y)) break;
            int n = m->n_mons++;
            m->mon_type[n] = type;
            m->mon_tx[n] = x; m->mon_ty[n] = y;
            memcpy(m->mon_area[n], area, sizeof area);
            m->mon_delay[n][0] = (int)d1; m->mon_delay[n][1] = (int)d2;
        }
    }
    int nw = 0;
    if (ok) {
        if (p + 2 > len) ok = 0;
        else nw = (int)rd16(b + p);
        p += 2;
    }
    for (int i = 0; ok && i < nw; i++, p += 28) {
        if (p + 28 > len || m->n_warps >= RO_MAX_WARPS) { ok = 0; break; }
        RoWarp *wp = &m->warps[m->n_warps];
        wp->x = (int)rd16(b + p); wp->y = (int)rd16(b + p + 2);
        wp->xs = (int)rd16(b + p + 4); wp->ys = (int)rd16(b + p + 6);
        if (!get_name(wp->dest, b + p + 8, 16, NAME_MAP)) { ok = 0; break; }
        wp->dx = (int)rd16(b + p + 24); wp->dy = (int)rd16(b + p + 26);
        wp->dy_ra = wp->dy >> 15;                    /* tools/ro_db.py: destination outside the converted set */
        wp->dy &= 0x7FFF;
        if (wp->x >= m->w || wp->y >= m->h || wp->xs > 32 || wp->ys > 32 || wp->dx >= RO_MAX_MAP_W || wp->dy >= RO_MAX_MAP_H) {
            ok = 0;
            break;
        }
        m->n_warps++;
    }
    int nn = 0;
    if (ok) {
        if (p + 2 > len) ok = 0;
        else nn = (int)rd16(b + p);
        p += 2;
    }
    for (int i = 0; ok && i < nn; i++) {
        if (p + 54 > len || m->n_npcs >= RO_MAX_NPCS) { ok = 0; break; }
        RoNpc *n = &m->npcs[m->n_npcs];
        memset(n, 0, sizeof *n);
        n->x = (int)rd16(b + p); n->y = (int)rd16(b + p + 2); n->dir = b[p + 4] & 7;
        if (!get_name(n->name, b + p + 5, RO_NAME_LEN, NAME_DISPLAY) || !get_name(n->sprite, b + p + 29, RO_NAME_LEN, NAME_RESOURCE) ||
            n->x >= m->w || n->y >= m->h) { ok = 0; break; }
        int ns = b[p + 53];
        p += 54;
        if (ns > RO_MAX_SHOP || p + 2 * ns > len) { ok = 0; break; }
        for (int k = 0; k < ns; k++) {
            int id = (int)rd16(b + p + 2 * k);
            if (ro_item_known(id)) n->shop[n->n_shop++] = id;   /* items the db lacks are left out */
        }
        p += 2 * ns;
        m->n_npcs++;
    }
    if (ok && p != len) ok = 0;
    free(b);
    return ok;
}

/* .rmap from tools/ro_convert.py: "RMAP", u16le w, u16le h, w*h cells
 * (0 walk, 1 blocked, 2 water, 3 blocked-but-shootable), row 0 = north. */
static int parse_rmap(RoMap *m, FILE *f) {
    uint8_t wh[4];
    if (fread(wh, 1, 4, f) != 4) return 0;
    int w = wh[0] | (wh[1] << 8), h = wh[2] | (wh[3] << 8);
    if (w <= 0 || h <= 0 || w > RO_MAX_MAP_W || h > RO_MAX_MAP_H) return 0;
    m->tiles = (uint8_t *)malloc((size_t)w * (size_t)h);
    if (!m->tiles) return 0;
    if (fread(m->tiles, 1, (size_t)w * h, f) != (size_t)w * h) { map_reset(m); return 0; }
    static const uint8_t remap[4] = { TILE_GRASS, TILE_WALL, TILE_DIRT, TILE_TREE };
    for (int i = 0; i < w * h; i++) m->tiles[i] = remap[m->tiles[i] & 3];
    m->w = w; m->h = h;

    /* player spawn: walkable cell nearest the map centre */
    int best = -1, bd = 1 << 30;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            if (!tile_walkable(m->tiles[y * w + x])) continue;
            int d = (x - w / 2) * (x - w / 2) + (y - h / 2) * (y - h / 2);
            if (d < bd) { bd = d; best = y * w + x; }
        }
    if (best < 0) { map_reset(m); return 0; }
    m->spawn_x = best % w; m->spawn_y = best / w;
    return 1;
}

/* Maps without a .rinfo (old conversions): monsters scattered on walkable cells within 24 cells of the spawn,
 * 50/30/20 % over the first three monster definitions. */
static void scatter_monsters(RoMap *m) {
    static const int mix[10] = { 0, 0, 0, 0, 0, 1, 1, 1, 2, 2 };
    uint32_t s = 0x9E3779B9u;
    for (int tries = 0; tries < 20000 && m->n_mons < 32; tries++) {
        xs32(&s);
        int x = m->spawn_x - 24 + (int)(s % 49);
        int y = m->spawn_y - 24 + (int)((s >> 8) % 49);
        if (abs(x - m->spawn_x) + abs(y - m->spawn_y) < 6 || !map_cell_walkable(m, x, y)) continue;
        int n = m->n_mons++;
        m->mon_type[n] = mix[(s >> 16) % 10] % ro_mon_count();
        m->mon_tx[n] = x; m->mon_ty[n] = y;
        m->mon_area[n][0] = x; m->mon_area[n][1] = y; m->mon_area[n][2] = 0; m->mon_area[n][3] = 0;
        m->mon_delay[n][0] = 30000; m->mon_delay[n][1] = 0;
    }
}

/* Legacy/test ASCII map: first line "W H", then H rows of W chars. Rows may be
 * up to RO_MAX_MAP_W chars; longer rows are truncated, shorter rows padded. */
static int parse_ascii(RoMap *m, FILE *f) {
    char line[RO_MAX_MAP_W + 8];
    int w = 0, h = 0;
    if (!fgets(line, sizeof line, f)) return 0;
    if (sscanf(line, " %d %d", &w, &h) != 2 || w <= 0 || h <= 0 || w > RO_MAX_MAP_W || h > RO_MAX_MAP_H)
        return 0;
    m->tiles = (uint8_t *)calloc((size_t)w * (size_t)h, 1);
    if (!m->tiles) return 0;
    m->w = w; m->h = h;
    m->spawn_x = w / 2; m->spawn_y = h / 2;
    int ty = 0;
    while (ty < h && !feof(f) && !ferror(f) && fgets(line, sizeof line, f)) {
        size_t len = strlen(line);
        int complete = len > 0 && line[len - 1] == '\n';
        if (!complete && !feof(f)) {           /* over-long row: drop the tail */
            int c;
            while ((c = fgetc(f)) != EOF && c != '\n') {}
        }
        if (line[0] == '\n' || line[0] == '\r') continue;
        int n = 0;
        for (const char *c = line; *c && *c != '\n' && *c != '\r' && n < w; c++, n++) {
            int t = TILE_GRASS, mon_t = -1, item_t = 0;
            switch (*c) {
            case ',': t = TILE_GRASS2; break;
            case 'd': t = TILE_DIRT; break;
            case 'w': t = TILE_WATER; break;
            case 't': t = TILE_TREE; break;
            case '#': t = TILE_WALL; break;
            case 'f': t = TILE_FLOOR; break;
            case 'r': t = TILE_ROAD; break;
            case 'P': m->spawn_x = n; m->spawn_y = ty; break;
            case '1': mon_t = MON_PORING; break;
            case '2': mon_t = MON_LUNATIC; break;
            case '3': mon_t = MON_FABRE; break;
            case 'a': item_t = ITEM_POTION; break;
            case 'b': item_t = ITEM_POTION_HIGH; break;
            default: break;
            }
            m->tiles[ty * w + n] = (uint8_t)t;
            if (mon_t >= 0 && m->n_mons < RO_MAX_MONSTERS) {
                int k = m->n_mons++;
                m->mon_type[k] = mon_t % ro_mon_count();
                m->mon_tx[k] = n;
                m->mon_ty[k] = ty;
                m->mon_area[k][0] = n; m->mon_area[k][1] = ty; m->mon_area[k][2] = 0; m->mon_area[k][3] = 0;
                m->mon_delay[k][0] = 30000; m->mon_delay[k][1] = 0;
            }
            if (item_t && m->n_items < RO_MAX_GROUND_ITEMS) {
                m->item_type[m->n_items] = item_t;
                m->item_tx[m->n_items] = n;
                m->item_ty[m->n_items] = ty;
                m->n_items++;
            }
        }
        ty++;
    }
    if (!tile_walkable(m->tiles[m->spawn_y * w + m->spawn_x])) { map_reset(m); return 0; }
    return 1;
}

/* <dir>/<name>.rmap (+ .rinfo) or an ASCII map at path. name gets the file name without extension. */
static int parse_map_file(RoMap *m, const char *path) {
    memset(m, 0, sizeof *m);
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    size_t n = strcspn(base, ".");
    if (n == 0 || n >= sizeof m->name) return 0;
    memcpy(m->name, base, n);
    m->name[n] = 0;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    char magic[4];
    int ok, rmap = 0;
    if (fread(magic, 1, 4, f) == 4 && memcmp(magic, "RMAP", 4) == 0) {
        ok = parse_rmap(m, f);
        rmap = 1;
    } else {
        rewind(f);
        ok = parse_ascii(m, f);
    }
    fclose(f);
    if (ok && rmap) {
        char ipath[512];
        snprintf(ipath, sizeof ipath, "%.*s.rinfo", (int)(strlen(path) - strlen(base) + n), path);
        int ri = parse_rinfo(m, ipath);
        if (ri == 0) ok = 0;
        else if (ri == 2) scatter_monsters(m);
    }
    if (!ok && m->tiles) map_reset(m);
    return ok;
}

/* ---------------- progression (rAthena pre-renewal, see ro_recalc_stats) ---------------- */

/* Base exp to the next level for a Novice: rAthena db/pre-re/job_exp.yml @ 1ca3e77009 (BaseExp). */
static const int BASE_EXP[RO_MAX_LEVEL] = {
    9, 16, 25, 36, 77, 112, 153, 200,
    253, 320, 385, 490, 585, 700, 830, 970,
    1120, 1260, 1420, 1620, 1860, 1990, 2240, 2504,
    2950, 3426, 3934, 4474, 6889, 7995, 9174, 10425,
    11748, 13967, 15775, 17678, 19677, 21773, 30543, 34212,
    38065, 42102, 46323, 53026, 58419, 64041, 69892, 75973,
    102468, 115254, 128692, 142784, 157528, 178184, 196300, 215198,
    234879, 255341, 330188, 365914, 403224, 442116, 482590, 536948,
    585191, 635278, 687211, 740988, 925400, 1473746, 1594058, 1718928,
    1848355, 1982340, 2230113, 2386162, 2547417, 2713878, 3206160, 3681024,
    4022472, 4377024, 4744680, 5125440, 5767272, 6204000, 6655464, 7121664,
    7602600, 9738720, 11649960, 13643520, 18339300, 23836800, 35658000, 48687000,
    58135000, 99999998, 99999999,
};

/* Pre-renewal Job EXP tables: rAthena db/pre-re/job_exp.yml @ 1ca3e77009. */
static const int NOVICE_JOB_EXP[RO_NOVICE_MAX_JOB_LEVEL] = {
    10, 18, 28, 40, 91, 151, 205, 268, 340, 99999999
};

static const int FIRST_JOB_EXP[RO_CLASS_MAX_JOB_LEVEL] = {
    30, 45, 68, 95, 164, 224, 297, 385, 490, 613,
    757, 924, 1116, 1565, 1842, 2154, 2505, 2897, 3334, 4593,
    5222, 5913, 6669, 7494, 10202, 11416, 12735, 14167, 15717, 20650,
    22876, 25275, 27856, 30630, 40736, 44769, 49093, 53726, 58682, 81140,
    88435, 96227, 104543, 113407, 152882, 165604, 179147, 193557, 208878, 99999999
};

static const int SECOND_JOB_EXP[RO_CLASS_MAX_JOB_LEVEL] = {
    56, 116, 178, 244, 412, 560, 740, 959, 1222, 1799,
    2180, 2619, 3121, 3692, 5368, 6235, 7206, 8291, 9498, 13448,
    15195, 17118, 19231, 21546, 30445, 33997, 37868, 42081, 46656, 65080,
    72039, 79565, 87692, 96456, 134696, 148009, 162344, 177763, 194328, 272295,
    298283, 326152, 356013, 387980, 540200, 587643, 638343, 692490, 750275, 99999999
};

int ro_exp_next(int level) {
    if (level < 1) level = 1;
    if (level > RO_MAX_LEVEL) level = RO_MAX_LEVEL;
    return BASE_EXP[level - 1];
}

/* Transcendent classes inherit their base 2nd class for passive and active skill eligibility. */
static int effective_job(int job_id) {
    const RoJobSpec *s = ro_job_spec((RoJobId)job_id);
    return (s->tier == RO_TIER_TRANS) ? (int)s->base_job : job_id;
}

int ro_job_exp_next(int job_id, int job_level) {
    const RoJobSpec *spec = ro_job_spec((RoJobId)job_id);
    int max_lv = (int)spec->max_job_lv;
    if (job_level < 1) job_level = 1;
    if (job_level >= max_lv) return 99999999;
    int idx = job_level - 1;
    if (idx >= RO_CLASS_MAX_JOB_LEVEL - 1) idx = RO_CLASS_MAX_JOB_LEVEL - 2;
    if (spec->tier == RO_TIER_TRANS) return SECOND_JOB_EXP[idx] + SECOND_JOB_EXP[idx] / 2;
    if (spec->tier == RO_TIER_SECOND) return SECOND_JOB_EXP[idx];
    if (spec->tier == RO_TIER_FIRST) return FIRST_JOB_EXP[idx];
    return NOVICE_JOB_EXP[job_level - 1];
}

/* Class skills follow the job level and never regress: a job change resets job_level to 1 but keeps the skill
 * levels the player already earned (pre-renewal skills survive an advancement). SM_BASH is Lv 5 on advancement,
 * +1 every 4 job levels, Lv 10 from JLv 21. Called from ro_recalc_stats so a save, a level-up and a job change
 * all land on the same value. */
static void sync_class_skills(RoPlayer *p) {
    int ej = effective_job(p->job_id);
    if (ej != RO_JOB_SWORDMAN && ej != RO_JOB_KNIGHT && ej != RO_JOB_CRUSADER) return;
    int want = 5 + (p->job_level - 1) / 4;
    if (want > 10) want = 10;
    if (want > p->bash_lv) p->bash_lv = want;
}

int ro_improve_dodge_bonus(const RoPlayer *p) {
    if (!p) return 0;
    int ej = effective_job(p->job_id);
    if (ej != RO_JOB_THIEF && ej != RO_JOB_ASSASSIN && ej != RO_JOB_ROGUE) return 0;
    int lv = ej == RO_JOB_THIEF ? (p->job_level + 4) / 5 : 10;
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int mult = (ej == RO_JOB_ASSASSIN || ej == RO_JOB_ROGUE) ? 4 : 3;
    return lv * mult;
}

/* Pre-renewal player stats. Sources @ 1ca3e77009:
 *   max HP/SP: ro_jobs.c (JobDatabase::calc_basehp / calc_basesp + status_calc_maxhp_pc / status_calc_maxsp_pc)
 *   job stat bonuses: ro_job_bonus_stats (db/pre-re/job_stats.yml)
 *   batk: status.cpp status_base_atk  = STR + (STR/10)^2 + DEX/5 + LUK/5
 *   matk: status.cpp status_base_matk_min/max = INT + (INT/7)^2 .. INT + (INT/5)^2 (+ rod MATK% bonus)
 *   hit/flee/soft DEF/crit/perfect flee: status.cpp status_calc_misc (#else branch, not RENEWAL)
 * Also refreshes the class skill levels (sync_class_skills), so every path that recalculates a player — new
 * game, level-up, job change, save load — ends up with the same SM_BASH level for the same job level. */
/* MO_DODGE adds floor(1.5 FLEE per level) for the Monk line.
 * Until allocated skill levels exist, scale it with the current job-level convention. */
static int monk_dodge_bonus(const RoPlayer *p) {
    if (p->job_id == RO_JOB_CHAMPION) return 15;
    if (p->job_id != RO_JOB_MONK) return 0;
    int level = (p->job_level + 4) / 5;
    if (level < 1) level = 1;
    if (level > 10) level = 10;
    return level * 3 / 2;
}

void ro_recalc_stats(RoPlayer *p) {
    sync_class_skills(p);
    RoJobStatBonus jb = ro_job_bonus_stats((RoJobId)p->job_id, p->job_level);
    int str = p->str + jb.str;
    int agi = p->agi + jb.agi;
    int vit = p->vit + jb.vit;
    int intel = p->int_ + jb.intel;
    int dex = p->dex + jb.dex;
    int luk = p->luk + jb.luk;

    /* Equipment & accessory stat bonuses (WP-A35 / AG-OM-01 data-driven across all 7 slots) */
    int eq_ids[7] = { p->equip_weapon, p->equip_armor, p->equip_shield,
                      p->equip_head, p->equip_garment, p->equip_foot, p->equip_acc };
    int eq_hp_flat = 0, eq_sp_flat = 0, hp_pct = 0, sp_pct = 0;
    int atk_bonus = 0, matk_flat = 0, matk_pct_bonus = 0, hit_bonus = 0, flee_bonus = 0;
    int crit_bonus = 0, def_bonus = 0, mdef_bonus = 0;
    for (int ei = 0; ei < 7; ei++) {
        if (eq_ids[ei] <= 0) continue;
        RoJobStatBonus eb = ro_item_stat_bonus(eq_ids[ei]);
        str += eb.str; agi += eb.agi; vit += eb.vit;
        intel += eb.intel; dex += eb.dex; luk += eb.luk;
        const RoItemExt *eext = find_item_ext(eq_ids[ei]);
        if (eext && (eext->flags & RO_IFLAG_EQUIP)) {
            eq_hp_flat += eext->b_hp;
            eq_sp_flat += eext->b_sp;
            hp_pct += eext->b_hp_pct; sp_pct += eext->b_sp_pct;
            atk_bonus += eext->flat_atk; matk_flat += eext->flat_matk;
            if (eq_ids[ei] != p->equip_weapon) matk_pct_bonus += eext->matk_pct;
            hit_bonus += eext->b_hit; flee_bonus += eext->b_flee; crit_bonus += eext->b_cri;
            def_bonus += eext->b_def; mdef_bonus += eext->b_mdef;
        }
    }

    /* Blessing & Increase AGI buff bonuses (WP-A22) */
    if (p->blessing_t > 0 && p->blessing_lv > 0) {
        str += p->blessing_lv;
        intel += p->blessing_lv;
        dex += p->blessing_lv;
    }
    if (p->inc_agi_t > 0 && p->inc_agi_lv > 0) {
        agi += 2 + p->inc_agi_lv;
    }
    if (p->gloria_t > 0) luk += 30;

    /* Archer / Hunter / Bard / Dancer (+ Transcendent) Owl's Eye passive (+1..+10 DEX, WP-A23) */
    int ej_owl = effective_job(p->job_id);
    if (ej_owl == RO_JOB_ARCHER || ej_owl == RO_JOB_HUNTER ||
        ej_owl == RO_JOB_BARD   || ej_owl == RO_JOB_DANCER) {
        int owl = ej_owl == RO_JOB_ARCHER ? (p->job_level + 4) / 5 : 10;
        if (owl < 1) owl = 1;
        if (owl > 10) owl = 10;
        dex += owl;
    }

    /* Compounded card stat bonuses (WP-A43, #166) */
    if (p->card_armor == ITEM_PORING_CARD) luk += 2;
    if (p->card_weapon == ITEM_FABRE_CARD) vit += 1;
    if (p->card_weapon == ITEM_DROPS_CARD) dex += 1;
    if (p->card_armor == ITEM_PICKY_CARD) str += 1;
    if (p->card_armor == ITEM_ROCKER_CARD) dex += 1;
    if (p->card_armor == ITEM_SPORE_CARD) vit += 2;
    if (p->card_armor == ITEM_THIEF_BUG_CARD) agi += 1;
    if (p->card_weapon == ITEM_LUNATIC_CARD) luk += 1;
    const RoItemExt *cards[] = { find_additional_card(p->card_weapon), find_additional_card(p->card_armor) };
    for (size_t i = 0; i < sizeof cards / sizeof cards[0]; i++) {
        const RoItemExt *ext = cards[i];
        if (!ext) continue;
        str += ext->b_str; agi += ext->b_agi; vit += ext->b_vit;
        intel += ext->b_int; dex += ext->b_dex; luk += ext->b_luk;
        eq_hp_flat += ext->b_hp; eq_sp_flat += ext->b_sp;
        hp_pct += ext->b_hp_pct; sp_pct += ext->b_sp_pct;
        atk_bonus += ext->atk_def; matk_flat += ext->flat_matk; matk_pct_bonus += ext->matk_pct;
        hit_bonus += ext->b_hit; flee_bonus += ext->b_flee; crit_bonus += ext->b_cri;
        def_bonus += ext->b_def; mdef_bonus += ext->b_mdef;
    }


    /* Active Cordial/Loyal pet stat bonuses (intimacy >= 750, #166) */
    const RoPetSpec *pet = (p->pet_egg > 0 && p->pet_intimacy >= 750) ? find_pet_by_egg(p->pet_egg) : NULL;
    if (pet) {
        str += pet->str; agi += pet->agi; vit += pet->vit;
        intel += pet->intel; dex += pet->dex; luk += pet->luk;
    }

    /* Status ailment Curse: LUK becomes 0 (WP-A49) */
    if (p->status_curse_t > 0) luk = 0;

    p->max_hp = ro_job_calc_max_hp((RoJobId)p->job_id, p->level, vit);
    p->max_sp = ro_job_calc_max_sp((RoJobId)p->job_id, p->level, intel);
    p->max_hp += eq_hp_flat;
    p->max_sp += eq_sp_flat;
    if (p->equip_acc == ITEM_CLIP && !find_item_ext(ITEM_CLIP)) p->max_sp += 10;
    if (p->card_armor == ITEM_PUPA_CARD) p->max_hp += 700;
    if (p->card_weapon == ITEM_FABRE_CARD) p->max_hp += 100;
    if (p->card_armor == ITEM_WILLOW_CARD) p->max_sp += 80;
    if (p->card_armor == ITEM_PECO_PECO_CARD) p->max_hp += p->max_hp / 10;
    p->max_hp += p->max_hp * hp_pct / 100;
    p->max_sp += p->max_sp * sp_pct / 100;
    if (pet) { p->max_hp += pet->max_hp; p->max_sp += pet->max_sp; }
    if (p->max_hp < 1) p->max_hp = 1;
    if (p->max_sp < 0) p->max_sp = 0;

    int dstr = str / 10;
    p->atk = str + dstr * dstr + dex / 5 + luk / 5 + atk_bonus;
    if (p->card_armor == ITEM_PORING_CARD) p->flee2 = luk + 10 + 10;
    else if (p->card_weapon == ITEM_LUNATIC_CARD) p->flee2 = luk + 10 + 10;
    else p->flee2 = luk + 10;
    if (p->card_armor == ITEM_PICKY_CARD) p->atk += 10;
    if (p->card_armor == ITEM_ROCKER_CARD) p->atk += 5;
    if (p->card_weapon == ITEM_ANDRE_CARD) p->atk += 20;
    if (p->card_weapon == ITEM_SKEL_WORKER_CARD || p->card_weapon == ITEM_DESERT_WOLF_CARD ||
        p->card_weapon == ITEM_MINOROUS_CARD) p->atk += 5;
    if (pet) p->atk += pet->atk;
    if (p->status_curse_t > 0) p->atk = (p->atk * 75) / 100;

    /* Pre-renewal MATK & soft MDEF (WP-A16) */
    int i7 = intel / 7, i5 = intel / 5;
    int mmin = intel + i7 * i7 + matk_flat;
    int mmax = intel + i5 * i5 + matk_flat;
    int matk_pct = ro_item_weapon_matk_pct(p->equip_weapon) + (pet ? pet->matk_pct : 0) + matk_pct_bonus;
    if (matk_pct > 0) {
        mmin = (mmin * (100 + matk_pct)) / 100;
        mmax = (mmax * (100 + matk_pct)) / 100;
    }
    p->matk_min = mmin;
    p->matk_max = mmax;
    p->mdef = intel + vit / 2 + mdef_bonus;

    p->def = vit + def_bonus;
    p->hit = p->level + dex + (p->card_weapon == ITEM_DROPS_CARD ? 3 : 0) + (pet ? pet->hit : 0) + hit_bonus;
    p->flee = p->level + agi + ro_improve_dodge_bonus(p) + monk_dodge_bonus(p) + (pet ? pet->flee : 0) + flee_bonus;
    if (p->status_blind_t > 0) {
        p->hit = (p->hit * 75) / 100;
        p->flee = (p->flee * 75) / 100;
    }
    p->cri = 10 + luk * 10 / 3 + 10 * crit_bonus;
    if (p->card_weapon == ITEM_LUNATIC_CARD) p->cri += 10;
    if (pet) p->cri += pet->cri;
    /* Assassin with Katar doubles critical rate (pre-renewal battle.cpp, WP-A24) */
    if (ro_item_weapon_class(p->equip_weapon) == WC_KATAR) p->cri *= 2;

    if (p->hp > p->max_hp) p->hp = p->max_hp;
    if (p->sp > p->max_sp) p->sp = p->max_sp;
}

/* Class skill helpers (WP-A3 / CBT-009):
 *   SM_BASH (db/pre-re/skill_db.yml): Lv 1..5 costs 8 SP, Lv 6..10 costs 15 SP;
 *     ATK multiplier = 100 + 30 * lv % (130%..400%); accuracy bonus = +5% of the hit rate per level.
 *     bash_lv == 0 is a character without the skill: the legacy Novice baseline of 160% ATK and
 *     +25% accuracy, which is exactly SM_BASH Lv 2 (ATK) / Lv 5 (HIT) — so ro_job_change starts every
 *     class with the skill at Lv 5 and a job change can never lower the Bash a player already had.
 *   SM_RECOVERY: passive HP regen & potion bonus (Swordman scales 1..10 with job_level, Lv 10 when the
 *     advancement to Knight happens, and the level is kept — pre-renewal skills survive a job change).
 *   SM_SWORD / Knight mastery: flat +4 ATK per level, capped at the skill's real maximum (+40). */
int ro_bash_sp_cost(int bash_lv) {
    if (bash_lv <= 5) return RO_BASH_SP;
    return 15;
}

int ro_bash_atk_mult(int bash_lv) {
    if (bash_lv <= 0) return 160;
    if (bash_lv > 10) bash_lv = 10;
    return 100 + 30 * bash_lv;
}

int ro_bash_hit_bonus(int bash_lv) {
    if (bash_lv <= 0) return 25;
    if (bash_lv > 10) bash_lv = 10;
    return 5 * bash_lv;
}

int ro_hp_recovery_lv(const RoPlayer *p) {
    if (!p) return 0;
    int ej = effective_job(p->job_id);
    if (ej == RO_JOB_KNIGHT || ej == RO_JOB_CRUSADER) return 10;
    if (ej == RO_JOB_SWORDMAN) {
        int lv = (p->job_level + 4) / 5;
        return lv < 1 ? 1 : (lv > 10 ? 10 : lv);
    }
    return 0;
}

int ro_sp_recovery_lv(const RoPlayer *p) {
    if (!p) return 0;
    int ej = effective_job(p->job_id);
    if (ej == RO_JOB_WIZARD || ej == RO_JOB_SAGE || ej == RO_JOB_PRIEST) return 10;
    if (ej == RO_JOB_MAGE) {
        int lv = (p->job_level + 4) / 5;
        return lv < 1 ? 1 : (lv > 10 ? 10 : lv);
    }
    return 0;
}

int ro_double_attack_chance(const RoPlayer *p) {
    if (!p) return 0;
    int ej = effective_job(p->job_id);
    if (ej != RO_JOB_THIEF && ej != RO_JOB_ASSASSIN && ej != RO_JOB_ROGUE) return 0;
    if (p->equip_weapon > 0 && ro_item_weapon_class(p->equip_weapon) != WC_DAGGER) return 0;
    int lv = ej == RO_JOB_THIEF ? (p->job_level + 4) / 5 : 10;
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    return lv * 5;
}

int ro_auto_guard_chance(const RoPlayer *p) {
    if (!p || effective_job(p->job_id) != RO_JOB_CRUSADER || p->equip_shield <= 0) return 0;
    int lv = (p->job_level + 4) / 5;
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    static const uint8_t GUARD_PCT[11] = { 0, 5, 10, 14, 18, 21, 24, 26, 28, 29, 30 };
    return (int)GUARD_PCT[lv];
}

int ro_weapon_mastery_atk(const RoPlayer *p) {
    if (!p) return 0;
    int ej = effective_job(p->job_id);
    if (ej == RO_JOB_SWORDMAN) {
        int lv = (p->job_level + 4) / 5;
        if (lv < 1) lv = 1;
        if (lv > 10) lv = 10;
        return 4 * lv;
    }
    if (ej == RO_JOB_KNIGHT || ej == RO_JOB_CRUSADER) return 40;
    return 0;
}

/* Pre-renewal monster size from db/pre-re/mob_db.yml (mobs.rdb `Size` / the built-in row). */
int ro_mon_size(int mon_type) {
    int v = ro_mon_def(mon_type)->size;
    return (v < RO_SIZE_SMALL || v > RO_SIZE_LARGE) ? RO_SIZE_SMALL : v;
}

/* Pre-renewal monster element from db/pre-re/mob_db.yml (mobs.rdb `Element`), and its level. */
int ro_mon_element(int mon_type) {
    int v = ro_mon_def(mon_type)->element;
    return (v < RO_ELE_NEUTRAL || v > RO_ELE_UNDEAD) ? RO_ELE_NEUTRAL : v;
}

/* Pre-renewal monster race from db/pre-re/mob_db.yml (mobs.rdb `Race`). */
int ro_mon_race(int mon_type) {
    int v = ro_mon_def(mon_type)->race;
    return (v < RO_RACE_FORMLESS || v > RO_RACE_DRAGON) ? RO_RACE_FORMLESS : v;
}

int ro_mon_is_boss(int mon_type) {
    const RoMonDef *d = ro_mon_def(mon_type);
    if (d->mode & RO_MD_MVP) return 1;
    int id = d->id;
    return (id == 1038 || id == 1039 || id == 1086) ? 1 : 0;
}

/* Pre-renewal Level-1 Elemental Attribute Table (% damage, db/pre-re/attr_fix.yml @ 1ca3e77009, WP-A17). */
int ro_ele_mod(int atk_ele, int def_ele) {
    if (atk_ele < 0 || atk_ele >= RO_ELE_COUNT) atk_ele = RO_ELE_NEUTRAL;
    if (def_ele < 0 || def_ele >= RO_ELE_COUNT) def_ele = RO_ELE_NEUTRAL;
    static const int16_t ATTR_FIX_LV1[RO_ELE_COUNT][RO_ELE_COUNT] = {
        /* Defender:  Neu  Wat  Ear  Fir  Win  Poi  Hol  Sha  Gho  Und */
        /* Neutral */ { 100, 100, 100, 100, 100, 100, 100, 100,  25, 100 },
        /* Water   */ { 100,  25, 100, 150,  50, 100,  75, 100, 100, 100 },
        /* Earth   */ { 100, 100, 100,  50, 150, 100,  75, 100, 100, 100 },
        /* Fire    */ { 100,  50, 150,  25, 100, 100,  75, 100, 100, 125 },
        /* Wind    */ { 100, 175,  50, 100,  25, 100,  75, 100, 100, 100 },
        /* Poison  */ { 100, 100, 125, 125, 125,   0,  75,  50, 100, -25 },
        /* Holy    */ { 100, 100, 100, 100, 100, 100,   0, 125, 100, 150 },
        /* Shadow  */ { 100, 100, 100, 100, 100,  50, 125,   0, 100, -25 },
        /* Ghost   */ {  25, 100, 100, 100, 100, 100,  75,  75, 125, 100 },
        /* Undead  */ { 100, 100, 100, 100, 100,  50, 100,   0, 100,   0 }
    };
    return (int)ATTR_FIX_LV1[atk_ele][def_ele];
}

/* Pre-renewal weapon size modifier % from db/pre-re/size_fix.yml @ 1ca3e77009 (WP-A31..WP-A34).
 * Bare hands / starter Knife (weapon_id <= 0) has no size penalty (100% vs all sizes). */
int ro_weapon_size_mod(int weapon_id, int size) {
    if (weapon_id <= 0) return 100;
    if (size < RO_SIZE_SMALL) size = RO_SIZE_SMALL;
    if (size > RO_SIZE_LARGE) size = RO_SIZE_LARGE;
    int wclass = ro_item_weapon_class(weapon_id);
    if (wclass == WC_NONE) return 100;
    static const uint8_t SIZE_MOD[15][3] = {
        /* Small, Medium, Large */
        { 100, 100, 100 }, /* WC_NONE */
        { 100,  75,  50 }, /* WC_DAGGER */
        {  75, 100,  75 }, /* WC_1HSWORD */
        {  75,  75, 100 }, /* WC_2HSWORD */
        {  75,  75, 100 }, /* WC_1HSPEAR */
        {  75,  75, 100 }, /* WC_2HSPEAR */
        {  50,  75, 100 }, /* WC_AXE */
        { 100, 100, 100 }, /* WC_ROD */
        { 100, 100,  75 }, /* WC_BOW */
        {  75, 100,  75 }, /* WC_KATAR */
        {  75, 100, 100 }, /* WC_MACE */
        { 100, 100,  50 }, /* WC_BOOK */
        { 100,  75,  50 }, /* WC_KNUCKLE */
        {  75, 100,  75 }, /* WC_INSTRUMENT */
        {  75, 100,  50 }  /* WC_WHIP */
    };
    uint8_t wc = (wclass > 0 && wclass < 15) ? (uint8_t)wclass : 0;
    return (int)SIZE_MOD[wc][size];
}

/* Pre-renewal player attack cooldown in ticks (40 ticks = 1.0s baseline at AGI 10, DEX 10;
 * scales faster with AGI/DEX, -30% when KN_TWOHANDQUICKEN or Adrenaline Rush is active, and ASPD potions). */
int ro_player_atk_cd(const RoPlayer *p) {
    if (!p) return 40;
    RoJobStatBonus jb = ro_job_bonus_stats((RoJobId)p->job_id, p->job_level);
    int agi = p->agi + jb.agi + (p->inc_agi_t > 0 ? 2 + p->inc_agi_lv : 0);
    int dex = p->dex + jb.dex + (p->blessing_t > 0 ? p->blessing_lv : 0);
    int bonus = (agi > 10 ? (agi - 10) / 5 : 0) + (dex > 10 ? (dex - 10) / 10 : 0);
    int cd = 40 - bonus;
    if (p->quicken_t > 0)
        cd = (cd * 70) / 100;
    if (p->aspd_buff_t > 0 && p->aspd_buff_pct > 0)
        cd = (cd * (100 - p->aspd_buff_pct)) / 100;
    if (cd < 10) cd = 10;
    if (cd > 40) cd = 40;
    return cd;
}

/* ---------------- evidence trace ---------------- */

/* One JSON object per line, written only when --trace is given: the device build must not pay for it.
 * Every player-visible event already goes through ro_msg, so that is the single place to hook: a hand-play
 * session then carries its own evidence for shops, travel, combat and level-ups, with the position it
 * happened at. The camera step is renderer state, so main reports it through ro_trace_yaw. */
static FILE *trace_f;
static int trace_yaw;

static void trace_escape(const char *s, char *out, size_t n) {
    size_t o = 0;
    for (; *s && o + 7 < n; s++) {
        unsigned char c = (unsigned char)*s;
        if (c == '"' || c == '\\') { out[o++] = '\\'; out[o++] = (char)c; }
        else if (c < 0x20) o += (size_t)snprintf(out + o, n - o, "\\u%04x", c);
        else out[o++] = (char)c;
    }
    out[o] = 0;
}

int ro_trace_open(const char *path) {
    ro_trace_close();
    if (!path || !*path) return 0;
    trace_f = fopen(path, "w");
    return trace_f != NULL;
}

void ro_trace_close(void) {
    if (trace_f) fclose(trace_f);
    trace_f = NULL;
    trace_yaw = 0;
}

void ro_trace_yaw(int yaw_step) { trace_yaw = yaw_step; }

void ro_trace_mark(const RoWorld *w, const char *kind, const char *text) {
    if (!trace_f) return;
    /* worst case for an 80-byte message is 6 bytes per control character */
    char esc[512];
    trace_escape(text ? text : "", esc, sizeof esc);
    fprintf(trace_f, "{\"t\":%d,\"map\":\"%s\",\"x\":%.0f,\"y\":%.0f,\"yaw\":%d,\"lv\":%d,"
                     "\"hp\":%d,\"sp\":%d,\"zeny\":%d,\"kind\":\"%s\",\"msg\":\"%s\"}\n",
            w->tick, w->map.name, (double)RO_PL(w)->pos.x, (double)RO_PL(w)->pos.y, trace_yaw, RO_PL(w)->level,
            RO_PL(w)->hp, RO_PL(w)->sp, RO_PL(w)->gold, kind ? kind : "event", esc);
    fflush(trace_f);   /* a device run can be switched off mid-session: never leave a buffered tail */
}

void ro_msg(RoWorld *w, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(RO_PL(w)->msg, sizeof RO_PL(w)->msg, fmt, ap);
    va_end(ap);
    RO_PL(w)->msg_t = 160; /* 4 s */
    ro_trace_mark(w, "event", RO_PL(w)->msg);
}

static void sfx(RoWorld *w, int kind, int mon_type) {
    if (w->n_sfx < RO_MAX_SFX) w->sfx[w->n_sfx++] = (RoSfx){ kind, mon_type };
}

/* ---------------- world lifecycle ---------------- */

static void spawn_monster_def(RoWorld *w, int i, int mon_type, int tx, int ty, int is_slave, int master_idx) {
    RoMonster *m = &w->mons[i];
    const RoMonDef *d = ro_mon_def(mon_type);
    memset(m, 0, sizeof *m);
    m->id = i;
    m->type = mon_type;
    m->pos.x = (float)(tx * RO_TILE);
    m->pos.y = (float)(ty * RO_TILE);
    m->facing = 0;
    m->hp = m->max_hp = d->hp;
    m->atk_min = d->atk_min; m->atk_max = d->atk_max;
    m->def = d->def; m->agi = d->agi; m->vit = d->vit; m->dex = d->dex; m->luk = d->luk;
    m->mlevel = d->level;
    m->exp = d->exp;
    m->state = is_slave ? RO_MON_CHASE : RO_MON_IDLE;
    m->spawn_tx = tx; m->spawn_ty = ty;
    m->wander_t = ro_rand_range(w, 120, 480);
    m->wander_dir = ro_rand_range(w, 0, 7);
    m->is_slave = is_slave;
    m->master_idx = master_idx;
}

static void spawn_monster_at(RoWorld *w, int i, int tx, int ty) {
    spawn_monster_def(w, i, w->map.mon_type[i], tx, ty, 0, -1);
}

/* Script NPCs of w->map from <dir>/<map>.rnpc: the visible ones join map.npcs after the shops, then every
 * OnInit runs. A map without an .rnpc has none. */
static void attach_scripts(RoWorld *w) {
    w->touch_npc = 0;
    if (!w->vm) return;
    char path[512];
    if (snprintf(path, sizeof path, "%s/%s.rnpc", w->dir, w->map.name) >= (int)sizeof path) return;
    ro_vm_load(w->vm, path);
    int n = ro_vm_npc_count(w->vm), dropped = 0;
    for (int i = 0; i < n; i++) {
        const RoScriptNpc *s = ro_vm_npc(w->vm, i);
        if (!s->sprite) continue;                     /* invisible: OnTouch areas and helpers */
        if (w->map.n_npcs >= RO_MAX_NPCS || s->x >= w->map.w || s->y >= w->map.h) { dropped++; continue; }
        RoNpc *np = &w->map.npcs[w->map.n_npcs++];
        memset(np, 0, sizeof *np);
        np->x = s->x; np->y = s->y; np->dir = s->dir;
        snprintf(np->name, sizeof np->name, "%.*s", (int)strcspn(s->name, "#:"), s->name);
        snprintf(np->sprite, sizeof np->sprite, "%s", s->sprite);
        np->script = i + 1;
        np->hidden = s->hidden;
    }
    if (dropped) fprintf(stderr, "npc scripts: %d NPCs on %s not placed (over %d or off the map)\n", dropped,
                         w->map.name, RO_MAX_NPCS);
    for (int i = 0; i < n; i++) ro_vm_start(w, i, RO_EV_INIT);
}

/* Monsters and ground items of the freshly loaded w->map. */
static void populate(RoWorld *w) {
    w->n_mons = w->map.n_mons;
    for (int i = 0; i < w->n_mons; i++) spawn_monster_at(w, i, w->map.mon_tx[i], w->map.mon_ty[i]);
    w->n_items = w->map.n_items;
    for (int i = 0; i < w->n_items; i++) {
        w->items[i].id = i;
        w->items[i].type = w->map.item_type[i];
        w->items[i].pos.x = (float)(w->map.item_tx[i] * RO_TILE);
        w->items[i].pos.y = (float)(w->map.item_ty[i] * RO_TILE);
        w->items[i].bob_t = ro_rand_range(w, 0, 40);
    }
}

/* Put the player on the walkable cell nearest (x, y); 0 if there is none within 8 cells. */
static int place_player(RoWorld *w, int x, int y) {
    for (int r = 0; r <= 8; r++)
        for (int dy = -r; dy <= r; dy++)
            for (int dx = -r; dx <= r; dx++) {
                if (abs(dx) != r && abs(dy) != r) continue;
                RVec2 p = { (float)((x + dx) * RO_TILE), (float)((y + dy) * RO_TILE) };
                if (ro_can_move_box(w, p)) { RO_PL(w)->pos = p; return 1; }
            }
    return 0;
}

int ro_world_new(RoWorld *w, const char *map_path) {
    memset(w, 0, sizeof *w);
    w->n_players = 1;
    const char *slash = strrchr(map_path, '/');
    int dl = slash ? (int)(slash - map_path) : 1;
    if (dl >= (int)sizeof w->dir) return 0;
    snprintf(w->dir, sizeof w->dir, "%.*s", dl, slash ? map_path : ".");
    if (!parse_map_file(&w->map, map_path)) { memset(w, 0, sizeof *w); return 0; }
    w->rng = 0xC0FFEEu;
    w->vm = ro_vm_new();
    populate(w);
    RoPlayer *p = RO_PL(w);
    p->pos.x = (float)(w->map.spawn_x * RO_TILE);
    p->pos.y = (float)(w->map.spawn_y * RO_TILE);
    p->facing = 0;
    p->job_id = RO_JOB_NOVICE;
    p->level = 1; p->job_level = 1;
    p->exp = 0; p->exp_next = ro_exp_next(1);
    p->job_exp = 0; p->job_exp_next = ro_job_exp_next(p->job_id, 1);
    p->bash_lv = 0;
    p->str = 10; p->agi = 10; p->vit = 10; p->int_ = 10; p->dex = 10; p->luk = 10;
    p->gold = 0;
    /* A new game starts with the client's basic sword and no armour, which keeps the damage numbers the
     * hardcoded RO_WEAPON_ATK produced before weapon ATK became a field. */
    p->weapon_atk = RO_WEAPON_ATK;
    p->armor_def = 0;
    p->equip_weapon = 0;
    p->equip_armor = 0;
    ro_recalc_stats(p);
    p->hp = p->max_hp; p->sp = p->max_sp;
    memcpy(w->save_map, w->map.name, sizeof w->save_map);
    w->save_x = w->map.spawn_x; w->save_y = w->map.spawn_y;
    w->talk_npc = -1;
    w->pending_job = -1;
    attach_scripts(w);
    return 1;
}

void ro_world_free(RoWorld *w) {
    free(w->map.tiles);
    w->map.tiles = NULL;
    ro_vm_free(w->vm);
    w->vm = NULL;
}

static int load_named_map(RoMap *m, const char *dir, const char *name) {
    char path[512];
    if (snprintf(path, sizeof path, "%s/%s.rmap", dir, name) >= (int)sizeof path) return 0;
    return parse_map_file(m, path);
}

/* dy_ra = 1: y is an rAthena row (counted from the south), flipped against the loaded map's height; with
 * x = y = 0 that is rAthena's "random cell", the first walkable one of a few random draws. */
static int world_goto(RoWorld *w, const char *name, int x, int y, int dy_ra) {
    static RoMap m;                                  /* ~13 KB of spawn tables: keep it off the stack */
    if (!load_named_map(&m, w->dir, name)) return 0;
    if (dy_ra && x == 0 && y == 0) {
        x = m.spawn_x; y = m.spawn_y;
        for (int k = 0; k < 200; k++) {
            int rx = ro_rand_range(w, 0, m.w - 1), ry = ro_rand_range(w, 0, m.h - 1);
            if (map_cell_walkable(&m, rx, ry)) { x = rx; y = ry; break; }
        }
    } else if (dy_ra) {
        y = m.h - 1 - y;
    }
    RoMap old = w->map;
    w->map = m;
    if (!place_player(w, x, y)) {
        w->map = old;
        map_reset(&m);
        return 0;
    }
    free(old.tiles);
    memset(&m, 0, sizeof m);
    populate(w);
    attach_scripts(w);
    w->map_gen++;
    w->warp_cd = 40;
    w->bash_flash_t = 0;
    memset(w->pops, 0, sizeof w->pops);
    w->talk_npc = -1;
    ro_trace_mark(w, "map", name);   /* no-op without --trace: the map a warp landed on is evidence */
    return 1;
}

int ro_world_goto(RoWorld *w, const char *name, int x, int y) { return world_goto(w, name, x, y, 0); }
int ro_world_goto_ra(RoWorld *w, const char *name, int x, int y) { return world_goto(w, name, x, y, 1); }

int ro_map_height(const RoWorld *w, const char *name) {
    if (strcmp(name, w->map.name) == 0) return w->map.h;
    char path[512];
    uint8_t b[8];
    if (snprintf(path, sizeof path, "%s/%s.rmap", w->dir, name) >= (int)sizeof path) return 0;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    int ok = fread(b, 1, 8, f) == 8 && memcmp(b, "RMAP", 4) == 0;
    fclose(f);
    return ok ? (int)(b[6] | b[7] << 8) : 0;
}

static int map_file_exists(const RoWorld *w, const char *name) {
    char path[512];
    if (snprintf(path, sizeof path, "%s/%s.rmap", w->dir, name) >= (int)sizeof path) return 0;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    fclose(f);
    return 1;
}

/* ---------------- combat helpers ---------------- */

/* 8-way facing from a direction vector. A component counts only if it is at
 * least ~40% of the other (about 22 degrees), so chasing monsters walk straight
 * instead of zig-zagging diagonally when the target is almost in line. */
static int ro_facing_f(float fx, float fy) {
    float ax = fabsf(fx), ay = fabsf(fy);
    int dx = ax >= 0.4f * ay && ax > 0.0f ? (fx > 0 ? 1 : -1) : 0;
    int dy = ay >= 0.4f * ax && ay > 0.0f ? (fy > 0 ? 1 : -1) : 0;
    if (dx > 0 && dy < 0) return 5;
    if (dx > 0 && dy > 0) return 4;
    if (dx < 0 && dy < 0) return 6;
    if (dx < 0 && dy > 0) return 7;
    if (dx > 0) return 1;
    if (dx < 0) return 3;
    if (dy < 0) return 2;
    return 0;
}

static int ro_facing(int dx, int dy) {
    if (dx > 0 && dy < 0) return 5;
    if (dx > 0 && dy > 0) return 4;
    if (dx < 0 && dy < 0) return 6;
    if (dx < 0 && dy > 0) return 7;
    if (dx > 0) return 1;
    if (dx < 0) return 3;
    if (dy < 0) return 2;
    return 0;
}

static const float DIRV[8][2] = {
    { 0, 1 }, { 1, 0 }, { 0, -1 }, { -1, 0 },
    { 0.7071f, 0.7071f }, { 0.7071f, -0.7071f },
    { -0.7071f, -0.7071f }, { -0.7071f, 0.7071f }
};

static int ro_box_overlap(RVec2 a, RVec2 b) {
    /* 24x24 hitboxes as in ro_can_move_box */
    float ax0 = a.x + 12, ax1 = a.x + 36, ay0 = a.y + 24, ay1 = a.y + 48;
    float bx0 = b.x + 12, bx1 = b.x + 36, by0 = b.y + 24, by1 = b.y + 48;
    return ax0 < bx1 && bx0 < ax1 && ay0 < by1 && by0 < ay1;
}

static int ro_find_attack_target(const RoWorld *w) {
    const RoPlayer *p = RO_PL(w);
    float px = p->pos.x + 24, py = p->pos.y + 24;
    int best = -1;
    float best_d = 64.0f * 64.0f;
    for (int i = 0; i < w->n_mons; i++) {
        const RoMonster *m = &w->mons[i];
        if (m->state == RO_MON_DEAD) continue;
        float dx = m->pos.x + 24 - px, dy = m->pos.y + 24 - py;
        float d = dx * dx + dy * dy;
        if (d < best_d) { best_d = d; best = i; }
    }
    return best;
}

int ro_attack_target(const RoWorld *w) { return ro_find_attack_target(w); }

static void ro_player_die(RoWorld *w) {
    RoPlayer *p = RO_PL(w);
    p->hp = p->max_hp;
    char where[RO_NAME_LEN];
    memcpy(where, w->save_map, sizeof where);
    if (strcmp(where, w->map.name) == 0 ? place_player(w, w->save_x, w->save_y)
                                        : ro_world_goto(w, where, w->save_x, w->save_y)) {
        ro_msg(w, "You died. Respawned at %s.", where);
    } else {
        p->pos.x = (float)(w->map.spawn_x * RO_TILE);
        p->pos.y = (float)(w->map.spawn_y * RO_TILE);
        ro_msg(w, "You died.");
    }
}

/* Drop item `id` near pos (a free slot required; otherwise the drop is lost, like a full RO cell stack). */
static void drop_item(RoWorld *w, int id, RVec2 pos) {
    if (w->n_items >= RO_MAX_GROUND_ITEMS) return;
    RVec2 at = { pos.x + (float)ro_rand_range(w, -12, 12), pos.y + (float)ro_rand_range(w, -8, 8) };
    if (!ro_can_move_box(w, at)) at = pos;
    int idx = w->n_items++;
    w->items[idx].id = idx;
    w->items[idx].type = id;
    w->items[idx].pos = at;
    w->items[idx].bob_t = 0;
}

static int respawn_ticks(RoWorld *w, int i) {
    int d1 = w->map.mon_delay[i][0], d2 = w->map.mon_delay[i][1];
    if (d1 < RO_MIN_RESPAWN_MS) d1 = RO_MIN_RESPAWN_MS;
    long ms = (long)d1 + (d2 > 0 ? ro_rand_range(w, 0, d2) : 0);
    return (int)(ms / RO_TICK_MS);
}

/* Boss/MVP and explicit status immunity both prevent Poison and Stun. */
int ro_mon_apply_status(RoMonster *m, int poison_t, int stun_t) {
    if (!m || m->state == RO_MON_DEAD || ro_mon_is_boss(m->type) ||
        (ro_mon_def(m->type)->mode & RO_MD_STATUSIMMUNE)) return 0;
    int applied = 0;
    if (poison_t > 0 && poison_t > m->status_poison_t) { m->status_poison_t = poison_t; applied = 1; }
    if (stun_t > 0 && stun_t > m->status_stun_t) { m->status_stun_t = stun_t; applied = 1; }
    return applied;
}

static int pick_mvp_reward_item(RoWorld *w) {
    static const int POOL[] = { ITEM_YGGDRASIL_BERRY, ITEM_ORIDECON, ITEM_ELUNIUM, ITEM_ROYAL_JELLY };
    int valid[4], n = 0;
    for (int k = 0; k < 4; k++)
        if (ro_item_known(POOL[k])) valid[n++] = POOL[k];
    if (n > 0) return valid[ro_rand_range(w, 0, n - 1)];
    return ro_item_known(ITEM_POTION) ? ITEM_POTION : 0;
}

/* Kill: base EXP, job EXP and the rAthena drop table (each entry rolls Rate/10000). RO monsters drop no zeny; it
 * comes from selling loot. Boss monsters (RO_MD_BOSS / RO_MD_MVP) grant +50% MVP bonus EXP, a guaranteed MVP
 * reward drop, and dismiss their summoned slaves (WP-A54, #162). */
static void ro_kill_monster(RoWorld *w, RoMonster *m) {
    const RoMonDef *d = ro_mon_def(m->type);
    int boss = ro_mon_is_boss(m->type);
    int midx = (int)(m - w->mons);
    m->state = RO_MON_DEAD;
    m->status_poison_t = 0;
    m->status_stun_t = 0;
    m->respawn_cd = m->is_slave ? 0 : respawn_ticks(w, m->id);
    sfx(w, RO_SFX_MON_DIE, m->type);
    /* Pre-renewal RO rule: boss-summoned slaves (is_slave==1) yield no EXP, drops, or kill-count credit.
     * NPC quest-spawned mobs (is_slave==2) yield full EXP, drops, and kill-count credit, but never respawn. */
    if (m->is_slave == 1) {
        ro_msg(w, "%s minion defeated.", d->name);
        return;
    }
    w->kills++;
    RoPlayer *qp = RO_PL(w);
    if (qp->quest_state == 1 && m->type == MON_PORING) {
        if (qp->quest_kills < 9999) qp->quest_kills++;
        ro_msg(w, "Poring killed: %d/%d", qp->quest_kills, RO_QUEST_PORING_TARGET);
    }
    int bexp = m->exp;
    int jexp = d->job_exp;
    if (boss) {
        bexp += bexp / 2;
        jexp += jexp / 2;
        sfx(w, RO_SFX_LEVELUP, 0);
        int reward = pick_mvp_reward_item(w);
        if (reward > 0) drop_item(w, reward, m->pos);
        for (int k = 0; k < w->n_mons; k++) {
            if (w->mons[k].is_slave && w->mons[k].master_idx == midx && w->mons[k].state != RO_MON_DEAD) {
                w->mons[k].hp = 0;
                w->mons[k].state = RO_MON_DEAD;
                w->mons[k].respawn_cd = 0;
            }
        }
        ro_msg(w, "MVP! %s defeated! +%d EXP", d->name, bexp);
    } else {
        ro_msg(w, "%s defeated! +%d EXP", d->name, bexp);
    }
    for (int k = 0; k < d->n_drops; k++)
        if (ro_rand_range(w, 0, 9999) < d->drops[k].rate) drop_item(w, d->drops[k].item, m->pos);
    if (m->loot_item > 0) {
        drop_item(w, m->loot_item, m->pos);
        m->loot_item = 0;
    }
    ro_gain_exp(w, bexp, jexp);
}

/* Base and job EXP with the level-ups they reach (kills, and the getexp script command). */
void ro_gain_exp(RoWorld *w, int bexp, int jexp) {
    RoPlayer *p = RO_PL(w);
    if (bexp > 0) p->exp = bexp > 0x7FFFFFFF - p->exp ? 0x7FFFFFFF : p->exp + bexp;
    if (jexp > 0) p->job_exp = jexp > 0x7FFFFFFF - p->job_exp ? 0x7FFFFFFF : p->job_exp + jexp;
    if (p->job_exp_next <= 0) p->job_exp_next = ro_job_exp_next(p->job_id, p->job_level);
    int max_jlv = ro_job_max_job_lv((RoJobId)p->job_id);
    while (p->job_level < max_jlv && p->job_exp >= p->job_exp_next) {
        p->job_exp -= p->job_exp_next;
        p->job_level++;
        /* SM_BASH / SM_SWORD / SM_RECOVERY: ro_recalc_stats below re-derives the skill level from job_level
         * (see sync_class_skills) and never lowers it. */
        sfx(w, RO_SFX_LEVELUP, 0);
        ro_recalc_stats(p);
        p->hp = p->max_hp;
        p->sp = p->max_sp;
        p->job_exp_next = ro_job_exp_next(p->job_id, p->job_level);
        ro_msg(w, "Job level up! Now job level %d", p->job_level);
    }
    while (p->level < RO_MAX_LEVEL && p->exp >= p->exp_next) {
        p->exp -= p->exp_next;
        p->level++;
        sfx(w, RO_SFX_LEVELUP, 0);
        p->status_points += ro_status_points_gain(p->level);
        ro_recalc_stats(p);
        p->hp = p->max_hp;
        p->sp = p->max_sp;
        p->exp_next = ro_exp_next(p->level);
        ro_msg(w, "Level up! Now level %d (+%d status points)", p->level, ro_status_points_gain(p->level));
    }
}

/* ---- combat, rAthena pre-renewal (src/map/battle.cpp @ 1ca3e77009) ----
 * hit rate: battle_calc_weapon_attack's is_attack_hitting: 80 + hit - flee, clamped to [5, 100]
 * crit: is_attack_critical: player cri (1/10 %) - target LUK*2, a crit always hits, uses max weapon ATK
 * weapon damage: battle_calc_base_damage: min = DEX * (80 + 20*weapon level) / 100 capped at max
 * defence: battle_calc_defense: dmg * (100 - DEF) / 100 - vit_def;
 *   player vit_def = 0.3*VIT + rnd(0, VIT^2/150 - 0.3*VIT - 1) + 0.5*VIT, monster vit_def = VIT + rnd % (VIT/20)^2
 * Mobs neither crit nor perfect-dodge here (battle.conf enable_critical 17, enable_baseatk 0x9: players only). */
static int ro_hit_roll(RoWorld *w, int rate) {
    if (rate < 5) rate = 5;
    if (rate > 100) rate = 100;
    return ro_rand_range(w, 0, 99) < rate;
}

static int ro_mob_vit_def(RoWorld *w, int vit) {
    int sq = (vit / 20) * (vit / 20);
    return vit + (sq > 0 ? (int)(ro_rng(w) % (uint32_t)sq) : 0);
}

static int ro_pc_vit_def(RoWorld *w, int vit) {
    int v = 3 * vit / 10;
    int hi = vit * vit / 150 - 3 * vit / 10 - 1;
    return v + ro_rand_range(w, 0, hi > 0 ? hi : 0) + vit / 2;
}

/* Queue a floating number at a world position; the oldest one is replaced when all slots are busy. */
static void ro_dmg_pop(RoWorld *w, RVec2 pos, int value, int kind) {
    RoDmgPop *slot = &w->pops[0];
    for (int i = 0; i < RO_MAX_DMG_POPS; i++) {
        if (w->pops[i].t <= 0) { slot = &w->pops[i]; break; }
        if (w->pops[i].t < slot->t) slot = &w->pops[i];
    }
    slot->pos = pos; slot->value = value; slot->kind = kind; slot->t = RO_DMG_POP_TICKS;
}

/* Turn a hit monster on the player (if mobile or able to attack), and alert nearby idle same-species
 * monsters when RO_MD_ASSIST is set (rAthena pre-renewal assist pack behavior). */
static void alert_monster_hit(RoWorld *w, RoMonster *m) {
    const RoMonDef *d = ro_mon_def(m->type);
    if (d->mode & (RO_MD_CANMOVE | RO_MD_CANATTACK)) m->state = RO_MON_CHASE;
    if (!(d->mode & RO_MD_ASSIST)) return;
    int cells = d->skill_range > 0 ? d->skill_range : 11;
    float r2 = (float)(cells * RO_TILE) * (float)(cells * RO_TILE);
    for (int i = 0; i < w->n_mons; i++) {
        RoMonster *o = &w->mons[i];
        if (o == m || o->state != RO_MON_IDLE || o->type != m->type) continue;
        float dx = o->pos.x - m->pos.x, dy = o->pos.y - m->pos.y;
        if (dx * dx + dy * dy <= r2 && (d->mode & (RO_MD_CANMOVE | RO_MD_CANATTACK)))
            o->state = RO_MON_CHASE;
    }
}

enum HitModifier { FLAT_HIT, BASH_ACCURACY };
/* Bash scales the final HIT/FLEE rate before clamping, and cannot critical (pre-re SM_BASH). */
static void ro_player_hit(RoWorld *w, int target, int mult_pct, int hit_bonus, enum HitModifier modifier, const char *skill) {
    RoPlayer *p = RO_PL(w);
    RoMonster *m = &w->mons[target];
    int cri = p->cri - m->luk * 2;
    int crit = modifier != BASH_ACCURACY && cri > 0 && ro_rand_range(w, 0, 999) < cri;
    int rate = 80 + p->hit - (m->mlevel + m->agi);
    rate += modifier == BASH_ACCURACY ? rate * hit_bonus / 100 : hit_bonus;
    /* a hit monster turns on the player (passive monsters only fight back) if it can move or attack */
    alert_monster_hit(w, m);
    if (!crit && !ro_hit_roll(w, rate)) {
        ro_msg(w, "You missed %s.", ro_mon_def(m->type)->name);
        ro_dmg_pop(w, m->pos, 0, 2);
        return;
    }
    int wmax = p->weapon_atk > 0 ? p->weapon_atk : 0;
    int wlv = ro_item_weapon_lv(p->equip_weapon);
    int dex = p->dex + ro_job_bonus_stats((RoJobId)p->job_id, p->job_level).dex;
    int wmin = dex * (80 + wlv * 20) / 100;
    if (wmin > wmax) wmin = wmax;
    int weapon = (crit || p->maximize_t > 0) ? wmax
               : wmin + (wmax > wmin ? (int)(ro_rng(w) % (uint32_t)(wmax - wmin)) : 0);
    if (p->refine_weapon > 0) {
        weapon += ro_refine_weapon_atk(wlv, p->refine_weapon);
        int omax = ro_refine_overupgrade_max(wlv, p->refine_weapon);
        if (omax > 0) weapon += ro_rand_range(w, 1, omax);
    }
    if (p->impositio_t > 0) weapon += p->impositio_atk;
    weapon = (weapon * ro_weapon_size_mod(p->equip_weapon, ro_mon_size(m->type))) / 100;
    if (p->magnum_t > 0) weapon = (weapon * 120) / 100;
    /* SM_SWORD / Knight mastery is weapon ATK: it rides in before DEF mitigates, like rAthena's status calc. */
    int d = (weapon + p->atk + ro_weapon_mastery_atk(p)) * mult_pct / 100;
    /* Elemental modifier when weapon_ele is non-Neutral (WP-A20) */
    if (p->weapon_ele > RO_ELE_NEUTRAL && p->weapon_ele < RO_ELE_COUNT) {
        int emod = ro_ele_mod(p->weapon_ele, ro_mon_element(m->type));
        d = (d * emod) / 100;
    }
    /* Racial / Size / Elemental card modifiers (WP-A44, #166) */
    if (p->card_weapon == ITEM_SKEL_WORKER_CARD && ro_mon_size(m->type) == RO_SIZE_MEDIUM)
        d = (d * 115) / 100;
    if (p->card_weapon == ITEM_DESERT_WOLF_CARD && ro_mon_size(m->type) == RO_SIZE_SMALL)
        d = (d * 115) / 100;
    if (p->card_weapon == ITEM_MINOROUS_CARD && ro_mon_size(m->type) == RO_SIZE_LARGE)
        d = (d * 115) / 100;
    if (p->card_weapon == ITEM_HYDRA_CARD && ro_mon_race(m->type) == RO_RACE_DEMIHUMAN)
        d = (d * 120) / 100;
    if ((p->card_weapon == ITEM_MANDRAGORA_CARD && ro_mon_element(m->type) == RO_ELE_WIND) ||
        (p->card_weapon == ITEM_VADON_CARD      && ro_mon_element(m->type) == RO_ELE_FIRE) ||
        (p->card_weapon == ITEM_DRAINLIAR_CARD  && ro_mon_element(m->type) == RO_ELE_WATER) ||
        (p->card_weapon == ITEM_KAHO_CARD       && ro_mon_element(m->type) == RO_ELE_EARTH))
        d = (d * 120) / 100;
    const RoItemExt *card = find_additional_card(p->card_weapon);
    if (card && (card->card_size == ro_mon_size(m->type) ||
                 card->card_race == ro_mon_race(m->type) ||
                 card->card_ele == ro_mon_element(m->type)))
        d = d * (100 + card->card_bonus_pct) / 100;
    /* Thief / Assassin / Rogue Double Attack on normal attack with dagger (WP-A24) */
    int dbl = 0;
    if (mult_pct == 100 && ro_double_attack_chance(p) > 0 && ro_rand_range(w, 0, 99) < ro_double_attack_chance(p)) {
        d *= 2;
        dbl = 1;
    }
    d = d * (100 - m->def) / 100 - ro_mob_vit_def(w, m->vit);
    if (d < 1) d = 1;
    if (m->lex_aeterna) { d *= 2; m->lex_aeterna = 0; }
    m->hp -= d;
    ro_dmg_pop(w, m->pos, d, crit ? 1 : 0);
    sfx(w, mult_pct > 100 ? RO_SFX_BASH : RO_SFX_HIT, m->type);
    if (m->hp > 0) sfx(w, RO_SFX_MON_DAMAGE, m->type);
    ro_msg(w, "%s %s for %d%s", dbl ? "Double Attack!" : skill, ro_mon_def(m->type)->name, d, crit ? " (crit!)" : "");
    if (m->hp <= 0) ro_kill_monster(w, m);
}

static void ro_player_attack(RoWorld *w, int target) { ro_player_hit(w, target, 100, 0, FLAT_HIT, "Hit"); }

static void ro_monster_attack(RoWorld *w, RoMonster *m) {
    RoPlayer *p = RO_PL(w);
    p->sitting = 0; /* taking a swing wakes a sitting player (WP-A50) */
    sfx(w, RO_SFX_MON_ATTACK, m->type);
    if (ro_rand_range(w, 0, 999) < p->flee2 || !ro_hit_roll(w, 80 + m->mlevel + m->dex - p->flee)) {
        ro_msg(w, "%s missed you.", ro_mon_def(m->type)->name);
        return;
    }
    /* Crusader Auto Guard (WP-A26) */
    int guard_pct = ro_auto_guard_chance(p);
    if (guard_pct > 0 && ro_rand_range(w, 0, 99) < guard_pct) {
        ro_msg(w, "Auto Guard blocked %s!", ro_mon_def(m->type)->name);
        return;
    }
    /* Priest Kyrie Eleison barrier (WP-A29) */
    if (p->kyrie_t > 0 && p->kyrie_hits > 0 && p->kyrie_hp > 0) {
        int raw = m->atk_min + (m->atk_max > m->atk_min ? (int)(ro_rng(w) % (uint32_t)(m->atk_max - m->atk_min)) : 0);
        p->kyrie_hp -= raw;
        p->kyrie_hits--;
        if (p->kyrie_hp <= 0 || p->kyrie_hits <= 0) {
            p->kyrie_t = 0;
            p->kyrie_hits = 0;
            p->kyrie_hp = 0;
        }
        ro_msg(w, "Kyrie Eleison absorbed %s's attack!", ro_mon_def(m->type)->name);
        return;
    }
    int atk = m->atk_min + (m->atk_max > m->atk_min ? (int)(ro_rng(w) % (uint32_t)(m->atk_max - m->atk_min)) : 0);
    int edef = 0;
    if (p->endure_t > 0 && p->endure_hits > 0) {
        edef = 5;
        if (--p->endure_hits <= 0) p->endure_t = 0;
    }
    int vdef = p->status_poison_t > 0 ? (p->def * 75) / 100 : p->def;
    int d = atk - ro_pc_vit_def(w, vdef) - p->armor_def - ro_refine_armor_def(p->refine_armor) - edef;
    if (p->assumptio_t > 0) d = (d + 1) / 2;
    if (d < 1) d = 1;
    p->hp -= d;
    ro_dmg_pop(w, p->pos, d, 3);
    ro_msg(w, "%s hit you for %d", ro_mon_def(m->type)->name, d);
    if (p->hp <= 0) {
        ro_player_die(w);
        return;
    }
    /* Pre-renewal monster status infliction (#162): bosses and mid/high-level elemental monsters can apply
     * Poison, Curse, Blind, or Stun, resisted by player VIT / LUK / INT. */
    int boss = ro_mon_is_boss(m->type);
    if (boss || m->mlevel >= 15) {
        int ele = ro_mon_element(m->type);
        int applied = 0;
        if (ele == RO_ELE_POISON && p->status_poison_t == 0) {
            int rate = 15 * (100 - (p->vit > 95 ? 95 : p->vit)) / 100;
            if (rate > 0 && ro_rand_range(w, 0, 99) < rate) {
                p->status_poison_t = 400;
                applied = 1;
                ro_msg(w, "%s poisoned you!", ro_mon_def(m->type)->name);
            }
        } else if ((ele == RO_ELE_UNDEAD || ele == RO_ELE_SHADOW) && p->status_curse_t == 0) {
            int rate = 10 * (100 - (p->luk > 95 ? 95 : p->luk)) / 100;
            if (rate > 0 && ro_rand_range(w, 0, 99) < rate) {
                p->status_curse_t = 400;
                applied = 1;
                ro_msg(w, "%s cursed you!", ro_mon_def(m->type)->name);
            }
        } else if (ele == RO_ELE_SHADOW && p->status_blind_t == 0) {
            int rate = 10 * (100 - (p->int_ > 95 ? 95 : p->int_)) / 100;
            if (rate > 0 && ro_rand_range(w, 0, 99) < rate) {
                p->status_blind_t = 400;
                applied = 1;
                ro_msg(w, "%s blinded you!", ro_mon_def(m->type)->name);
            }
        }
        if (boss && p->status_stun_t == 0) {
            int rate = 12 * (100 - (p->vit > 95 ? 95 : p->vit)) / 100;
            if (rate > 0 && ro_rand_range(w, 0, 99) < rate) {
                p->status_stun_t = 80;
                applied = 1;
                ro_msg(w, "%s stunned you!", ro_mon_def(m->type)->name);
            }
        }
        if (applied) ro_recalc_stats(p);
    }
}

/* ---------------- items, storage, refinement & cards ---------------- */

int ro_inv_count(const RoPlayer *p, int type) {
    int n = 0;
    for (int i = 0; i < RO_MAX_INV; i++)
        if (p->inv[i] == type) n += p->inv_n[i];
    return n;
}

int ro_inv_add(RoPlayer *p, int type, int n) {
    if (!ro_item_known(type) || n <= 0 || n > RO_MAX_STACK) return 0;
    for (int i = 0; i < RO_MAX_INV; i++)
        if (p->inv[i] == type) {
            if (p->inv_n[i] + n > RO_MAX_STACK) return 0;
            p->inv_n[i] += n;
            return 1;
        }
    for (int i = 0; i < RO_MAX_INV; i++)
        if (p->inv[i] == ITEM_NONE) { p->inv[i] = type; p->inv_n[i] = n; return 1; }
    return 0;
}

int ro_inv_take(RoPlayer *p, int type) {
    for (int i = 0; i < RO_MAX_INV; i++)
        if (p->inv[i] == type && p->inv_n[i] > 0) {
            if (--p->inv_n[i] == 0) p->inv[i] = ITEM_NONE;
            return 1;
        }
    return 0;
}

/* Kafra Storage (WP-A51): 32 slots, excluded from ro_player_weight. */
int ro_storage_count(const RoPlayer *p, int type) {
    if (!p) return 0;
    int n = 0;
    for (int i = 0; i < RO_MAX_STORAGE; i++)
        if (p->storage[i] == type) n += p->storage_n[i];
    return n;
}

int ro_storage_put(RoWorld *w, int type, int n) {
    if (!w || !ro_item_known(type) || n <= 0 || ro_inv_count(RO_PL(w), type) < n) return 0;
    RoPlayer *p = RO_PL(w);
    int slot = -1;
    for (int i = 0; i < RO_MAX_STORAGE; i++) {
        if (p->storage[i] == type) {
            if (p->storage_n[i] + n > RO_MAX_STACK) return 0;
            slot = i;
            break;
        }
    }
    if (slot < 0) {
        if (n > RO_MAX_STACK) return 0;
        for (int i = 0; i < RO_MAX_STORAGE; i++)
            if (p->storage[i] == ITEM_NONE) { slot = i; break; }
    }
    if (slot < 0) { ro_msg(w, "Kafra storage full."); return 0; }
    for (int k = 0; k < n; k++) ro_inv_take(p, type);
    p->storage[slot] = type;
    p->storage_n[slot] += n;
    ro_msg(w, "Stored %d %s in Kafra storage.", n, ro_item_def(type)->name);
    return 1;
}

int ro_storage_take(RoWorld *w, int type, int n) {
    if (!w || n <= 0 || ro_storage_count(RO_PL(w), type) < n) return 0;
    RoPlayer *p = RO_PL(w);
    if (!ro_inv_add(p, type, n)) { ro_msg(w, "Inventory full."); return 0; }
    int rem = n;
    for (int i = 0; i < RO_MAX_STORAGE && rem > 0; i++) {
        if (p->storage[i] == type) {
            int take = p->storage_n[i] < rem ? p->storage_n[i] : rem;
            p->storage_n[i] -= take;
            rem -= take;
            if (p->storage_n[i] == 0) p->storage[i] = ITEM_NONE;
        }
    }
    ro_msg(w, "Withdrew %d %s from Kafra storage.", n, ro_item_def(type)->name);
    return 1;
}

/* Equipment refinement (WP-A36..WP-A39, db/pre-re/refine.yml @ 1ca3e77009). */
int ro_refine_weapon_atk(int weapon_lv, int refine) {
    if (refine <= 0 || weapon_lv <= 0) return 0;
    if (refine > RO_MAX_REFINE) refine = RO_MAX_REFINE;
    static const uint8_t ATK_PER_LV[5] = { 0, 2, 3, 5, 7 };
    int per = weapon_lv <= 4 ? (int)ATK_PER_LV[weapon_lv] : 7;
    return refine * per;
}

int ro_refine_overupgrade_max(int weapon_lv, int refine) {
    if (refine <= 0 || weapon_lv <= 0) return 0;
    if (refine > RO_MAX_REFINE) refine = RO_MAX_REFINE;
    static const uint8_t SAFE_LIMIT[5] = { 0, 7, 6, 5, 4 };
    static const uint8_t BONUS_PER[5]  = { 0, 3, 5, 8, 13 };
    int wlv = weapon_lv <= 4 ? weapon_lv : 4;
    int over = refine - (int)SAFE_LIMIT[wlv];
    return over > 0 ? over * (int)BONUS_PER[wlv] : 0;
}

int ro_refine_armor_def(int refine) {
    if (refine <= 0) return 0;
    if (refine > RO_MAX_REFINE) refine = RO_MAX_REFINE;
    return (refine * 2 + 1) / 3;
}

int ro_refine_success_rate(int weapon_lv, int next_ref) {
    if (next_ref <= 0) return 100;
    if (next_ref > RO_MAX_REFINE) return 0;
    static const uint8_t RATES[5][11] = {
        /* 0(Armor): +1..+4 100%, +5 60%, +6 40%, +7 40%, +8 20%, +9 20%, +10 10% */
        { 100, 100, 100, 100, 100,  60,  40,  40,  20,  20,  10 },
        /* 1(Lv1):   +1..+7 100%, +8 60%, +9 40%, +10 20% */
        { 100, 100, 100, 100, 100, 100, 100, 100,  60,  40,  20 },
        /* 2(Lv2):   +1..+6 100%, +7 60%, +8 40%, +9 20%, +10 20% */
        { 100, 100, 100, 100, 100, 100, 100,  60,  40,  20,  20 },
        /* 3(Lv3):   +1..+5 100%, +6 60%, +7 50%, +8 20%, +9 20%, +10 20% */
        { 100, 100, 100, 100, 100, 100,  60,  50,  20,  20,  20 },
        /* 4(Lv4):   +1..+4 100%, +5 60%, +6 40%, +7 40%, +8 20%, +9 20%, +10 10% */
        { 100, 100, 100, 100, 100,  60,  40,  40,  20,  20,  10 }
    };
    int idx = weapon_lv <= 0 ? 0 : (weapon_lv > 4 ? 4 : weapon_lv);
    return (int)RATES[idx][next_ref];
}

int ro_refine_equip(RoWorld *w, int slot) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (slot == RO_EQUIP_WEAPON) {
        if (p->equip_weapon <= 0 || p->refine_weapon >= RO_MAX_REFINE) return 0;
        int wlv = ro_item_weapon_lv(p->equip_weapon);
        int fee = wlv == 1 ? 50 : (wlv == 2 ? 200 : (wlv == 3 ? 5000 : 20000));
        if (p->gold < fee) { ro_msg(w, "Need %d zeny to refine weapon.", fee); return 0; }
        p->gold -= fee;
        int target = p->refine_weapon + 1;
        int rate = ro_refine_success_rate(wlv, target);
        if (ro_rand_range(w, 0, 99) < rate) {
            p->refine_weapon = target;
            sfx(w, RO_SFX_REFINE_OK, 0);
            ro_msg(w, "Refined %s to +%d!", ro_item_def(p->equip_weapon)->name, p->refine_weapon);
            return 1;
        } else {
            p->equip_weapon = 0;
            p->weapon_atk = RO_WEAPON_ATK;
            p->refine_weapon = 0;
            p->card_weapon = 0;
            p->quicken_t = 0;
            ro_recalc_stats(p);
            sfx(w, RO_SFX_REFINE_FAIL, 0);
            ro_msg(w, "Refinement failed! Weapon broke.");
            return -1;
        }
    } else if (slot == RO_EQUIP_ARMOR) {
        if (p->equip_armor <= 0 || p->refine_armor >= RO_MAX_REFINE) return 0;
        int fee = 2000;
        if (p->gold < fee) { ro_msg(w, "Need %d zeny to refine armor.", fee); return 0; }
        p->gold -= fee;
        int target = p->refine_armor + 1;
        int rate = ro_refine_success_rate(0, target);
        if (ro_rand_range(w, 0, 99) < rate) {
            p->refine_armor = target;
            sfx(w, RO_SFX_REFINE_OK, 0);
            ro_msg(w, "Refined %s to +%d!", ro_item_def(p->equip_armor)->name, p->refine_armor);
            return 1;
        } else {
            p->equip_armor = 0;
            p->refine_armor = 0;
            p->card_armor = 0;
            p->armor_def = ro_item_armor_def(p->equip_shield) + ro_item_armor_def(p->equip_head) +
                           ro_item_armor_def(p->equip_garment) + ro_item_armor_def(p->equip_foot) +
                           ro_item_armor_def(p->equip_acc);
            ro_recalc_stats(p);
            sfx(w, RO_SFX_REFINE_FAIL, 0);
            ro_msg(w, "Refinement failed! Armor broke.");
            return -1;
        }
    }
    return 0;
}

int ro_compound_card(RoWorld *w, int card_id) {
    if (!w || ro_item_def(card_id)->type != RO_ITEM_CARD) return 0;
    RoPlayer *p = RO_PL(w);
    if (ro_inv_count(p, card_id) <= 0) return 0;
    const RoItemExt *ext = find_additional_card(card_id);
    if (is_legacy_weapon_card(card_id) || (ext && (ext->flags & RO_IFLAG_CARD_WEAPON))) {
        if (p->equip_weapon <= 0) { ro_msg(w, "Equip a weapon first to compound %s.", ro_item_def(card_id)->name); return 0; }
        if (p->card_weapon > 0) { ro_msg(w, "Weapon card slot is already compounded."); return 0; }
        ro_inv_take(p, card_id);
        p->card_weapon = card_id;
        ro_recalc_stats(p);
        sfx(w, RO_SFX_CARD, 0);
        ro_msg(w, "Compounded %s into %s!", ro_item_def(card_id)->name, ro_item_def(p->equip_weapon)->name);
        return 1;
    }
    if (is_legacy_armor_card(card_id) || (ext && !(ext->flags & RO_IFLAG_CARD_WEAPON))) {
        if (p->equip_armor <= 0) { ro_msg(w, "Equip armor first to compound %s.", ro_item_def(card_id)->name); return 0; }
        if (p->card_armor > 0) { ro_msg(w, "Armor card slot is already compounded."); return 0; }
        ro_inv_take(p, card_id);
        p->card_armor = card_id;
        ro_recalc_stats(p);
        sfx(w, RO_SFX_CARD, 0);
        ro_msg(w, "Compounded %s into %s!", ro_item_def(card_id)->name, ro_item_def(p->equip_armor)->name);
        return 1;
    }
    return 0;
}

static int *equip_slot_ref(RoPlayer *p, int slot) {
    switch (slot) {
    case RO_EQUIP_WEAPON:  return &p->equip_weapon;
    case RO_EQUIP_ARMOR:   return &p->equip_armor;
    case RO_EQUIP_SHIELD:  return &p->equip_shield;
    case RO_EQUIP_HEAD:    return &p->equip_head;
    case RO_EQUIP_GARMENT: return &p->equip_garment;
    case RO_EQUIP_FOOT:    return &p->equip_foot;
    case RO_EQUIP_ACC:     return &p->equip_acc;
    default:               return NULL;
    }
}

static const int *equip_slot_view(const RoPlayer *p, int slot) {
    if (!p) return NULL;
    switch (slot) {
    case RO_EQUIP_WEAPON:  return &p->equip_weapon;
    case RO_EQUIP_ARMOR:   return &p->equip_armor;
    case RO_EQUIP_SHIELD:  return &p->equip_shield;
    case RO_EQUIP_HEAD:    return &p->equip_head;
    case RO_EQUIP_GARMENT: return &p->equip_garment;
    case RO_EQUIP_FOOT:    return &p->equip_foot;
    case RO_EQUIP_ACC:     return &p->equip_acc;
    default: return NULL;
    }
}

int ro_equip_id(const RoPlayer *p, int slot) {
    const int *v = equip_slot_view(p, slot);
    return v ? *v : 0;
}

static void recalc_equip_def(RoPlayer *p) {
    p->armor_def = ro_item_armor_def(p->equip_armor) +
                   ro_item_armor_def(p->equip_shield) +
                   ro_item_armor_def(p->equip_head) +
                   ro_item_armor_def(p->equip_garment) +
                   ro_item_armor_def(p->equip_foot) +
                   ro_item_armor_def(p->equip_acc);
}

int ro_player_weight(const RoPlayer *p) {
    if (!p) return 0;
    int w = 0;
    for (int i = 0; i < RO_MAX_INV; i++)
        if (p->inv[i] > 0 && p->inv_n[i] > 0)
            w += ro_item_def(p->inv[i])->weight * p->inv_n[i];
    int eq[7] = {
        p->equip_weapon, p->equip_armor, p->equip_shield,
        p->equip_head, p->equip_garment, p->equip_foot, p->equip_acc
    };
    for (int i = 0; i < 7; i++)
        if (eq[i] > 0) w += ro_item_def(eq[i])->weight;
    return w;
}

int ro_player_max_weight(const RoPlayer *p) {
    if (!p) return 2000;
    return ro_job_max_weight((RoJobId)p->job_id, p->str);
}

int ro_equip_item(RoWorld *w, int id) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    const RoItemDef *d = ro_item_def(id);
    int slot = ro_item_equip_slot(id);
    int *slot_ptr = equip_slot_ref(p, slot);
    if (!slot_ptr || ro_inv_count(p, id) <= 0) return 0;
    if (!ro_job_can_equip(p->job_id, id)) {
        ro_msg(w, "%s cannot equip %s.", ro_job_name((RoJobId)p->job_id), d->name);
        return 0;
    }
    int prev = *slot_ptr;
    int conflict_id = 0;
    int *conflict_ptr = NULL;
    if (slot == RO_EQUIP_WEAPON && ro_item_is_two_handed(id) && p->equip_shield > 0) {
        conflict_id = p->equip_shield;
        conflict_ptr = &p->equip_shield;
    } else if (slot == RO_EQUIP_SHIELD && ro_item_is_two_handed(p->equip_weapon)) {
        conflict_id = p->equip_weapon;
        conflict_ptr = &p->equip_weapon;
    }
    if (!ro_inv_take(p, id)) return 0;
    if (prev > 0 && !ro_inv_add(p, prev, 1)) {
        ro_inv_add(p, id, 1);
        ro_msg(w, "Inventory full.");
        return 0;
    }
    if (conflict_id > 0 && !ro_inv_add(p, conflict_id, 1)) {
        if (prev > 0) ro_inv_take(p, prev);
        ro_inv_add(p, id, 1);
        ro_msg(w, "Inventory full.");
        return 0;
    }
    if (conflict_ptr) {
        *conflict_ptr = 0;
        if (conflict_ptr == &p->equip_weapon) {
            p->weapon_atk = RO_WEAPON_ATK;
            p->quicken_t = 0;
        }
    }
    int old_max_sp = p->max_sp, old_sp = p->sp;
    *slot_ptr = id;
    if (slot == RO_EQUIP_WEAPON) {
        p->weapon_atk = ro_item_weapon_atk(id);
        if (!ro_item_is_two_handed(id)) p->quicken_t = 0;
        recalc_equip_def(p);
        ro_recalc_stats(p);
        if (old_max_sp > p->max_sp) { p->max_sp = old_max_sp; p->sp = old_sp; }
        ro_msg(w, "Equipped %s (ATK %d).", d->name, p->weapon_atk);
    } else {
        recalc_equip_def(p);
        ro_recalc_stats(p);
        if (slot != RO_EQUIP_ACC && old_max_sp > p->max_sp) { p->max_sp = old_max_sp; p->sp = old_sp; }
        ro_msg(w, "Equipped %s (DEF %d).", d->name, ro_item_armor_def(id));
    }
    return 1;
}

int ro_unequip_item(RoWorld *w, int slot) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    int *slot_ptr = equip_slot_ref(p, slot);
    if (!slot_ptr || *slot_ptr <= 0) return 0;
    int id = *slot_ptr;
    if (!ro_inv_add(p, id, 1)) { ro_msg(w, "Inventory full."); return 0; }
    int old_max_sp = p->max_sp, old_sp = p->sp;
    *slot_ptr = 0;
    if (slot == RO_EQUIP_WEAPON) {
        p->weapon_atk = RO_WEAPON_ATK;
        p->quicken_t = 0;
    } else {
        recalc_equip_def(p);
    }
    ro_recalc_stats(p);
    if (slot != RO_EQUIP_ACC && old_max_sp > p->max_sp) { p->max_sp = old_max_sp; p->sp = old_sp; }
    ro_msg(w, "Unequipped %s.", ro_item_def(id)->name);
    return 1;
}

/* Active class skills (WP-A06 & WP-A21..WP-A30):
 *   SM_MAGNUM: 30 SP, 5x5 cell AoE around the player, (100+20*lv)% Fire damage, +10*lv HIT, +10s +20% fire buff.
 *   SM_ENDURE: 10 SP, (10+3*lv)s duration or 7 monster hits, +5 bonus DEF & flinch immunity.
 *   KN_TWOHANDQUICKEN: (10+4*lv) SP, Knight only with 2H sword equipped, (30*lv)s duration, -30% attack cooldown. */
int ro_cast_magnum_break(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    int ej = effective_job(p->job_id);
    if (ej != RO_JOB_SWORDMAN && ej != RO_JOB_KNIGHT && ej != RO_JOB_CRUSADER) {
        ro_msg(w, "Only Swordman/Knight/Crusader can use Magnum Break.");
        return 0;
    }
    if (p->skill_cd > 0) return 0;
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    if (p->sp < RO_MAGNUM_SP) {
        ro_msg(w, "Not enough SP for Magnum Break (%d/%d).", p->sp, RO_MAGNUM_SP);
        return 0;
    }
    p->sp -= RO_MAGNUM_SP;
    p->skill_cd = RO_MAGNUM_CD;
    p->magnum_t = RO_MAGNUM_BUFF_TICKS;
    sfx(w, RO_SFX_BASH, 0);
    float px = p->pos.x + 24, py = p->pos.y + 24;
    float r2 = (float)(RO_TILE * 2) * (float)(RO_TILE * 2); /* 5x5 cell AoE around player */
    int hits = 0;
    int gen = w->map_gen;
    for (int i = 0; i < w->n_mons && w->map_gen == gen; i++) {
        RoMonster *m = &w->mons[i];
        if (m->state == RO_MON_DEAD) continue;
        float dx = (m->pos.x + 24) - px, dy = (m->pos.y + 24) - py;
        if (dx * dx + dy * dy <= r2) {
            ro_player_hit(w, i, 100 + 20 * lv, 10 * lv, FLAT_HIT, "Magnum Break hit");
            hits++;
        }
    }
    if (hits == 0) ro_msg(w, "Magnum Break! Fire weapon bonus active.");
    return 1;
}

int ro_cast_endure(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    int ej = effective_job(p->job_id);
    if (ej != RO_JOB_SWORDMAN && ej != RO_JOB_KNIGHT && ej != RO_JOB_CRUSADER) {
        ro_msg(w, "Only Swordman/Knight/Crusader can use Endure.");
        return 0;
    }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    if (p->sp < RO_ENDURE_SP) {
        ro_msg(w, "Not enough SP for Endure (%d/%d).", p->sp, RO_ENDURE_SP);
        return 0;
    }
    p->sp -= RO_ENDURE_SP;
    p->endure_t = (10 + 3 * lv) * RO_TICKS_PER_SEC;
    p->endure_hits = RO_ENDURE_HITS;
    sfx(w, RO_SFX_HEAL, 0);
    ro_msg(w, "Endure active (7 hits).");
    return 1;
}

int ro_cast_twohand_quicken(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_KNIGHT) {
        ro_msg(w, "Only Knight can use Two-Hand Quicken.");
        return 0;
    }
    if (!ro_item_is_two_handed(p->equip_weapon)) {
        ro_msg(w, "Requires a Two-Handed Sword.");
        return 0;
    }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int sp_cost = 10 + 4 * lv;
    if (p->sp < sp_cost) {
        ro_msg(w, "Not enough SP for Two-Hand Quicken (%d/%d).", p->sp, sp_cost);
        return 0;
    }
    p->sp -= sp_cost;
    p->quicken_t = 30 * lv * RO_TICKS_PER_SEC;
    sfx(w, RO_SFX_HEAL, 0);
    ro_msg(w, "Two-Hand Quicken active!");
    return 1;
}

static int find_ranged_target(RoWorld *w, int cells) {
    RoPlayer *p = RO_PL(w);
    float px = p->pos.x + 24, py = p->pos.y + 24;
    int best = -1;
    float max_r = (float)(cells * RO_TILE);
    float best_d = max_r * max_r;
    for (int i = 0; i < w->n_mons; i++) {
        RoMonster *m = &w->mons[i];
        if (m->state == RO_MON_DEAD) continue;
        float dx = m->pos.x + 24 - px, dy = m->pos.y + 24 - py;
        float d = dx * dx + dy * dy;
        if (d <= best_d) { best_d = d; best = i; }
    }
    return best;
}

/* Helper to apply magic damage against monster target i. */
static void apply_magic_hit(RoWorld *w, int target, int hits, int matk_pct, int ele, const char *name) {
    RoPlayer *p = RO_PL(w);
    RoMonster *m = &w->mons[target];
    alert_monster_hit(w, m);
    int mmin = p->matk_min > 0 ? p->matk_min : 1;
    int mmax = p->matk_max >= mmin ? p->matk_max : mmin;
    int total = 0;
    int emod = ro_ele_mod(ele, ro_mon_element(m->type));
    for (int h = 0; h < hits; h++) {
        int roll = mmin + (mmax > mmin ? (int)(ro_rng(w) % (uint32_t)(mmax - mmin + 1)) : 0);
        int d = (roll * matk_pct) / 100;
        d = (d * emod) / 100;
        if (d < 1) d = 1;
        total += d;
    }
    if (m->lex_aeterna) { total *= 2; m->lex_aeterna = 0; }
    m->hp -= total;
    ro_dmg_pop(w, m->pos, total, 0);
    sfx(w, RO_SFX_SKILL_CAST, m->type);
    if (m->hp > 0) sfx(w, RO_SFX_MON_DAMAGE, m->type);
    ro_msg(w, "%s hit %s for %d (%d hits)!", name, ro_mon_def(m->type)->name, total, hits);
    if (m->hp <= 0) ro_kill_monster(w, m);
}

/* WP-A21: Mage / Wizard / Sage / Super Novice Elemental Bolts (Fire/Cold/Lightning). */
int ro_cast_bolt(RoWorld *w, int target, int ele, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    int ej = effective_job(p->job_id);
    if (ej != RO_JOB_MAGE && ej != RO_JOB_WIZARD &&
        ej != RO_JOB_SAGE && ej != RO_JOB_SUPERNOVICE) {
        ro_msg(w, "Only Mage classes can cast Elemental Bolts.");
        return 0;
    }
    if (ele != RO_ELE_FIRE && ele != RO_ELE_WATER && ele != RO_ELE_WIND) return 0;
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int sp_cost = 10 + 2 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Bolt (%d/%d).", p->sp, sp_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 9);
    if (target < 0) { ro_msg(w, "No target in range for Bolt."); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 30;
    const char *bname = ele == RO_ELE_FIRE ? "Fire Bolt" : (ele == RO_ELE_WATER ? "Cold Bolt" : "Lightning Bolt");
    apply_magic_hit(w, target, lv, 100, ele, bname);
    return 1;
}

/* WP-A22: Acolyte / Priest / Monk / Crusader / Super Novice Heal, Blessing, Increase AGI. */
int ro_cast_heal(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    int ej = effective_job(p->job_id);
    if (ej != RO_JOB_ACOLYTE && ej != RO_JOB_PRIEST &&
        ej != RO_JOB_MONK    && ej != RO_JOB_CRUSADER &&
        ej != RO_JOB_SUPERNOVICE) {
        ro_msg(w, "Cannot cast Heal.");
        return 0;
    }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int sp_cost = 10 + 3 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Heal (%d/%d).", p->sp, sp_cost); return 0; }
    p->sp -= sp_cost;
    RoJobStatBonus jb = ro_job_bonus_stats((RoJobId)p->job_id, p->job_level);
    int intel = p->int_ + jb.intel + (p->blessing_t > 0 ? p->blessing_lv : 0);
    int heal = ((p->level + intel) / 8) * (4 + 8 * lv);
    if (heal < 1) heal = 1;
    p->hp += heal;
    if (p->hp > p->max_hp) p->hp = p->max_hp;
    sfx(w, RO_SFX_HEAL, 0);
    ro_msg(w, "Heal restored %d HP!", heal);
    return 1;
}

int ro_cast_blessing(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    int ej = effective_job(p->job_id);
    if (ej != RO_JOB_ACOLYTE && ej != RO_JOB_PRIEST &&
        ej != RO_JOB_MONK    && ej != RO_JOB_SUPERNOVICE) {
        ro_msg(w, "Cannot cast Blessing.");
        return 0;
    }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int sp_cost = 24 + 4 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Blessing (%d/%d).", p->sp, sp_cost); return 0; }
    p->sp -= sp_cost;
    p->blessing_lv = lv;
    p->blessing_t = (40 + 20 * lv) * RO_TICKS_PER_SEC;
    p->status_curse_t = 0;
    ro_recalc_stats(p);
    sfx(w, RO_SFX_SKILL_BUFF, 0);
    ro_msg(w, "Blessing Lv %d active (+%d STR/INT/DEX)!", lv, lv);
    return 1;
}

int ro_cast_inc_agi(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    int ej = effective_job(p->job_id);
    if (ej != RO_JOB_ACOLYTE && ej != RO_JOB_PRIEST &&
        ej != RO_JOB_MONK    && ej != RO_JOB_SUPERNOVICE) {
        ro_msg(w, "Cannot cast Increase AGI.");
        return 0;
    }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int sp_cost = 15 + 3 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Increase AGI (%d/%d).", p->sp, sp_cost); return 0; }
    p->sp -= sp_cost;
    p->inc_agi_lv = lv;
    p->inc_agi_t = (40 + 20 * lv) * RO_TICKS_PER_SEC;
    ro_recalc_stats(p);
    sfx(w, RO_SFX_SKILL_BUFF, 0);
    ro_msg(w, "Increase AGI Lv %d active (+%d AGI)!", lv, 2 + lv);
    return 1;
}

/* WP-A23: Archer / Hunter / Bard / Dancer / Rogue Double Strafe. */
int ro_cast_double_strafe(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    int ej = effective_job(p->job_id);
    if (ej != RO_JOB_ARCHER && ej != RO_JOB_HUNTER &&
        ej != RO_JOB_BARD   && ej != RO_JOB_DANCER &&
        ej != RO_JOB_ROGUE) {
        ro_msg(w, "Cannot use Double Strafe.");
        return 0;
    }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    if (p->sp < 12) { ro_msg(w, "Not enough SP for Double Strafe (%d/12).", p->sp); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 9);
    if (target < 0) { ro_msg(w, "No target in range for Double Strafe."); return 0; }
    p->sp -= 12;
    p->skill_cd = 25;
    int mult = 2 * (100 + 10 * (lv - 1));
    ro_player_hit(w, target, mult, 10, FLAT_HIT, "Double Strafe");
    return 1;
}

/* WP-A24: Thief / Assassin / Rogue Envenom. */
int ro_cast_envenom(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    int ej = effective_job(p->job_id);
    if (ej != RO_JOB_THIEF && ej != RO_JOB_ASSASSIN &&
        ej != RO_JOB_ROGUE && ej != RO_JOB_SUPERNOVICE && ej != RO_JOB_NINJA) {
        ro_msg(w, "Cannot use Envenom.");
        return 0;
    }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    if (p->sp < 12) { ro_msg(w, "Not enough SP for Envenom (%d/12).", p->sp); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = ro_find_attack_target(w);
    if (target < 0) { ro_msg(w, "Nothing to Envenom nearby."); return 0; }
    p->sp -= 12;
    p->skill_cd = 25;
    int prev_ele = p->weapon_ele;
    p->weapon_ele = RO_ELE_POISON;
    ro_player_hit(w, target, 100 + 15 * lv, 15, FLAT_HIT, "Envenom");
    p->weapon_ele = prev_ele;
    if (w->mons[target].state != RO_MON_DEAD && ro_rand_range(w, 0, 99) < 10 + 4 * lv)
        ro_mon_apply_status(&w->mons[target], 400, 0);
    return 1;
}

/* WP-A25: Merchant / Blacksmith / Alchemist / Super Novice Mammonite (100..600% ATK, 5 SP + 100*lv zeny). */
int ro_cast_mammonite(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    int ej = effective_job(p->job_id);
    if (ej != RO_JOB_MERCHANT && ej != RO_JOB_BLACKSMITH &&
        ej != RO_JOB_ALCHEMIST && ej != RO_JOB_SUPERNOVICE) {
        ro_msg(w, "Cannot use Mammonite.");
        return 0;
    }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int zeny_cost = 100 * lv;
    if (p->sp < 5) { ro_msg(w, "Not enough SP for Mammonite (%d/5).", p->sp); return 0; }
    if (p->gold < zeny_cost) { ro_msg(w, "Need %d zeny for Mammonite.", zeny_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = ro_find_attack_target(w);
    if (target < 0) { ro_msg(w, "Nothing to Mammonite nearby."); return 0; }
    p->sp -= 5;
    p->gold -= zeny_cost;
    p->skill_cd = 25;
    ro_player_hit(w, target, 100 + 50 * lv, 15, FLAT_HIT, "Mammonite");
    return 1;
}

/* WP-A26: Knight Bowling Bash & Pierce; Crusader Holy Cross. */
int ro_cast_bowling_bash(RoWorld *w, int target, int lv) {
    (void)target;
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_KNIGHT) { ro_msg(w, "Only Knight can use Bowling Bash."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int sp_cost = 12 + lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Bowling Bash (%d/%d).", p->sp, sp_cost); return 0; }
    float px = p->pos.x + 24, py = p->pos.y + 24;
    float r2 = (float)(RO_TILE * 2) * (float)(RO_TILE * 2);
    int hits = 0;
    int gen = w->map_gen;
    p->sp -= sp_cost;
    p->skill_cd = 30;
    for (int i = 0; i < w->n_mons && w->map_gen == gen; i++) {
        RoMonster *m = &w->mons[i];
        if (m->state == RO_MON_DEAD) continue;
        float dx = (m->pos.x + 24) - px, dy = (m->pos.y + 24) - py;
        if (dx * dx + dy * dy <= r2) {
            ro_player_hit(w, i, 2 * (100 + 40 * lv), 15, FLAT_HIT, "Bowling Bash");
            hits++;
        }
    }
    if (hits == 0) ro_msg(w, "Bowling Bash missed!");
    return 1;
}

int ro_cast_pierce(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_KNIGHT) { ro_msg(w, "Only Knight can use Pierce."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    if (p->sp < 7) { ro_msg(w, "Not enough SP for Pierce (%d/7).", p->sp); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = ro_find_attack_target(w);
    if (target < 0) { ro_msg(w, "Nothing to Pierce nearby."); return 0; }
    p->sp -= 7;
    p->skill_cd = 25;
    int sz = ro_mon_size(w->mons[target].type);
    int mult_hits = sz == RO_SIZE_SMALL ? 1 : (sz == RO_SIZE_MEDIUM ? 2 : 3);
    ro_player_hit(w, target, mult_hits * (100 + 10 * lv), 5 * lv, FLAT_HIT, "Pierce");
    return 1;
}

int ro_cast_holy_cross(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_CRUSADER) { ro_msg(w, "Only Crusader can use Holy Cross."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int sp_cost = 10 + lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Holy Cross (%d/%d).", p->sp, sp_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = ro_find_attack_target(w);
    if (target < 0) { ro_msg(w, "Nothing to Holy Cross nearby."); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 25;
    int prev_ele = p->weapon_ele;
    p->weapon_ele = RO_ELE_HOLY;
    ro_player_hit(w, target, 100 + 35 * lv, 3 * lv, FLAT_HIT, "Holy Cross");
    p->weapon_ele = prev_ele;
    return 1;
}

/* WP-A27: Wizard Jupitel Thunder & Storm Gust. */
int ro_cast_jupitel_thunder(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_WIZARD && effective_job(p->job_id) != RO_JOB_SAGE) {
        ro_msg(w, "Only Wizard/Sage can cast Jupitel Thunder.");
        return 0;
    }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int sp_cost = 20 + 3 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Jupitel Thunder (%d/%d).", p->sp, sp_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 9);
    if (target < 0) { ro_msg(w, "No target in range for Jupitel Thunder."); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 35;
    apply_magic_hit(w, target, 2 + lv, 100, RO_ELE_WIND, "Jupitel Thunder");
    return 1;
}

int ro_cast_storm_gust(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_WIZARD) { ro_msg(w, "Only Wizard can cast Storm Gust."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    if (p->sp < 78) { ro_msg(w, "Not enough SP for Storm Gust (%d/78).", p->sp); return 0; }
    p->sp -= 78;
    p->skill_cd = 60;
    float px = p->pos.x + 24, py = p->pos.y + 24;
    float r2 = (float)(RO_TILE * 4) * (float)(RO_TILE * 4);
    int hits = 0, gen = w->map_gen;
    for (int i = 0; i < w->n_mons && w->map_gen == gen; i++) {
        RoMonster *m = &w->mons[i];
        if (m->state == RO_MON_DEAD) continue;
        float dx = (m->pos.x + 24) - px, dy = (m->pos.y + 24) - py;
        if (dx * dx + dy * dy <= r2) {
            apply_magic_hit(w, i, 3, 100 + 40 * lv, RO_ELE_WATER, "Storm Gust");
            hits++;
        }
    }
    if (hits == 0) ro_msg(w, "Storm Gust cast!");
    return 1;
}

/* WP-A28: Hunter Blitz Beat (DEF-ignoring Falcon strike). */
int ro_cast_blitz_beat(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_HUNTER) { ro_msg(w, "Only Hunter can use Blitz Beat."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    int sp_cost = 10 + 3 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Blitz Beat (%d/%d).", p->sp, sp_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 9);
    if (target < 0) { ro_msg(w, "No target in range for Blitz Beat."); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 30;
    RoJobStatBonus jb = ro_job_bonus_stats((RoJobId)p->job_id, p->job_level);
    int dex = p->dex + jb.dex;
    int intel = p->int_ + jb.intel;
    int per_hit = (dex / 10 + intel / 2 + 40) * 2;
    int total = per_hit * lv;
    RoMonster *m = &w->mons[target];
    alert_monster_hit(w, m);
    m->hp -= total;
    ro_dmg_pop(w, m->pos, total, 0);
    sfx(w, RO_SFX_BASH, m->type);
    ro_msg(w, "Blitz Beat hit %s for %d (%d hits)!", ro_mon_def(m->type)->name, total, lv);
    if (m->hp <= 0) ro_kill_monster(w, m);
    return 1;
}

/* WP-A29: Priest Kyrie Eleison & Magnificat; Monk Asura Strike. */
int ro_cast_kyrie(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_PRIEST) { ro_msg(w, "Only Priest can cast Kyrie Eleison."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int sp_cost = 20 + (lv > 5 ? 15 : (lv - 1) * 3);
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Kyrie Eleison (%d/%d).", p->sp, sp_cost); return 0; }
    p->sp -= sp_cost;
    p->kyrie_t = 120 * RO_TICKS_PER_SEC;
    p->kyrie_hits = 5 + lv / 2;
    p->kyrie_hp = (p->max_hp * (12 + 2 * lv)) / 100;
    sfx(w, RO_SFX_HEAL, 0);
    ro_msg(w, "Kyrie Eleison active (%d HP / %d hits)!", p->kyrie_hp, p->kyrie_hits);
    return 1;
}

int ro_cast_magnificat(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_PRIEST) { ro_msg(w, "Only Priest can cast Magnificat."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    if (p->sp < 40) { ro_msg(w, "Not enough SP for Magnificat (%d/40).", p->sp); return 0; }
    p->sp -= 40;
    p->magnificat_t = (15 + 15 * lv) * RO_TICKS_PER_SEC;
    sfx(w, RO_SFX_HEAL, 0);
    ro_msg(w, "Magnificat active (2x SP recovery)!");
    return 1;
}

static int cast_impositio_manus(RoWorld *w, int lv) {
    RoPlayer *p = RO_PL(w);
    /* The pre-renewal table has SP costs 13, 16, 19, 22 and 25. */
    int cost = 10 + 3 * lv;
    if (p->sp < cost) {
        ro_msg(w, "Not enough SP for Impositio Manus (%d/%d).", p->sp, cost);
        return 0;
    }
    p->sp -= cost;
    p->skill_cd = 3 * RO_TICKS_PER_SEC;
    p->impositio_t = 60 * RO_TICKS_PER_SEC;
    p->impositio_atk = 5 * lv;
    sfx(w, RO_SFX_HEAL, 0);
    ro_msg(w, "Impositio Manus (+%d weapon ATK)!", p->impositio_atk);
    return 1;
}


int ro_cast_asura_strike(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_MONK) { ro_msg(w, "Only Monk can use Asura Strike."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    if (p->sp <= 0) { ro_msg(w, "Need SP for Asura Strike."); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = ro_find_attack_target(w);
    if (target < 0) { ro_msg(w, "Nothing to Asura Strike nearby."); return 0; }
    int sp_used = p->sp;
    p->sp = 0;
    p->skill_cd = 60;
    int base = p->weapon_atk + p->atk;
    int d = base * (8 + sp_used / 10) + 250 + 150 * lv;
    RoMonster *m = &w->mons[target];
    alert_monster_hit(w, m);
    m->hp -= d;
    ro_dmg_pop(w, m->pos, d, 0);
    sfx(w, RO_SFX_BASH, m->type);
    ro_msg(w, "Asura Strike hit %s for %d!", ro_mon_def(m->type)->name, d);
    if (m->hp <= 0) ro_kill_monster(w, m);
    return 1;
}

/* WP-A30: Blacksmith Adrenaline Rush; Assassin Sonic Blow; Rogue Backstab. */
int ro_cast_adrenaline_rush(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_BLACKSMITH) { ro_msg(w, "Only Blacksmith can use Adrenaline Rush."); return 0; }
    int weapon_class = ro_item_weapon_class(p->equip_weapon);
    if (weapon_class != WC_AXE && weapon_class != WC_MACE) {
        ro_msg(w, "Adrenaline Rush requires an Axe or Mace.");
        return 0;
    }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    int sp_cost = 17 + 3 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Adrenaline Rush (%d/%d).", p->sp, sp_cost); return 0; }
    p->sp -= sp_cost;
    p->quicken_t = 30 * lv * RO_TICKS_PER_SEC;
    sfx(w, RO_SFX_HEAL, 0);
    ro_msg(w, "Adrenaline Rush active!");
    return 1;
}

int ro_cast_sonic_blow(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_ASSASSIN) { ro_msg(w, "Only Assassin can use Sonic Blow."); return 0; }
    if (ro_item_weapon_class(p->equip_weapon) != WC_KATAR) { ro_msg(w, "Sonic Blow requires a Katar."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int sp_cost = 14 + 2 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Sonic Blow (%d/%d).", p->sp, sp_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = ro_find_attack_target(w);
    if (target < 0) { ro_msg(w, "Nothing to Sonic Blow nearby."); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 30;
    ro_player_hit(w, target, 300 + 50 * lv, 20, FLAT_HIT, "Sonic Blow");
    return 1;
}

int ro_cast_backstab(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_ROGUE) { ro_msg(w, "Only Rogue can use Backstab."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    if (p->sp < 16) { ro_msg(w, "Not enough SP for Backstab (%d/16).", p->sp); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = ro_find_attack_target(w);
    if (target < 0) { ro_msg(w, "Nothing to Backstab nearby."); return 0; }
    p->sp -= 16;
    p->skill_cd = 25;
    ro_player_hit(w, target, 300 + 40 * lv, 100, FLAT_HIT, "Backstab");
    return 1;
}

/* Iconic 2nd, Transcendent & Expanded class active skills (#165). */
int ro_cast_heavens_drive(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    int ej = effective_job(p->job_id);
    if (ej != RO_JOB_WIZARD && ej != RO_JOB_SAGE) { ro_msg(w, "Cannot cast Heaven's Drive."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    int sp_cost = 24 + 4 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Heaven's Drive (%d/%d).", p->sp, sp_cost); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 35;
    float px = p->pos.x + 24, py = p->pos.y + 24;
    float r2 = (float)(RO_TILE * 3) * (float)(RO_TILE * 3);
    int hits = 0, gen = w->map_gen;
    for (int i = 0; i < w->n_mons && w->map_gen == gen; i++) {
        RoMonster *m = &w->mons[i];
        if (m->state == RO_MON_DEAD) continue;
        float dx = (m->pos.x + 24) - px, dy = (m->pos.y + 24) - py;
        if (dx * dx + dy * dy <= r2) {
            apply_magic_hit(w, i, lv, 125, RO_ELE_EARTH, "Heaven's Drive");
            hits++;
        }
    }
    if (hits == 0) ro_msg(w, "Heaven's Drive cast!");
    return 1;
}

int ro_cast_acid_terror(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_ALCHEMIST) { ro_msg(w, "Only Alchemist/Creator can use Acid Terror."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    if (p->sp < 15) { ro_msg(w, "Not enough SP for Acid Terror (%d/15).", p->sp); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 9);
    if (target < 0) { ro_msg(w, "No target in range for Acid Terror."); return 0; }
    p->sp -= 15;
    p->skill_cd = 30;
    RoMonster *m = &w->mons[target];
    alert_monster_hit(w, m);
    int base = (p->weapon_atk > 0 ? p->weapon_atk : 10) + p->atk;
    int dmg = (base * (50 + 50 * lv)) / 100; /* ignores target DEF */
    if (dmg < 1) dmg = 1;
    m->hp -= dmg;
    ro_dmg_pop(w, m->pos, dmg, 0);
    sfx(w, RO_SFX_BASH, m->type);
    ro_msg(w, "Acid Terror hit %s for %d!", ro_mon_def(m->type)->name, dmg);
    if (m->hp <= 0) ro_kill_monster(w, m);
    return 1;
}

int ro_cast_musical_strike(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_BARD) { ro_msg(w, "Only Bard/Clown can use Musical Strike."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    int sp_cost = 1 + 2 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Musical Strike (%d/%d).", p->sp, sp_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 9);
    if (target < 0) { ro_msg(w, "No target in range for Musical Strike."); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 25;
    ro_player_hit(w, target, 60 + 40 * lv, 15, FLAT_HIT, "Musical Strike");
    return 1;
}

int ro_cast_throw_arrow(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_DANCER) { ro_msg(w, "Only Dancer/Gypsy can use Throw Arrow."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    int sp_cost = 1 + 2 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Throw Arrow (%d/%d).", p->sp, sp_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 9);
    if (target < 0) { ro_msg(w, "No target in range for Throw Arrow."); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 25;
    ro_player_hit(w, target, 60 + 40 * lv, 15, FLAT_HIT, "Throw Arrow");
    return 1;
}

/* LK_SPIRALPIERCE: Lord Knight 5-hit piercing burst (size-scaled: S 125%, M 100%, L 75%). */
int ro_cast_spiral_pierce(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->job_id != RO_JOB_LORD_KNIGHT) { ro_msg(w, "Only Lord Knight can use Spiral Pierce."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    int sp_cost = 15 + 3 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Spiral Pierce (%d/%d).", p->sp, sp_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 4);
    if (target < 0) { ro_msg(w, "No target in range for Spiral Pierce."); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 35;
    int sz = ro_mon_size(w->mons[target].type);
    int smod = sz == RO_SIZE_SMALL ? 125 : (sz == RO_SIZE_LARGE ? 75 : 100);
    int mult = ((150 + 50 * lv) * smod) / 100;
    ro_player_hit(w, target, mult, 20, FLAT_HIT, "Spiral Pierce");
    return 1;
}

/* HW_NAPALMVULCAN: High Wizard Ghost-element multi-hit 3x3 AoE around target. */
int ro_cast_napalm_vulcan(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->job_id != RO_JOB_HIGH_WIZARD) { ro_msg(w, "Only High Wizard can cast Napalm Vulcan."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    int sp_cost = 10 + 15 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Napalm Vulcan (%d/%d).", p->sp, sp_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 9);
    if (target < 0) { ro_msg(w, "No target in range for Napalm Vulcan."); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 35;
    float cx = w->mons[target].pos.x + 24, cy = w->mons[target].pos.y + 24;
    float r2 = (float)(RO_TILE * 2) * (float)(RO_TILE * 2);
    int gen = w->map_gen;
    for (int i = 0; i < w->n_mons && w->map_gen == gen; i++) {
        RoMonster *m = &w->mons[i];
        if (m->state == RO_MON_DEAD) continue;
        float dx = (m->pos.x + 24) - cx, dy = (m->pos.y + 24) - cy;
        if (dx * dx + dy * dy <= r2) apply_magic_hit(w, i, lv, 70, RO_ELE_GHOST, "Napalm Vulcan");
    }
    return 1;
}

/* SN_SHARPSHOOTING: Sniper long-range high-crit piercing arrow. */
int ro_cast_sharpshooting(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->job_id != RO_JOB_SNIPER) { ro_msg(w, "Only Sniper can use Sharpshooting."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    int sp_cost = 18 + 3 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Sharpshooting (%d/%d).", p->sp, sp_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 10);
    if (target < 0) { ro_msg(w, "No target in range for Sharpshooting."); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 30;
    int saved_cri = p->cri;
    p->cri += 200; /* +20% critical chance */
    ro_player_hit(w, target, 100 + 50 * lv, 25, FLAT_HIT, "Sharpshooting");
    p->cri = saved_cri;
    return 1;
}

/* HP_ASSUMPTIO: High Priest protective buff halving incoming damage. */
int ro_cast_assumptio(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->job_id != RO_JOB_HIGH_PRIEST) { ro_msg(w, "Only High Priest can cast Assumptio."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    int sp_cost = 10 + 10 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Assumptio (%d/%d).", p->sp, sp_cost); return 0; }
    p->sp -= sp_cost;
    p->assumptio_t = (20 + 20 * lv) * RO_TICKS_PER_SEC;
    sfx(w, RO_SFX_HEAL, 0);
    ro_msg(w, "Assumptio Lv %d active (damage taken halved)!", lv);
    return 1;
}

/* WS_CARTTERMINATION: Whitesmith Zeny-powered stun smash. */
int ro_cast_cart_termination(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->job_id != RO_JOB_WHITESMITH) { ro_msg(w, "Only Whitesmith can use Cart Termination."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int zeny_cost = 500 + 100 * lv;
    if (p->sp < 15) { ro_msg(w, "Not enough SP for Cart Termination (%d/15).", p->sp); return 0; }
    if (p->gold < zeny_cost) { ro_msg(w, "Need %d zeny for Cart Termination.", zeny_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = ro_find_attack_target(w);
    if (target < 0) { ro_msg(w, "Nothing to hit with Cart Termination."); return 0; }
    p->sp -= 15;
    p->gold -= zeny_cost;
    p->skill_cd = 30;
    ro_player_hit(w, target, 150 + 40 * lv, 20, FLAT_HIT, "Cart Termination");
    if (w->mons[target].state != RO_MON_DEAD && ro_rand_range(w, 0, 99) < 5 * lv)
        ro_mon_apply_status(&w->mons[target], 0, 120);
    return 1;
}

/* ASC_METEORASSAULT: Assassin Cross 5x5 AoE strike + Stun/Poison chance. */
int ro_cast_meteor_assault(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->job_id != RO_JOB_ASSASSIN_CROSS) { ro_msg(w, "Only Assassin Cross can use Meteor Assault."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int sp_cost = 10 + 2 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Meteor Assault (%d/%d).", p->sp, sp_cost); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 30;
    float px = p->pos.x + 24, py = p->pos.y + 24;
    float r2 = (float)(RO_TILE * 3) * (float)(RO_TILE * 3);
    int hits = 0, gen = w->map_gen;
    for (int i = 0; i < w->n_mons && w->map_gen == gen; i++) {
        RoMonster *m = &w->mons[i];
        if (m->state == RO_MON_DEAD) continue;
        float dx = (m->pos.x + 24) - px, dy = (m->pos.y + 24) - py;
        if (dx * dx + dy * dy <= r2) {
            ro_player_hit(w, i, 40 + 40 * lv, 15, FLAT_HIT, "Meteor Assault");
            if (m->state != RO_MON_DEAD && ro_rand_range(w, 0, 99) < 5 + 5 * lv)
                ro_mon_apply_status(m, 320, 80);
            hits++;
        }
    }
    if (hits == 0) ro_msg(w, "Meteor Assault missed!");
    return 1;
}

/* PA_SHIELDCHAIN: Paladin 5-hit ranged Shield attack (requires equipped Shield). */
int ro_cast_shield_chain(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->job_id != RO_JOB_PALADIN) { ro_msg(w, "Only Paladin can use Shield Chain."); return 0; }
    if (p->equip_shield == ITEM_NONE) { ro_msg(w, "Shield Chain requires an equipped Shield."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    int sp_cost = 25 + 3 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Shield Chain (%d/%d).", p->sp, sp_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 4);
    if (target < 0) { ro_msg(w, "No target in range for Shield Chain."); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 30;
    ro_player_hit(w, target, 100 + 30 * lv + ro_item_armor_def(p->equip_shield) * 10, 20, FLAT_HIT, "Shield Chain");
    return 1;
}

/* CH_PALMSTRIKE: Champion high-ATK melee strike without draining all SP. */
int ro_cast_palm_push_strike(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->job_id != RO_JOB_CHAMPION) { ro_msg(w, "Only Champion can use Palm Push Strike."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    int sp_cost = 2 + 2 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Palm Push Strike (%d/%d).", p->sp, sp_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = ro_find_attack_target(w);
    if (target < 0) { ro_msg(w, "Nothing to hit with Palm Push Strike."); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 25;
    ro_player_hit(w, target, 200 + 100 * lv, 15, FLAT_HIT, "Palm Push Strike");
    return 1;
}

/* PF_SOULBURN: Professor ranged magic burst that recovers SP on hit. */
int ro_cast_soul_burn(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->job_id != RO_JOB_PROFESSOR) { ro_msg(w, "Only Professor can cast Soul Burn."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    int sp_cost = 25 + 5 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Soul Burn (%d/%d).", p->sp, sp_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 9);
    if (target < 0) { ro_msg(w, "No target in range for Soul Burn."); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 35;
    apply_magic_hit(w, target, 2, 100 + 30 * lv, RO_ELE_NEUTRAL, "Soul Burn");
    p->sp += 10 * lv;
    if (p->sp > p->max_sp) p->sp = p->max_sp;
    return 1;
}

/* RG_RAID: Rogue/Stalker Sightless Mind 5x5 AoE + Stun chance. */
int ro_cast_raid(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_ROGUE) { ro_msg(w, "Only Rogue/Stalker can use Raid."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    if (p->sp < 20) { ro_msg(w, "Not enough SP for Raid (%d/20).", p->sp); return 0; }
    p->sp -= 20;
    p->skill_cd = 30;
    float px = p->pos.x + 24, py = p->pos.y + 24;
    float r2 = (float)(RO_TILE * 3) * (float)(RO_TILE * 3);
    int hits = 0, gen = w->map_gen;
    for (int i = 0; i < w->n_mons && w->map_gen == gen; i++) {
        RoMonster *m = &w->mons[i];
        if (m->state == RO_MON_DEAD) continue;
        float dx = (m->pos.x + 24) - px, dy = (m->pos.y + 24) - py;
        if (dx * dx + dy * dy <= r2) {
            ro_player_hit(w, i, 100 + 40 * lv, 15, FLAT_HIT, "Raid");
            if (m->state != RO_MON_DEAD && ro_rand_range(w, 0, 99) < 10 + 3 * lv)
                ro_mon_apply_status(m, 0, 100);
            hits++;
        }
    }
    if (hits == 0) ro_msg(w, "Raid missed!");
    return 1;
}

/* CR_ACIDDEMONSTRATION: Creator iconic INT + target-VIT scaling ranged nuke. */
int ro_cast_acid_demonstration(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->job_id != RO_JOB_CREATOR) { ro_msg(w, "Only Creator can use Acid Demonstration."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    if (p->sp < 30) { ro_msg(w, "Not enough SP for Acid Demonstration (%d/30).", p->sp); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 9);
    if (target < 0) { ro_msg(w, "No target in range for Acid Demonstration."); return 0; }
    p->sp -= 30;
    p->skill_cd = 40;
    RoMonster *m = &w->mons[target];
    alert_monster_hit(w, m);
    RoJobStatBonus jb = ro_job_bonus_stats((RoJobId)p->job_id, p->job_level);
    long intel = p->int_ + jb.intel;
    long tvit = m->vit > 1 ? m->vit : 1;
    long per_hit = (7L * intel * intel * tvit) / (10L * (intel + tvit > 0 ? intel + tvit : 1));
    if (per_hit < 100) per_hit = 100;
    long total = per_hit * lv;
    if (total > 999999L) total = 999999L;
    int dmg = (int)total;
    m->hp -= dmg;
    ro_dmg_pop(w, m->pos, dmg, 0);
    sfx(w, RO_SFX_BASH, m->type);
    ro_msg(w, "Acid Demonstration hit %s for %d (%d hits)!", ro_mon_def(m->type)->name, dmg, lv);
    if (m->hp <= 0) ro_kill_monster(w, m);
    return 1;
}

/* CG_ARROWVULCAN: Clown / Gypsy 9-hit ranged burst. */
int ro_cast_arrow_vulcan(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->job_id != RO_JOB_CLOWN && p->job_id != RO_JOB_GYPSY) {
        ro_msg(w, "Only Clown/Gypsy can use Arrow Vulcan.");
        return 0;
    }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int sp_cost = 10 + 2 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Arrow Vulcan (%d/%d).", p->sp, sp_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 9);
    if (target < 0) { ro_msg(w, "No target in range for Arrow Vulcan."); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 35;
    ro_player_hit(w, target, 200 + 100 * lv, 20, FLAT_HIT, "Arrow Vulcan");
    return 1;
}

/* TK_JUMPKICK: Taekwon / Star Gladiator / Soul Linker 7-cell gap-closing leap kick. */
int ro_cast_flying_kick(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->job_id != RO_JOB_TAEKWON && p->job_id != RO_JOB_STAR_GLADIATOR &&
        p->job_id != RO_JOB_SOUL_LINKER) {
        ro_msg(w, "Only Taekwon branch can use Flying Kick.");
        return 0;
    }
    if (lv < 1) lv = 1;
    if (lv > 7) lv = 7;
    int sp_cost = 80 - 10 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Flying Kick (%d/%d).", p->sp, sp_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 7);
    if (target < 0) { ro_msg(w, "No target in range for Flying Kick."); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 25;
    /* Leap directly to target's walkable position if valid. */
    RVec2 land = w->mons[target].pos;
    if (ro_can_move_box(w, land)) p->pos = land;
    ro_player_hit(w, target, 100 + 25 * lv + p->level * 2, 20, FLAT_HIT, "Flying Kick");
    return 1;
}

/* SG_SUN_WARM: Star Gladiator 3x3 Fire AoE aura burst. */
int ro_cast_solar_heat(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->job_id != RO_JOB_STAR_GLADIATOR) { ro_msg(w, "Only Star Gladiator can use Warmth of the Sun."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 3) lv = 3;
    if (p->sp < 20) { ro_msg(w, "Not enough SP for Warmth of the Sun (%d/20).", p->sp); return 0; }
    p->sp -= 20;
    p->skill_cd = 30;
    float px = p->pos.x + 24, py = p->pos.y + 24;
    float r2 = (float)(RO_TILE * 2) * (float)(RO_TILE * 2);
    int prev_ele = p->weapon_ele;
    p->weapon_ele = RO_ELE_FIRE;
    int hits = 0, gen = w->map_gen;
    for (int i = 0; i < w->n_mons && w->map_gen == gen; i++) {
        RoMonster *m = &w->mons[i];
        if (m->state == RO_MON_DEAD) continue;
        float dx = (m->pos.x + 24) - px, dy = (m->pos.y + 24) - py;
        if (dx * dx + dy * dy <= r2) {
            ro_player_hit(w, i, 150 + 50 * lv, 15, FLAT_HIT, "Warmth of the Sun");
            hits++;
        }
    }
    p->weapon_ele = prev_ele;
    if (hits == 0) ro_msg(w, "Warmth of the Sun flared!");
    return 1;
}

/* SL_SMA: Soul Linker 10-hit ranged magic barrage scaling with Base Level. */
int ro_cast_esma(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->job_id != RO_JOB_SOUL_LINKER) { ro_msg(w, "Only Soul Linker can cast Esma."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int sp_cost = 30 + 5 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Esma (%d/%d).", p->sp, sp_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 9);
    if (target < 0) { ro_msg(w, "No target in range for Esma."); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 35;
    apply_magic_hit(w, target, lv, 40 + p->level, RO_ELE_NEUTRAL, "Esma");
    return 1;
}

/* NJ_KUNAI: Ninja 3-hit ranged never-miss physical burst. */
int ro_cast_throw_kunai(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->job_id != RO_JOB_NINJA) { ro_msg(w, "Only Ninja can use Throw Kunai."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    int sp_cost = 15 + 3 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Throw Kunai (%d/%d).", p->sp, sp_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 9);
    if (target < 0) { ro_msg(w, "No target in range for Throw Kunai."); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 25;
    ro_player_hit(w, target, 120 + 40 * lv, 100, FLAT_HIT, "Throw Kunai");
    return 1;
}

/* NJ_KOUENKA: Ninja Fire-element multi-hit magic barrage. */
int ro_cast_crimson_fire(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->job_id != RO_JOB_NINJA) { ro_msg(w, "Only Ninja can cast Crimson Fire Blossom."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int sp_cost = 18 + 2 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Crimson Fire Blossom (%d/%d).", p->sp, sp_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 9);
    if (target < 0) { ro_msg(w, "No target in range for Crimson Fire Blossom."); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 30;
    apply_magic_hit(w, target, lv, 90, RO_ELE_FIRE, "Crimson Fire Blossom");
    return 1;
}

/* GS_DESPERADO: Gunslinger 7x7 AoE bullet storm around player. */
int ro_cast_desperado(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->job_id != RO_JOB_GUNSLINGER) { ro_msg(w, "Only Gunslinger can use Desperado."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int sp_cost = 30 + 2 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Desperado (%d/%d).", p->sp, sp_cost); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 35;
    float px = p->pos.x + 24, py = p->pos.y + 24;
    float r2 = (float)(RO_TILE * 3) * (float)(RO_TILE * 3);
    int hits = 0, gen = w->map_gen;
    for (int i = 0; i < w->n_mons && w->map_gen == gen; i++) {
        RoMonster *m = &w->mons[i];
        if (m->state == RO_MON_DEAD) continue;
        float dx = (m->pos.x + 24) - px, dy = (m->pos.y + 24) - py;
        if (dx * dx + dy * dy <= r2) {
            ro_player_hit(w, i, 100 + 50 * lv, 15, FLAT_HIT, "Desperado");
            hits++;
        }
    }
    if (hits == 0) ro_msg(w, "Desperado fired!");
    return 1;
}

/* GS_TRACKING: Gunslinger 10-cell high-accuracy sniper shot. */
int ro_cast_tracking(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->job_id != RO_JOB_GUNSLINGER) { ro_msg(w, "Only Gunslinger can use Tracking."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int sp_cost = 15 + 3 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Tracking (%d/%d).", p->sp, sp_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 10);
    if (target < 0) { ro_msg(w, "No target in range for Tracking."); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 35;
    ro_player_hit(w, target, 200 + 100 * lv, 50, FLAT_HIT, "Tracking");
    return 1;
}

/* Additional iconic pre-renewal class skills (#165): WZ_METEOR, WZ_VERMILION, MG_FROSTDIVER, PR_LEXAETERNA,
 * PR_GLORIA, PR_TURNUNDEAD, MO_INVESTIGATE, MO_FINGEROFFENSIVE, KN_BRANDISHSPEAR, CR_GRANDCROSS,
 * CR_SHIELDBOOMERANG, AC_ARROWSHOWER, AS_GRIMTOOTH, TF_STEAL, BS_HAMMERFALL, BS_MAXIMIZE. */
int ro_cast_meteor_storm(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_WIZARD) { ro_msg(w, "Only Wizard can cast Meteor Storm."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int sp_cost = 20 + 4 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Meteor Storm (%d/%d).", p->sp, sp_cost); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 55;
    float px = p->pos.x + 24, py = p->pos.y + 24;
    float r2 = (float)(RO_TILE * 4) * (float)(RO_TILE * 4);
    int hits = 0, gen = w->map_gen;
    for (int i = 0; i < w->n_mons && w->map_gen == gen; i++) {
        RoMonster *m = &w->mons[i];
        if (m->state == RO_MON_DEAD) continue;
        float dx = (m->pos.x + 24) - px, dy = (m->pos.y + 24) - py;
        if (dx * dx + dy * dy <= r2) {
            apply_magic_hit(w, i, 2 + lv / 2, 125, RO_ELE_FIRE, "Meteor Storm");
            if (m->state != RO_MON_DEAD && ro_rand_range(w, 0, 99) < 3 * lv) ro_mon_apply_status(m, 0, 100);
            hits++;
        }
    }
    if (hits == 0) ro_msg(w, "Meteor Storm cast!");
    return 1;
}

int ro_cast_lord_of_vermilion(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_WIZARD) { ro_msg(w, "Only Wizard can cast Lord of Vermilion."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int sp_cost = 40 + 4 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Lord of Vermilion (%d/%d).", p->sp, sp_cost); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 55;
    float px = p->pos.x + 24, py = p->pos.y + 24;
    float r2 = (float)(RO_TILE * 4) * (float)(RO_TILE * 4);
    int hits = 0, gen = w->map_gen;
    for (int i = 0; i < w->n_mons && w->map_gen == gen; i++) {
        RoMonster *m = &w->mons[i];
        if (m->state == RO_MON_DEAD) continue;
        float dx = (m->pos.x + 24) - px, dy = (m->pos.y + 24) - py;
        if (dx * dx + dy * dy <= r2) {
            apply_magic_hit(w, i, 4, 80 + 20 * lv, RO_ELE_WIND, "Lord of Vermilion");
            hits++;
        }
    }
    if (hits == 0) ro_msg(w, "Lord of Vermilion cast!");
    return 1;
}

int ro_cast_frost_diver(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    int ej = effective_job(p->job_id);
    if (ej != RO_JOB_MAGE && ej != RO_JOB_WIZARD && ej != RO_JOB_SAGE && ej != RO_JOB_SUPERNOVICE) {
        ro_msg(w, "Cannot cast Frost Diver.");
        return 0;
    }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int sp_cost = 26 - lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Frost Diver (%d/%d).", p->sp, sp_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 9);
    if (target < 0) { ro_msg(w, "No target in range for Frost Diver."); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 30;
    apply_magic_hit(w, target, 1, 100 + 10 * lv, RO_ELE_WATER, "Frost Diver");
    if (w->mons[target].state != RO_MON_DEAD && ro_rand_range(w, 0, 99) < 35 + 3 * lv)
        ro_mon_apply_status(&w->mons[target], 0, 120);
    return 1;
}

int ro_cast_lex_aeterna(RoWorld *w, int target) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_PRIEST) { ro_msg(w, "Only Priest can cast Lex Aeterna."); return 0; }
    if (p->sp < 10) { ro_msg(w, "Not enough SP for Lex Aeterna (%d/10).", p->sp); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 9);
    if (target < 0) { ro_msg(w, "No target in range for Lex Aeterna."); return 0; }
    p->sp -= 10;
    p->skill_cd = 30;
    w->mons[target].lex_aeterna = 1;
    alert_monster_hit(w, &w->mons[target]);
    sfx(w, RO_SFX_HEAL, 0);
    ro_msg(w, "Lex Aeterna on %s (next hit 2x damage)!", ro_mon_def(w->mons[target].type)->name);
    return 1;
}

int ro_cast_gloria(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_PRIEST) { ro_msg(w, "Only Priest can cast Gloria."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    if (p->sp < 20) { ro_msg(w, "Not enough SP for Gloria (%d/20).", p->sp); return 0; }
    p->sp -= 20;
    p->gloria_t = (5 + 5 * lv) * RO_TICKS_PER_SEC;
    ro_recalc_stats(p);
    sfx(w, RO_SFX_HEAL, 0);
    ro_msg(w, "Gloria active (+30 LUK)!");
    return 1;
}

int ro_cast_turn_undead(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_PRIEST) { ro_msg(w, "Only Priest can cast Turn Undead."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    if (p->sp < 20) { ro_msg(w, "Not enough SP for Turn Undead (%d/20).", p->sp); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 9);
    if (target < 0) { ro_msg(w, "No target in range for Turn Undead."); return 0; }
    p->sp -= 20;
    p->skill_cd = 35;
    RoMonster *m = &w->mons[target];
    alert_monster_hit(w, m);
    int undead = ro_mon_race(m->type) == RO_RACE_UNDEAD || ro_mon_element(m->type) == RO_ELE_UNDEAD;
    if (undead && !ro_mon_is_boss(m->type)) {
        int chance = 2 * lv + (p->level + p->int_ + p->luk) / 10;
        if (chance > 70) chance = 70;
        int dmg = (ro_rand_range(w, 0, 99) < chance) ? m->hp : (p->level + p->int_ + lv * 10) * 3;
        if (m->lex_aeterna && dmg < m->hp) { dmg *= 2; m->lex_aeterna = 0; }
        m->hp -= dmg;
        ro_dmg_pop(w, m->pos, dmg, 0);
        sfx(w, RO_SFX_BASH, m->type);
        ro_msg(w, "Turn Undead hit %s for %d!", ro_mon_def(m->type)->name, dmg);
        if (m->hp <= 0) ro_kill_monster(w, m);
    } else {
        apply_magic_hit(w, target, 1, 100 + 20 * lv, RO_ELE_HOLY, "Turn Undead");
    }
    return 1;
}

int ro_cast_occult_impaction(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_MONK) { ro_msg(w, "Only Monk can use Occult Impaction."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    int sp_cost = 10 + 2 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Occult Impaction (%d/%d).", p->sp, sp_cost); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = ro_find_attack_target(w);
    if (target < 0) { ro_msg(w, "Nothing to hit with Occult Impaction."); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 25;
    RoMonster *m = &w->mons[target];
    alert_monster_hit(w, m);
    int tdef = m->def + m->vit;
    if (tdef < 10) tdef = 10;
    int base = (p->weapon_atk > 0 ? p->weapon_atk : 10) + p->atk;
    int dmg = (base * (100 + 75 * lv) * tdef) / 5000;
    if (dmg < base) dmg = base;
    if (m->lex_aeterna) { dmg *= 2; m->lex_aeterna = 0; }
    m->hp -= dmg;
    ro_dmg_pop(w, m->pos, dmg, 0);
    sfx(w, RO_SFX_BASH, m->type);
    ro_msg(w, "Occult Impaction hit %s for %d!", ro_mon_def(m->type)->name, dmg);
    if (m->hp <= 0) ro_kill_monster(w, m);
    return 1;
}

int ro_cast_finger_offensive(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_MONK) { ro_msg(w, "Only Monk can use Finger Offensive."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    if (p->sp < 10) { ro_msg(w, "Not enough SP for Finger Offensive (%d/10).", p->sp); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 9);
    if (target < 0) { ro_msg(w, "No target in range for Finger Offensive."); return 0; }
    p->sp -= 10;
    p->skill_cd = 30;
    ro_player_hit(w, target, lv * (100 + 25 * lv), 15, FLAT_HIT, "Finger Offensive");
    return 1;
}

int ro_cast_brandish_spear(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_KNIGHT) { ro_msg(w, "Only Knight can use Brandish Spear."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    if (p->sp < 12) { ro_msg(w, "Not enough SP for Brandish Spear (%d/12).", p->sp); return 0; }
    p->sp -= 12;
    p->skill_cd = 30;
    float px = p->pos.x + 24, py = p->pos.y + 24;
    float r2 = (float)(RO_TILE * 3) * (float)(RO_TILE * 3);
    int hits = 0, gen = w->map_gen;
    for (int i = 0; i < w->n_mons && w->map_gen == gen; i++) {
        RoMonster *m = &w->mons[i];
        if (m->state == RO_MON_DEAD) continue;
        float dx = (m->pos.x + 24) - px, dy = (m->pos.y + 24) - py;
        if (dx * dx + dy * dy <= r2) {
            ro_player_hit(w, i, 100 + 20 * lv, 15, FLAT_HIT, "Brandish Spear");
            hits++;
        }
    }
    if (hits == 0) ro_msg(w, "Brandish Spear missed!");
    return 1;
}

int ro_cast_grand_cross(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_CRUSADER) { ro_msg(w, "Only Crusader can cast Grand Cross."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    int sp_cost = 25 + 5 * lv;
    if (p->sp < sp_cost) { ro_msg(w, "Not enough SP for Grand Cross (%d/%d).", p->sp, sp_cost); return 0; }
    p->sp -= sp_cost;
    p->skill_cd = 50;
    float px = p->pos.x + 24, py = p->pos.y + 24;
    float r2 = (float)(RO_TILE * 3) * (float)(RO_TILE * 3);
    int hits = 0, gen = w->map_gen;
    for (int i = 0; i < w->n_mons && w->map_gen == gen; i++) {
        RoMonster *m = &w->mons[i];
        if (m->state == RO_MON_DEAD) continue;
        float dx = (m->pos.x + 24) - px, dy = (m->pos.y + 24) - py;
        if (dx * dx + dy * dy <= r2) {
            apply_magic_hit(w, i, 3, 100 + 40 * lv, RO_ELE_HOLY, "Grand Cross");
            hits++;
        }
    }
    if (hits == 0) ro_msg(w, "Grand Cross cast!");
    return 1;
}

int ro_cast_shield_boomerang(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_CRUSADER) { ro_msg(w, "Only Crusader can use Shield Boomerang."); return 0; }
    if (p->equip_shield == ITEM_NONE) { ro_msg(w, "Shield Boomerang requires an equipped Shield."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    if (p->sp < 12) { ro_msg(w, "Not enough SP for Shield Boomerang (%d/12).", p->sp); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = find_ranged_target(w, 3 + lv);
    if (target < 0) { ro_msg(w, "No target in range for Shield Boomerang."); return 0; }
    p->sp -= 12;
    p->skill_cd = 25;
    ro_player_hit(w, target, 100 + 30 * lv + ro_item_armor_def(p->equip_shield) * 10, 20, FLAT_HIT, "Shield Boomerang");
    return 1;
}

int ro_cast_arrow_shower(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    int ej = effective_job(p->job_id);
    if (ej != RO_JOB_ARCHER && ej != RO_JOB_HUNTER && ej != RO_JOB_BARD && ej != RO_JOB_DANCER) {
        ro_msg(w, "Cannot use Arrow Shower.");
        return 0;
    }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    if (p->sp < 15) { ro_msg(w, "Not enough SP for Arrow Shower (%d/15).", p->sp); return 0; }
    int anchor = find_ranged_target(w, 9);
    if (anchor < 0) { ro_msg(w, "No target in range for Arrow Shower."); return 0; }
    p->sp -= 15;
    p->skill_cd = 30;
    float cx = w->mons[anchor].pos.x + 24, cy = w->mons[anchor].pos.y + 24;
    float r2 = (float)(RO_TILE * 3) * (float)(RO_TILE * 3);
    int gen = w->map_gen;
    for (int i = 0; i < w->n_mons && w->map_gen == gen; i++) {
        RoMonster *m = &w->mons[i];
        if (m->state == RO_MON_DEAD) continue;
        float dx = (m->pos.x + 24) - cx, dy = (m->pos.y + 24) - cy;
        if (dx * dx + dy * dy <= r2) ro_player_hit(w, i, 75 + 5 * lv, 10, FLAT_HIT, "Arrow Shower");
    }
    return 1;
}

int ro_cast_grimtooth(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_ASSASSIN) { ro_msg(w, "Only Assassin can use Grimtooth."); return 0; }
    if (ro_item_weapon_class(p->equip_weapon) != WC_KATAR) { ro_msg(w, "Grimtooth requires a Katar."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    if (p->sp < 3) { ro_msg(w, "Not enough SP for Grimtooth (%d/3).", p->sp); return 0; }
    int anchor = find_ranged_target(w, 2 + lv);
    if (anchor < 0) { ro_msg(w, "No target in range for Grimtooth."); return 0; }
    p->sp -= 3;
    p->skill_cd = 20;
    float cx = w->mons[anchor].pos.x + 24, cy = w->mons[anchor].pos.y + 24;
    float r2 = (float)(RO_TILE * 2) * (float)(RO_TILE * 2);
    int gen = w->map_gen;
    for (int i = 0; i < w->n_mons && w->map_gen == gen; i++) {
        RoMonster *m = &w->mons[i];
        if (m->state == RO_MON_DEAD) continue;
        float dx = (m->pos.x + 24) - cx, dy = (m->pos.y + 24) - cy;
        if (dx * dx + dy * dy <= r2) ro_player_hit(w, i, 100 + 20 * lv, 15, FLAT_HIT, "Grimtooth");
    }
    return 1;
}

int ro_cast_steal(RoWorld *w, int target, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    int ej = effective_job(p->job_id);
    if (ej != RO_JOB_THIEF && ej != RO_JOB_ASSASSIN && ej != RO_JOB_ROGUE && ej != RO_JOB_SUPERNOVICE) {
        ro_msg(w, "Cannot use Steal.");
        return 0;
    }
    if (lv < 1) lv = 1;
    if (lv > 10) lv = 10;
    if (p->sp < 10) { ro_msg(w, "Not enough SP for Steal (%d/10).", p->sp); return 0; }
    if (target < 0 || target >= w->n_mons || w->mons[target].state == RO_MON_DEAD)
        target = ro_find_attack_target(w);
    if (target < 0) { ro_msg(w, "Nothing to Steal from nearby."); return 0; }
    p->sp -= 10;
    p->skill_cd = 20;
    RoMonster *m = &w->mons[target];
    if (ro_mon_is_boss(m->type) || m->stolen) {
        ro_msg(w, "Nothing to steal from %s.", ro_mon_def(m->type)->name);
        return 1;
    }
    const RoMonDef *d = ro_mon_def(m->type);
    int item = d->n_drops > 0 ? d->drops[0].item : ITEM_POTION;
    int chance = 15 + 5 * lv + (p->dex - m->dex) / 2;
    if (chance < 10) chance = 10;
    if (chance > 95) chance = 95;
    if (ro_rand_range(w, 0, 99) < chance && ro_item_known(item)) {
        m->stolen = 1;
        if (!ro_inv_add(p, item, 1)) drop_item(w, item, p->pos);
        sfx(w, RO_SFX_HEAL, 0);
        ro_msg(w, "Stole %s from %s!", ro_item_def(item)->name, d->name);
    } else {
        ro_msg(w, "Failed to steal from %s.", d->name);
    }
    return 1;
}

int ro_cast_hammer_fall(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_BLACKSMITH) { ro_msg(w, "Only Blacksmith can use Hammer Fall."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    if (p->sp < 10) { ro_msg(w, "Not enough SP for Hammer Fall (%d/10).", p->sp); return 0; }
    p->sp -= 10;
    p->skill_cd = 30;
    float px = p->pos.x + 24, py = p->pos.y + 24;
    float r2 = (float)(RO_TILE * 3) * (float)(RO_TILE * 3);
    int stunned = 0;
    for (int i = 0; i < w->n_mons; i++) {
        RoMonster *m = &w->mons[i];
        if (m->state == RO_MON_DEAD) continue;
        float dx = (m->pos.x + 24) - px, dy = (m->pos.y + 24) - py;
        if (dx * dx + dy * dy <= r2) {
            alert_monster_hit(w, m);
            if (ro_rand_range(w, 0, 99) < 20 + 10 * lv && ro_mon_apply_status(m, 0, 160)) stunned++;
        }
    }
    sfx(w, RO_SFX_BASH, 0);
    ro_msg(w, "Hammer Fall! Stunned %d monster(s).", stunned);
    return 1;
}

int ro_cast_maximize_power(RoWorld *w, int lv) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_BLACKSMITH) { ro_msg(w, "Only Blacksmith can use Maximize Power."); return 0; }
    if (lv < 1) lv = 1;
    if (lv > 5) lv = 5;
    if (p->sp < 10) { ro_msg(w, "Not enough SP for Maximize Power (%d/10).", p->sp); return 0; }
    p->sp -= 10;
    p->maximize_t = (30 + 30 * lv) * RO_TICKS_PER_SEC;
    sfx(w, RO_SFX_HEAL, 0);
    ro_msg(w, "Maximize Power active (max weapon ATK)!");
    return 1;
}

const char *ro_skill_name(RoSkillId id) {
    switch (id) {
    case RO_SKILL_BASH:               return "Bash";
    case RO_SKILL_MAGNUM_BREAK:       return "Magnum Break";
    case RO_SKILL_ENDURE:             return "Endure";
    case RO_SKILL_TWOHAND_QUICKEN:    return "Two-Hand Quicken";
    case RO_SKILL_BOWLING_BASH:       return "Bowling Bash";
    case RO_SKILL_PIERCE:             return "Pierce";
    case RO_SKILL_HOLY_CROSS:         return "Holy Cross";
    case RO_SKILL_FIRE_BOLT:          return "Fire Bolt";
    case RO_SKILL_COLD_BOLT:          return "Cold Bolt";
    case RO_SKILL_LIGHTNING_BOLT:     return "Lightning Bolt";
    case RO_SKILL_JUPITEL_THUNDER:    return "Jupitel Thunder";
    case RO_SKILL_STORM_GUST:         return "Storm Gust";
    case RO_SKILL_HEAL:               return "Heal";
    case RO_SKILL_BLESSING:           return "Blessing";
    case RO_SKILL_INC_AGI:            return "Increase AGI";
    case RO_SKILL_KYRIE:              return "Kyrie Eleison";
    case RO_SKILL_MAGNIFICAT:         return "Magnificat";
    case RO_SKILL_ASURA_STRIKE:       return "Asura Strike";
    case RO_SKILL_DOUBLE_STRAFE:      return "Double Strafe";
    case RO_SKILL_BLITZ_BEAT:         return "Blitz Beat";
    case RO_SKILL_ENVENOM:            return "Envenom";
    case RO_SKILL_SONIC_BLOW:         return "Sonic Blow";
    case RO_SKILL_BACKSTAB:           return "Backstab";
    case RO_SKILL_MAMMONITE:          return "Mammonite";
    case RO_SKILL_ADRENALINE_RUSH:    return "Adrenaline Rush";
    case RO_SKILL_HEAVENS_DRIVE:      return "Heaven's Drive";
    case RO_SKILL_ACID_TERROR:        return "Acid Terror";
    case RO_SKILL_MUSICAL_STRIKE:     return "Musical Strike";
    case RO_SKILL_THROW_ARROW:        return "Throw Arrow";
    case RO_SKILL_SPIRAL_PIERCE:      return "Spiral Pierce";
    case RO_SKILL_NAPALM_VULCAN:      return "Napalm Vulcan";
    case RO_SKILL_SHARPSHOOTING:      return "Sharpshooting";
    case RO_SKILL_ASSUMPTIO:          return "Assumptio";
    case RO_SKILL_CART_TERMINATION:   return "Cart Termination";
    case RO_SKILL_METEOR_ASSAULT:     return "Meteor Assault";
    case RO_SKILL_SHIELD_CHAIN:       return "Shield Chain";
    case RO_SKILL_PALM_PUSH_STRIKE:   return "Palm Push Strike";
    case RO_SKILL_SOUL_BURN:          return "Soul Burn";
    case RO_SKILL_RAID:               return "Raid";
    case RO_SKILL_ACID_DEMONSTRATION: return "Acid Demo";
    case RO_SKILL_ARROW_VULCAN:       return "Arrow Vulcan";
    case RO_SKILL_FLYING_KICK:        return "Flying Kick";
    case RO_SKILL_SOLAR_HEAT:         return "Warmth of Sun";
    case RO_SKILL_ESMA:               return "Esma";
    case RO_SKILL_THROW_KUNAI:        return "Throw Kunai";
    case RO_SKILL_CRIMSON_FIRE:       return "Crimson Fire";
    case RO_SKILL_DESPERADO:          return "Desperado";
    case RO_SKILL_TRACKING:           return "Tracking";
    case RO_SKILL_METEOR_STORM:       return "Meteor Storm";
    case RO_SKILL_LORD_OF_VERMILION:  return "Lord of Vermilion";
    case RO_SKILL_FROST_DIVER:        return "Frost Diver";
    case RO_SKILL_LEX_AETERNA:        return "Lex Aeterna";
    case RO_SKILL_GLORIA:             return "Gloria";
    case RO_SKILL_TURN_UNDEAD:        return "Turn Undead";
    case RO_SKILL_OCCULT_IMPACTION:   return "Occult Impaction";
    case RO_SKILL_FINGER_OFFENSIVE:   return "Finger Offensive";
    case RO_SKILL_BRANDISH_SPEAR:     return "Brandish Spear";
    case RO_SKILL_GRAND_CROSS:        return "Grand Cross";
    case RO_SKILL_SHIELD_BOOMERANG:   return "Shield Boomerang";
    case RO_SKILL_ARROW_SHOWER:       return "Arrow Shower";
    case RO_SKILL_GRIMTOOTH:          return "Grimtooth";
    case RO_SKILL_STEAL:              return "Steal";
    case RO_SKILL_HAMMER_FALL:        return "Hammer Fall";
    case RO_SKILL_MAXIMIZE_POWER:     return "Maximize Power";
    case RO_SKILL_IMPOSITIO_MANUS:    return "Impositio Manus";
    default:                          return "Skill";
    }
}

int ro_skill_max_level(RoSkillId id) {
    switch (id) {
    case RO_SKILL_LEX_AETERNA:
        return 1;
    case RO_SKILL_SOLAR_HEAT:
        return 3;
    case RO_SKILL_BLITZ_BEAT:
    case RO_SKILL_IMPOSITIO_MANUS:
    case RO_SKILL_MAGNIFICAT:
    case RO_SKILL_ASURA_STRIKE:
    case RO_SKILL_ADRENALINE_RUSH:
    case RO_SKILL_HEAVENS_DRIVE:
    case RO_SKILL_ACID_TERROR:
    case RO_SKILL_MUSICAL_STRIKE:
    case RO_SKILL_THROW_ARROW:
    case RO_SKILL_SPIRAL_PIERCE:
    case RO_SKILL_NAPALM_VULCAN:
    case RO_SKILL_SHARPSHOOTING:
    case RO_SKILL_ASSUMPTIO:
    case RO_SKILL_SHIELD_CHAIN:
    case RO_SKILL_PALM_PUSH_STRIKE:
    case RO_SKILL_SOUL_BURN:
    case RO_SKILL_RAID:
    case RO_SKILL_THROW_KUNAI:
    case RO_SKILL_GLORIA:
    case RO_SKILL_OCCULT_IMPACTION:
    case RO_SKILL_FINGER_OFFENSIVE:
    case RO_SKILL_SHIELD_BOOMERANG:
    case RO_SKILL_GRIMTOOTH:
    case RO_SKILL_HAMMER_FALL:
    case RO_SKILL_MAXIMIZE_POWER:
        return 5;
    case RO_SKILL_FLYING_KICK:
        return 7;
    default:
        return (id > RO_SKILL_AUTO && id < RO_SKILL_COUNT) ? 10 : 0;
    }
}

int ro_job_can_use_skill(int job_id, RoSkillId id) {
    if (!ro_job_is_valid(job_id)) return 0;
    int orig = job_id;
    int ej = effective_job(job_id);
    switch (id) {
    case RO_SKILL_BASH:
        return ej == RO_JOB_NOVICE || ej == RO_JOB_SWORDMAN || ej == RO_JOB_KNIGHT ||
               ej == RO_JOB_CRUSADER || ej == RO_JOB_SUPERNOVICE;
    case RO_SKILL_MAGNUM_BREAK:
    case RO_SKILL_ENDURE:
        return ej == RO_JOB_SWORDMAN || ej == RO_JOB_KNIGHT || ej == RO_JOB_CRUSADER;
    case RO_SKILL_TWOHAND_QUICKEN:
    case RO_SKILL_BOWLING_BASH:
    case RO_SKILL_PIERCE:
        return ej == RO_JOB_KNIGHT;
    case RO_SKILL_HOLY_CROSS:
        return ej == RO_JOB_CRUSADER;
    case RO_SKILL_FIRE_BOLT:
    case RO_SKILL_COLD_BOLT:
    case RO_SKILL_LIGHTNING_BOLT:
        return ej == RO_JOB_MAGE || ej == RO_JOB_WIZARD ||
               ej == RO_JOB_SAGE || ej == RO_JOB_SUPERNOVICE;
    case RO_SKILL_JUPITEL_THUNDER:
    case RO_SKILL_HEAVENS_DRIVE:
        return ej == RO_JOB_WIZARD || ej == RO_JOB_SAGE;
    case RO_SKILL_STORM_GUST:
        return ej == RO_JOB_WIZARD;
    case RO_SKILL_HEAL:
        return ej == RO_JOB_ACOLYTE || ej == RO_JOB_PRIEST || ej == RO_JOB_MONK ||
               ej == RO_JOB_CRUSADER || ej == RO_JOB_SUPERNOVICE;
    case RO_SKILL_BLESSING:
    case RO_SKILL_INC_AGI:
        return ej == RO_JOB_ACOLYTE || ej == RO_JOB_PRIEST ||
               ej == RO_JOB_MONK || ej == RO_JOB_SUPERNOVICE;
    case RO_SKILL_KYRIE:
    case RO_SKILL_IMPOSITIO_MANUS:
    case RO_SKILL_MAGNIFICAT:
        return ej == RO_JOB_PRIEST;
    case RO_SKILL_ASURA_STRIKE:
        return ej == RO_JOB_MONK;
    case RO_SKILL_DOUBLE_STRAFE:
        return ej == RO_JOB_ARCHER || ej == RO_JOB_HUNTER || ej == RO_JOB_BARD ||
               ej == RO_JOB_DANCER || ej == RO_JOB_ROGUE;
    case RO_SKILL_BLITZ_BEAT:
        return ej == RO_JOB_HUNTER;
    case RO_SKILL_ENVENOM:
        return ej == RO_JOB_THIEF || ej == RO_JOB_ASSASSIN ||
               ej == RO_JOB_ROGUE || ej == RO_JOB_SUPERNOVICE;
    case RO_SKILL_SONIC_BLOW:
        return ej == RO_JOB_ASSASSIN;
    case RO_SKILL_BACKSTAB:
    case RO_SKILL_RAID:
        return ej == RO_JOB_ROGUE;
    case RO_SKILL_MAMMONITE:
        return ej == RO_JOB_MERCHANT || ej == RO_JOB_BLACKSMITH ||
               ej == RO_JOB_ALCHEMIST || ej == RO_JOB_SUPERNOVICE;
    case RO_SKILL_ADRENALINE_RUSH:
        return ej == RO_JOB_BLACKSMITH;
    case RO_SKILL_ACID_TERROR:
        return ej == RO_JOB_ALCHEMIST;
    case RO_SKILL_MUSICAL_STRIKE:
        return ej == RO_JOB_BARD;
    case RO_SKILL_THROW_ARROW:
        return ej == RO_JOB_DANCER;
    case RO_SKILL_SPIRAL_PIERCE:
        return orig == RO_JOB_LORD_KNIGHT;
    case RO_SKILL_NAPALM_VULCAN:
        return orig == RO_JOB_HIGH_WIZARD;
    case RO_SKILL_SHARPSHOOTING:
        return orig == RO_JOB_SNIPER;
    case RO_SKILL_ASSUMPTIO:
        return orig == RO_JOB_HIGH_PRIEST;
    case RO_SKILL_CART_TERMINATION:
        return orig == RO_JOB_WHITESMITH;
    case RO_SKILL_METEOR_ASSAULT:
        return orig == RO_JOB_ASSASSIN_CROSS;
    case RO_SKILL_SHIELD_CHAIN:
        return orig == RO_JOB_PALADIN;
    case RO_SKILL_PALM_PUSH_STRIKE:
        return orig == RO_JOB_CHAMPION;
    case RO_SKILL_SOUL_BURN:
        return orig == RO_JOB_PROFESSOR;
    case RO_SKILL_ACID_DEMONSTRATION:
        return orig == RO_JOB_CREATOR;
    case RO_SKILL_ARROW_VULCAN:
        return orig == RO_JOB_CLOWN || orig == RO_JOB_GYPSY;
    case RO_SKILL_FLYING_KICK:
        return orig == RO_JOB_TAEKWON || orig == RO_JOB_STAR_GLADIATOR || orig == RO_JOB_SOUL_LINKER;
    case RO_SKILL_SOLAR_HEAT:
        return orig == RO_JOB_STAR_GLADIATOR;
    case RO_SKILL_ESMA:
        return orig == RO_JOB_SOUL_LINKER;
    case RO_SKILL_THROW_KUNAI:
    case RO_SKILL_CRIMSON_FIRE:
        return orig == RO_JOB_NINJA;
    case RO_SKILL_DESPERADO:
    case RO_SKILL_TRACKING:
        return orig == RO_JOB_GUNSLINGER;
    case RO_SKILL_METEOR_STORM:
    case RO_SKILL_LORD_OF_VERMILION:
        return ej == RO_JOB_WIZARD;
    case RO_SKILL_FROST_DIVER:
        return ej == RO_JOB_MAGE || ej == RO_JOB_WIZARD || ej == RO_JOB_SAGE || ej == RO_JOB_SUPERNOVICE;
    case RO_SKILL_LEX_AETERNA:
    case RO_SKILL_GLORIA:
    case RO_SKILL_TURN_UNDEAD:
        return ej == RO_JOB_PRIEST;
    case RO_SKILL_OCCULT_IMPACTION:
    case RO_SKILL_FINGER_OFFENSIVE:
        return ej == RO_JOB_MONK;
    case RO_SKILL_BRANDISH_SPEAR:
        return ej == RO_JOB_KNIGHT;
    case RO_SKILL_GRAND_CROSS:
    case RO_SKILL_SHIELD_BOOMERANG:
        return ej == RO_JOB_CRUSADER;
    case RO_SKILL_ARROW_SHOWER:
        return ej == RO_JOB_ARCHER || ej == RO_JOB_HUNTER || ej == RO_JOB_BARD || ej == RO_JOB_DANCER;
    case RO_SKILL_GRIMTOOTH:
        return ej == RO_JOB_ASSASSIN;
    case RO_SKILL_STEAL:
        return ej == RO_JOB_THIEF || ej == RO_JOB_ASSASSIN || ej == RO_JOB_ROGUE || ej == RO_JOB_SUPERNOVICE;
    case RO_SKILL_HAMMER_FALL:
    case RO_SKILL_MAXIMIZE_POWER:
        return ej == RO_JOB_BLACKSMITH;
    default:
        return 0;
    }
}

RoSkillId ro_job_default_skill(int job_id) {
    switch (job_id) {
    case RO_JOB_LORD_KNIGHT:    return RO_SKILL_SPIRAL_PIERCE;
    case RO_JOB_HIGH_WIZARD:    return RO_SKILL_NAPALM_VULCAN;
    case RO_JOB_SNIPER:         return RO_SKILL_SHARPSHOOTING;
    case RO_JOB_HIGH_PRIEST:    return RO_SKILL_ASSUMPTIO;
    case RO_JOB_WHITESMITH:     return RO_SKILL_CART_TERMINATION;
    case RO_JOB_ASSASSIN_CROSS: return RO_SKILL_METEOR_ASSAULT;
    case RO_JOB_PALADIN:        return RO_SKILL_SHIELD_CHAIN;
    case RO_JOB_CHAMPION:       return RO_SKILL_PALM_PUSH_STRIKE;
    case RO_JOB_PROFESSOR:      return RO_SKILL_SOUL_BURN;
    case RO_JOB_STALKER:        return RO_SKILL_RAID;
    case RO_JOB_CREATOR:        return RO_SKILL_ACID_DEMONSTRATION;
    case RO_JOB_CLOWN:
    case RO_JOB_GYPSY:          return RO_SKILL_ARROW_VULCAN;
    case RO_JOB_TAEKWON:        return RO_SKILL_FLYING_KICK;
    case RO_JOB_STAR_GLADIATOR: return RO_SKILL_SOLAR_HEAT;
    case RO_JOB_SOUL_LINKER:    return RO_SKILL_ESMA;
    case RO_JOB_NINJA:          return RO_SKILL_THROW_KUNAI;
    case RO_JOB_GUNSLINGER:     return RO_SKILL_DESPERADO;
    case RO_JOB_ALCHEMIST:      return RO_SKILL_ACID_TERROR;
    case RO_JOB_BARD:           return RO_SKILL_MUSICAL_STRIKE;
    case RO_JOB_DANCER:         return RO_SKILL_THROW_ARROW;
    case RO_JOB_CRUSADER:       return RO_SKILL_HOLY_CROSS;
    case RO_JOB_MAGE:           return RO_SKILL_FIRE_BOLT;
    case RO_JOB_WIZARD:
    case RO_JOB_SAGE:           return RO_SKILL_JUPITEL_THUNDER;
    case RO_JOB_ACOLYTE:
    case RO_JOB_PRIEST:         return RO_SKILL_HEAL;
    case RO_JOB_MONK:           return RO_SKILL_ASURA_STRIKE;
    case RO_JOB_ARCHER:
    case RO_JOB_HUNTER:         return RO_SKILL_DOUBLE_STRAFE;
    case RO_JOB_THIEF:          return RO_SKILL_ENVENOM;
    case RO_JOB_ASSASSIN:       return RO_SKILL_SONIC_BLOW;
    case RO_JOB_ROGUE:          return RO_SKILL_BACKSTAB;
    case RO_JOB_MERCHANT:
    case RO_JOB_BLACKSMITH:     return RO_SKILL_MAMMONITE;
    default:                    return RO_SKILL_BASH;
    }
}

RoSkillId ro_player_active_skill(const RoPlayer *p) {
    if (!p) return RO_SKILL_BASH;
    if (p->active_skill > RO_SKILL_AUTO && p->active_skill < RO_SKILL_COUNT &&
        ro_job_can_use_skill(p->job_id, (RoSkillId)p->active_skill))
        return (RoSkillId)p->active_skill;
    return ro_job_default_skill(p->job_id);
}

int ro_skill_level(const RoPlayer *p, RoSkillId id) {
    if (!p || !ro_job_can_use_skill(p->job_id, id)) return 0;
    if (id == RO_SKILL_BASH) return p->bash_lv;
    int max_lv = ro_skill_max_level(id);
    int jlv = p->job_level < 1 ? 1 : p->job_level;
    int lv = 1 + ((jlv - 1) * (max_lv - 1)) / 39;
    if (lv < 1) lv = 1;
    if (lv > max_lv) lv = max_lv;
    return lv;
}

int ro_skill_sp_cost(const RoPlayer *p, RoSkillId id) {
    if (!p || !ro_job_can_use_skill(p->job_id, id)) return 0;
    int lv = ro_skill_level(p, id);
    switch (id) {
    case RO_SKILL_BASH:               return ro_bash_sp_cost(lv);
    case RO_SKILL_MAGNUM_BREAK:       return RO_MAGNUM_SP;
    case RO_SKILL_ENDURE:             return RO_ENDURE_SP;
    case RO_SKILL_TWOHAND_QUICKEN:    return 10 + 4 * lv;
    case RO_SKILL_BOWLING_BASH:       return 12 + lv;
    case RO_SKILL_PIERCE:             return 7;
    case RO_SKILL_HOLY_CROSS:         return 10 + lv;
    case RO_SKILL_FIRE_BOLT:
    case RO_SKILL_COLD_BOLT:
    case RO_SKILL_LIGHTNING_BOLT:     return 10 + 2 * lv;
    case RO_SKILL_JUPITEL_THUNDER:    return 20 + 3 * lv;
    case RO_SKILL_STORM_GUST:         return 78;
    case RO_SKILL_HEAL:               return 10 + 3 * lv;
    case RO_SKILL_BLESSING:           return 24 + 4 * lv;
    case RO_SKILL_INC_AGI:            return 15 + 3 * lv;
    case RO_SKILL_KYRIE:              return 20 + (lv > 5 ? 15 : (lv - 1) * 3);
    case RO_SKILL_MAGNIFICAT:         return 40;
    case RO_SKILL_ASURA_STRIKE:       return p->sp > 0 ? p->sp : 1;
    case RO_SKILL_DOUBLE_STRAFE:      return 12;
    case RO_SKILL_BLITZ_BEAT:         return 10 + 3 * lv;
    case RO_SKILL_ENVENOM:            return 12;
    case RO_SKILL_SONIC_BLOW:         return 14 + 2 * lv;
    case RO_SKILL_BACKSTAB:           return 16;
    case RO_SKILL_MAMMONITE:          return 5;
    case RO_SKILL_ADRENALINE_RUSH:    return 17 + 3 * lv;
    case RO_SKILL_HEAVENS_DRIVE:      return 24 + 4 * lv;
    case RO_SKILL_ACID_TERROR:        return 15;
    case RO_SKILL_MUSICAL_STRIKE:
    case RO_SKILL_THROW_ARROW:        return 1 + 2 * lv;
    case RO_SKILL_SPIRAL_PIERCE:      return 15 + 3 * lv;
    case RO_SKILL_NAPALM_VULCAN:      return 10 + 15 * lv;
    case RO_SKILL_SHARPSHOOTING:      return 18 + 3 * lv;
    case RO_SKILL_ASSUMPTIO:          return 10 + 10 * lv;
    case RO_SKILL_CART_TERMINATION:   return 15;
    case RO_SKILL_METEOR_ASSAULT:     return 10 + 2 * lv;
    case RO_SKILL_SHIELD_CHAIN:       return 25 + 3 * lv;
    case RO_SKILL_PALM_PUSH_STRIKE:   return 2 + 2 * lv;
    case RO_SKILL_SOUL_BURN:          return 25 + 5 * lv;
    case RO_SKILL_RAID:               return 20;
    case RO_SKILL_ACID_DEMONSTRATION: return 30;
    case RO_SKILL_ARROW_VULCAN:       return 10 + 2 * lv;
    case RO_SKILL_FLYING_KICK:        return 80 - 10 * lv;
    case RO_SKILL_SOLAR_HEAT:         return 20;
    case RO_SKILL_ESMA:               return 30 + 5 * lv;
    case RO_SKILL_THROW_KUNAI:        return 15 + 3 * lv;
    case RO_SKILL_CRIMSON_FIRE:       return 18 + 2 * lv;
    case RO_SKILL_DESPERADO:          return 30 + 2 * lv;
    case RO_SKILL_TRACKING:           return 15 + 3 * lv;
    case RO_SKILL_METEOR_STORM:       return 20 + 4 * lv;
    case RO_SKILL_LORD_OF_VERMILION:  return 40 + 4 * lv;
    case RO_SKILL_FROST_DIVER:        return 26 - lv;
    case RO_SKILL_LEX_AETERNA:        return 10;
    case RO_SKILL_GLORIA:             return 20;
    case RO_SKILL_TURN_UNDEAD:        return 20;
    case RO_SKILL_OCCULT_IMPACTION:   return 10 + 2 * lv;
    case RO_SKILL_FINGER_OFFENSIVE:   return 10;
    case RO_SKILL_BRANDISH_SPEAR:     return 12;
    case RO_SKILL_GRAND_CROSS:        return 25 + 5 * lv;
    case RO_SKILL_SHIELD_BOOMERANG:   return 12;
    case RO_SKILL_ARROW_SHOWER:       return 15;
    case RO_SKILL_GRIMTOOTH:          return 3;
    case RO_SKILL_STEAL:              return 10;
    case RO_SKILL_HAMMER_FALL:        return 10;
    case RO_SKILL_MAXIMIZE_POWER:     return 10;
    case RO_SKILL_IMPOSITIO_MANUS:    return 10 + 3 * lv;
    default:                          return 0;
    }
}

int ro_player_skills(const RoPlayer *p, int *out_ids, int max) {
    if (!p || !out_ids || max <= 0) return 0;
    int n = 0;
    RoSkillId def = ro_job_default_skill(p->job_id);
    if (ro_job_can_use_skill(p->job_id, def)) out_ids[n++] = (int)def;
    for (int s = RO_SKILL_BASH; s < RO_SKILL_COUNT && n < max; s++) {
        if (s == (int)def) continue;
        if (ro_job_can_use_skill(p->job_id, (RoSkillId)s)) out_ids[n++] = s;
    }
    return n;
}

int ro_player_set_skill(RoWorld *w, RoSkillId id) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (id == RO_SKILL_AUTO) {
        p->active_skill = RO_SKILL_AUTO;
        return 1;
    }
    if (!ro_job_can_use_skill(p->job_id, id)) {
        ro_msg(w, "%s cannot use %s.", ro_job_name((RoJobId)p->job_id), ro_skill_name(id));
        return 0;
    }
    p->active_skill = (int)id;
    int lv = ro_skill_level(p, id);
    if (id == RO_SKILL_BASH && lv == 0) ro_msg(w, "X skill: Bash.");
    else ro_msg(w, "X skill: %s Lv %d.", ro_skill_name(id), lv);
    return 1;
}

int ro_cast_active_skill(RoWorld *w) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->skill_cd > 0) return 0;
    RoSkillId id = ro_player_active_skill(p);
    int lv = ro_skill_level(p, id);
    int ok = 0;
    switch (id) {
    case RO_SKILL_BASH: {
        int b_sp = ro_bash_sp_cost(p->bash_lv);
        if (p->sp < b_sp) {
            ro_msg(w, "Not enough SP for Bash (%d/%d).", p->sp, b_sp);
            return 0;
        }
        int target = ro_find_attack_target(w);
        if (target < 0) {
            ro_msg(w, "Nothing to Bash nearby.");
            return 0;
        }
        p->sp -= b_sp;
        p->skill_cd = RO_BASH_CD;
        p->attack_cd = ro_player_atk_cd(p);
        w->bash_flash_pos = w->mons[target].pos;
        w->bash_flash_t = RO_BASH_FLASH_TICKS;
        ro_player_hit(w, target, ro_bash_atk_mult(p->bash_lv), ro_bash_hit_bonus(p->bash_lv), BASH_ACCURACY, "Bash hit");
        return 1;
    }
    case RO_SKILL_MAGNUM_BREAK:       ok = ro_cast_magnum_break(w, lv); break;
    case RO_SKILL_ENDURE:             ok = ro_cast_endure(w, lv); break;
    case RO_SKILL_TWOHAND_QUICKEN:    ok = ro_cast_twohand_quicken(w, lv); break;
    case RO_SKILL_BOWLING_BASH:       ok = ro_cast_bowling_bash(w, -1, lv); break;
    case RO_SKILL_PIERCE:             ok = ro_cast_pierce(w, -1, lv); break;
    case RO_SKILL_HOLY_CROSS:         ok = ro_cast_holy_cross(w, -1, lv); break;
    case RO_SKILL_FIRE_BOLT:          ok = ro_cast_bolt(w, -1, RO_ELE_FIRE, lv); break;
    case RO_SKILL_COLD_BOLT:          ok = ro_cast_bolt(w, -1, RO_ELE_WATER, lv); break;
    case RO_SKILL_LIGHTNING_BOLT:     ok = ro_cast_bolt(w, -1, RO_ELE_WIND, lv); break;
    case RO_SKILL_JUPITEL_THUNDER:    ok = ro_cast_jupitel_thunder(w, -1, lv); break;
    case RO_SKILL_STORM_GUST:         ok = ro_cast_storm_gust(w, lv); break;
    case RO_SKILL_HEAL:               ok = ro_cast_heal(w, lv); break;
    case RO_SKILL_BLESSING:           ok = ro_cast_blessing(w, lv); break;
    case RO_SKILL_INC_AGI:            ok = ro_cast_inc_agi(w, lv); break;
    case RO_SKILL_KYRIE:              ok = ro_cast_kyrie(w, lv); break;
    case RO_SKILL_MAGNIFICAT:         ok = ro_cast_magnificat(w, lv); break;
    case RO_SKILL_ASURA_STRIKE:       ok = ro_cast_asura_strike(w, -1, lv); break;
    case RO_SKILL_DOUBLE_STRAFE:      ok = ro_cast_double_strafe(w, -1, lv); break;
    case RO_SKILL_BLITZ_BEAT:         ok = ro_cast_blitz_beat(w, -1, lv); break;
    case RO_SKILL_ENVENOM:            ok = ro_cast_envenom(w, -1, lv); break;
    case RO_SKILL_SONIC_BLOW:         ok = ro_cast_sonic_blow(w, -1, lv); break;
    case RO_SKILL_BACKSTAB:           ok = ro_cast_backstab(w, -1, lv); break;
    case RO_SKILL_MAMMONITE:          ok = ro_cast_mammonite(w, -1, lv); break;
    case RO_SKILL_ADRENALINE_RUSH:    ok = ro_cast_adrenaline_rush(w, lv); break;
    case RO_SKILL_HEAVENS_DRIVE:      ok = ro_cast_heavens_drive(w, lv); break;
    case RO_SKILL_ACID_TERROR:        ok = ro_cast_acid_terror(w, -1, lv); break;
    case RO_SKILL_MUSICAL_STRIKE:     ok = ro_cast_musical_strike(w, -1, lv); break;
    case RO_SKILL_THROW_ARROW:        ok = ro_cast_throw_arrow(w, -1, lv); break;
    case RO_SKILL_SPIRAL_PIERCE:      ok = ro_cast_spiral_pierce(w, -1, lv); break;
    case RO_SKILL_NAPALM_VULCAN:      ok = ro_cast_napalm_vulcan(w, -1, lv); break;
    case RO_SKILL_SHARPSHOOTING:      ok = ro_cast_sharpshooting(w, -1, lv); break;
    case RO_SKILL_ASSUMPTIO:          ok = ro_cast_assumptio(w, lv); break;
    case RO_SKILL_CART_TERMINATION:   ok = ro_cast_cart_termination(w, -1, lv); break;
    case RO_SKILL_METEOR_ASSAULT:     ok = ro_cast_meteor_assault(w, lv); break;
    case RO_SKILL_SHIELD_CHAIN:       ok = ro_cast_shield_chain(w, -1, lv); break;
    case RO_SKILL_PALM_PUSH_STRIKE:   ok = ro_cast_palm_push_strike(w, -1, lv); break;
    case RO_SKILL_SOUL_BURN:          ok = ro_cast_soul_burn(w, -1, lv); break;
    case RO_SKILL_RAID:               ok = ro_cast_raid(w, lv); break;
    case RO_SKILL_ACID_DEMONSTRATION: ok = ro_cast_acid_demonstration(w, -1, lv); break;
    case RO_SKILL_ARROW_VULCAN:       ok = ro_cast_arrow_vulcan(w, -1, lv); break;
    case RO_SKILL_FLYING_KICK:        ok = ro_cast_flying_kick(w, -1, lv); break;
    case RO_SKILL_SOLAR_HEAT:         ok = ro_cast_solar_heat(w, lv); break;
    case RO_SKILL_ESMA:               ok = ro_cast_esma(w, -1, lv); break;
    case RO_SKILL_THROW_KUNAI:        ok = ro_cast_throw_kunai(w, -1, lv); break;
    case RO_SKILL_CRIMSON_FIRE:       ok = ro_cast_crimson_fire(w, -1, lv); break;
    case RO_SKILL_DESPERADO:          ok = ro_cast_desperado(w, lv); break;
    case RO_SKILL_TRACKING:           ok = ro_cast_tracking(w, -1, lv); break;
    case RO_SKILL_METEOR_STORM:       ok = ro_cast_meteor_storm(w, lv); break;
    case RO_SKILL_LORD_OF_VERMILION:  ok = ro_cast_lord_of_vermilion(w, lv); break;
    case RO_SKILL_FROST_DIVER:        ok = ro_cast_frost_diver(w, -1, lv); break;
    case RO_SKILL_LEX_AETERNA:        ok = ro_cast_lex_aeterna(w, -1); break;
    case RO_SKILL_GLORIA:             ok = ro_cast_gloria(w, lv); break;
    case RO_SKILL_TURN_UNDEAD:        ok = ro_cast_turn_undead(w, -1, lv); break;
    case RO_SKILL_OCCULT_IMPACTION:   ok = ro_cast_occult_impaction(w, -1, lv); break;
    case RO_SKILL_FINGER_OFFENSIVE:   ok = ro_cast_finger_offensive(w, -1, lv); break;
    case RO_SKILL_BRANDISH_SPEAR:     ok = ro_cast_brandish_spear(w, lv); break;
    case RO_SKILL_GRAND_CROSS:        ok = ro_cast_grand_cross(w, lv); break;
    case RO_SKILL_SHIELD_BOOMERANG:   ok = ro_cast_shield_boomerang(w, -1, lv); break;
    case RO_SKILL_ARROW_SHOWER:       ok = ro_cast_arrow_shower(w, lv); break;
    case RO_SKILL_GRIMTOOTH:          ok = ro_cast_grimtooth(w, lv); break;
    case RO_SKILL_STEAL:              ok = ro_cast_steal(w, -1, lv); break;
    case RO_SKILL_HAMMER_FALL:        ok = ro_cast_hammer_fall(w, lv); break;
    case RO_SKILL_MAXIMIZE_POWER:     ok = ro_cast_maximize_power(w, lv); break;
    case RO_SKILL_IMPOSITIO_MANUS:    ok = cast_impositio_manus(w, lv); break;
    default:                          return 0;
    }
    if (ok && p->skill_cd < 15) p->skill_cd = 15;
    return ok;
}

/* Pre-renewal pet companion system (db/pre-re/pet_db.yml, #166). */
const char *ro_pet_intimacy_name(int intimacy) {
    if (intimacy >= 910) return "Loyal";
    if (intimacy >= 750) return "Cordial";
    if (intimacy >= 250) return "Neutral";
    if (intimacy >= 100) return "Shy";
    return "Awkward";
}

static void pet_sync_vm(RoWorld *w, const RoPlayer *p) {
    if (!w || !w->vm || !p) return;
    ro_vm_set_int(w->vm, RO_VS_CHAR, "__pet_egg", 0, p->pet_egg);
    ro_vm_set_int(w->vm, RO_VS_CHAR, "__pet_intimacy", 0, p->pet_intimacy);
    ro_vm_set_int(w->vm, RO_VS_CHAR, "__pet_hunger", 0, p->pet_hunger);
}

int ro_pet_tame(RoWorld *w, int tame_item_id) {
    if (!w) return 0;
    const RoPetSpec *ps = find_pet_by_tame(tame_item_id);
    if (!ps) return 0;
    RoPlayer *p = RO_PL(w);
    if (ro_inv_count(p, tame_item_id) <= 0) { ro_msg(w, "No %s to tame with.", ro_item_def(tame_item_id)->name); return 0; }
    float px = p->pos.x + 24, py = p->pos.y + 24;
    float r2 = (float)(RO_TILE * 6) * (float)(RO_TILE * 6);
    int best = -1;
    float best_d2 = r2 + 1.0f;
    for (int i = 0; i < w->n_mons; i++) {
        RoMonster *m = &w->mons[i];
        if (m->state == RO_MON_DEAD || ro_mon_is_boss(m->type)) continue;
        if (ro_mon_def(m->type)->id != ps->mob_id) continue;
        float dx = (m->pos.x + 24) - px, dy = (m->pos.y + 24) - py, d2 = dx * dx + dy * dy;
        if (d2 <= r2 && d2 < best_d2) { best_d2 = d2; best = i; }
    }
    if (best < 0) { ro_msg(w, "No %s nearby to tame.", ps->name); return 0; }
    if (!ro_inv_take(p, tame_item_id)) return 0;
    RoMonster *m = &w->mons[best];
    int hp_pct = m->max_hp > 0 ? (m->hp * 100) / m->max_hp : 100;
    if (hp_pct < 1) hp_pct = 1;
    if (hp_pct > 100) hp_pct = 100;
    int chance = ps->base_rate + (100 - hp_pct) / 2;
    if (chance < 5) chance = 5;
    if (chance > 95) chance = 95;
    if (ro_rand_range(w, 0, 99) < chance) {
        m->state = RO_MON_DEAD;
        m->hp = 0;
        m->respawn_cd = m->is_slave ? 0 : respawn_ticks(w, m->id);
        if (!ro_inv_add(p, ps->egg_item, 1)) drop_item(w, ps->egg_item, p->pos);
        sfx(w, RO_SFX_LEVELUP, 0);
        ro_msg(w, "Tamed %s! Received %s Egg.", ps->name, ps->name);
        return 1;
    }
    alert_monster_hit(w, m);
    ro_msg(w, "Failed to tame %s.", ps->name);
    return -1;
}

int ro_pet_hatch(RoWorld *w, int egg_id) {
    if (!w) return 0;
    const RoPetSpec *ps = find_pet_by_egg(egg_id);
    if (!ps) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->pet_egg > 0) { ro_msg(w, "Return your current pet to its egg first."); return 0; }
    if (!ro_inv_take(p, egg_id)) return 0;
    p->pet_egg = egg_id;
    p->pet_intimacy = 250; /* Neutral default */
    p->pet_hunger = 70;
    pet_sync_vm(w, p);
    ro_recalc_stats(p);
    sfx(w, RO_SFX_LEVELUP, 0);
    ro_msg(w, "Hatched %s (%s)!", ps->name, ro_pet_intimacy_name(p->pet_intimacy));
    return 1;
}

int ro_pet_feed(RoWorld *w, int food_id) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->pet_egg <= 0) { ro_msg(w, "No active pet to feed."); return 0; }
    const RoPetSpec *ps = find_pet_by_egg(p->pet_egg);
    if (!ps) return 0;
    if (food_id != ITEM_PET_FOOD && food_id != ps->food_item) {
        ro_msg(w, "%s does not eat %s.", ps->name, ro_item_def(food_id)->name);
        return 0;
    }
    if (!ro_inv_take(p, food_id)) return 0;
    if (p->pet_hunger <= 75) {
        p->pet_hunger += 40;
        if (p->pet_hunger > 100) p->pet_hunger = 100;
        p->pet_intimacy += 50;
        if (p->pet_intimacy > 1000) p->pet_intimacy = 1000;
        ro_msg(w, "Fed %s! Intimacy: %s (%d).", ps->name, ro_pet_intimacy_name(p->pet_intimacy), p->pet_intimacy);
    } else {
        p->pet_hunger += 20;
        if (p->pet_hunger > 100) p->pet_hunger = 100;
        p->pet_intimacy -= 25;
        if (p->pet_intimacy < 0) p->pet_intimacy = 0;
        ro_msg(w, "Overfed %s! Intimacy: %s (%d).", ps->name, ro_pet_intimacy_name(p->pet_intimacy), p->pet_intimacy);
    }
    pet_sync_vm(w, p);
    ro_recalc_stats(p);
    sfx(w, RO_SFX_HEAL, 0);
    return 1;
}

int ro_pet_return_egg(RoWorld *w) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->pet_egg <= 0) return 0;
    const RoPetSpec *ps = find_pet_by_egg(p->pet_egg);
    if (!ro_inv_add(p, p->pet_egg, 1)) { ro_msg(w, "Inventory full; cannot return pet to egg."); return 0; }
    p->pet_egg = 0;
    p->pet_intimacy = 0;
    p->pet_hunger = 0;
    pet_sync_vm(w, p);
    ro_recalc_stats(p);
    ro_msg(w, "Returned %s to its egg.", ps ? ps->name : "pet");
    return 1;
}

/* WP-A46..WP-A49: Usable items, Wings, ASPD Potions, Cards, Pets, and Status-Curing Healing Items. */
int ro_use_item(RoWorld *w, int id) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    const RoItemDef *d = ro_item_def(id);
    if (d->type == RO_ITEM_WEAPON || d->type == RO_ITEM_ARMOR) return ro_equip_item(w, id);
    if (d->type == RO_ITEM_CARD) return ro_compound_card(w, id);
    if (find_pet_by_tame(id)) return ro_pet_tame(w, id) != 0;
    if (find_pet_by_egg(id)) return ro_pet_hatch(w, id);
    if (id == ITEM_PET_FOOD) return ro_pet_feed(w, id);
    if (d->type == RO_ITEM_USABLE) {
        if (id == ITEM_AWAKENING_POTION && p->level < 40) {
            ro_msg(w, "Need Base Level 40 to use Awakening Potion.");
            return 0;
        }
        int ej_b = effective_job(p->job_id);
        if (id == ITEM_BERSERK_POTION && (p->level < 85 ||
            (ej_b != RO_JOB_SWORDMAN && ej_b != RO_JOB_KNIGHT && ej_b != RO_JOB_CRUSADER &&
             ej_b != RO_JOB_MERCHANT && ej_b != RO_JOB_BLACKSMITH && ej_b != RO_JOB_ALCHEMIST))) {
            ro_msg(w, "Cannot use Berserk Potion.");
            return 0;
        }
        if (!ro_inv_take(p, id)) return 0;
        if (id == ITEM_FLY_WING) {
            uint32_t s = ro_rng(w) | 1u;
            int tx = (int)(p->pos.x / RO_TILE), ty = (int)(p->pos.y / RO_TILE);
            int area[4] = { 0, 0, -1, -1 };
            pick_cell(&w->map, area, &s, &tx, &ty);
            place_player(w, tx, ty);
            sfx(w, RO_SFX_WARP, 0);
            ro_msg(w, "Used Fly Wing! Teleported to (%d,%d).", tx, ty);
            return 1;
        }
        if (id == ITEM_BUTTERFLY_WING) {
            char where[RO_NAME_LEN];
            memcpy(where, w->save_map, sizeof where);
            if (strcmp(where, w->map.name) == 0) place_player(w, w->save_x, w->save_y);
            else ro_world_goto(w, where, w->save_x, w->save_y);
            sfx(w, RO_SFX_WARP, 0);
            ro_msg(w, "Used Butterfly Wing! Returned to %s.", where);
            return 1;
        }
        if (id == ITEM_CONCENTRATION_POTION) {
            p->aspd_buff_pct = 10;
            p->aspd_buff_t = 300 * RO_TICKS_PER_SEC;
            sfx(w, RO_SFX_HEAL, 0);
            ro_msg(w, "Used Concentration Potion (+10%% ASPD)!");
            return 1;
        }
        if (id == ITEM_AWAKENING_POTION) {
            p->aspd_buff_pct = 15;
            p->aspd_buff_t = 300 * RO_TICKS_PER_SEC;
            sfx(w, RO_SFX_HEAL, 0);
            ro_msg(w, "Used Awakening Potion (+15%% ASPD)!");
            return 1;
        }
        if (id == ITEM_BERSERK_POTION) {
            p->aspd_buff_pct = 20;
            p->aspd_buff_t = 300 * RO_TICKS_PER_SEC;
            sfx(w, RO_SFX_HEAL, 0);
            ro_msg(w, "Used Berserk Potion (+20%% ASPD)!");
            return 1;
        }
        if (id == ITEM_HOLY_WATER) {
            p->status_curse_t = 0;
            ro_recalc_stats(p);
            sfx(w, RO_SFX_HEAL, 0);
            ro_msg(w, "Used Holy Water. Cured Curse!");
            return 1;
        }
        if (id == ITEM_CONV_FIRE || id == ITEM_CONV_WATER || id == ITEM_CONV_EARTH ||
            id == ITEM_CONV_WIND || id == ITEM_CURSED_WATER) {
            int ele = id == ITEM_CONV_FIRE ? RO_ELE_FIRE
                    : id == ITEM_CONV_WATER ? RO_ELE_WATER
                    : id == ITEM_CONV_EARTH ? RO_ELE_EARTH
                    : id == ITEM_CONV_WIND ? RO_ELE_WIND : RO_ELE_SHADOW;
            p->weapon_ele = ele;
            sfx(w, RO_SFX_HEAL, 0);
            ro_msg(w, "Endowed weapon with %s!", d->name);
            return 1;
        }
        return 1;
    }
    if (d->type != RO_ITEM_HEALING || !ro_inv_take(p, id)) return 0;
    if (id == ITEM_GREEN_POTION || id == ITEM_ROYAL_JELLY || id == ITEM_PANACEA) {
        p->status_poison_t = 0;
        p->status_blind_t = 0;
        if (id == ITEM_ROYAL_JELLY || id == ITEM_PANACEA) p->status_curse_t = 0;
        if (id == ITEM_PANACEA) p->status_stun_t = 0;
        ro_recalc_stats(p);
    }
    if (id == ITEM_YGGDRASIL_BERRY) {
        p->hp = p->max_hp;
        p->sp = p->max_sp;
        sfx(w, RO_SFX_HEAL, 0);
        ro_msg(w, "Used Yggdrasil Berry! Full HP & SP restored.");
        return 1;
    }
    if (id == ITEM_YGGDRASIL_SEED) {
        p->hp = p->hp + p->max_hp / 2 > p->max_hp ? p->max_hp : p->hp + p->max_hp / 2;
        p->sp = p->sp + p->max_sp / 2 > p->max_sp ? p->max_sp : p->sp + p->max_sp / 2;
        sfx(w, RO_SFX_HEAL, 0);
        ro_msg(w, "Used Yggdrasil Seed! +50%% HP & SP restored.");
        return 1;
    }
    int hp = d->hp_max ? ro_rand_range(w, d->hp_min, d->hp_max) : 0;
    int sp = d->sp_max ? ro_rand_range(w, d->sp_min, d->sp_max) : 0;
    int rec_lv = ro_hp_recovery_lv(p);
    if (hp > 0 && rec_lv > 0) hp = hp * (100 + rec_lv * 10) / 100;
    p->hp = p->hp + hp > p->max_hp ? p->max_hp : p->hp + hp;
    p->sp = p->sp + sp > p->max_sp ? p->max_sp : p->sp + sp;
    sfx(w, RO_SFX_HEAL, 0);
    if (id == ITEM_GREEN_POTION) ro_msg(w, "Used Green Potion. Cured Poison/Blind!");
    else if (id == ITEM_PANACEA) ro_msg(w, "Used Panacea. Cured all ailments!");
    else if (sp && !hp) ro_msg(w, "Used %s. +%d SP", d->name, sp);
    else ro_msg(w, "Used %s. +%d HP", d->name, hp);
    return 1;
}

/* Pre-renewal crafting (#166): Alchemist AM_PHARMACY & Blacksmith Weapon Forging. */
int ro_craft_potion(RoWorld *w, int target_potion) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_ALCHEMIST) {
        ro_msg(w, "Only Alchemist can brew potions.");
        return 0;
    }
    int herb = 0, base_rate = 0;
    switch (target_potion) {
    case ITEM_POTION:       herb = ITEM_RED_HERB;    base_rate = 60; break;
    case ITEM_POTION_HIGH:  herb = ITEM_YELLOW_HERB; base_rate = 55; break;
    case ITEM_POTION_WHITE: herb = ITEM_WHITE_HERB;  base_rate = 50; break;
    case ITEM_BLUE_POTION:  herb = ITEM_BLUE_HERB;   base_rate = 45; break;
    default: return 0;
    }
    if (ro_inv_count(p, ITEM_MEDICINE_BOWL) < 1 ||
        ro_inv_count(p, ITEM_EMPTY_POTION_BOTTLE) < 1 ||
        ro_inv_count(p, herb) < 1) {
        ro_msg(w, "Missing Pharmacy materials (Medicine Bowl, Empty Bottle, Herb).");
        return 0;
    }
    ro_inv_take(p, ITEM_MEDICINE_BOWL);
    ro_inv_take(p, ITEM_EMPTY_POTION_BOTTLE);
    ro_inv_take(p, herb);
    RoJobStatBonus jb = ro_job_bonus_stats((RoJobId)p->job_id, p->job_level);
    int rate = base_rate + (p->job_level * 2 + (p->dex + jb.dex) + (p->luk + jb.luk) + (p->int_ + jb.intel) / 2) / 10;
    if (rate < 5) rate = 5;
    if (rate > 95) rate = 95;
    if (ro_rand_range(w, 0, 99) < rate) {
        ro_inv_add(p, target_potion, 1);
        sfx(w, RO_SFX_LEVELUP, 0);
        ro_msg(w, "Brewed %s!", ro_item_def(target_potion)->name);
        return 1;
    }
    ro_msg(w, "Pharmacy brewing failed.");
    return -1;
}

int ro_craft_weapon(RoWorld *w, int weapon_id, int elem_stone) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    if (effective_job(p->job_id) != RO_JOB_BLACKSMITH) {
        ro_msg(w, "Only Blacksmith can forge weapons.");
        return 0;
    }
    int ore = 0, ore_n = 0, base_rate = 0;
    switch (weapon_id) {
    case ITEM_SWORD:      ore = ITEM_IRON;  ore_n = 2; base_rate = 65; break;
    case ITEM_AXE:        ore = ITEM_IRON;  ore_n = 2; base_rate = 65; break;
    case ITEM_CLUB:       ore = ITEM_IRON;  ore_n = 2; base_rate = 65; break;
    case ITEM_BLADE:      ore = ITEM_STEEL; ore_n = 3; base_rate = 55; break;
    case ITEM_KATANA:     ore = ITEM_STEEL; ore_n = 3; base_rate = 55; break;
    case ITEM_BATTLE_AXE: ore = ITEM_STEEL; ore_n = 3; base_rate = 55; break;
    default: return 0;
    }
    int ele = RO_ELE_NEUTRAL;
    if (elem_stone != 0) {
        if (elem_stone == ITEM_FLAME_HEART) ele = RO_ELE_FIRE;
        else if (elem_stone == ITEM_MYSTIC_FROZEN) ele = RO_ELE_WATER;
        else if (elem_stone == ITEM_ROUGH_WIND) ele = RO_ELE_WIND;
        else if (elem_stone == ITEM_GREAT_NATURE) ele = RO_ELE_EARTH;
        else return 0;
        if (ro_inv_count(p, elem_stone) < 1) {
            ro_msg(w, "Missing elemental stone %s.", ro_item_def(elem_stone)->name);
            return 0;
        }
    }
    if (ro_inv_count(p, ore) < ore_n) {
        ro_msg(w, "Need %d x %s to forge %s.", ore_n, ro_item_def(ore)->name, ro_item_def(weapon_id)->name);
        return 0;
    }
    for (int i = 0; i < ore_n; i++) ro_inv_take(p, ore);
    if (elem_stone != 0) ro_inv_take(p, elem_stone);
    RoJobStatBonus jb = ro_job_bonus_stats((RoJobId)p->job_id, p->job_level);
    int penalty = ele != RO_ELE_NEUTRAL ? 15 : 0;
    int rate = base_rate - penalty + (p->job_level * 2 + (p->dex + jb.dex) + (p->luk + jb.luk)) / 10;
    if (rate < 5) rate = 5;
    if (rate > 95) rate = 95;
    if (ro_rand_range(w, 0, 99) < rate) {
        ro_inv_add(p, weapon_id, 1);
        if (ele != RO_ELE_NEUTRAL) p->weapon_ele = ele;
        sfx(w, RO_SFX_LEVELUP, 0);
        ro_msg(w, "Forged %s!", ro_item_def(weapon_id)->name);
        return 1;
    }
    ro_msg(w, "Weapon forging failed.");
    return -1;
}

/* WP-A25: Merchant / Blacksmith / Alchemist / Super Novice Discount & Overcharge. */
static int merchant_trade_lv(const RoPlayer *p) {
    if (!p) return 0;
    int ej = effective_job(p->job_id);
    if (ej == RO_JOB_BLACKSMITH || ej == RO_JOB_ALCHEMIST) return 10;
    if (ej == RO_JOB_MERCHANT || ej == RO_JOB_SUPERNOVICE) {
        int lv = (p->job_level + 4) / 5;
        return lv < 1 ? 1 : (lv > 10 ? 10 : lv);
    }
    return 0;
}

int ro_discount_pct(const RoPlayer *p) {
    int lv = merchant_trade_lv(p);
    if (lv <= 0) return 0;
    static const uint8_t DISC[11] = { 0, 7, 9, 11, 13, 15, 17, 19, 21, 23, 24 };
    return (int)DISC[lv];
}

int ro_overcharge_pct(const RoPlayer *p) {
    int lv = merchant_trade_lv(p);
    if (lv <= 0) return 0;
    static const uint8_t OVER[11] = { 0, 7, 9, 11, 13, 15, 17, 19, 21, 23, 24 };
    return (int)OVER[lv];
}

int ro_buy_price(const RoPlayer *p, int id) {
    int base = ro_item_def(id)->price;
    int disc = ro_discount_pct(p);
    if (disc > 0) {
        int v = (base * (100 - disc)) / 100;
        return v < 1 && base > 0 ? 1 : v;
    }
    return base;
}

int ro_sell_price(int id) { return ro_item_def(id)->price / 2; }

int ro_sell_price_for(const RoPlayer *p, int id) {
    int base = ro_sell_price(id);
    int over = ro_overcharge_pct(p);
    if (over > 0) return (base * (100 + over)) / 100;
    return base;
}

int ro_shop_buy(RoWorld *w, int id, int n) {
    RoPlayer *p = RO_PL(w);
    const RoItemDef *d = ro_item_def(id);
    if (!ro_item_known(id) || n <= 0 || n > RO_MAX_STACK) return 0;
    long cost = (long)ro_buy_price(p, id) * n;
    if (cost > p->gold) { ro_msg(w, "Not enough zeny for %s.", d->name); return 0; }
    if (!ro_inv_add(p, id, n)) { ro_msg(w, "Inventory full."); return 0; }
    p->gold -= (int)cost;
    ro_msg(w, "Bought %d %s for %ld zeny.", n, d->name, cost);
    return 1;
}

int ro_shop_sell(RoWorld *w, int id, int n) {
    RoPlayer *p = RO_PL(w);
    if (n <= 0 || ro_inv_count(p, id) < n) return 0;
    for (int i = 0; i < n; i++) ro_inv_take(p, id);
    long gain = (long)ro_sell_price_for(p, id) * n;
    p->gold = gain > 0x7FFFFFFF - (long)p->gold ? 0x7FFFFFFF : p->gold + (int)gain;
    ro_msg(w, "Sold %d %s for %ld zeny.", n, ro_item_def(id)->name, gain);
    return 1;
}

int ro_npc_near(const RoWorld *w) {
    int fx = (int)((RO_PL(w)->pos.x + 24) / RO_TILE), fy = (int)((RO_PL(w)->pos.y + 40) / RO_TILE);
    int best = -1, bd = 1 << 30;
    for (int i = 0; i < w->map.n_npcs; i++) {
        if (w->map.npcs[i].hidden) continue;
        int dx = w->map.npcs[i].x - fx, dy = w->map.npcs[i].y - fy;
        int d = dx * dx + dy * dy;
        if (abs(dx) <= RO_NPC_TALK_RANGE && abs(dy) <= RO_NPC_TALK_RANGE && d < bd) { bd = d; best = i; }
    }
    return best;
}

/* Case-insensitive substring helper for Job Changer & Kafra NPC detection. */
static int has_substr_ci(const char *haystack, const char *needle) {
    if (!haystack || !needle || !*needle) return 0;
    size_t nlen = strlen(needle);
    for (const char *p = haystack; *p; p++) {
        size_t i = 0;
        while (i < nlen && p[i]) {
            char a = p[i], b = needle[i];
            if (a >= 'A' && a <= 'Z') a = (char)(a - 'A' + 'a');
            if (b >= 'A' && b <= 'Z') b = (char)(b - 'A' + 'a');
            if (a != b) break;
            i++;
        }
        if (i == nlen) return 1;
    }
    return 0;
}

int ro_npc_is_kafra(const RoNpc *npc) {
    if (!npc || npc->n_shop > 0) return 0;
    return has_substr_ci(npc->name, "kafra") || has_substr_ci(npc->sprite, "kafra") ||
           has_substr_ci(npc->sprite, "4_f_kafra");
}

int ro_npc_is_refiner(const RoNpc *npc) {
    if (!npc || npc->n_shop > 0 || ro_npc_is_kafra(npc)) return 0;
    return has_substr_ci(npc->name, "hollgrehenn") || has_substr_ci(npc->name, "refin") ||
           has_substr_ci(npc->name, "smith") || has_substr_ci(npc->name, "aragham") ||
           has_substr_ci(npc->sprite, "4_m_03");
}

int ro_npc_is_healer(const RoNpc *npc) {
    if (!npc || npc->n_shop > 0 || ro_npc_is_kafra(npc)) return 0;
    return has_substr_ci(npc->name, "healer") || has_substr_ci(npc->name, "nurse") ||
           has_substr_ci(npc->name, "inn") || has_substr_ci(npc->name, "sammy");
}

int ro_npc_is_culvert_guard(const RoNpc *npc) {
    if (!npc || npc->n_shop > 0 || ro_npc_is_kafra(npc)) return 0;
    return has_substr_ci(npc->name, "culvert") || has_substr_ci(npc->name, "recruiter");
}

int ro_kafra_use(RoWorld *w) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    int fx = (int)((p->pos.x + 24) / RO_TILE), fy = (int)((p->pos.y + 40) / RO_TILE);
    if (fx < 0) fx = 0;
    if (fy < 0) fy = 0;
    if (w->map.w > 0 && fx >= w->map.w) fx = w->map.w - 1;
    if (w->map.h > 0 && fy >= w->map.h) fy = w->map.h - 1;
    memcpy(w->save_map, w->map.name, sizeof w->save_map);
    w->save_x = fx;
    w->save_y = fy;
    p->hp = p->max_hp;
    p->sp = p->max_sp;
    sfx(w, RO_SFX_HEAL, 0);
    ro_msg(w, "Kafra saved point at %s (%d,%d) & restored HP/SP.", w->save_map, fx, fy);
    return 1;
}

/* Pre-renewal inter-city Kafra Teleport network (rAthena npc/kafras/functions_kafras.txt, #161). */
static const RoKafraDest KAFRA_DESTS[] = {
    { "Prontera",  "prontera",  116,  72,  600 },
    { "Izlude",    "izlude",    128,  98,  600 },
    { "Geffen",    "geffen",    120,  39, 1200 },
    { "Payon",     "payon",     161,  58, 1200 },
    { "Morroc",    "morocc",    156,  46, 1200 },
    { "Alberta",   "alberta",   117,  56, 1800 },
    { "Aldebaran", "aldebaran", 168, 112, 1800 },
    { "Juno",      "yuno",      158, 125, 1800 },
};

int ro_kafra_dest_count(void) { return (int)(sizeof KAFRA_DESTS / sizeof KAFRA_DESTS[0]); }

const RoKafraDest *ro_kafra_dest(int idx) {
    if (idx < 0 || idx >= ro_kafra_dest_count()) return NULL;
    return &KAFRA_DESTS[idx];
}

int ro_kafra_warp_town(RoWorld *w, int idx) {
    const RoKafraDest *d = ro_kafra_dest(idx);
    if (!w || !d) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->gold < d->fee) { ro_msg(w, "Need %d zeny to warp to %s.", d->fee, d->name); return 0; }
    if (!ro_world_goto_ra(w, d->map, d->ra_x, d->ra_y)) {
        ro_msg(w, "Kafra cannot warp to %s (map not installed).", d->name);
        return 0;
    }
    p->gold -= d->fee;
    sfx(w, RO_SFX_WARP, 0);
    ro_msg(w, "Kafra warped you to %s (-%d zeny).", d->name, d->fee);
    return 1;
}

int ro_kafra_warp(RoWorld *w, const char *dest_map, int x, int y, int fee) {
    if (!w || !dest_map || !*dest_map || fee < 0) return 0;
    RoPlayer *p = RO_PL(w);
    if (p->gold < fee) { ro_msg(w, "Need %d zeny for Kafra Teleport.", fee); return 0; }
    if (!ro_world_goto(w, dest_map, x, y)) {
        ro_msg(w, "Kafra cannot warp to %s.", dest_map);
        return 0;
    }
    p->gold -= fee;
    sfx(w, RO_SFX_WARP, 0);
    ro_msg(w, "Kafra warped you to %s (-%d zeny).", dest_map, fee);
    return 1;
}

int ro_toggle_sit(RoWorld *w) {
    if (!w) return 0;
    RoPlayer *p = RO_PL(w);
    p->sitting = p->sitting ? 0 : 1;
    ro_msg(w, p->sitting ? "Sitting (2x HP/SP recovery)." : "Standing.");
    return p->sitting;
}

int ro_npc_job_target(const RoNpc *npc, int current_job) {
    if (!npc || npc->n_shop > 0 || ro_npc_is_kafra(npc)) return -1;
    if (has_substr_ci(npc->name, "valkyrie") || has_substr_ci(npc->name, "rebirth") ||
        has_substr_ci(npc->name, "transcend")) {
        int tr = (int)ro_job_transcendent((RoJobId)current_job);
        if (tr != RO_JOB_NOVICE) return tr;
    }
    if (has_substr_ci(npc->name, "star gladiator")) return RO_JOB_STAR_GLADIATOR;
    if (has_substr_ci(npc->name, "soul linker"))    return RO_JOB_SOUL_LINKER;
    if (has_substr_ci(npc->name, "taekwon"))        return RO_JOB_TAEKWON;
    if (has_substr_ci(npc->name, "ninja"))          return RO_JOB_NINJA;
    if (has_substr_ci(npc->name, "gunslinger"))     return RO_JOB_GUNSLINGER;
    if (has_substr_ci(npc->name, "super novice") || has_substr_ci(npc->name, "tzerero"))
        return RO_JOB_SUPERNOVICE;
    if (has_substr_ci(npc->name, "crusader")) return RO_JOB_CRUSADER;
    if (has_substr_ci(npc->name, "monk"))     return RO_JOB_MONK;
    if (has_substr_ci(npc->name, "sage"))     return RO_JOB_SAGE;
    if (has_substr_ci(npc->name, "rogue"))    return RO_JOB_ROGUE;
    if (has_substr_ci(npc->name, "alchemist")) return RO_JOB_ALCHEMIST;
    if (has_substr_ci(npc->name, "bard"))     return RO_JOB_BARD;
    if (has_substr_ci(npc->name, "dancer"))   return RO_JOB_DANCER;
    if (has_substr_ci(npc->name, "knight") || has_substr_ci(npc->name, "chivalry") ||
        has_substr_ci(npc->sprite, "knight"))
        return RO_JOB_KNIGHT;
    if (has_substr_ci(npc->name, "wizard")) return RO_JOB_WIZARD;
    if (has_substr_ci(npc->name, "hunter")) return RO_JOB_HUNTER;
    if (has_substr_ci(npc->name, "priest") || has_substr_ci(npc->name, "bishop")) return RO_JOB_PRIEST;
    if (has_substr_ci(npc->name, "blacksmith")) return RO_JOB_BLACKSMITH;
    if (has_substr_ci(npc->name, "assassin")) return RO_JOB_ASSASSIN;
    if (has_substr_ci(npc->name, "mage"))
        return current_job == RO_JOB_MAGE ? RO_JOB_WIZARD : RO_JOB_MAGE;
    if (has_substr_ci(npc->name, "archer"))
        return current_job == RO_JOB_ARCHER ? RO_JOB_HUNTER : RO_JOB_ARCHER;
    if (has_substr_ci(npc->name, "acolyte") || has_substr_ci(npc->name, "pastor"))
        return current_job == RO_JOB_ACOLYTE ? RO_JOB_PRIEST : RO_JOB_ACOLYTE;
    if (has_substr_ci(npc->name, "merchant"))
        return current_job == RO_JOB_MERCHANT ? RO_JOB_BLACKSMITH : RO_JOB_MERCHANT;
    if (has_substr_ci(npc->name, "thief"))
        return current_job == RO_JOB_THIEF ? RO_JOB_ASSASSIN : RO_JOB_THIEF;
    if (has_substr_ci(npc->name, "sword"))
        return current_job == RO_JOB_SWORDMAN ? RO_JOB_KNIGHT : RO_JOB_SWORDMAN;
    if (has_substr_ci(npc->name, "2-2") || has_substr_ci(npc->name, "alternate")) {
        int b22 = (int)ro_job_branch_2_2((RoJobId)current_job);
        if (b22 != current_job) return b22;
    }
    if (has_substr_ci(npc->name, "job") || has_substr_ci(npc->name, "master") ||
        has_substr_ci(npc->name, "guild") || has_substr_ci(npc->sprite, "jobguider")) {
        switch (current_job) {
        case RO_JOB_NOVICE:   return RO_JOB_SWORDMAN;
        case RO_JOB_SWORDMAN: return RO_JOB_KNIGHT;
        case RO_JOB_MAGE:     return RO_JOB_WIZARD;
        case RO_JOB_ARCHER:   return RO_JOB_HUNTER;
        case RO_JOB_ACOLYTE:  return RO_JOB_PRIEST;
        case RO_JOB_MERCHANT: return RO_JOB_BLACKSMITH;
        case RO_JOB_THIEF:    return RO_JOB_ASSASSIN;
        default:              break;
        }
    }
    return -1;
}

int ro_job_change(RoWorld *w, int target_job) {
    if (!w || !ro_job_is_valid(target_job)) return 0;
    RoPlayer *p = RO_PL(w);
    const RoJobSpec *ts = ro_job_spec((RoJobId)target_job);
    if (target_job == RO_JOB_SUPERNOVICE && p->level < 45) {
        ro_msg(w, "Need Base Level 45 to become a Super Novice (now %d).", p->level);
        return 0;
    }
    if (ts->tier == RO_TIER_TRANS && p->level < RO_MAX_LEVEL) {
        ro_msg(w, "Need Base Level %d to transcend to %s (now %d).", RO_MAX_LEVEL, ts->name, p->level);
        return 0;
    }
    if (!ro_job_can_advance((RoJobId)p->job_id, p->job_level, (RoJobId)target_job)) {
        if (ts->base_job == (RoJobId)p->job_id && p->job_id != target_job) {
            int req = (p->job_id == RO_JOB_NOVICE) ? RO_NOVICE_MAX_JOB_LEVEL
                    : (ts->tier == RO_TIER_TRANS ? RO_CLASS_MAX_JOB_LEVEL : 40);
            ro_msg(w, "Need Job Level %d to become a %s (now %d).", req, ts->name, p->job_level);
        } else {
            ro_msg(w, "Cannot change job from %s to %s.", ro_job_name((RoJobId)p->job_id), ts->name);
        }
        return 0;
    }
    p->job_id = target_job;
    p->job_level = 1;
    p->job_exp = 0;
    p->job_exp_next = ro_job_exp_next(p->job_id, 1);
    p->active_skill = RO_SKILL_AUTO;
    int ej = effective_job(target_job);
    if ((ej == RO_JOB_SWORDMAN || ej == RO_JOB_KNIGHT || ej == RO_JOB_CRUSADER) && p->bash_lv < 5) p->bash_lv = 5;
    ro_recalc_stats(p);
    p->hp = p->max_hp;
    p->sp = p->max_sp;
    sfx(w, RO_SFX_JOBCHANGE, 0);
    ro_msg(w, "Job changed to %s!", ro_job_name((RoJobId)target_job));
    return 1;
}

/* Status points, rAthena pre-renewal: PC_STATUS_POINT_COST(low) = 1 + (low + 9) / 10 (src/map/pc.cpp), and the
 * points per level from db/pre-re/statpoint.yml, which follow (level - 1) / 5 + 3 for levels 2..99. */
int ro_stat_cost(int value) { return 1 + (value + 9) / 10; }

int ro_status_points_gain(int new_level) { return new_level < 2 ? 0 : (new_level - 1) / 5 + 3; }

static int *stat_ref(RoPlayer *p, int stat) {
    switch (stat) {
    case 0: return &p->str;
    case 1: return &p->agi;
    case 2: return &p->vit;
    case 3: return &p->int_;
    case 4: return &p->dex;
    case 5: return &p->luk;
    default: return NULL;
    }
}

int ro_stat(const RoPlayer *p, int stat) {
    int *v = stat_ref((RoPlayer *)p, stat);
    return v ? *v : 0;
}

int ro_raise_stat(RoPlayer *p, int stat) {
    int *v = stat_ref(p, stat);
    if (!v || *v >= RO_MAX_STAT || p->status_points < ro_stat_cost(*v)) return 0;
    p->status_points -= ro_stat_cost(*v);
    (*v)++;
    ro_recalc_stats(p);
    return 1;
}

/* ---------------- pathfinding ---------------- */

/* Straight tile line (Bresenham) from a to b; 1 when every tile on it is walkable. */
static int ro_line_clear(const RoWorld *w, int ax, int ay, int bx, int by) {
    int dx = abs(bx - ax), dy = -abs(by - ay);
    int sx = ax < bx ? 1 : -1, sy = ay < by ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        if (!ro_map_walkable(w, ax, ay)) return 0;
        if (ax == bx && ay == by) return 1;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; ax += sx; }
        if (e2 <= dx) { err += dx; ay += sy; }
    }
}

#define PATH_W (2 * RO_PATH_R + 1)
#define PATH_N (PATH_W * PATH_W)
#define PATH_MAX_EXPAND 400

int ro_path_next(const RoWorld *w, int sx, int sy, int gx, int gy, int *nx, int *ny) {
    if (sx == gx && sy == gy) return 0;
    int ox = sx - RO_PATH_R, oy = sy - RO_PATH_R;           /* window origin in map tiles */
    int lgx = gx - ox, lgy = gy - oy;
    if (lgx < 0 || lgy < 0 || lgx >= PATH_W || lgy >= PATH_W) return 0;
    if (!ro_map_walkable(w, gx, gy) || !ro_map_walkable(w, sx, sy)) return 0;

    static const int D[8][2] = { {1,0},{-1,0},{0,1},{0,-1},{1,1},{-1,1},{1,-1},{-1,-1} };
    int g[PATH_N], f[PATH_N], parent[PATH_N];
    uint8_t state[PATH_N];                                  /* 0 unseen, 1 open, 2 closed */
    for (int i = 0; i < PATH_N; i++) { g[i] = 0; f[i] = 0; parent[i] = -1; state[i] = 0; }

    int start = RO_PATH_R * PATH_W + RO_PATH_R, goal = lgy * PATH_W + lgx;
    #define H(ix, iy) (10 * (abs((ix) - lgx) + abs((iy) - lgy)) - 6 * ((abs((ix) - lgx) < abs((iy) - lgy)) ? abs((ix) - lgx) : abs((iy) - lgy)))
    state[start] = 1;
    f[start] = H(RO_PATH_R, RO_PATH_R);
    for (int expanded = 0; expanded < PATH_MAX_EXPAND; expanded++) {
        int cur = -1;
        for (int i = 0; i < PATH_N; i++)                    /* linear scan: the window is only 625 nodes */
            if (state[i] == 1 && (cur < 0 || f[i] < f[cur])) cur = i;
        if (cur < 0) return 0;
        if (cur == goal) {
            int step = goal;
            while (parent[step] != start) step = parent[step];
            *nx = ox + step % PATH_W;
            *ny = oy + step / PATH_W;
            return 1;
        }
        state[cur] = 2;
        int cx = cur % PATH_W, cy = cur / PATH_W;
        for (int k = 0; k < 8; k++) {
            int ax = cx + D[k][0], ay = cy + D[k][1];
            if (ax < 0 || ay < 0 || ax >= PATH_W || ay >= PATH_W) continue;
            if (!ro_map_walkable(w, ox + ax, oy + ay)) continue;
            if (k >= 4 && (!ro_map_walkable(w, ox + cx + D[k][0], oy + cy) ||
                           !ro_map_walkable(w, ox + cx, oy + cy + D[k][1])))
                continue;                                   /* no cutting corners */
            int ni = ay * PATH_W + ax, ng = g[cur] + (k < 4 ? 10 : 14);
            if (state[ni] == 2 || (state[ni] == 1 && ng >= g[ni])) continue;
            g[ni] = ng;
            f[ni] = ng + H(ax, ay);
            parent[ni] = cur;
            state[ni] = 1;
        }
    }
    #undef H
    return 0;
}

/* ---------------- monster AI ---------------- */

static void ro_monster_step(RoWorld *w, RoMonster *m, int dir, float speed) {
    /* Try dir, then rotated alternatives; update facing on success. */
    int order[4] = { dir, (dir + 1) & 7, (dir + 3) & 7, (dir + 2) & 7 };
    for (int k = 0; k < 4; k++) {
        int d = order[k];
        RVec2 np = { m->pos.x + DIRV[d][0] * speed, m->pos.y + DIRV[d][1] * speed };
        if (ro_can_move_box(w, np)) {
            m->pos = np;
            m->facing = d;
            return;
        }
    }
}

/* Respawn at a new random cell of the monster's spawn area (RO respawns anywhere in the area). */
static void respawn(RoWorld *w, int i) {
    uint32_t s = ro_rng(w) | 1u;
    int x = w->map.mon_tx[i], y = w->map.mon_ty[i];
    pick_cell(&w->map, w->map.mon_area[i], &s, &x, &y);
    spawn_monster_at(w, i, x, y);
}

/* Boss/MVP skill AI (#162): Summon Slaves (<=65% HP), Self-Heal (<50% HP), and 5-cell AoE Slam. */
static int pick_boss_slave_type(int boss_type) {
    int n = ro_mon_count();
    for (int t = 0; t < n; t++)
        if (t != boss_type && !ro_mon_is_boss(t)) return t;
    return 0;
}

static int ro_boss_try_skill(RoWorld *w, int idx, float dist) {
    RoMonster *m = &w->mons[idx];
    const RoMonDef *d = ro_mon_def(m->type);
    if (!ro_mon_is_boss(m->type) || m->skill_cd > 0) return 0;
    if (m->state != RO_MON_CHASE && m->state != RO_MON_ATTACK) return 0;
    if (!(d->mode & RO_MD_CANATTACK) || (d->mode & RO_MD_NOCAST)) return 0;

    /* 1. Summon Slaves once per life below 65% HP (NPC_SUMMONSLAVE). */
    if (!m->slave_summoned && m->max_hp > 0 && m->hp * 100 <= m->max_hp * 65) {
        int btx = (int)((m->pos.x + 24) / RO_TILE);
        int bty = (int)((m->pos.y + 36) / RO_TILE);
        int stype = pick_boss_slave_type(m->type);
        static const int OFF[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
        int spawned = 0;
        for (int k = 0; k < 4 && spawned < 2 && w->n_mons < RO_MAX_MONSTERS; k++) {
            int tx = btx + OFF[k][0], ty = bty + OFF[k][1];
            if (!ro_map_walkable(w, tx, ty)) continue;
            spawn_monster_def(w, w->n_mons, stype, tx, ty, 1, idx);
            w->n_mons++;
            spawned++;
        }
        m->slave_summoned = 1;
        m->skill_cd = 160;
        if (spawned > 0) ro_msg(w, "%s summoned %d minion(s)!", d->name, spawned);
        return spawned > 0;
    }

    /* 2. Boss Self-Heal below 50% HP (AL_HEAL). */
    if (m->max_hp > 0 && m->hp * 100 < m->max_hp * 50) {
        int heal = m->max_hp / 10;
        if (heal < 50) heal = 50;
        if (m->hp + heal > m->max_hp) heal = m->max_hp - m->hp;
        if (heal > 0) {
            m->hp += heal;
            m->skill_cd = 240;
            ro_dmg_pop(w, m->pos, heal, 0);
            sfx(w, RO_SFX_HEAL, 0);
            ro_msg(w, "%s cast Heal (+%d HP)!", d->name, heal);
            return 1;
        }
    }

    /* 3. Boss 5-cell Elemental AoE Slam hitting all live players in range. */
    float aoe_r = (float)(5 * RO_TILE);
    if (dist <= aoe_r) {
        int hit_any = 0;
        int saved_pl = w->pl;
        for (int k = 0; k < w->n_players; k++) {
            RoPlayer *q = &w->players[k];
            if (q->hp <= 0) continue;
            float qdx = (q->pos.x + 24) - (m->pos.x + 24);
            float qdy = (q->pos.y + 24) - (m->pos.y + 24);
            if (qdx * qdx + qdy * qdy > aoe_r * aoe_r) continue;
            w->pl = k;
            q->sitting = 0;
            if (q->kyrie_t > 0 && q->kyrie_hits > 0 && q->kyrie_hp > 0) {
                int raw = (m->atk_max > 0 ? m->atk_max : 20) * 3 / 2;
                q->kyrie_hp -= raw;
                q->kyrie_hits--;
                if (q->kyrie_hp <= 0 || q->kyrie_hits <= 0) {
                    q->kyrie_t = q->kyrie_hits = q->kyrie_hp = 0;
                }
                hit_any = 1;
                continue;
            }
            int base = m->atk_min + (m->atk_max > m->atk_min
                ? (int)(ro_rng(w) % (uint32_t)(m->atk_max - m->atk_min)) : 0);
            int dmg = (base * 150) / 100 - ro_pc_vit_def(w, q->def) - q->armor_def - q->mdef / 2;
            if (q->endure_t > 0 && q->endure_hits > 0) {
                dmg -= 5;
                if (--q->endure_hits <= 0) q->endure_t = 0;
            }
            if (q->assumptio_t > 0) dmg = (dmg + 1) / 2;
            if (dmg < 1) dmg = 1;
            q->hp -= dmg;
            ro_dmg_pop(w, q->pos, dmg, 3);
            if (q->hp <= 0) ro_player_die(w);
            hit_any = 1;
        }
        w->pl = saved_pl;
        if (hit_any) {
            m->skill_cd = 180;
            sfx(w, RO_SFX_MON_ATTACK, m->type);
            ro_msg(w, "%s unleashed an MVP AoE attack!", d->name);
            return 1;
        }
    }
    return 0;
}

/* NPC script dynamic monster spawning (`monster`, `killmonster`, `mobcount`, #163).
 * Quest-spawned mobs use is_slave == 2: full EXP/drops/kills, excluded from v9 map monster saves, never respawn. */
int ro_spawn_quest_mob(RoWorld *w, int mob_id, int tx, int ty, int count) {
    if (!w || count <= 0) return 0;
    int mtype = ro_mon_index(mob_id);
    if (mtype < 0) mtype = 0;
    if (tx <= 0 && ty <= 0) {
        tx = (int)((RO_PL(w)->pos.x + 24) / RO_TILE) + 2;
        ty = (int)((RO_PL(w)->pos.y + 36) / RO_TILE);
    }
    int spawned = 0;
    for (int k = 0; k < count && w->n_mons < RO_MAX_MONSTERS; k++) {
        int sx = tx + (k % 3) - (k > 0 ? 1 : 0);
        int sy = ty + (k / 3);
        if (!ro_map_walkable(w, sx, sy)) {
            sx = tx; sy = ty;
            if (!ro_map_walkable(w, sx, sy)) {
                sx = (int)((RO_PL(w)->pos.x + 24) / RO_TILE);
                sy = (int)((RO_PL(w)->pos.y + 36) / RO_TILE);
            }
        }
        spawn_monster_def(w, w->n_mons, mtype, sx, sy, 2, -1);
        w->n_mons++;
        spawned++;
    }
    return spawned;
}

int ro_clear_quest_mobs(RoWorld *w) {
    if (!w) return 0;
    int cleared = 0;
    for (int i = 0; i < w->n_mons; i++) {
        if (w->mons[i].is_slave == 2 && w->mons[i].state != RO_MON_DEAD) {
            w->mons[i].hp = 0;
            w->mons[i].state = RO_MON_DEAD;
            w->mons[i].respawn_cd = 0;
            cleared++;
        }
    }
    return cleared;
}

int ro_count_quest_mobs(const RoWorld *w) {
    if (!w) return 0;
    int n = 0;
    for (int i = 0; i < w->n_mons; i++)
        if (w->mons[i].is_slave == 2 && w->mons[i].state != RO_MON_DEAD) n++;
    return n;
}

/* AI by rAthena mode bits: only RO_MD_AGGRESSIVE monsters start a fight; passive ones chase after being hit
 * (ro_player_hit). Without CANMOVE a monster stays put, without CANATTACK it never attacks. Speeds and attack
 * rates come from WalkSpeed (ms per cell) and AttackDelay; ranges are in cells. */
static void ro_monster_tick(RoWorld *w, int i) {
    RoMonster *m = &w->mons[i];
    const RoMonDef *d = ro_mon_def(m->type);

    if (m->state == RO_MON_DEAD) {
        if (m->is_slave) return;
        if (m->respawn_cd > 0) m->respawn_cd--;
        else respawn(w, i);
        return;
    }
    if (m->status_poison_t > 0) {
        m->status_poison_t--;
        if ((m->status_poison_t % 40) == 0 && m->hp > 1) {
            int pdmg = m->max_hp / 50;
            if (pdmg < 1) pdmg = 1;
            if (m->hp - pdmg < 1) pdmg = m->hp - 1;
            m->hp -= pdmg;
            ro_dmg_pop(w, m->pos, pdmg, 0);
        }
    }
    if (m->status_stun_t > 0) {
        m->status_stun_t--;
        return;
    }
    /* Target: the nearest live player, lowest index on a tie. ro_monster_attack hits RO_PL(w), so the target is
     * the acting player until this monster's turn ends. */
    int me = w->pl, tgt = 0;
    float best = -1.0f;
    for (int k = 0; k < w->n_players; k++) {
        const RoPlayer *q = &w->players[k];
        if (q->hp <= 0 && w->n_players > 1) continue;
        float qx = q->pos.x - m->pos.x, qy = q->pos.y - m->pos.y, q2 = qx * qx + qy * qy;
        if (best < 0.0f || q2 < best) { best = q2; tgt = k; }
    }
    w->pl = tgt;
    RoPlayer *p = RO_PL(w);
    if (m->attack_cd > 0) m->attack_cd--;
    if (m->skill_cd > 0) m->skill_cd--;

    float dx = (p->pos.x + 24) - (m->pos.x + 24);
    float dy = (p->pos.y + 24) - (m->pos.y + 24);
    float dist = sqrtf(dx * dx + dy * dy);

    if (ro_boss_try_skill(w, i, dist)) {
        w->pl = me;
        return;
    }

    int can_move = (d->mode & RO_MD_CANMOVE) != 0, can_attack = (d->mode & RO_MD_CANATTACK) != 0;
    float speed = (float)(RO_TILE * RO_TICK_MS) / (float)d->walk_ms;
    float view = (float)(d->skill_range * RO_TILE), chase = (float)(d->chase_range * RO_TILE);
    float atk_range = (float)((d->range > 1 ? d->range : 1) * RO_TILE);
    int moved = 0;

    /* WP-A53: Looter AI (RO_MD_LOOTER) picks up overlapping ground items while idle. */
    if (m->state == RO_MON_IDLE && (d->mode & RO_MD_LOOTER) && m->loot_item == 0) {
        for (int k = 0; k < w->n_items; k++) {
            if (ro_box_overlap(m->pos, w->items[k].pos)) {
                m->loot_item = w->items[k].type;
                w->n_items--;
                for (int j = k; j < w->n_items; j++) w->items[j] = w->items[j + 1];
                break;
            }
        }
    }

    switch (m->state) {
    case RO_MON_IDLE:
        if ((d->mode & RO_MD_AGGRESSIVE) && dist < view && (can_move || can_attack)) {
            m->state = RO_MON_CHASE;
        } else if (!can_move || (d->mode & RO_MD_NORANDOMWALK)) {
            break;
        } else if (m->wander_t > 0) {
            m->wander_t--;
            ro_monster_step(w, m, m->wander_dir, speed * 0.5f);
            moved = 1;
        } else {
            m->wander_t = ro_rand_range(w, 120, 480);
            m->wander_dir = ro_rand_range(w, 0, 7);
            if (ro_rand_range(w, 0, 99) >= 15) m->wander_t = 0; /* mostly stand still */
        }
        break;
    case RO_MON_CHASE:
        if (dist <= atk_range + 4.0f && can_attack) {
            m->state = RO_MON_ATTACK;
        } else if (dist > chase || !can_move) {
            m->state = RO_MON_IDLE;
        } else {
            /* Straight at the player when the way is clear; otherwise follow an A* waypoint
             * (recomputed every 10 ticks) so trees and walls do not trap the monster. */
            int mtx = (int)((m->pos.x + 24) / RO_TILE), mty = (int)((m->pos.y + 36) / RO_TILE);
            int ptx = (int)((p->pos.x + 24) / RO_TILE), pty = (int)((p->pos.y + 36) / RO_TILE);
            float tx = dx, ty = dy;
            if (ro_line_clear(w, mtx, mty, ptx, pty)) {
                m->wp_ok = 0;
            } else {
                if (m->path_t-- <= 0) {
                    m->path_t = 10;
                    m->wp_ok = ro_path_next(w, mtx, mty, ptx, pty, &m->wp_x, &m->wp_y);
                }
                if (m->wp_ok) {
                    tx = (float)(m->wp_x * RO_TILE + 24) - (m->pos.x + 24);
                    ty = (float)(m->wp_y * RO_TILE + 24) - (m->pos.y + 36);
                }
            }
            ro_monster_step(w, m, ro_facing_f(tx, ty), speed);
            moved = 1;
        }
        break;
    case RO_MON_ATTACK:
        if (dist > atk_range * 1.5f) {
            m->state = RO_MON_CHASE;
        } else {
            m->facing = ro_facing_f(dx, dy);
            if (m->attack_cd == 0) {
                m->attack_cd = d->attack_delay_ms / RO_TICK_MS > 10 ? d->attack_delay_ms / RO_TICK_MS : 10;
                ro_monster_attack(w, m);
            }
        }
        break;
    }

    if (moved) {
        m->anim_t++;
        if (m->anim_t >= 12) { m->anim_t = 0; m->anim_frame ^= 1; }
    } else {
        m->anim_t = 0;
        m->anim_frame = 0;
    }
    w->pl = me;
}

/* ---------------- main tick ---------------- */

/* Warp when the player's feet stand inside a warp's area (x +- xs, y +- ys, rAthena semantics). */
/* OnTouch: walking into a script NPC's area (rAthena's xs,ys around it) starts its OnTouch once per entry. */
static void check_touch(RoWorld *w) {
    if (!w->vm || ro_vm_state(w->vm) != RO_VM_IDLE) return;
    int fx = (int)((RO_PL(w)->pos.x + 24) / RO_TILE), fy = (int)((RO_PL(w)->pos.y + 40) / RO_TILE);
    int in = 0, n = ro_vm_npc_count(w->vm);
    for (int i = 0; i < n && !in; i++) {
        const RoScriptNpc *s = ro_vm_npc(w->vm, i);
        if (s->on_touch != 0xFFFFFFFFu && !s->hidden && (s->xs || s->ys) &&
            abs(fx - s->x) <= s->xs && abs(fy - s->y) <= s->ys)
            in = i + 1;
    }
    if (in && in != w->touch_npc) {
        w->touch_npc = in;
        ro_vm_start(w, in - 1, RO_EV_TOUCH);
    } else if (!in) {
        w->touch_npc = 0;
    }
}

static void check_warps(RoWorld *w) {
    if (w->warp_cd > 0) { w->warp_cd--; return; }
    int fx = (int)((RO_PL(w)->pos.x + 24) / RO_TILE), fy = (int)((RO_PL(w)->pos.y + 40) / RO_TILE);
    for (int i = 0; i < w->map.n_warps; i++) {
        const RoWarp *wp = &w->map.warps[i];
        if (abs(fx - wp->x) > wp->xs || abs(fy - wp->y) > wp->ys) continue;
        RoWarp go = *wp;                              /* the map (and *wp) is replaced by the warp */
        if (world_goto(w, go.dest, go.dx, go.dy, go.dy_ra)) { ro_msg(w, "Entered %s.", go.dest); sfx(w, RO_SFX_WARP, 0); }
        else {
            /* A real rAthena warp whose map is not on this card yet: say so instead of hiding the exit. */
            if (map_file_exists(w, go.dest)) ro_msg(w, "Cannot enter %s.", go.dest);
            else ro_msg(w, "%s is not converted yet.", go.dest);
            w->warp_cd = 40;
        }
        return;
    }
}

/* ---------------- lockstep checksum (#153) ---------------- */

/* The hashed structs hold only 4-byte fields (int, float, char[80]), so they have no padding and their bytes are
 * fully determined by their values. These fail to compile if a field ever breaks that. */
typedef char ro_ck_player_no_pad[(sizeof(RoPlayer) % 4 == 0 && sizeof(float) == 4 && sizeof(int) == 4) ? 1 : -1];
typedef char ro_ck_mon_no_pad[(sizeof(RoMonster) % 4 == 0) ? 1 : -1];
typedef char ro_ck_item_no_pad[(sizeof(RoGroundItem) % 4 == 0) ? 1 : -1];

static uint32_t fnv(uint32_t h, const void *p, size_t n) {
    const unsigned char *b = (const unsigned char *)p;
    for (size_t i = 0; i < n; i++) { h ^= b[i]; h *= 16777619u; }
    return h;
}

uint32_t ro_world_checksum(const RoWorld *w) {
    uint32_t h = 2166136261u;
    h = fnv(h, &w->tick, sizeof w->tick);
    h = fnv(h, &w->rng, sizeof w->rng);
    size_t name_len = 0;                           /* up to the NUL: bytes after it are not state */
    while (name_len < sizeof w->map.name && w->map.name[name_len]) name_len++;
    h = fnv(h, w->map.name, name_len);
    h = fnv(h, &w->kills, sizeof w->kills);
    h = fnv(h, &w->warp_cd, sizeof w->warp_cd);
    h = fnv(h, &w->n_players, sizeof w->n_players);
    h = fnv(h, w->players, sizeof w->players[0] * (size_t)w->n_players);
    h = fnv(h, &w->n_mons, sizeof w->n_mons);
    h = fnv(h, w->mons, sizeof w->mons[0] * (size_t)w->n_mons);
    h = fnv(h, &w->n_items, sizeof w->n_items);
    h = fnv(h, w->items, sizeof w->items[0] * (size_t)w->n_items);
    return h;
}

/* The acting player's buffs, movement, attack, Bash and regeneration. */
static void tick_player(RoWorld *w, const RoInput *in) {
    RoPlayer *p = RO_PL(w);
    int need_recalc = 0;
    if (p->endure_t > 0 && --p->endure_t == 0) p->endure_hits = 0;
    if (p->magnum_t > 0) p->magnum_t--;
    if (p->quicken_t > 0) {
        int weapon_class = ro_item_weapon_class(p->equip_weapon);
        int valid_q = ro_item_is_two_handed(p->equip_weapon) || weapon_class == WC_AXE || weapon_class == WC_MACE;
        if (!valid_q) p->quicken_t = 0;
        else p->quicken_t--;
    }
    if (p->blessing_t > 0 && --p->blessing_t == 0) { p->blessing_lv = 0; need_recalc = 1; }
    if (p->inc_agi_t > 0 && --p->inc_agi_t == 0) { p->inc_agi_lv = 0; need_recalc = 1; }
    if (p->kyrie_t > 0 && --p->kyrie_t == 0) { p->kyrie_hits = 0; p->kyrie_hp = 0; }
    if (p->assumptio_t > 0) p->assumptio_t--;
    if (p->gloria_t > 0 && --p->gloria_t == 0) need_recalc = 1;
    if (p->maximize_t > 0) p->maximize_t--;
    if (p->magnificat_t > 0) p->magnificat_t--;
    if (p->impositio_t > 0 && --p->impositio_t == 0) p->impositio_atk = 0;
    if (p->aspd_buff_t > 0 && --p->aspd_buff_t == 0) p->aspd_buff_pct = 0;
    if (p->status_poison_t > 0) {
        p->status_poison_t--;
        if (w->tick % RO_TICKS_PER_SEC == 0 && p->hp > 1) {
            int drain = 3 + p->max_hp / 66;
            p->hp = p->hp - drain > 1 ? p->hp - drain : 1;
        }
    }
    if (p->status_blind_t > 0 && --p->status_blind_t == 0) need_recalc = 1;
    if (p->status_curse_t > 0 && --p->status_curse_t == 0) need_recalc = 1;
    /* Pet hunger ticks every 15s (600 ticks); starving pets lose intimacy. */
    if (p->pet_egg > 0 && w->tick > 0 && (w->tick % 600) == 0) {
        if (p->pet_hunger > 0) p->pet_hunger--;
        else if (p->pet_intimacy > 0) {
            int was_bonus = p->pet_intimacy >= 750;
            p->pet_intimacy -= 10;
            if (p->pet_intimacy < 0) p->pet_intimacy = 0;
            if (was_bonus && p->pet_intimacy < 750) need_recalc = 1;
        }
        pet_sync_vm(w, p);
    }
    if (need_recalc) ro_recalc_stats(p);

    int wt = ro_player_weight(p), max_wt = ro_player_max_weight(p);
    int over50 = max_wt > 0 && wt * 2 >= max_wt;
    int over90 = max_wt > 0 && wt * 10 >= max_wt * 9;

    /* player movement: walk 10.5 px/tick (420 px/s), run (Y held) 1.6x that */
    int dx = (in->right ? 1 : 0) - (in->left ? 1 : 0);
    int dy = (in->down ? 1 : 0) - (in->up ? 1 : 0);
    /* A short D-pad tap moves at most a few px a tick; it finishes one whole cell so a tap is a real step.
     * Holding walks freely; a new direction starts a new step. Blocked cells end the step early. */
    if (dx || dy) {
        if (dx != p->step_dx || dy != p->step_dy) { p->step_dx = dx; p->step_dy = dy; p->step_px = 0; }
    } else if (p->step_px > 0 && p->step_px < RO_TILE) {
        dx = p->step_dx; dy = p->step_dy;
    } else {
        p->step_dx = p->step_dy = 0; p->step_px = 0;
    }
    if (dx || dy) {
        p->sitting = 0;
        float len = sqrtf((float)dx * dx + (float)dy * dy);
        float sp = in->run ? RO_RUN_PX : RO_WALK_PX;
        int held = in->up || in->down || in->left || in->right;
        if (!held && p->step_px + sp > RO_TILE) sp = RO_TILE - p->step_px;   /* a tap ends exactly on the cell */
        p->running = in->run != 0;
        float nx = (float)dx / len * sp;
        float ny = (float)dy / len * sp;
        p->facing = ro_facing(dx, dy);
        RVec2 np = { p->pos.x + nx, p->pos.y };
        int moved = 0;
        if (nx != 0 && ro_can_move_box(w, np)) { p->pos.x = np.x; moved = 1; }
        np.x = p->pos.x;
        np.y = p->pos.y + ny;
        if (ny != 0 && ro_can_move_box(w, np)) { p->pos.y = np.y; moved = 1; }
        p->step_px = moved ? p->step_px + sp : RO_TILE;   /* blocked: the step is over */
        p->anim_t++;
        if (p->anim_t >= 12) { p->anim_t = 0; p->anim_frame ^= 1; }
    } else {
        p->anim_t = 0;
        p->anim_frame = 0;
    }

    /* player attack: ASPD-scaled cooldown (40 ticks baseline), nearest monster within 64 px */
    if (p->attack_cd > 0) p->attack_cd--;
    if (in->attack && p->attack_cd == 0) {
        p->sitting = 0;
        if (over90) {
            ro_msg(w, "Overweight (90%%)! Cannot attack.");
        } else {
            p->attack_cd = ro_player_atk_cd(p);
            sfx(w, RO_SFX_SWING, 0);
            int target = ro_find_attack_target(w);
            if (target >= 0) ro_player_attack(w, target);
            else ro_msg(w, "Nothing to attack nearby.");
        }
    }

    /* Active class skill on X (in->skill): defaults to each job's signature skill (Bash for Novice/Swordman/Knight). */
    if (p->skill_cd > 0) p->skill_cd--;
    if (in->skill && p->skill_cd == 0) {
        p->sitting = 0;
        if (over90) {
            ro_msg(w, "Overweight (90%%)! Cannot use skills.");
        } else {
            ro_cast_active_skill(w);
        }
    }

    /* natural regeneration, RO style: slow trickle that scales with the pool (+ SM_RECOVERY / MG_SRECOVERY);
     * doubled while sitting or under Magnificat; paused at >= 50% MaxWeight (pre-renewal rAthena status.cpp). */
    int hp_interval = p->sitting ? (RO_HP_REGEN_TICKS / 2) : RO_HP_REGEN_TICKS;
    if (!over50 && p->hp > 0 && w->tick % hp_interval == 0 && p->hp < p->max_hp) {
        int rec_lv = ro_hp_recovery_lv(p);
        int gain = 1 + p->max_hp / 100 + rec_lv * 5 + (p->max_hp * 2 * rec_lv) / 1000;
        p->hp += gain;
        if (p->hp > p->max_hp) p->hp = p->max_hp;
    }
    int sp_interval = RO_SP_REGEN_TICKS;
    if (p->sitting) sp_interval /= 2;
    if (p->magnificat_t > 0 && sp_interval > 20) sp_interval /= 2;
    if (!over50 && w->tick % sp_interval == 0 && p->sp < p->max_sp) {
        int srec_lv = ro_sp_recovery_lv(p);
        int sgain = 1 + p->max_sp / 50 + srec_lv * 3 + (p->max_sp * 2 * srec_lv) / 1000;
        p->sp += sgain;
        if (p->sp > p->max_sp) p->sp = p->max_sp;
    }

}

/* The acting player's pickup, NPC talk or potion, OnTouch and warps, after the monsters moved. */
static void tick_player_after(RoWorld *w, const RoInput *in) {
    RoPlayer *p = RO_PL(w);
    int wt = ro_player_weight(p), max_wt = ro_player_max_weight(p);
    int over90 = max_wt > 0 && wt * 10 >= max_wt * 9;

    /* ground items: pickup (blocked at >= 90% MaxWeight) */
    for (int i = 0; i < w->n_items; i++) {
        if (!over90 && ro_box_overlap(p->pos, w->items[i].pos)) {
            if (ro_inv_add(p, w->items[i].type, 1)) {
                sfx(w, RO_SFX_PICKUP, 0);
                ro_msg(w, "Picked up %s.", ro_item_def(w->items[i].type)->name);
            } else {
                continue; /* inventory full, leave on ground */
            }
            /* remove item, shift tail */
            w->n_items--;
            for (int j = i; j < w->n_items; j++) w->items[j] = w->items[j + 1];
            i--;
        }
    }

    /* interact: talk to an NPC next to the player (Kafra saves respawn & heals; Healer heals; Refiner refines;
     * Culvert Guard warps to prt_sewb1; Job Changer advances job; shop NPC opens in UI),
     * else drink the weakest healing potion carried (red, orange, yellow, white) */
    if (in->interact && (w->talk_npc = ro_npc_near(w)) >= 0) {
        const RoNpc *npc = &w->map.npcs[w->talk_npc];
        int target_job = ro_npc_job_target(npc, p->job_id);
        if (npc->script > 0 && npc->n_shop == 0) {
            /* An rAthena script NPC runs its own script; the UI shows the dialog from w->vm. */
            w->talk_npc = -1;
            ro_vm_start(w, npc->script - 1, RO_EV_CLICK);
        } else if (ro_npc_is_kafra(npc)) {
            /* The Kafra sets the respawn point (and heals) here; the UI opens the storage window from talk_npc,
             * which is why it is not cleared. */
            ro_kafra_use(w);
        } else if (ro_npc_is_healer(npc)) {
            p->hp = p->max_hp;
            p->sp = p->max_sp;
            p->status_poison_t = p->status_blind_t = p->status_curse_t = 0;
            ro_recalc_stats(p);
            sfx(w, RO_SFX_HEAL, 0);
            ro_msg(w, "%s restored your HP and SP!", npc->name);
            w->talk_npc = -1;
        } else if (ro_npc_is_refiner(npc)) {
            if (p->equip_weapon > 0) ro_refine_equip(w, RO_EQUIP_WEAPON);
            else if (p->equip_armor > 0) ro_refine_equip(w, RO_EQUIP_ARMOR);
            else ro_msg(w, "%s: Equip a weapon or armor to refine.", npc->name);
            w->talk_npc = -1;
        } else if (ro_npc_is_culvert_guard(npc)) {
            if (p->quest_state == 0) {
                p->quest_state = 1;
                p->quest_kills = 0;
                ro_msg(w, "Culvert Guard: Porings swarm the nearby field. Bring me %d of them.",
                       RO_QUEST_PORING_TARGET);
                sfx(w, RO_SFX_HEAL, 0);
            } else if (p->quest_state == 1) {
                if (p->quest_kills >= RO_QUEST_PORING_TARGET) {
                    p->quest_state = 2;
                    p->gold += 5000;
                    ro_inv_add(p, ITEM_POTION_WHITE, 5);
                    sfx(w, RO_SFX_LEVELUP, 0);
                    ro_msg(w, "Culvert Guard: Well done! Here, take 5000 zeny and 5 Potions.");
                } else {
                    ro_msg(w, "Culvert Guard: %d/%d Porings. They lurk in the field outside Prontera.",
                           p->quest_kills, RO_QUEST_PORING_TARGET);
                }
            } else {
                ro_msg(w, "Culvert Guard: Thanks to you, the culvert is safe.");
            }
            w->talk_npc = -1;
        } else if (target_job >= 0) {
            /* Never advance on the button press: a job change resets job_level/job_exp, so the UI asks first and
             * calls ro_job_change() only after the player confirms. */
            w->pending_job = target_job;
            w->talk_npc = -1;
        }
    } else if (in->interact) {
        static const int order[4] = { ITEM_POTION, ITEM_POTION_ORANGE, ITEM_POTION_HIGH, ITEM_POTION_WHITE };
        int used = 0;
        for (int k = 0; k < 4 && !used; k++) used = ro_use_item(w, order[k]);
        if (!used) ro_msg(w, "No potions left.");
    }

    check_touch(w);
    check_warps(w);
    if (p->msg_t > 0) p->msg_t--;
}

void ro_tick_players(RoWorld *w, const RoInput *in, int n) {
    static const RoInput idle;
    int pauses = 0;
    for (int i = 0; i < n; i++) pauses += in[i].pause != 0;
    if (pauses & 1) w->paused = !w->paused;
    if (w->paused) return;
    w->tick++;
    if (w->bash_flash_t > 0) w->bash_flash_t--;
    for (int i = 0; i < RO_MAX_DMG_POPS; i++) if (w->pops[i].t > 0) w->pops[i].t--;

    int me = w->pl;
    for (int i = 0; i < w->n_players; i++) { w->pl = i; tick_player(w, i < n ? &in[i] : &idle); }

    /* monsters */
    int gen = w->map_gen;
    for (int i = 0; i < w->n_mons && w->map_gen == gen; i++) ro_monster_tick(w, i);   /* death may change map */
    for (int i = 0; i < w->n_items; i++) w->items[i].bob_t++;

    for (int i = 0; i < w->n_players; i++) { w->pl = i; tick_player_after(w, i < n ? &in[i] : &idle); }
    w->pl = me < w->n_players ? me : 0;
}

void ro_tick(RoWorld *w, const RoInput *in) { ro_tick_players(w, in, 1); }

int ro_player_join(RoWorld *w, const RoPlayer *p) {
    if (w->n_players >= RO_MAX_PLAYERS) return -1;
    int i = w->n_players++;
    w->players[i] = *p;
    w->players[i].pos = w->players[0].pos;
    w->players[i].msg[0] = 0;
    w->players[i].msg_t = 0;
    return i;
}

/* ---------------- save / load ----------------
 * v9 layout, all little-endian:
 *   "ROMS" u32 version, char map[24]
 *   u32 tick, u32 kills
 *   player: f32 x, f32 y, u8 facing, u16 level, u16 job_level, u32 exp,
 *           6 x u16 stats (str agi vit int dex luk), u32 hp, u32 sp, u32 gold, u16 status points,
 *           u8 body colour, u8 head colour, u16 weapon atk, u16 armour def,
 *           u8 job_id, u32 job_exp, u8 bash_lv, u16 equip_weapon, u16 equip_armor,
 *           u16 equip_shield, u16 equip_head, u16 equip_garment, u16 equip_foot, u16 equip_acc,
 *           u8 refine_weapon, u8 refine_armor, u16 card_weapon, u16 card_armor, u8 weapon_ele, u8 sitting,
 *           u16 poison_ticks, u16 stun_ticks, u16 blind_ticks, u16 curse_ticks,
 *           RO_MAX_STORAGE x (u16 item id, u16 count),
 *           RO_MAX_INV x (u16 item id, u16 count)
 *   char save_map[24], u16 save_x, u16 save_y
 *   u16 n_mons, n x (u16 type, f32 x, f32 y, u32 hp, u8 state, u32 respawn_cd)
 *   u16 n_items, n x (u16 item id, f32 x, f32 y)
 *   u16 n_vars, n x (u8 scope, u32 idx, u8 name_len, name, u8 is_str, then u32 value or u8 len + bytes)
 *       the NPC scripts' permanent variables (engine/npcvm.h): quest state and script progress
 * v3 adds the save point; v2 had no map name, u8 item types (1 = Red / 2 = Yellow Potion) and u8 block counts.
 * v5 adds the equipped weapon ATK and armour DEF; a v4 or older save loads with weapon ATK = RO_WEAPON_ATK (the
 * constant it used to be hardcoded to) and armour DEF 0, so its damage is unchanged.
 * v6 adds job_id, job_exp, bash_lv, equip_weapon and equip_armor; v5 and older saves default to Novice (0).
 * v7 adds the remaining five equipment slots; v6 and older saves default these slots to empty.
 * v8 adds refinement, compounded cards, the weapon endow, status ailment timers, sitting and Kafra storage;
 * v7 and older saves load unrefined and uncarded, standing, with empty storage.
 * v9 adds the NPC scripts' permanent variables; v8 and older saves start with none (no quest progress).
 * v10 adds the Culvert quest pair (u8 quest_state, u16 quest_kills) between the Kafra storage and the inventory;
 * v9 and older saves load with the quest not started.
 * v11 adds a trailer of tagged chunks after the variables: u16 chunk_count, then chunk_count x
 *   (u16 tag, u32 payload_length, payload), tags RO_SAVE_TAG_* in core.h. ro_save() still writes v10.
 * Supported older versions still load: missing fields keep their defaults; the player and inventory carry over.
 * Monsters that no longer match the map's spawn table respawn fresh. The monster and ground-item blocks of any
 * version must be well-formed, but are applied only if they match the loaded map (a re-converted map changes its
 * spawn table; that must not cost the player's progress).
 */

typedef struct { FILE *f; int ok; } Io;

static void put_bytes(Io *io, const uint8_t *b, size_t n) {
    if (io->ok && fwrite(b, 1, n, io->f) != n) io->ok = 0;
}
static void put_u8(Io *io, uint32_t v) { uint8_t b = (uint8_t)v; put_bytes(io, &b, 1); }
static void put_u16(Io *io, uint32_t v) { uint8_t b[2] = { (uint8_t)v, (uint8_t)(v >> 8) }; put_bytes(io, b, 2); }
static void put_u32(Io *io, uint32_t v) {
    uint8_t b[4] = { (uint8_t)v, (uint8_t)(v >> 8), (uint8_t)(v >> 16), (uint8_t)(v >> 24) };
    put_bytes(io, b, 4);
}
static void put_f32(Io *io, float v) { uint32_t u; memcpy(&u, &v, 4); put_u32(io, u); }
static void put_name(Io *io, const char *s) {
    uint8_t b[RO_NAME_LEN] = { 0 };
    size_t n = 0;
    while (n < RO_NAME_LEN - 1 && s[n]) n++;
    memcpy(b, s, n);
    put_bytes(io, b, RO_NAME_LEN);
}

static void get_bytes(Io *io, uint8_t *b, size_t n) {
    if (io->ok && fread(b, 1, n, io->f) != n) io->ok = 0;
    if (!io->ok) memset(b, 0, n);
}
static uint32_t get_u8(Io *io) { uint8_t b; get_bytes(io, &b, 1); return b; }
static uint32_t get_u16(Io *io) { uint8_t b[2]; get_bytes(io, b, 2); return (uint32_t)b[0] | ((uint32_t)b[1] << 8); }
static uint32_t get_u32(Io *io) {
    uint8_t b[4]; get_bytes(io, b, 4);
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}
static float get_f32(Io *io) { uint32_t u = get_u32(io); float v; memcpy(&v, &u, 4); return v; }
static int get_map_name(Io *io, char *dst) {
    uint8_t b[RO_NAME_LEN];
    get_bytes(io, b, RO_NAME_LEN);
    return io->ok && get_name(dst, b, RO_NAME_LEN, NAME_MAP);
}

static uint32_t clamp_u32(int v) { return v < 0 ? 0u : (uint32_t)v; }

/* Move the finished temp file over the save. POSIX rename() replaces the target atomically. The Windows CRT
 * rename() refuses an existing target (EEXIST, issue #84), so every save after the first one failed there;
 * MoveFileExA with MOVEFILE_REPLACE_EXISTING replaces it in one step. On failure the old save is untouched. */
static int replace_file(const char *tmp, const char *path) {
#ifdef _WIN32
    return MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    return rename(tmp, path) == 0;
#endif
}

int ro_save(const RoWorld *w, const char *path) {
    char tmp[512];
    if (snprintf(tmp, sizeof tmp, "%s.tmp", path) >= (int)sizeof tmp) return 0;
    FILE *f = fopen(tmp, "wb");
    if (!f) return 0;
    Io io = { f, 1 };
    put_bytes(&io, (const uint8_t *)RO_SAVE_MAGIC, 4);
    put_u32(&io, RO_SAVE_VERSION);
    put_name(&io, w->map.name);
    put_u32(&io, clamp_u32(w->tick));
    put_u32(&io, clamp_u32(w->kills));
    const RoPlayer *p = RO_PL(w);
    put_f32(&io, p->pos.x); put_f32(&io, p->pos.y);
    put_u8(&io, (uint32_t)(p->facing & 7));
    put_u16(&io, clamp_u32(p->level)); put_u16(&io, clamp_u32(p->job_level));
    put_u32(&io, clamp_u32(p->exp));
    put_u16(&io, clamp_u32(p->str)); put_u16(&io, clamp_u32(p->agi)); put_u16(&io, clamp_u32(p->vit));
    put_u16(&io, clamp_u32(p->int_)); put_u16(&io, clamp_u32(p->dex)); put_u16(&io, clamp_u32(p->luk));
    put_u32(&io, clamp_u32(p->hp)); put_u32(&io, clamp_u32(p->sp)); put_u32(&io, clamp_u32(p->gold));
    put_u16(&io, clamp_u32(p->status_points));
    put_u8(&io, (uint32_t)(p->body_pal & (RO_MAX_PAL - 1)));   /* v4 */
    put_u8(&io, (uint32_t)(p->head_pal & (RO_MAX_PAL - 1)));
    put_u16(&io, clamp_u32(p->weapon_atk));   /* v5 */
    put_u16(&io, clamp_u32(p->armor_def));
    put_u8(&io, clamp_u32(p->job_id));        /* v6 */
    put_u32(&io, clamp_u32(p->job_exp));
    put_u8(&io, clamp_u32(p->bash_lv));
    put_u16(&io, clamp_u32(p->equip_weapon));
    put_u16(&io, clamp_u32(p->equip_armor));
    put_u16(&io, clamp_u32(p->equip_shield));  /* v7 */
    put_u16(&io, clamp_u32(p->equip_head));
    put_u16(&io, clamp_u32(p->equip_garment));
    put_u16(&io, clamp_u32(p->equip_foot));
    put_u16(&io, clamp_u32(p->equip_acc));
    /* v8: refinement, compounded cards, weapon endow, status ailments, sitting and Kafra storage. */
    put_u8(&io, clamp_u32(p->refine_weapon));
    put_u8(&io, clamp_u32(p->refine_armor));
    put_u16(&io, clamp_u32(p->card_weapon));
    put_u16(&io, clamp_u32(p->card_armor));
    put_u8(&io, clamp_u32(p->weapon_ele));
    put_u8(&io, clamp_u32(p->sitting));
    put_u16(&io, clamp_u32(p->status_poison_t));
    put_u16(&io, clamp_u32(p->status_stun_t));
    put_u16(&io, clamp_u32(p->status_blind_t));
    put_u16(&io, clamp_u32(p->status_curse_t));
    for (int i = 0; i < RO_MAX_STORAGE; i++) {
        put_u16(&io, clamp_u32(p->storage[i]));
        put_u16(&io, clamp_u32(p->storage_n[i]));
    }
    /* v10: early-game quest (kill Porings for the Culvert Guard); a v9 save loads it as not started. */
    put_u8(&io, clamp_u32(p->quest_state));
    put_u16(&io, clamp_u32(p->quest_kills));
    for (int i = 0; i < RO_MAX_INV; i++) {
        put_u16(&io, clamp_u32(p->inv[i]));
        put_u16(&io, clamp_u32(p->inv_n[i]));
    }
    put_name(&io, w->save_map);
    put_u16(&io, clamp_u32(w->save_x)); put_u16(&io, clamp_u32(w->save_y));
    int save_nm = 0;
    for (int i = 0; i < w->n_mons; i++) if (!w->mons[i].is_slave) save_nm++;
    put_u16(&io, clamp_u32(save_nm));
    for (int i = 0; i < w->n_mons; i++) {
        const RoMonster *m = &w->mons[i];
        if (m->is_slave) continue;
        put_u16(&io, clamp_u32(m->type));
        put_f32(&io, m->pos.x); put_f32(&io, m->pos.y);
        put_u32(&io, clamp_u32(m->hp));
        put_u8(&io, clamp_u32(m->state));
        put_u32(&io, clamp_u32(m->respawn_cd));
    }
    put_u16(&io, clamp_u32(w->n_items));
    for (int i = 0; i < w->n_items; i++) {
        const RoGroundItem *it = &w->items[i];
        put_u16(&io, clamp_u32(it->type));
        put_f32(&io, it->pos.x); put_f32(&io, it->pos.y);
    }
    int nv = ro_vm_perm_count(w->vm);
    put_u16(&io, (uint32_t)nv);
    for (int i = 0; i < nv; i++) {
        int scope, idx, ival;
        const char *name, *str;
        if (!ro_vm_perm_get(w->vm, i, &scope, &name, &idx, &ival, &str)) { io.ok = 0; break; }
        size_t n = strlen(name);
        put_u8(&io, (uint32_t)scope); put_u32(&io, (uint32_t)idx);
        put_u8(&io, (uint32_t)n); put_bytes(&io, (const uint8_t *)name, n);
        put_u8(&io, str != NULL);
        if (str) { size_t sl = strlen(str); put_u8(&io, (uint32_t)sl); put_bytes(&io, (const uint8_t *)str, sl); }
        else put_u32(&io, (uint32_t)ival);
    }
    if (fflush(f) != 0) io.ok = 0;
    if (fclose(f) != 0) io.ok = 0;
    if (!io.ok || !replace_file(tmp, path)) { remove(tmp); return 0; }
    return 1;
}

/* A saved position must be a finite pixel position whose hitbox is walkable. */
static int pos_valid(const RoWorld *w, RVec2 pos) {
    if (!isfinite(pos.x) || !isfinite(pos.y)) return 0;
    if (pos.x < 0 || pos.y < 0) return 0;
    if (pos.x > (float)(w->map.w * RO_TILE) || pos.y > (float)(w->map.h * RO_TILE)) return 0;
    return ro_can_move_box(w, pos);
}

static int in_range(uint32_t v, uint32_t lo, uint32_t hi) { return v >= lo && v <= hi; }

/* v2 item types 1/2 -> rAthena ids */
static int v2_item(uint32_t t) { return t == 1 ? ITEM_POTION : t == 2 ? ITEM_POTION_HIGH : -1; }

/* ---- version 11 trailer (docs/save-migration.md) ----
 * The trailer is read into this record first and applied to the player only after the whole file
 * proved well-formed, so a rejected save changes nothing. */
typedef struct {
    int has_skills, has_cards, has_pet;
    int skill_points, active_skill;
    uint8_t skill_level[RO_SKILL_COUNT];      /* indexed by RoSkillId; 0 = not allocated */
    int card_weapon[RO_SAVE_EQUIP_CARDS], card_armor[RO_SAVE_EQUIP_CARDS];
    int pet_egg, pet_intimacy, pet_hunger;
} RoSaveChunks;

static int skip_save_bytes(Io *io, uint32_t n) {
    uint8_t skip[256];
    while (n > 0 && io->ok) {
        uint32_t step = n > sizeof skip ? (uint32_t)sizeof skip : n;
        get_bytes(io, skip, step);
        n -= step;
    }
    return io->ok;
}

static int save_card_valid(uint32_t id) {
    return id == 0 || (ro_item_known((int)id) && ro_item_def((int)id)->type == RO_ITEM_CARD);
}

/* Reads the version 11 trailer. Every length and count is checked before it is used. A chunk with a
 * tag that is already loaded is skipped (the first one wins). An unknown tag is skipped. Returns 0
 * when any chunk is malformed. */
static int read_save_chunks(Io *io, RoSaveChunks *ch) {
    uint32_t n = get_u16(io);
    if (!io->ok || n > RO_SAVE_MAX_CHUNKS) return 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t tag = get_u16(io), len = get_u32(io);
        if (!io->ok || len > RO_SAVE_MAX_CHUNK_LEN) return 0;
        int seen = (tag == RO_SAVE_TAG_SKILLS && ch->has_skills) ||
                   (tag == RO_SAVE_TAG_CARDS && ch->has_cards) ||
                   (tag == RO_SAVE_TAG_PET && ch->has_pet);
        if (seen || (tag != RO_SAVE_TAG_SKILLS && tag != RO_SAVE_TAG_CARDS && tag != RO_SAVE_TAG_PET)) {
            if (!skip_save_bytes(io, len)) return 0;
            continue;
        }
        if (tag == RO_SAVE_TAG_SKILLS) {
            uint32_t points = get_u16(io), active = get_u16(io), count = get_u16(io);
            if (!io->ok || len != 6u + count * 3u || points > 500u || active >= (uint32_t)RO_SKILL_COUNT) return 0;
            memset(ch->skill_level, 0, sizeof ch->skill_level);
            for (uint32_t k = 0; k < count; k++) {
                uint32_t id = get_u16(io), lv = get_u8(io);
                if (!io->ok || id == 0 || id >= (uint32_t)RO_SKILL_COUNT || lv == 0 ||
                    (int)lv > ro_skill_max_level((RoSkillId)id)) return 0;
                ch->skill_level[id] = (uint8_t)lv;
            }
            ch->skill_points = (int)points;
            ch->active_skill = (int)active;
            ch->has_skills = 1;
        } else if (tag == RO_SAVE_TAG_CARDS) {
            if (len != 4u * RO_SAVE_EQUIP_CARDS) return 0;
            for (int k = 0; k < RO_SAVE_EQUIP_CARDS; k++) {
                uint32_t id = get_u16(io);
                if (!io->ok || !save_card_valid(id)) return 0;
                ch->card_weapon[k] = (int)id;
            }
            for (int k = 0; k < RO_SAVE_EQUIP_CARDS; k++) {
                uint32_t id = get_u16(io);
                if (!io->ok || !save_card_valid(id)) return 0;
                ch->card_armor[k] = (int)id;
            }
            ch->has_cards = 1;
        } else {
            uint32_t egg = get_u16(io), intimacy = get_u16(io), hunger = get_u16(io);
            if (!io->ok || len != 6u || (egg != 0 && find_pet_by_egg((int)egg) == NULL) ||
                intimacy > 1000u || hunger > 100u) return 0;
            ch->pet_egg = (int)egg;
            ch->pet_intimacy = (int)intimacy;
            ch->pet_hunger = (int)hunger;
            ch->has_pet = 1;
        }
    }
    return io->ok;
}

/* This build stores one card per item and one selected skill, and no skill allocation yet (lanes
 * B16 and B18 add that state). So card slot 0, the selected skill and the pet are applied, and the
 * pet is mirrored into the variables that ro_save() writes. The other values passed the checks in
 * read_save_chunks() and are not stored. */
static void apply_save_chunks(RoWorld *w, const RoSaveChunks *ch) {
    RoPlayer *p = &w->players[0];
    int recalc = 0;
    if (ch->has_skills && (ch->active_skill == RO_SKILL_AUTO ||
                           ro_job_can_use_skill(p->job_id, (RoSkillId)ch->active_skill)))
        p->active_skill = ch->active_skill;
    if (ch->has_cards) {
        p->card_weapon = ch->card_weapon[0];
        p->card_armor = ch->card_armor[0];
        recalc = 1;
    }
    if (ch->has_pet) {
        p->pet_egg = ch->pet_egg;
        p->pet_intimacy = ch->pet_intimacy;
        p->pet_hunger = ch->pet_hunger;
        pet_sync_vm(w, p);
        recalc = 1;
    }
    if (recalc) {
        int hp = p->hp, sp = p->sp;
        ro_recalc_stats(p);
        p->hp = hp > p->max_hp ? p->max_hp : hp;
        p->sp = sp > p->max_sp ? p->max_sp : sp;
        if (p->hp <= 0) p->hp = 1;
    }
}

int ro_load(RoWorld *w, const char *path, const char *map_path) {
    /* Build into a scratch world and only commit on full success, so the
     * caller's world is never half-overwritten and never freed uninitialised. */
    static RoWorld t;                                /* ~70 KB: keep it off the (small, threaded) stack */
    memset(w, 0, sizeof *w);
    w->n_players = 1;
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    Io io = { f, 1 };

    uint8_t magic[4];
    get_bytes(&io, magic, 4);
    uint32_t ver = get_u32(&io);
    int ok = io.ok && memcmp(magic, RO_SAVE_MAGIC, 4) == 0 && ver >= 2 && ver <= RO_SAVE_READ_VERSION;
    char map_name[RO_NAME_LEN] = { 0 };
    if (ok && ver >= 3) ok = get_map_name(&io, map_name);
    if (ok) {
        /* v2 saves belong to map_path itself; v3 names its map inside map_path's folder */
        if (!ro_world_new(&t, map_path)) ok = 0;
        else if (ver >= 3 && strcmp(map_name, t.map.name) != 0) {
            /* ro_world_new loaded map_path (for the folder and a fresh player); swap in the saved map */
            static RoMap m2;
            if (!load_named_map(&m2, t.dir, map_name)) {
                ok = 0;
            } else {
                free(t.map.tiles);
                t.map = m2;
                memset(&m2, 0, sizeof m2);
                populate(&t);
                attach_scripts(&t);
                t.players[0].pos.x = (float)(t.map.spawn_x * RO_TILE);
                t.players[0].pos.y = (float)(t.map.spawn_y * RO_TILE);
            }
        }
    }
    if (!ok) { fclose(f); if (t.map.tiles) ro_world_free(&t); memset(&t, 0, sizeof t); return 0; }

    uint32_t tick = get_u32(&io), kills = get_u32(&io);
    RoPlayer *p = &t.players[0];
    RVec2 ppos = { get_f32(&io), get_f32(&io) };
    uint32_t facing = get_u8(&io), level = get_u16(&io), job = get_u16(&io), exp = get_u32(&io);
    uint32_t st[6];
    for (int i = 0; i < 6; i++) st[i] = get_u16(&io);
    uint32_t hp = get_u32(&io), sp = get_u32(&io), gold = get_u32(&io);
    ok = io.ok && facing < 8 && in_range(level, 1, 99) && in_range(job, 1, 99) &&
         exp <= 0x7FFFFFFFu && gold <= 0x7FFFFFFFu && hp <= 0x7FFFFFFFu && sp <= 0x7FFFFFFFu;
    for (int i = 0; i < 6; i++) ok = ok && in_range(st[i], 1, 255);
    uint32_t spts = ver >= 3 ? get_u16(&io) : 0;
    ok = ok && spts <= 9999;
    uint32_t bpal = ver >= 4 ? get_u8(&io) : 0, hpal = ver >= 4 ? get_u8(&io) : 0;
    ok = ok && bpal < RO_MAX_PAL && hpal < RO_MAX_PAL;
    /* v5 adds the equipped weapon ATK and armour DEF. An older save has neither, so it loads with the sword the
     * hardcoded RO_WEAPON_ATK used to stand for and no armour: the same damage it dealt when it was written. */
    uint32_t watk = ver >= 5 ? get_u16(&io) : (uint32_t)RO_WEAPON_ATK;
    uint32_t adef = ver >= 5 ? get_u16(&io) : 0;
    ok = ok && watk <= 999 && adef <= 999;
    uint32_t jid = ver >= 6 ? get_u8(&io) : (uint32_t)RO_JOB_NOVICE;
    uint32_t jexp = ver >= 6 ? get_u32(&io) : 0;
    uint32_t blv = ver >= 6 ? get_u8(&io) : 0;
    uint32_t eq_w = ver >= 6 ? get_u16(&io) : 0;
    uint32_t eq_a = ver >= 6 ? get_u16(&io) : 0;
    int eq_extra[5] = { 0 };
    for (int i = 0; i < 5; i++) {
        eq_extra[i] = ver >= 7 ? (int)get_u16(&io) : 0;
        ok = ok && (eq_extra[i] == 0 || (ro_item_known(eq_extra[i]) &&
                    ro_item_equip_slot(eq_extra[i]) == RO_EQUIP_SHIELD + i));
    }
    ok = ok && !(ro_item_is_two_handed((int)eq_w) && eq_extra[0] > 0);
    /* v8: refinement, compounded cards, weapon endow, ailments, sitting and Kafra storage. A v7 or older save has
     * none of these, so it loads unrefined, uncarded, unendowed, unafflicted, standing, with empty storage. */
    uint32_t ref_w = ver >= 8 ? get_u8(&io) : 0;
    uint32_t ref_a = ver >= 8 ? get_u8(&io) : 0;
    uint32_t card_w = ver >= 8 ? get_u16(&io) : 0;
    uint32_t card_a = ver >= 8 ? get_u16(&io) : 0;
    uint32_t wele = ver >= 8 ? get_u8(&io) : 0;
    uint32_t sit = ver >= 8 ? get_u8(&io) : 0;
    uint32_t pois = ver >= 8 ? get_u16(&io) : 0;
    uint32_t stun = ver >= 8 ? get_u16(&io) : 0;
    uint32_t blind = ver >= 8 ? get_u16(&io) : 0;
    uint32_t curse = ver >= 8 ? get_u16(&io) : 0;
    int st_item[RO_MAX_STORAGE], st_n[RO_MAX_STORAGE];
    for (int i = 0; i < RO_MAX_STORAGE; i++) {
        st_item[i] = ver >= 8 ? (int)get_u16(&io) : 0;
        st_n[i] = ver >= 8 ? (int)get_u16(&io) : 0;
        int empty = st_item[i] == ITEM_NONE && st_n[i] == 0;
        int filled = st_item[i] > ITEM_NONE && ro_item_known(st_item[i]) && in_range(st_n[i], 1, RO_MAX_STACK);
        ok = ok && io.ok && (empty || filled);
    }
    ok = ok && ref_w <= RO_MAX_REFINE && ref_a <= RO_MAX_REFINE && wele < RO_ELE_COUNT && sit <= 1 &&
         (card_w == 0 || (ro_item_known((int)card_w) && ro_item_def((int)card_w)->type == RO_ITEM_CARD)) &&
         (card_a == 0 || (ro_item_known((int)card_a) && ro_item_def((int)card_a)->type == RO_ITEM_CARD));
    ok = ok && ro_job_is_valid((int)jid) && jexp <= 0x7FFFFFFFu && blv <= 10 &&
         (ver < 6 || in_range(job, 1, (uint32_t)ro_job_max_job_lv((RoJobId)jid))) &&
         /* A save must not smuggle an item into the wrong slot: each equipped id is checked against the slot it
          * is stored in (the item *type* is not enough — a shield, headgear or accessory all share RO_ITEM_ARMOR,
          * so a shield in the body-armour field would duplicate DEF and could pair a 2H weapon with a shield). */
          (eq_w == 0 || (ro_item_known((int)eq_w) && ro_item_equip_slot((int)eq_w) == RO_EQUIP_WEAPON)) &&
          (eq_a == 0 || (ro_item_known((int)eq_a) && ro_item_equip_slot((int)eq_a) == RO_EQUIP_ARMOR));
    /* v10: early-game quest (kill Porings for the Culvert Guard), adjacent to v8 fields.
     * The bytes are always consumed so the stream stays aligned; assignment happens only when ok. */
    uint32_t qst = ver >= 10 ? get_u8(&io) : 0;
    uint32_t qk = ver >= 10 ? get_u16(&io) : 0;
    ok = ok && qst <= 2 && qk <= 9999;
    for (int i = 0; i < RO_MAX_INV; i++) {
        uint32_t ty = ver >= 3 ? get_u16(&io) : get_u8(&io), n = get_u16(&io);
        int id = ver >= 3 ? (int)ty : (ty == 0 ? 0 : v2_item(ty));
        int empty = id == ITEM_NONE && n == 0;
        int filled = id > ITEM_NONE && ro_item_known(id) && in_range(n, 1, RO_MAX_STACK);
        ok = ok && io.ok && (empty || filled);
        p->inv[i] = filled ? id : 0;
        p->inv_n[i] = filled ? (int)n : 0;
    }
    if (ver >= 3) {
        char sm[RO_NAME_LEN];
        int smok = get_map_name(&io, sm);
        uint32_t sx = get_u16(&io), sy = get_u16(&io);
        ok = ok && smok && sx < RO_MAX_MAP_W && sy < RO_MAX_MAP_H;
        if (ok) { memcpy(t.save_map, sm, sizeof sm); t.save_x = (int)sx; t.save_y = (int)sy; }
    }
    if (ok) {
        p->facing = (int)facing; p->level = (int)level; p->job_level = (int)job; p->exp = (int)exp;
        p->job_id = (int)jid; p->job_exp = (int)jexp; p->bash_lv = (int)blv;
        p->str = (int)st[0]; p->agi = (int)st[1]; p->vit = (int)st[2];
        p->int_ = (int)st[3]; p->dex = (int)st[4]; p->luk = (int)st[5];
        p->gold = (int)gold;
        p->status_points = (int)spts;
        p->body_pal = (int)bpal;
        p->head_pal = (int)hpal;
        p->weapon_atk = (int)watk;
        p->armor_def = (int)adef;
        p->equip_weapon = (int)eq_w;
        p->equip_armor = (int)eq_a;
        int have_armor = p->equip_armor > 0;
        for (int i = 0; i < 5; i++) {
            *equip_slot_ref(p, RO_EQUIP_SHIELD + i) = eq_extra[i];
            have_armor |= eq_extra[i] > 0;
        }
        /* An equipped item is the authority on its own power. Otherwise a v6 save could carry a weapon_atk
         * that does not match equip_weapon and combat would mix two weapons in one damage roll (wmax from
         * weapon_atk, the weapon level from equip_weapon). A v5 or older save has no equipped ids, so the
         * weapon ATK / armour DEF it does carry stand: that is the equipment it actually had. */
        if (p->equip_weapon > 0) p->weapon_atk = ro_item_weapon_atk(p->equip_weapon);
        if (have_armor) recalc_equip_def(p);
        /* v8 state is set before the stat recalculation: cards and refinement feed ATK/MaxHP/FLEE. */
        p->refine_weapon = (int)ref_w;
        p->refine_armor = (int)ref_a;
        p->card_weapon = (int)card_w;
        p->card_armor = (int)card_a;
        p->weapon_ele = (int)wele;
        p->sitting = (int)sit;
        p->status_poison_t = (int)pois;
        p->status_stun_t = (int)stun;
        p->status_blind_t = (int)blind;
        p->status_curse_t = (int)curse;
        for (int i = 0; i < RO_MAX_STORAGE; i++) {
            p->storage[i] = st_item[i];
            p->storage_n[i] = st_n[i];
        }
        p->quest_state = (int)qst;
        p->quest_kills = (int)qk;
        ro_recalc_stats(p);
        p->hp = hp > (uint32_t)p->max_hp ? p->max_hp : (int)hp;
        p->sp = sp > (uint32_t)p->max_sp ? p->max_sp : (int)sp;
        if (p->hp <= 0) p->hp = 1;
        p->exp_next = ro_exp_next(p->level);
        p->job_exp_next = ro_job_exp_next(p->job_id, p->job_level);
        if (pos_valid(&t, ppos)) p->pos = ppos;   /* else keep the map spawn */
    }

    /* Monsters: well-formed always; applied only when the block matches the map's spawn table. */
    uint32_t nm = ver >= 3 ? get_u16(&io) : get_u8(&io);
    ok = ok && io.ok && nm <= RO_MAX_MONSTERS;
    int match = ok && nm == (uint32_t)t.n_mons;
    static RoMonster saved[RO_MAX_MONSTERS];
    for (uint32_t i = 0; ok && i < nm; i++) {
        uint32_t mt = ver >= 3 ? get_u16(&io) : get_u8(&io);
        RVec2 mpos = { get_f32(&io), get_f32(&io) };
        uint32_t mhp = get_u32(&io), mst = get_u8(&io), rc = ver >= 3 ? get_u32(&io) : get_u16(&io);
        ok = io.ok && mst <= RO_MON_DEAD && rc <= 4000000u;
        if (!ok) break;
        if (match && mt != (uint32_t)t.mons[i].type) match = 0;
        saved[i] = t.mons[i < (uint32_t)t.n_mons ? i : 0];
        saved[i].pos = mpos;
        saved[i].hp = (int)mhp;
        saved[i].state = (int)mst;
        saved[i].respawn_cd = (int)rc;
    }
    for (int i = 0; ok && match && i < t.n_mons; i++) {
        RoMonster *m = &t.mons[i];
        if (saved[i].state == RO_MON_DEAD) {
            m->state = RO_MON_DEAD;
            m->respawn_cd = saved[i].respawn_cd;
        } else {
            if (pos_valid(&t, saved[i].pos)) m->pos = saved[i].pos;
            m->hp = (saved[i].hp == 0 || saved[i].hp > m->max_hp) ? m->max_hp : saved[i].hp;
            m->state = RO_MON_IDLE;   /* re-evaluate aggro on the first tick */
        }
    }

    uint32_t ni = ver >= 3 ? get_u16(&io) : get_u8(&io);
    ok = ok && io.ok && ni <= RO_MAX_GROUND_ITEMS;
    t.n_items = 0;
    for (uint32_t i = 0; ok && i < ni; i++) {
        uint32_t ity = ver >= 3 ? get_u16(&io) : get_u8(&io);
        RVec2 ipos = { get_f32(&io), get_f32(&io) };
        int id = ver >= 3 ? (int)ity : v2_item(ity);
        ok = io.ok && ro_item_known(id);
        if (ok && match && pos_valid(&t, ipos)) {
            RoGroundItem *it = &t.items[t.n_items];
            it->id = t.n_items;
            it->type = id;
            it->pos = ipos;
            it->bob_t = 0;
            t.n_items++;
        }
    }
    /* v9: permanent NPC script variables; every entry must be one ro_vm_perm_set accepts */
    uint32_t nv = ver >= 9 ? get_u16(&io) : 0;
    ok = ok && io.ok;
    for (uint32_t i = 0; ok && i < nv; i++) {
        char name[256], str[256];
        uint32_t scope = get_u8(&io), idx = get_u32(&io), nl = get_u8(&io);
        get_bytes(&io, (uint8_t *)name, nl); name[nl] = 0;
        uint32_t is_str = get_u8(&io), ival = 0;
        if (is_str) { uint32_t sl = get_u8(&io); get_bytes(&io, (uint8_t *)str, sl); str[sl] = 0; }
        else ival = get_u32(&io);
        ok = io.ok && is_str <= 1 && strlen(name) == nl && idx <= 0x7FFFFFFFu &&
             ro_vm_perm_set(t.vm, (int)scope, name, (int)idx, (int)ival, is_str ? str : NULL);
    }
    /* v11: the trailer of tagged chunks follows the variables */
    RoSaveChunks chunks;
    memset(&chunks, 0, sizeof chunks);
    if (ok && ver >= 11) ok = read_save_chunks(&io, &chunks);
    /* trailing garbage means this is not a file we wrote */
    uint8_t extra;
    if (ok && fread(&extra, 1, 1, f) == 1) ok = 0;
    fclose(f);

    if (!ok || tick > 0x7FFFFFFFu || kills > 0x7FFFFFFFu) { ro_world_free(&t); memset(&t, 0, sizeof t); return 0; }
    /* Restore active pet state from v9 permanent char variables when present (#166). */
    if (t.vm) {
        int pegg = ro_vm_get_int(t.vm, RO_VS_CHAR, "__pet_egg", 0);
        if (pegg > 0 && find_pet_by_egg(pegg)) {
            RoPlayer *tp = &t.players[0];
            int pint = ro_vm_get_int(t.vm, RO_VS_CHAR, "__pet_intimacy", 0);
            int phun = ro_vm_get_int(t.vm, RO_VS_CHAR, "__pet_hunger", 0);
            if (pint < 0) pint = 0;
            if (pint > 1000) pint = 1000;
            if (phun < 0) phun = 0;
            if (phun > 100) phun = 100;
            tp->pet_egg = pegg;
            tp->pet_intimacy = pint;
            tp->pet_hunger = phun;
            int shp = tp->hp, ssp = tp->sp;
            ro_recalc_stats(tp);
            tp->hp = shp > tp->max_hp ? tp->max_hp : shp;
            tp->sp = ssp > tp->max_sp ? tp->max_sp : ssp;
        }
    }
    t.tick = (int)tick;
    t.kills = (int)kills;
    /* v11: a PET chunk is the authority on the pet and replaces the v9 variable restore above */
    if (ver >= 11) apply_save_chunks(&t, &chunks);
    *w = t;
    memset(&t, 0, sizeof t);
    return 1;
}
