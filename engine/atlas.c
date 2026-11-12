/* Procedural placeholder atlas. Deterministic, no assets required. */
#include "atlas.h"
#include <string.h>

static void put_px(uint8_t *px, int W, int H, int x, int y, int r, int g, int b, int a) {
    if (x < 0 || y < 0 || x >= W || y >= H) return;
    uint8_t *p = px + ((size_t)y * W + x) * 4;
    p[0] = (uint8_t)r; p[1] = (uint8_t)g; p[2] = (uint8_t)b; p[3] = (uint8_t)a;
}

static void fill_rect(uint8_t *px, int W, int H, int x, int y, int w, int h, int r, int g, int b) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            put_px(px, W, H, x + i, y + j, r, g, b, 255);
}

static void fill_circle(uint8_t *px, int W, int H, int cx, int cy, int r, int cr, int cg, int cb) {
    for (int y = -r; y <= r; y++)
        for (int x = -r; x <= r; x++)
            if (x * x + y * y <= r * r)
                put_px(px, W, H, cx + x, cy + y, cr, cg, cb, 255);
}

static void draw_grass_base(uint8_t *px, int W, int H, int ox, int oy, int r, int g, int b) {
    fill_rect(px, W, H, ox, oy, 48, 48, r, g, b);
    for (int y = 0; y < 48; y++)
        for (int x = 0; x < 48; x++)
            if ((x * 7 + y * 13) % 11 == 0)
                put_px(px, W, H, ox + x, oy + y, r - 14, g - 18, b - 10, 255);
}

static void draw_tile(uint8_t *px, int W, int H, int ox, int oy, int t) {
    switch (t) {
    case TILE_GRASS:
        draw_grass_base(px, W, H, ox, oy, 86, 140, 60);
        break;
    case TILE_GRASS2:
        draw_grass_base(px, W, H, ox, oy, 76, 128, 54);
        break;
    case TILE_DIRT:
        fill_rect(px, W, H, ox, oy, 48, 48, 140, 110, 70);
        for (int y = 0; y < 48; y++)
            for (int x = 0; x < 48; x++)
                if ((x * 5 + y * 11) % 13 == 0)
                    put_px(px, W, H, ox + x, oy + y, 120, 92, 58, 255);
        break;
    case TILE_WATER:
        fill_rect(px, W, H, ox, oy, 48, 48, 50, 90, 160);
        for (int y = 0; y < 48; y += 16)
            fill_rect(px, W, H, ox, oy + y, 48, 2, 70, 110, 180);
        break;
    case TILE_TREE:
        draw_grass_base(px, W, H, ox, oy, 86, 140, 60);
        fill_rect(px, W, H, ox + 20, oy + 26, 8, 18, 100, 70, 40);
        fill_circle(px, W, H, ox + 24, oy + 18, 14, 40, 90, 40);
        fill_circle(px, W, H, ox + 18, oy + 22, 8, 50, 100, 50);
        fill_circle(px, W, H, ox + 30, oy + 22, 8, 50, 100, 50);
        break;
    case TILE_WALL:
        for (int by = 0; by < 2; by++)
            for (int bx = 0; bx < 2; bx++) {
                int x = ox + bx * 24, y = oy + by * 24;
                fill_rect(px, W, H, x, y, 24, 24, 120, 120, 130);
                fill_rect(px, W, H, x, y, 24, 1, 90, 90, 100);
                fill_rect(px, W, H, x, y, 1, 24, 90, 90, 100);
            }
        break;
    case TILE_FLOOR:
        fill_rect(px, W, H, ox, oy, 48, 48, 170, 140, 100);
        fill_rect(px, W, H, ox, oy + 23, 48, 1, 140, 110, 75);
        fill_rect(px, W, H, ox + 23, oy, 1, 48, 140, 110, 75);
        break;
    case TILE_ROAD:
        fill_rect(px, W, H, ox, oy, 48, 48, 150, 125, 85);
        for (int y = 0; y < 48; y++)
            for (int x = 0; x < 48; x++)
                if ((x * 11 + y * 7) % 17 == 0)
                    put_px(px, W, H, ox + x, oy + y, 130, 108, 70, 255);
        break;
    default:
        fill_rect(px, W, H, ox, oy, 48, 48, 200, 0, 200);
        break;
    }
}

/* Player: novice. dir: 0 down,1 right,2 up,3 left,4 dr,5 ur,6 ul,7 dl */
static void draw_player(uint8_t *px, int W, int H, int ox, int oy, int dir, int frame) {
    int sx = 0, back = 0;
    switch (dir) {
    case 5: sx = 2; back = 1; break;
    case 6: sx = -2; back = 1; break;
    case 2: back = 1; break;
    case 1: sx = 3; break;
    case 3: sx = -3; break;
    default: break;
    }
    /* hair */
    fill_rect(px, W, H, ox + 18 + sx, oy + 4, 12, 8, 120, 80, 40);
    if (back) {
        fill_rect(px, W, H, ox + 18 + sx, oy + 11, 12, 8, 110, 72, 36);
    } else {
        fill_rect(px, W, H, ox + 18 + sx, oy + 11, 12, 8, 230, 190, 150);
        put_px(px, W, H, ox + 21 + sx, oy + 14, 40, 30, 30, 255);
        put_px(px, W, H, ox + 27 + sx, oy + 14, 40, 30, 30, 255);
    }
    /* torso: white shirt */
    fill_rect(px, W, H, ox + 14 + sx, oy + 19, 20, 13, 240, 240, 240);
    /* arms */
    fill_rect(px, W, H, ox + 11 + sx, oy + 20, 4, 9, 230, 190, 150);
    fill_rect(px, W, H, ox + 33 + sx, oy + 20, 4, 9, 230, 190, 150);
    /* legs (blue pants), two stride frames */
    if (frame == 0) {
        fill_rect(px, W, H, ox + 16 + sx, oy + 32, 7, 13, 70, 90, 160);
        fill_rect(px, W, H, ox + 25 + sx, oy + 32, 7, 13, 70, 90, 160);
        fill_rect(px, W, H, ox + 16 + sx, oy + 45, 7, 2, 60, 50, 40);
        fill_rect(px, W, H, ox + 25 + sx, oy + 45, 7, 2, 60, 50, 40);
    } else {
        fill_rect(px, W, H, ox + 14 + sx, oy + 32, 7, 13, 70, 90, 160);
        fill_rect(px, W, H, ox + 27 + sx, oy + 32, 7, 13, 70, 90, 160);
        fill_rect(px, W, H, ox + 14 + sx, oy + 45, 7, 2, 60, 50, 40);
        fill_rect(px, W, H, ox + 27 + sx, oy + 45, 7, 2, 60, 50, 40);
    }
}

static void draw_poring(uint8_t *px, int W, int H, int ox, int oy, int dir, int frame) {
    int fy = frame;
    fill_circle(px, W, H, ox + 24, oy + 28 + fy, 15, 240, 150, 170);
    fill_circle(px, W, H, ox + 24, oy + 32 + fy, 9, 250, 205, 215);
    if (dir != 2) {
        put_px(px, W, H, ox + 18, oy + 24 + fy, 50, 30, 40, 255);
        put_px(px, W, H, ox + 30, oy + 24 + fy, 50, 30, 40, 255);
        put_px(px, W, H, ox + 24, oy + 28 + fy, 50, 30, 40, 255);
    }
}

static void draw_lunatic(uint8_t *px, int W, int H, int ox, int oy, int dir, int frame) {
    int fy = frame;
    fill_circle(px, W, H, ox + 24, oy + 28 + fy, 15, 140, 190, 90);
    fill_rect(px, W, H, ox + 15, oy + 10 + fy, 5, 7, 90, 60, 40);
    fill_rect(px, W, H, ox + 28, oy + 10 + fy, 5, 7, 90, 60, 40);
    if (dir != 2) {
        put_px(px, W, H, ox + 18, oy + 24 + fy, 40, 30, 30, 255);
        put_px(px, W, H, ox + 30, oy + 24 + fy, 40, 30, 30, 255);
        fill_rect(px, W, H, ox + 20, oy + 30 + fy, 8, 3, 80, 50, 40);
    }
}

static void draw_fabre(uint8_t *px, int W, int H, int ox, int oy, int dir, int frame) {
    int fy = frame;
    fill_circle(px, W, H, ox + 24, oy + 14, 6, 40, 100, 90);
    fill_circle(px, W, H, ox + 24, oy + 30 + fy, 13, 60, 140, 120);
    fill_rect(px, W, H, ox + 23, oy + 18 + fy, 2, 24, 30, 80, 70);
    if (dir != 2) {
        put_px(px, W, H, ox + 21, oy + 13, 220, 220, 220, 255);
        put_px(px, W, H, ox + 27, oy + 13, 220, 220, 220, 255);
    }
}

/* slot 0 red potion, 1 yellow potion, 2 loot bag (every other item) */
static void draw_item(uint8_t *px, int W, int H, int ox, int oy, int slot) {
    if (slot < 2) {
        int br = slot == 0 ? 200 : 230, bg = slot == 0 ? 50 : 190, bb = slot == 0 ? 50 : 40;
        fill_rect(px, W, H, ox + 10, oy + 1, 4, 2, 120, 80, 40);
        fill_rect(px, W, H, ox + 10, oy + 3, 4, 5, 210, 210, 220);
        fill_circle(px, W, H, ox + 12, oy + 15, 7, br, bg, bb);
        put_px(px, W, H, ox + 9, oy + 12, 255, 255, 255, 255);
    } else {
        fill_circle(px, W, H, ox + 12, oy + 15, 8, 150, 105, 60);
        fill_rect(px, W, H, ox + 9, oy + 4, 6, 4, 120, 80, 45);
        put_px(px, W, H, ox + 9, oy + 12, 230, 200, 150, 255);
    }
}

void ro_atlas_build(uint8_t *px, int w, int h) {
    memset(px, 0, (size_t)w * h * 4);
    for (int t = 0; t < TILE_COUNT; t++)
        draw_tile(px, w, h, t * 48, 0, t);
    for (int d = 0; d < 8; d++)
        for (int f = 0; f < 2; f++)
            draw_player(px, w, h, d * 48, 48 + f * 48, d, f);
    for (int d = 0; d < 4; d++)
        for (int f = 0; f < 2; f++) {
            draw_poring(px, w, h, d * 48, 144 + f * 48, d, f);
            draw_lunatic(px, w, h, d * 48, 240 + f * 48, d, f);
            draw_fabre(px, w, h, d * 48, 336 + f * 48, d, f);
        }
    for (int k = 0; k < 3; k++)
        draw_item(px, w, h, k * 24, 432, k);
}

#define AU(x) ((float)(x) / RO_ATLAS_SIZE)

void ro_atlas_tile_uv(int tile, float *u0, float *v0, float *u1, float *v1) {
    *u0 = AU(tile * 48); *v0 = 0.0f;
    *u1 = AU((tile + 1) * 48); *v1 = AU(48);
}

void ro_atlas_player_uv(int facing, int frame, float *u0, float *v0, float *u1, float *v1) {
    int col = facing & 7, row = frame & 1;
    *u0 = AU(col * 48); *v0 = AU(48 + row * 48);
    *u1 = AU((col + 1) * 48); *v1 = AU(48 + (row + 1) * 48);
}

void ro_atlas_monster_uv(int type, int dir, int frame, float *u0, float *v0, float *u1, float *v1) {
    int y = 144 + (type % MON_BUILTIN_COUNT) * 96 + (frame & 1) * 48;
    *u0 = AU((dir & 3) * 48); *v0 = AU(y);
    *u1 = AU(((dir & 3) + 1) * 48); *v1 = AU(y + 48);
}

void ro_atlas_item_uv(int type, float *u0, float *v0, float *u1, float *v1) {
    int x = (type == ITEM_POTION || type == ITEM_POTION_ORANGE ? 0 : type == ITEM_POTION_HIGH || type == ITEM_POTION_WHITE ? 1 : 2) * 24;
    *u0 = AU(x); *v0 = AU(432);
    *u1 = AU(x + 24); *v1 = AU(456);
}
