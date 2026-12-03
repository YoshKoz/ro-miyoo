/* Combined candidate regression: real save failure path + new HUD fallback.
 * Drawing capture checks values; actual pixels/goldens are tested separately. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "core.h"
#include "ui.h"
/* ---- captured drawing calls, without SDL ---- */
static char drawn[128][128];
static int drawn_count;
static int text_count(const char *text) {
    int count=0;
    for(int i=0;i<drawn_count;i++) if(strcmp(drawn[i],text)==0) count++;
    return count;
}
void ro_draw_text(RoRenderer *r, const char *s, int x, int y, int cr, int cg, int cb) {
    (void)r; (void)x; (void)y; (void)cr; (void)cg; (void)cb;
    if(drawn_count<128) snprintf(drawn[drawn_count++],sizeof drawn[0],"%s",s);
}
int ro_text_width(RoRenderer *r, const char *s) { (void)r; return s ? (int)strlen(s) * 6 : 0; }
void ro_draw_rect(RoRenderer *r, int x, int y, int w, int h, int cr, int cg, int cb, int alpha32) {
    (void)r; (void)x; (void)y; (void)w; (void)h; (void)cr; (void)cg; (void)cb; (void)alpha32;
}
void ro_draw_panel(RoRenderer *r, int x, int y, int w, int h, const char *title) {
    (void)r; (void)x; (void)y; (void)w; (void)h; (void)title;
}
void ro_draw_icon(RoRenderer *r, int item_id, int x, int y) { (void)r; (void)item_id; (void)x; (void)y; }
int ro_draw_ui3(RoRenderer *r, const char *l, const char *m, const char *rt, int x, int y, int w) {
    (void)r; (void)l; (void)m; (void)rt; (void)x; (void)y; (void)w; return 0;
}
int ro_draw_ui_icon(RoRenderer *r, const char *name, int x, int y, int w, int h) {
    (void)r; (void)name; (void)x; (void)y; (void)w; (void)h; return 0;
}
void ro_draw_player_preview(RoRenderer *r, int cx, int cy, int body_pal, int head_pal) {
    (void)r; (void)cx; (void)cy; (void)body_pal; (void)head_pal;
}


static int fail_rename, failures, checks;
int __real_rename(const char *, const char *);
int __wrap_rename(const char *a, const char *b) {
    if (fail_rename) { errno = EACCES; return -1; }
    return __real_rename(a, b);
}
static void check(int ok, const char *what) {
    checks++; if (!ok) failures++;
    printf("%s %s\n", ok ? "PASS" : "FAIL", what);
}
static int has(const char *text) { return text_count(text) > 0; }
int main(void) {
    FILE *map = fopen("candidate-map.txt", "w");
    if (!map) return 2;
    fputs("8 8\n########\n#......#\n#......#\n#..P...#\n#......#\n#......#\n#......#\n########\n", map); fclose(map);
    RoWorld w, loaded;
    if (!ro_world_new(&w, "candidate-map.txt")) return 2;
    check(ro_save(&w, "candidate-save.dat"), "first real save");
    int gold = w.player.gold;
    w.player.gold += 123;
    fail_rename = 1;
    check(!ro_save(&w, "candidate-save.dat"), "final replace failure is reported");
    check(ro_load(&loaded, "candidate-save.dat", "candidate-map.txt"), "previous save loads after replace failure");
    check(loaded.player.gold == gold, "previous contents retained after final replace failure");
    ro_world_free(&loaded);
    FILE *tmp = fopen("candidate-save.dat.tmp", "rb");
    check(!tmp, "failed temporary save cleaned, original retained"); if (tmp) fclose(tmp);
    fail_rename = 0;
    check(ro_save(&w, "candidate-save.dat") && ro_load(&loaded, "candidate-save.dat", "candidate-map.txt"), "subsequent replacement and reload succeed");
    check(loaded.player.gold == gold + 123, "replacement exposes newest contents"); ro_world_free(&loaded);
    RoUi ui; ro_ui_init(&ui); ui.mode = RO_UI_NONE;
    drawn_count = 0; ro_ui_draw(&ui, &w, NULL);
    check(has("Novice"), "HUD job available without UI assets");
    check(has("Base Lv. 1") && has("Job Lv. 1"), "HUD base/job levels without UI assets");
    char value[64]; snprintf(value, sizeof value, "HP %d / %d", w.player.hp, w.player.max_hp);
    check(has(value), "HUD HP without UI assets");
    snprintf(value, sizeof value, "SP %d / %d", w.player.sp, w.player.max_sp);
    check(has(value), "HUD SP without UI assets");
    snprintf(value, sizeof value, "Zeny : %d", w.player.gold);
    check(has(value), "HUD zeny without UI assets");
    ui.mode = RO_UI_CREATE; drawn_count = 0; ro_ui_draw(&ui, &w, NULL);
    check(!has("Base Lv. 1") && !has(value), "character creation excludes gameplay HUD");
    ui.mode = RO_UI_SELECT; drawn_count = 0; ro_ui_draw(&ui, &w, NULL);
    check(!has("Base Lv. 1") && !has(value), "character selection excludes gameplay HUD");
    ro_world_free(&w);
    printf("combined candidate: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
