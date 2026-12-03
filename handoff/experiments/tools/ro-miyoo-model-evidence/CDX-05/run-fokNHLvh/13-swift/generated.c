static int audit_candidate(int argc, char **argv)
{
    if (argc < 4) {
        return 1;
    }

    const char *root = argv[2];
    int n_maps = argc - 3;

    /* Load the database */
    char db_path[1024];
    int len = snprintf(db_path, sizeof(db_path), "%s/db", root);
    if (len < 0 || (size_t)len >= sizeof(db_path)) {
        return 1;
    }

    if (ro_db_load(db_path) != 1) {
        return 1;
    }

    int mon_count = ro_mon_count();
    printf("ASSET_MOBS %d\n", mon_count);

    for (int i = 0; i < n_maps; i++) {
        const char *map_name = argv[3 + i];
        char map_path[1024];
        int plen = snprintf(map_path, sizeof(map_path), "%s/maps/%s.rmap", root, map_name);
        if (plen < 0 || (size_t)plen >= sizeof(map_path)) {
            return 1;
        }

        static RoWorld w;
        if (ro_world_new(&w, map_path) != 1) {
            return 1;
        }

        printf("ASSET_MAP %s %d\n", map_name, w.n_mons);

        for (int m = 0; m < w.n_mons; m++) {
            int type = w.mons[m].type;
            if (type < 0 || type >= mon_count) {
                ro_world_free(&w);
                return 1;
            }

            const RoMonDef *def = ro_mon_def(type);
            if (!def) {
                ro_world_free(&w);
                return 1;
            }

            int tx = w.map.mon_tx[m];
            int ty = w.map.mon_ty[m];

            if (!ro_map_walkable(&w, tx, ty)) {
                ro_world_free(&w);
                return 1;
            }

            printf("ASSET_SPAWN %s %d\n", map_name, def->id);
        }

        ro_world_free(&w);
    }

    return 0;
}
