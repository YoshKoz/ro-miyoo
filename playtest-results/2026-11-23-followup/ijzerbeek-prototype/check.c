#include "core.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void require(int ok, const char *message) {
    if (!ok) {
        fprintf(stderr, "FAIL %s\n", message);
        exit(1);
    }
}

static void idle(RoWorld *world, int ticks) {
    const RoInput input = {0};
    for (int tick = 0; tick < ticks; ++tick) ro_tick(world, &input);
}

static void take_warp(RoWorld *world, const char *dest) {
    RoWarp link = {0};
    int found = 0;
    for (int i = 0; i < world->map.n_warps; ++i) {
        if (strcmp(world->map.warps[i].dest, dest) == 0) {
            link = world->map.warps[i];
            found++;
        }
    }
    require(found == 1, "exactly one outgoing link to expected map");
    require(ro_world_goto(world, world->map.name, link.x, link.y), "trigger is walkable");
    idle(world, 41);
    require(strcmp(world->map.name, dest) == 0, "engine took the expected warp");
    require((int)((world->player.pos.x + 24) / RO_TILE) == link.dx &&
            (int)((world->player.pos.y + 40) / RO_TILE) == link.dy, "arrival cell matches link");
    idle(world, 45);
    require(strcmp(world->map.name, dest) == 0, "arrival does not bounce back");
}

int main(void) {
    const char *start = "maps/ijzerbeek_dorp.rmap";
    RoWorld world;
    require(ro_world_new(&world, start), "loads original village map");
    require(!ro_world_goto(&world, "ijzerbeek_dal", 100, 100), "rejects arrival beyond walkable search radius");
    require(strcmp(world.map.name, "ijzerbeek_dorp") == 0, "failed arrival preserves map");
    world.player.gold = 321;
    for (int i = 0; i < 20; ++i) {
        take_warp(&world, "ijzerbeek_dal");
        take_warp(&world, "ijzerbeek_mijn");
        require(ro_save(&world, "prototype.dat"), "saves in the mine");
        RoWorld reload;
        require(ro_load(&reload, "prototype.dat", start), "reloads from village entry point");
        require(strcmp(reload.map.name, world.map.name) == 0 &&
                reload.player.pos.x == world.player.pos.x &&
                reload.player.pos.y == world.player.pos.y &&
                reload.player.gold == 321, "reload preserves map, position and zeny");
        ro_world_free(&reload);
        take_warp(&world, "ijzerbeek_dal");
        take_warp(&world, "ijzerbeek_dorp");
        require(world.player.gold == 321, "round trip preserves zeny");
    }
    ro_world_free(&world);
    puts("PASS 3 maps, 80 engine warps, 20 cross-map save/reloads, unreachable arrival and no warp bounce");
}
