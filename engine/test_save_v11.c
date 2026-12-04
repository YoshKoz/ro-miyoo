/* Save version 11: the version 10 layout plus a trailer of tagged chunks (docs/save-migration.md).
 * Every fixture is generated here from a file that ro_save() wrote: the version field is set to 11
 * and a trailer is appended. ro_save() itself still writes version 10 (issue #248). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core.h"
#include "npcvm.h"

static int fails = 0;
#define CHECK(cond, msg) do { \
    if (cond) printf("ok   %s\n", msg); \
    else { printf("FAIL %s  (%s:%d)\n", msg, __FILE__, __LINE__); fails++; } \
} while (0)

static const char *MAP = "v11_map.txt";
static const char *V10 = "v11_base_v10.dat";
static const char *CASE = "v11_case.dat";

static void write_map(void) {
    FILE *f = fopen(MAP, "w");
    if (!f) { fprintf(stderr, "cannot write %s\n", MAP); exit(2); }
    fputs("16 12\n", f);
    fputs("################\n", f);
    fputs("#................#\n", f);
    fputs("#.tttttttttttt..#\n", f);
    fputs("#................#\n", f);
    fputs("#....1..........#\n", f);
    fputs("#................#\n", f);
    fputs("#....2....a.....#\n", f);
    fputs("#................#\n", f);
    fputs("#....3..........#\n", f);
    fputs("#.....P.........#\n", f);
    fputs("################\n", f);
    fclose(f);
}

/* ---- fixture builder: the file that ro_save() wrote, then an appended trailer ---- */

#define FILE_MAX 262144
static unsigned char file[FILE_MAX];
static size_t file_len, count_at;

/* Starts from the version 10 file and sets the version number. */
static void begin(int version) {
    FILE *f = fopen(V10, "rb");
    if (!f) { fprintf(stderr, "cannot read %s\n", V10); exit(2); }
    file_len = fread(file, 1, sizeof file, f);
    fclose(f);
    if (file_len < 8 || file_len + 4096u > sizeof file) { fprintf(stderr, "%s has an unexpected size\n", V10); exit(2); }
    for (int i = 0; i < 4; i++) file[4 + i] = (unsigned char)((uint32_t)version >> (8 * i));
}

/* Opens the trailer with room for the chunk count. */
static void begin_trailer(int version) {
    begin(version);
    count_at = file_len;
    file[file_len++] = 0;
    file[file_len++] = 0;
}

/* Turns the version 10 base file into a version 9 file: the three Culvert quest bytes are removed
 * (the same conversion as engine/test_headless.c). */
static void begin_v9(void) {
    begin(9);
    const size_t off_v5 = 4 + 4 + 24 + 4 + 4 + 4 + 4 + 1 + 2 + 2 + 4 + 12 + 4 + 4 + 4 + 2 + 1 + 1;
    const size_t off_v8 = off_v5 + 4 + 10 + 10;
    const size_t quest_at = off_v8 + 8 + 8 + (size_t)RO_MAX_STORAGE * 4;
    if (quest_at + 3 >= file_len) { fprintf(stderr, "%s is too short for a v9 conversion\n", V10); exit(2); }
    memmove(file + quest_at, file + quest_at + 3, file_len - quest_at - 3);
    file_len -= 3;
}

static void raw8(uint32_t v) { file[file_len++] = (unsigned char)v; }
static void raw16(uint32_t v) { raw8(v); raw8(v >> 8); }
static void raw32(uint32_t v) { raw16(v); raw16(v >> 16); }

/* Appends the header of one chunk. The payload follows, written with the raw helpers, so a fixture
 * can also declare a length that does not match its payload. */
static void chunk(uint32_t tag, uint32_t declared_len) {
    uint32_t count = (uint32_t)file[count_at] | ((uint32_t)file[count_at + 1] << 8);
    count++;
    file[count_at] = (unsigned char)count;
    file[count_at + 1] = (unsigned char)(count >> 8);
    raw16(tag);
    raw32(declared_len);
}

static void cards_payload(uint32_t weapon0, uint32_t armor0) {
    raw16(weapon0); raw16(0); raw16(0); raw16(0);
    raw16(armor0); raw16(0); raw16(0); raw16(0);
}

static void skills_payload(uint32_t points, uint32_t active, uint32_t id, uint32_t level) {
    raw16(points); raw16(active); raw16(1);
    raw16(id); raw8(level);
}

static void pet_payload(uint32_t egg, uint32_t intimacy, uint32_t hunger) {
    raw16(egg); raw16(intimacy); raw16(hunger);
}

static int write_case(void) {
    FILE *f = fopen(CASE, "wb");
    if (!f) return 0;
    size_t n = fwrite(file, 1, file_len, f);
    fclose(f);
    return n == file_len;
}

/* ---- checks ---- */

static RoWorld loaded, ref;

static int load_case(void) {
    return write_case() && ro_load(&loaded, CASE, MAP) == 1;
}

/* The file is written first: ro_load() returns 0 and leaves nothing behind. */
static int rejected(void) {
    return write_case() && ro_load(&loaded, CASE, MAP) == 0;
}

static void free_loaded(void) { ro_world_free(&loaded); }

static int player_sane(const RoPlayer *p) {
    int card_ok = (p->card_weapon == 0 || ro_item_def(p->card_weapon)->type == RO_ITEM_CARD) &&
                  (p->card_armor == 0 || ro_item_def(p->card_armor)->type == RO_ITEM_CARD);
    int pet_ok = p->pet_intimacy >= 0 && p->pet_intimacy <= 1000 && p->pet_hunger >= 0 && p->pet_hunger <= 100 &&
                 (p->pet_egg == 0 || ro_item_known(p->pet_egg));
    int skill_ok = p->active_skill == RO_SKILL_AUTO ||
                   (p->active_skill > 0 && p->active_skill < RO_SKILL_COUNT &&
                    ro_job_can_use_skill(p->job_id, (RoSkillId)p->active_skill));
    return p->level >= 1 && p->level <= 99 && p->hp > 0 && card_ok && pet_ok && skill_ok;
}

int main(void) {
    write_map();
    static RoWorld w;
    if (!ro_world_new(&w, MAP)) { fprintf(stderr, "world init failed\n"); return 2; }
    RoPlayer *p = &w.players[0];

    /* The character carries equipment, so cards and a pet change its stats. */
    p->equip_weapon = ITEM_KATANA;
    p->equip_armor = ITEM_CHAIN_MAIL;
    p->gold = 4321;
    ro_recalc_stats(p);
    int plain_atk = p->atk, plain_hp = p->max_hp, plain_cri = p->cri;

    p->card_weapon = ITEM_ANDRE_CARD;
    p->card_armor = ITEM_PUPA_CARD;
    ro_recalc_stats(p);
    int card_atk = p->atk, card_hp = p->max_hp;
    p->card_weapon = 0;
    p->card_armor = 0;
    ro_recalc_stats(p);

    p->pet_egg = ITEM_PORING_EGG;
    p->pet_intimacy = 950;
    p->pet_hunger = 60;
    ro_recalc_stats(p);
    int pet_cri = p->cri;
    p->pet_egg = 0;
    p->pet_intimacy = 0;
    p->pet_hunger = 0;
    ro_recalc_stats(p);
    CHECK(card_atk != plain_atk && card_hp != plain_hp && pet_cri > plain_cri,
          "v11: the reference cards and the reference pet change the character stats");

    CHECK(ro_save(&w, V10) == 1, "v11: ro_save() wrote the version 10 base file");
    CHECK(ro_load(&ref, V10, MAP) == 1, "v11: the version 10 base file loads");
    uint32_t ref_sum = ro_world_checksum(&ref);

    /* 1. chunk_count = 0 is valid and gives the version 10 world. */
    begin_trailer(11);
    CHECK(load_case(), "v11: a trailer with zero chunks loads");
    CHECK(ro_world_checksum(&loaded) == ref_sum, "v11: zero chunks give the same world as version 10");
    free_loaded();

    /* 2. CARDS: slot 0 is applied and the stats follow. */
    begin_trailer(11);
    chunk(RO_SAVE_TAG_CARDS, 16);
    cards_payload(ITEM_ANDRE_CARD, ITEM_PUPA_CARD);
    CHECK(load_case(), "v11: a CARDS chunk loads");
    CHECK(RO_PL(&loaded)->card_weapon == ITEM_ANDRE_CARD && RO_PL(&loaded)->card_armor == ITEM_PUPA_CARD,
          "v11: card slot 0 is applied to the weapon and to the armour");
    CHECK(RO_PL(&loaded)->atk == card_atk && RO_PL(&loaded)->max_hp == card_hp,
          "v11: the stats are recalculated with the cards");
    free_loaded();

    begin_trailer(11);
    chunk(RO_SAVE_TAG_CARDS, 16);
    raw16(ITEM_ANDRE_CARD); raw16(ITEM_ANDRE_CARD); raw16(0); raw16(0);
    raw16(0); raw16(0); raw16(0); raw16(0);
    CHECK(load_case() && RO_PL(&loaded)->card_weapon == ITEM_ANDRE_CARD,
          "v11: card slots 1 to 3 are accepted; this build stores slot 0 only");
    free_loaded();

    /* 3. CARDS and PET together: applied, and the pet is mirrored into the variables that
     *    ro_save() writes, so a later save as version 10 keeps it. */
    begin_trailer(11);
    chunk(RO_SAVE_TAG_CARDS, 16);
    cards_payload(ITEM_ANDRE_CARD, ITEM_PUPA_CARD);
    chunk(RO_SAVE_TAG_PET, 6);
    pet_payload(ITEM_PORING_EGG, 950, 60);
    CHECK(load_case(), "v11: CARDS and PET chunks load together");
    CHECK(RO_PL(&loaded)->pet_egg == ITEM_PORING_EGG && RO_PL(&loaded)->pet_intimacy == 950 &&
          RO_PL(&loaded)->pet_hunger == 60 && RO_PL(&loaded)->cri == pet_cri,
          "v11: the pet and its bonus are restored");
    CHECK(ro_vm_get_int(loaded.vm, RO_VS_CHAR, "__pet_egg", 0) == ITEM_PORING_EGG &&
          ro_vm_get_int(loaded.vm, RO_VS_CHAR, "__pet_intimacy", 0) == 950 &&
          ro_vm_get_int(loaded.vm, RO_VS_CHAR, "__pet_hunger", 0) == 60,
          "v11: the pet is mirrored into the permanent NPC variables");
    CHECK(ro_save(&loaded, CASE) == 1, "v11: a loaded version 11 world can be saved again");
    {
        static RoWorld again;
        int ok = ro_load(&again, CASE, MAP) == 1;
        CHECK(ok && RO_PL(&again)->pet_egg == ITEM_PORING_EGG && RO_PL(&again)->card_weapon == ITEM_ANDRE_CARD &&
                  RO_PL(&again)->card_armor == ITEM_PUPA_CARD,
              "v11: cards and pet survive a save as version 10 and a reload");
        if (ok) ro_world_free(&again);
    }
    free_loaded();

    /* 4. SKILLS: the selected skill is applied. This build stores no skill allocation yet. */
    begin_trailer(11);
    chunk(RO_SAVE_TAG_SKILLS, 9);
    skills_payload(5, RO_SKILL_BASH, RO_SKILL_BASH, 3);
    CHECK(load_case(), "v11: a SKILLS chunk loads");
    CHECK(RO_PL(&loaded)->active_skill == RO_SKILL_BASH, "v11: the selected skill is restored");
    CHECK(ro_skill_level(RO_PL(&loaded), RO_SKILL_BASH) == 0,
          "v11: allocated skill levels are accepted and not stored on this build");
    free_loaded();

    begin_trailer(11);
    chunk(RO_SAVE_TAG_SKILLS, 9);
    skills_payload(0, RO_SKILL_FIRE_BOLT, RO_SKILL_FIRE_BOLT, 1);
    CHECK(load_case() && RO_PL(&loaded)->active_skill == RO_SKILL_AUTO,
          "v11: a selected skill that the job cannot use stays on the default skill");
    free_loaded();

    /* 5. An unknown tag is skipped. Of two chunks with one tag, the first wins. */
    begin_trailer(11);
    chunk(0x00FFu, 5);
    raw8(1); raw8(2); raw8(3); raw8(4); raw8(5);
    chunk(RO_SAVE_TAG_CARDS, 16);
    cards_payload(ITEM_ANDRE_CARD, ITEM_PUPA_CARD);
    chunk(RO_SAVE_TAG_CARDS, 16);
    cards_payload(0, 0);
    CHECK(load_case(), "v11: an unknown tag and a repeated tag load");
    CHECK(RO_PL(&loaded)->card_weapon == ITEM_ANDRE_CARD && RO_PL(&loaded)->card_armor == ITEM_PUPA_CARD,
          "v11: the first of two CARDS chunks wins");
    free_loaded();

    begin_trailer(11);
    chunk(RO_SAVE_TAG_PET, 6);
    pet_payload(0, 0, 0);
    chunk(RO_SAVE_TAG_PET, 6);
    pet_payload(ITEM_PORING_EGG, 950, 60);
    CHECK(load_case() && RO_PL(&loaded)->pet_egg == 0, "v11: the first of two PET chunks wins");
    free_loaded();

    /* 6. Rejected files. Each one is written and must be refused. */
    begin_trailer(11);
    chunk(RO_SAVE_TAG_SKILLS, 9);
    skills_payload(5, RO_SKILL_BASH, RO_SKILL_BASH, 3);
    chunk(RO_SAVE_TAG_CARDS, 16);
    cards_payload(ITEM_ANDRE_CARD, ITEM_PUPA_CARD);
    chunk(RO_SAVE_TAG_PET, 6);
    pet_payload(ITEM_PORING_EGG, 950, 60);
    file_len -= 1;
    CHECK(rejected(), "v11: a file that ends one byte early is rejected");

    begin_trailer(11);
    chunk(RO_SAVE_TAG_CARDS, 16);
    cards_payload(ITEM_ANDRE_CARD, ITEM_PUPA_CARD);
    file_len -= 1;
    CHECK(rejected(), "v11: a CARDS chunk with one payload byte missing is rejected");

    begin_trailer(11);
    chunk(RO_SAVE_TAG_CARDS, RO_SAVE_MAX_CHUNK_LEN + 1u);
    cards_payload(ITEM_ANDRE_CARD, ITEM_PUPA_CARD);
    CHECK(rejected(), "v11: a declared chunk length above the limit is rejected");

    begin_trailer(11);
    for (int i = 0; i < (int)RO_SAVE_MAX_CHUNKS + 1; i++) { chunk(0x0100u + (uint32_t)i, 0); }
    CHECK(rejected(), "v11: more chunks than the limit are rejected");

    begin_trailer(11);
    chunk(RO_SAVE_TAG_CARDS, 15);
    cards_payload(ITEM_ANDRE_CARD, ITEM_PUPA_CARD);
    CHECK(rejected(), "v11: a CARDS chunk with another length is rejected");

    begin_trailer(11);
    chunk(RO_SAVE_TAG_CARDS, 16);
    cards_payload(ITEM_POTION, ITEM_PUPA_CARD);
    CHECK(rejected(), "v11: a CARDS chunk that names an item that is not a card is rejected");

    begin_trailer(11);
    chunk(RO_SAVE_TAG_CARDS, 16);
    cards_payload(ITEM_ANDRE_CARD, 4999);
    CHECK(rejected(), "v11: a CARDS chunk that names an unknown item is rejected");

    begin_trailer(11);
    chunk(RO_SAVE_TAG_PET, 5);
    pet_payload(ITEM_PORING_EGG, 950, 60);
    CHECK(rejected(), "v11: a PET chunk with another length is rejected");

    begin_trailer(11);
    chunk(RO_SAVE_TAG_PET, 6);
    pet_payload(ITEM_PORING_EGG, 1001, 60);
    CHECK(rejected(), "v11: a PET chunk with an intimacy above 1000 is rejected");

    begin_trailer(11);
    chunk(RO_SAVE_TAG_PET, 6);
    pet_payload(ITEM_PORING_EGG, 950, 101);
    CHECK(rejected(), "v11: a PET chunk with a hunger above 100 is rejected");

    begin_trailer(11);
    chunk(RO_SAVE_TAG_PET, 6);
    pet_payload(9500, 950, 60);
    CHECK(rejected(), "v11: a PET chunk with an unknown egg is rejected");

    begin_trailer(11);
    chunk(RO_SAVE_TAG_SKILLS, 9);
    skills_payload(5, RO_SKILL_BASH, RO_SKILL_BASH, 3);
    file[count_at + 2u + 6u + 4u] = 2;       /* the count says two entries, the length says one */
    CHECK(rejected(), "v11: a SKILLS chunk whose length and count disagree is rejected");

    begin_trailer(11);
    chunk(RO_SAVE_TAG_SKILLS, 9);
    skills_payload(5, RO_SKILL_BASH, RO_SKILL_BASH, 11);
    CHECK(rejected(), "v11: a SKILLS chunk with a level above the skill maximum is rejected");

    begin_trailer(11);
    chunk(RO_SAVE_TAG_SKILLS, 9);
    skills_payload(5, RO_SKILL_BASH, 0, 1);
    CHECK(rejected(), "v11: a SKILLS chunk with skill number 0 is rejected");

    begin_trailer(11);
    chunk(RO_SAVE_TAG_SKILLS, 9);
    skills_payload(5, RO_SKILL_BASH, (uint32_t)RO_SKILL_COUNT, 1);
    CHECK(rejected(), "v11: a SKILLS chunk with a skill number past the last skill is rejected");

    begin_trailer(11);
    chunk(RO_SAVE_TAG_SKILLS, 9);
    skills_payload(501, RO_SKILL_BASH, RO_SKILL_BASH, 3);
    CHECK(rejected(), "v11: a SKILLS chunk with more than 500 skill points is rejected");

    /* The G14 handoff used the name "version 10" for this trailer. Version 10 has no trailer. */
    begin_trailer(10);
    chunk(RO_SAVE_TAG_PET, 6);
    pet_payload(ITEM_PORING_EGG, 950, 60);
    CHECK(rejected(), "v11: a version 10 file with a trailer is rejected");

    begin_v9();
    CHECK(load_case() && RO_PL(&loaded)->quest_state == 0, "v11: the generated version 9 file loads");
    free_loaded();
    begin_v9();
    raw8(0);
    CHECK(rejected(), "v11: a version 9 file with an extra byte is rejected");

    begin_trailer(11);
    chunk(RO_SAVE_TAG_PET, 6);
    pet_payload(ITEM_PORING_EGG, 950, 60);
    raw8(0);
    CHECK(rejected(), "v11: a byte after a valid trailer is rejected");

    begin(12);
    CHECK(rejected(), "v11: a version 12 file is rejected");

    /* 7. Damage: every changed file loads into a valid state or is rejected. */
    begin_trailer(11);
    chunk(RO_SAVE_TAG_SKILLS, 9);
    skills_payload(5, RO_SKILL_BASH, RO_SKILL_BASH, 3);
    chunk(RO_SAVE_TAG_CARDS, 16);
    cards_payload(ITEM_ANDRE_CARD, ITEM_PUPA_CARD);
    chunk(RO_SAVE_TAG_PET, 6);
    pet_payload(ITEM_PORING_EGG, 950, 60);
    static unsigned char pristine[FILE_MAX];
    size_t full_len = file_len;
    memcpy(pristine, file, full_len);
    uint32_t rng = 0x12345678u;
    int bad_state = 0, accepted = 0;
    for (int i = 0; i < 2000; i++) {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        memcpy(file, pristine, full_len);
        file_len = full_len;
        file[rng % (uint32_t)full_len] ^= (unsigned char)(1u << ((rng >> 16) & 7u));
        if (rng & 0x10000u) file_len -= 1;
        if (!write_case()) { bad_state++; continue; }
        if (ro_load(&loaded, CASE, MAP)) {
            accepted++;
            if (!player_sane(&loaded.players[0])) bad_state++;
            ro_world_free(&loaded);
        }
    }
    CHECK(bad_state == 0, "v11: 2000 damaged files load into a valid state or are rejected");
    printf("     (%d of the 2000 damaged files were accepted)\n", accepted);

    ro_world_free(&ref);
    ro_world_free(&w);
    remove(MAP);
    remove(V10);
    remove(CASE);
    if (fails) { printf("SAVE V11 FAILED: %d\n", fails); return 1; }
    printf("ALL SAVE V11 TESTS PASSED\n");
    return 0;
}
