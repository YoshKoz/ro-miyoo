#include "core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void require(int ok, const char *message) {
    if (!ok) { fprintf(stderr, "FAIL %s\n", message); exit(1); }
}

static void walk_to_map(RoWorld *world, const char *dest, int direction) {
    const RoInput move = {.left = direction < 0, .right = direction > 0};
    const RoInput idle = {0};
    int start_generation = world->map_gen;
    for (int i = 0; i < 260 && world->map_gen == start_generation; ++i) {
        float dy = 7 * RO_TILE - world->player.pos.y;
        const RoInput align = {.up = dy < -6, .down = dy > 6};
        ro_tick(world, align.up || align.down ? &align : &move);
    }
    require(world->map_gen == start_generation + 1 && strcmp(world->map.name, dest) == 0,
            "movement reaches intended warp");
    for (int i = 0; i < 45; ++i) ro_tick(world, &idle);
    require(world->map_gen == start_generation + 1, "arrival remains on destination");
}

static long resident_kib(void) {
    FILE *status = fopen("/proc/self/status", "r");
    if (!status) return -1;
    char line[256];
    long value = -1;
    while (fgets(line, sizeof line, status)) {
        if (sscanf(line, "VmRSS: %ld kB", &value) == 1) break;
    }
    fclose(status);
    return value;
}

int main(void) {
    const char *start = "maps/ijzerbeek_dorp.rmap";
    RoWorld world;
    require(ro_world_new(&world, start), "load village");
    world.player.gold = 321;
    const RoInput talk = {.interact = 1};
    ro_tick(&world, &talk);
    require(world.talk_npc >= 0 && strcmp(world.map.npcs[world.talk_npc].name, "Voorman Mare") == 0,
            "interact selects original merchant");
    int potions = ro_inv_count(&world.player, ITEM_POTION);
    int price = ro_buy_price(&world.player, ITEM_POTION);
    require(ro_shop_buy(&world, ITEM_POTION, 1), "purchase from merchant");
    require(world.player.gold == 321 - price && ro_inv_count(&world.player, ITEM_POTION) == potions + 1,
            "purchase updates zeny and inventory");
    puts("PASS village merchant interaction and purchase");
    walk_to_map(&world, "ijzerbeek_dal", 1);
    walk_to_map(&world, "ijzerbeek_mijn", 1);
    require(world.n_mons == 1, "mine loads one combat fixture");
    for (int i = 0; i < 480 && world.kills == 0; ++i) {
        float dx = world.mons[0].pos.x - world.player.pos.x;
        float dy = world.mons[0].pos.y - world.player.pos.y;
        const RoInput attack = {
            .attack = 1, .right = dx > 24, .left = dx < -24,
            .down = dy > 24, .up = dy < -24,
            .interact = world.player.hp < world.player.max_hp / 2
        };
        ro_tick(&world, &attack);
    }
    require(world.kills == 1, "defeat mine encounter using attack input");
    require(ro_save(&world, "mine.dat"), "save in the mine");
    RoWorld reload;
    require(ro_load(&reload, "mine.dat", start), "reload mine save from village entry");
    require(strcmp(reload.map.name, "ijzerbeek_mijn") == 0 && reload.kills == world.kills &&
            reload.player.gold == world.player.gold &&
            ro_inv_count(&reload.player, ITEM_POTION) == ro_inv_count(&world.player, ITEM_POTION),
            "reload preserves mine, kills, zeny and purchase");
    ro_world_free(&reload);
    walk_to_map(&world, "ijzerbeek_dal", -1);
    walk_to_map(&world, "ijzerbeek_dorp", -1);
    puts("PASS four input-driven warps, mine combat and cross-map save");
    for (int i = 1; i <= 100; ++i) {
        walk_to_map(&world, "ijzerbeek_dal", 1);
        walk_to_map(&world, "ijzerbeek_mijn", 1);
        walk_to_map(&world, "ijzerbeek_dal", -1);
        walk_to_map(&world, "ijzerbeek_dorp", -1);
        if (i % 20 == 0) printf("RSS after %d soak warps: %ld KiB\n", i * 4, resident_kib());
    }
    ro_world_free(&world);
    puts("PASS 400 additional input-driven soak warps");
}
