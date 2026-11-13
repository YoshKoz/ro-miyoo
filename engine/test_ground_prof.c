/* White-box regression: original one-cell texture, real renderer, no client assets. */
#include "render.c"

static void verify(int condition, const char *message) {
    printf("%s ground-prof: %s\n", condition ? "PASS" : "FAIL", message);
    if (!condition) exit(1);
}

int main(void) {
    RoRenderer *r = ro_render_alloc();
    RoWorld *w = calloc(1, sizeof *w);
    if (!r || !w) return 2;
    snprintf(w->map.name, sizeof w->map.name, "synthetic");
    snprintf(r->map_name, sizeof r->map_name, "synthetic");
    w->map.w = w->map.h = 16;
    w->map.tiles = calloc(16 * 16, 1);
    w->player.pos = (RVec2){100, 100};
    w->player.hp = w->player.max_hp = 44;
    w->player.sp = w->player.max_sp = 20;
    w->player.exp_next = 10;
    r->fb = calloc(RO_SCREEN_W * RO_SCREEN_H, sizeof *r->fb);
    r->scr = (SgSurf){r->fb, RO_SCREEN_W, RO_SCREEN_H, RO_SCREEN_W};
    r->atlas = (SgSurf){calloc(RO_ATLAS_SIZE * RO_ATLAS_SIZE, 2),
                        RO_ATLAS_SIZE, RO_ATLAS_SIZE, RO_ATLAS_SIZE};
    r->gnd.w = r->gnd.h = 1;
    r->gnd.c = calloc(1, sizeof *r->gnd.c);
    r->gnd.meta.c = r->gnd.c;
    r->gnd.tex = (SgSurf){calloc(4, 2), 2, 2, 2};
    if (!w->map.tiles || !r->fb || !r->atlas.px || !r->gnd.c || !r->gnd.tex.px) return 2;
    for (int i = 0; i < 4; i++) r->gnd.tex.px[i] = sg_rgb(40, 160, 60);
    r->gnd.c[0].rgb[0] = r->gnd.c[0].rgb[1] = r->gnd.c[0].rgb[2] = 255;
    r->gnd.c[0].uv[2] = r->gnd.c[0].uv[5] = r->gnd.c[0].uv[6] = r->gnd.c[0].uv[7] = 65535;
    RoRenderProf prof;
    ro_render_frame(r, w);
    ro_render_prof_take(r, &prof);
    verify(prof.cells > 0 && prof.ground_submits > 0, "first frame rasterises and submits ground");
    ro_render_frame(r, w);
    ro_render_prof_take(r, &prof);
    verify(prof.cells == 0 && prof.ground_submits > 0, "cached frame submits real cells without rerasterising");
    ro_render_rotate(r, 1);
    ro_render_frame(r, w);
    ro_render_prof_take(r, &prof);
    verify(prof.cells > 0 && prof.ground_submits > 0, "turned view submits direct ground cells");
    r->yaw = 0;
    r->gnd.c[0].slot = 255;
    for (int i = 0; i < CHUNK_SLOTS; i++) r->chunk[i].valid = 0;
    ro_render_frame(r, w);
    ro_render_prof_take(r, &prof);
    verify(prof.cells == 0 && prof.ground_submits == 0, "empty cached chunks do not fabricate ground evidence");
    ro_world_free(w);
    free(w);
    ro_render_free(r);
    return 0;
}
