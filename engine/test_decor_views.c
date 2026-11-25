/* Host-only disposable checkpoint generator. No personal save is opened. */
#include "core.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef VIS033_CACHE_TEST
/* Same translation unit, so the real private cache is exercised without a
 * second production cache implementation or test-only renderer API. */
#include "render.c"
static int cache_test(const char *assets) {
    Decor d;
    if (!load_decor(&d, assets, "cache.rmap", 64, 64)) return 1;
    int fails = 0, checks = 0;
#define CACHE_CHECK(ok) do { checks++; if (!(ok)) { fails++; fprintf(stderr, "FAIL cache line %d\n", __LINE__); } } while (0)
    for (int loop = 0; loop < 32; loop++) {
        for (int turn = 0; turn < 8; turn++) {
            int yaw = loop & 1 ? 7 - turn : turn;
            const SgSurf *s = decor_tex(&d, 0, yaw * 2);   /* 8-view fixture: camera step 2*yaw shows view yaw */
            CACHE_CHECK(s && s->px[0] == sg_rgb(24 + yaw * 24, 80, 100));
            CACHE_CHECK(d.bytes <= DECOR_BUDGET);
            long loads = d.loads;
            CACHE_CHECK(decor_tex(&d, 0, yaw * 2) == s && d.loads == loads);
        }
        d.frame++;
    }
    /* Four 2-MiB textures in the SAME frame: must evict even already drawn
     * ones rather than repeat the old soft-budget overrun. */
    for (int t = 0; t < 4; t++) {
        CACHE_CHECK(decor_tex(&d, t, 0) != NULL);
        CACHE_CHECK(d.bytes <= DECOR_BUDGET);
    }
    CACHE_CHECK(d.bytes == DECOR_BUDGET);
    CACHE_CHECK(!decor_tex(&d, 4, 14)); /* specifically absent view 7 (camera step 14) */
    CACHE_CHECK(decor_tex(&d, 4, 0));  /* other direction still valid */
    CACHE_CHECK(!decor_tex(&d, 5, 0)); /* wrong-sized PNG */
    CACHE_CHECK(d.bytes <= DECOR_BUDGET);
    decor_free(&d);
    CACHE_CHECK(d.bytes == 0 && !d.tex && !d.meta.t && !d.meta.v);
    CACHE_CHECK(load_decor(&d, assets, "cache.rmap", 64, 64));
    CACHE_CHECK(!d.bad[4] && d.bytes == 0 && d.loads == 0);
    decor_free(&d);
    printf("decor cache: %d checks, %d failures; missing/size diagnostics above are intentional\n", checks, fails);
    return fails != 0;
}
static int validate_assets(const char *assets, const char *map) {
    Decor d;
    if (!load_decor(&d, assets, map, 4096, 4096)) return 1;
    int files = 0, bad = 0;
    long disk = 0;
    for (int t = 0; t < d.meta.n_types; t++) {
        for (int v = 0; v < d.meta.t[t].views; v++) {
            const RoDecType *type = ro_rdec_view(&d.meta, t, v);
            char path[400]; int w, h, n;
            if (d.meta.t[t].views == 8) snprintf(path, sizeof path, "%s/%d-%d.png", d.dir, t, v);
            else snprintf(path, sizeof path, "%s/%d.png", d.dir, t);
            if (!stbi_info(path, &w, &h, &n) || w != type->w || h != type->h) {
                fprintf(stderr, "FAIL view %s\n", path); bad++;
            }
            files++; disk += (long)type->w * type->h * 2;
        }
    }
    printf("{\"map\":\"%s\",\"types\":%d,\"instances\":%d,\"view_files\":%d,\"all_views_rgb565_bytes\":%ld,\"bad\":%d}\n",
           map, d.meta.n_types, d.meta.n_inst, files, disk, bad);
    decor_free(&d);
    return bad != 0;
}
static int measure(const char *assets, const char *map, const char *save) {
    char path[1024], font[1024];
    snprintf(path, sizeof path, "%s/db", assets);
    if (!ro_db_load(path)) return 1;
    snprintf(path, sizeof path, "%s/maps/%s.rmap", assets, map);
    snprintf(font, sizeof font, "%s/fonts/ro_font.ttf", assets);
    RoWorld w;
    if (!ro_load(&w, save, path)) return 1;
    if (SDL_Init(SDL_INIT_TIMER) != 0) { ro_world_free(&w); return 1; }
    RoRenderer *r = ro_render_alloc();
    if (!r || !ro_render_init(r, font, assets, path)) { ro_render_free(r); ro_world_free(&w); SDL_Quit(); return 1; }
    int bad = 0;
    for (int cycle = 0; cycle < 3; cycle++) for (int turn = 0; turn < 8; turn++) {
        double begin = prof_now(); ro_render_frame(r, &w);
        double cold = prof_now() - begin;
        long loads = r->dec.loads;
        begin = prof_now(); ro_render_frame(r, &w);
        double warm = prof_now() - begin;
        long warm_loads = r->dec.loads - loads;
        printf("{\"cycle\":%d,\"yaw\":%d,\"cold_ms\":%.4f,\"warm_ms\":%.4f,\"warm_loads\":%ld,\"resident_rgb565\":%ld,\"peak_rgb565\":%ld,\"loads\":%ld,\"evictions\":%ld}\n",
            cycle, r->yaw, cold, warm, warm_loads, r->dec.bytes, r->dec.peak, r->dec.loads, r->dec.evictions);
        if (r->dec.meta.directional && r->dec.bytes > DECOR_BUDGET) bad++;
        ro_render_rotate(r, cycle & 1 ? -1 : 1);
    }
    ro_render_free(r); ro_world_free(&w); SDL_Quit();
    return bad != 0;
}
#endif

int main(int argc, char **argv) {
#ifdef VIS033_CACHE_TEST
    if (argc == 2) return cache_test(argv[1]);
    if (argc == 4 && !strcmp(argv[1], "--validate")) return validate_assets(argv[2], argv[3]);
    if (argc == 5 && !strcmp(argv[1], "--measure")) return measure(argv[2], argv[3], argv[4]);
#endif
    if (argc != 7) { fprintf(stderr, "usage: helper assets map x y new-save max-distance\n"); return 2; }
    char path[1024];
    snprintf(path, sizeof path, "%s/db", argv[1]);
    if (!ro_db_load(path)) return 1;
    snprintf(path, sizeof path, "%s/maps/%s.rmap", argv[1], argv[2]);
    RoWorld w, loaded;
    if (!ro_world_new(&w, path)) return 1;
    int tx = atoi(argv[3]), ty = atoi(argv[4]), radius = atoi(argv[6]);
    int bx = -1, by = -1, best = radius * radius + 1;
    for (int y = ty - radius; y <= ty + radius; y++)
        for (int x = tx - radius; x <= tx + radius; x++) {
            int d = (x - tx) * (x - tx) + (y - ty) * (y - ty);
            if (d < best && ro_map_walkable(&w, x, y)) { bx = x; by = y; best = d; }
        }
    FILE *existing = fopen(argv[5], "rb");
    if (existing) { fclose(existing); ro_world_free(&w); return 2; }
    if (bx < 0 || !ro_world_goto(&w, argv[2], bx, by) || !ro_save(&w, argv[5])) {
        ro_world_free(&w); return 1;
    }
    if (!ro_load(&loaded, argv[5], path)) { ro_world_free(&w); return 1; }
    int same = loaded.players[0].pos.x == w.players[0].pos.x && loaded.players[0].pos.y == w.players[0].pos.y;
    printf("{\"map\":\"%s\",\"x\":%d,\"y\":%d,\"roundtrip\":%s}\n", argv[2], bx, by, same ? "true" : "false");
    ro_world_free(&loaded); ro_world_free(&w);
    return same ? 0 : 1;
}
