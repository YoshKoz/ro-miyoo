/* GL-free asset parsers; see assets.h. */
#include "assets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint16_t rd16(const uint8_t *b) { return (uint16_t)(b[0] | (b[1] << 8)); }
static int16_t rds16(const uint8_t *b) { return (int16_t)rd16(b); }

void *ro_slurp(const char *path, long *len) {
    *len = 0;
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    long n = -1;
    if (fseek(f, 0, SEEK_END) == 0) n = ftell(f);
    if (n <= 0 || n > RO_MAX_ASSET_BYTES || fseek(f, 0, SEEK_SET) != 0) { fclose(f); return NULL; }
    void *b = malloc((size_t)n);
    if (b && fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); b = NULL; }
    fclose(f);
    if (b) *len = n;
    return b;
}

void ro_rspr_free(RoSprMeta *m) {
    if (!m) return;
    if (m->a)
        for (int i = 0; i < m->n_actions; i++) free(m->a[i].f);
    free(m->a);
    memset(m, 0, sizeof *m);
}

int ro_rspr_parse(const uint8_t *b, long len, RoSprMeta *out) {
    memset(out, 0, sizeof *out);
    if (!b || len < 10 || memcmp(b, "RSPR", 4) != 0) return 0;
    int n_actions = rd16(b + 8);
    if (n_actions <= 0 || n_actions > RO_MAX_SPR_ACTIONS) return 0;
    out->atlas_w = rd16(b + 4);
    out->atlas_h = rd16(b + 6);
    if (!out->atlas_w || !out->atlas_h) return 0;
    out->a = (RoSprAction *)calloc((size_t)n_actions, sizeof *out->a);
    if (!out->a) return 0;
    out->n_actions = n_actions;
    long p = 10;
    for (int i = 0; i < n_actions; i++) {
        if (len - p < 4) goto fail;
        RoSprAction *a = &out->a[i];
        a->delay = rd16(b + p);
        uint16_t n = rd16(b + p + 2);
        p += 4;
        if (n > RO_MAX_SPR_FRAMES || (long)n * 16 > len - p) goto fail;
        if (n) {
            a->f = (RoSprFrame *)malloc((size_t)n * sizeof *a->f);
            if (!a->f) goto fail;
        }
        for (int k = 0; k < n; k++, p += 16) {
            const uint8_t *q = b + p;
            RoSprFrame *fr = &a->f[k];
            fr->x = rd16(q); fr->y = rd16(q + 2); fr->w = rd16(q + 4); fr->h = rd16(q + 6);
            fr->ox = rds16(q + 8); fr->oy = rds16(q + 10); fr->ax = rds16(q + 12); fr->ay = rds16(q + 14);
            /* a frame must lie inside the atlas, or its UVs would sample outside it */
            if ((long)fr->x + fr->w > out->atlas_w || (long)fr->y + fr->h > out->atlas_h) goto fail;
        }
        a->n = n;
    }
    if (p != len) goto fail;
    return 1;
fail:
    ro_rspr_free(out);
    return 0;
}

void ro_rgnd_free(RoGndMeta *g) {
    if (!g) return;
    free(g->c);
    memset(g, 0, sizeof *g);
}

int ro_rgnd_parse(const uint8_t *b, long len, int max_w, int max_h, RoGndMeta *out) {
    memset(out, 0, sizeof *out);
    if (!b || len < 12 || memcmp(b, "RGND", 4) != 0) return 0;
    int w = rd16(b + 4), h = rd16(b + 6);
    if (w <= 0 || h <= 0 || w > max_w || h > max_h) return 0;
    if (len != 12 + (long)w * h * 20) return 0;
    out->c = (RoGndCell *)malloc((size_t)w * (size_t)h * sizeof *out->c);
    if (!out->c) return 0;
    out->w = w; out->h = h;
    out->atlas_w = rd16(b + 8);
    out->atlas_h = rd16(b + 10);
    for (int i = 0; i < w * h; i++) {
        const uint8_t *q = b + 12 + (size_t)i * 20;
        out->c[i].slot = q[0];
        for (int k = 0; k < 8; k++) out->c[i].uv[k] = rd16(q + 1 + k * 2);
        memcpy(out->c[i].rgb, q + 17, 3);
    }
    return 1;
}
