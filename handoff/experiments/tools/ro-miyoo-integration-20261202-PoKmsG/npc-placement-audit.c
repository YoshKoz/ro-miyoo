#include "core.h"
#include <stdio.h>

int main(int argc, char **argv) {
    char path[512];
    if (argc < 3 || snprintf(path, sizeof path, "%s/db", argv[1]) >= (int)sizeof path || !ro_db_load(path))
        return 2;
    unsigned blocked = 0, stranded = 0;
    for (int k = 2; k < argc; ++k) {
        static RoWorld world;
        if (snprintf(path, sizeof path, "%s/maps/%s.rmap", argv[1], argv[k]) >= (int)sizeof path ||
            !ro_world_new(&world, path)) return 2;
        for (int i = 0; i < world.map.n_npcs; ++i) {
            const RoNpc *npc = &world.map.npcs[i];
            if (ro_map_walkable(&world, npc->x, npc->y)) continue;
            int reachable = 0;
            for (int dy = -RO_NPC_TALK_RANGE; dy <= RO_NPC_TALK_RANGE && !reachable; ++dy)
                for (int dx = -RO_NPC_TALK_RANGE; dx <= RO_NPC_TALK_RANGE && !reachable; ++dx)
                    reachable = ro_map_walkable(&world, npc->x + dx, npc->y + dy);
            printf("%s\t%d\t%d\t%s\t%s\n", world.map.name, npc->x, npc->y,
                   reachable ? "blocked foot" : "no nearby walkable cell", npc->name);
            blocked++;
            stranded += !reachable;
        }
        ro_world_free(&world);
    }
    printf("blocked=%u stranded=%u\n", blocked, stranded);
    return 0;
}
