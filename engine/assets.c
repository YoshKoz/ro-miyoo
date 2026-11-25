/* GL-free asset parsers; see assets.h. */
#include "assets.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint16_t rd16(const uint8_t *b) { return (uint16_t)(b[0] | (b[1] << 8)); }
static int16_t rds16(const uint8_t *b) { return (int16_t)rd16(b); }

static float rdf32(const uint8_t *p) {
    uint32_t u = (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
    float f;
    memcpy(&f, &u, 4);
    return f;
}

int ro_rdec_parse(const uint8_t *b, long len, int max_x, int max_y, RoDecMeta *out) {
    memset(out, 0, sizeof *out);
    if (!b || len < 8 || len > RO_MAX_ASSET_BYTES || (memcmp(b, "RDE3", 4) && memcmp(b, "RDE4", 4))) return 0;
    int directional = b[3] == '4';
    int nt = rd16(b + 4), ni = rd16(b + 6);
    if (nt <= 0 || nt > RO_MAX_DECOR_TYPES || ni > RO_MAX_DECOR_INST) return 0;
    if (!directional && len != 8 + (long)nt * 14 + (long)ni * 14) return 0;
    out->t = (RoDecType *)malloc((size_t)nt * sizeof *out->t);
    out->i = (RoDecInst *)malloc((size_t)(ni ? ni : 1) * sizeof *out->i);
    if (directional) out->v = (RoDecType *)calloc((size_t)nt * 15, sizeof *out->v);
    if (!out->t || !out->i || (directional && !out->v)) { ro_rdec_free(out); return 0; }
    const uint8_t *q = b + 8;
    const uint8_t *end = b + len;
    for (int k = 0; k < nt; k++) {
        int views = 1;
        if (directional) {
            if (end - q < 2) { ro_rdec_free(out); return 0; }
            views = rd16(q); q += 2;
            if (views != 1 && views != 8 && views != 16) { ro_rdec_free(out); return 0; }
        }
        for (int v = 0; v < views; v++, q += 14) {
        if (end - q < 14) { ro_rdec_free(out); return 0; }
        RoDecType *t = v ? &out->v[k * 15 + v - 1] : &out->t[k];
        t->views = (uint16_t)views;
        t->w = rd16(q); t->h = rd16(q + 2); t->ax = rd16(q + 4); t->ay = rd16(q + 6);
        t->flags = rd16(q + 8); t->fw = rd16(q + 10); t->fd = rd16(q + 12);
        if (!t->w || !t->h || t->w > 2048 || t->h > 2048 || t->ax > t->w || t->ay > t->h) { ro_rdec_free(out); return 0; }
        /* a flat type without a footprint would be drawn as nothing at all */
        if ((t->flags & RO_DEC_FLAT) && (!t->fw || !t->fd || t->fw > 2000 || t->fd > 2000)) { ro_rdec_free(out); return 0; }
        if (t->flags & ~(RO_DEC_FLAT | RO_DEC_WALL)) { ro_rdec_free(out); return 0; }
        if ((views > 1 && (t->flags & RO_DEC_FLAT)) ||
            (directional && (t->w > 1024 || t->h > 1024)) ||
            (v && t->flags != out->t[k].flags)) { ro_rdec_free(out); return 0; }
        }
    }
    if (end - q != (long)ni * 14) { ro_rdec_free(out); return 0; }
    for (int k = 0; k < ni; k++, q += 14) {
        RoDecInst *d = &out->i[k];
        d->type = rd16(q); d->x = rdf32(q + 2); d->y = rdf32(q + 6); d->scale = rd16(q + 10); d->lift = rds16(q + 12);
        if (d->type >= nt || !(d->x >= 0 && d->x <= (float)max_x) || !(d->y >= 0 && d->y <= (float)max_y) ||
            d->scale == 0 || d->scale > 1000 || d->lift < -RO_MAX_DECOR_LIFT || d->lift > RO_MAX_DECOR_LIFT) {
            ro_rdec_free(out);
            return 0;
        }
    }
    out->n_types = nt;
    out->n_inst = ni;
    out->directional = directional;
    return 1;
}

int ro_rdec_view_index(const RoDecMeta *d, int type, int step) {
    if (!d || type < 0 || type >= d->n_types) return 0;
    int views = d->t[type].views;
    return views == 16 ? (int)((unsigned)step & 15) : views == 8 ? (int)(((unsigned)step & 15) >> 1) : 0;
}

const RoDecType *ro_rdec_view(const RoDecMeta *d, int type, int view) {
    if (!d || type < 0 || type >= d->n_types) return NULL;
    int views = d->t[type].views;
    int v = views > 1 ? (int)((unsigned)view % (unsigned)views) : 0;
    return v ? &d->v[type * 15 + v - 1] : &d->t[type];
}

void ro_rdec_free(RoDecMeta *d) {
    free(d->t);
    free(d->v);
    free(d->i);
    memset(d, 0, sizeof *d);
}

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
