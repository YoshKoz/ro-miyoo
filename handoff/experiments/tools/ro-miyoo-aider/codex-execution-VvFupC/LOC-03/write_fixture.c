#include "core.h"
#include "npcvm.h"

int main(int argc, char **argv) {
    static RoWorld world;
    if (argc != 3 || !ro_world_new(&world, argv[1])) return 1;
    int ok = ro_vm_perm_set(world.vm, RO_VS_CHAR, "quest_stage", 4, -7, NULL) &&
             ro_vm_perm_set(world.vm, RO_VS_GLOBAL, "notice$", 2, 0, "C engine save") &&
             ro_save(&world, argv[2]);
    ro_world_free(&world);
    return !ok;
}
