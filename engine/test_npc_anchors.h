#ifndef RO_TEST_NPC_ANCHORS_H
#define RO_TEST_NPC_ANCHORS_H

#include "atlas.h"

/* A jumping idle animation still needs a grounded pose and a bounded lift. */
static int npc_idle_anchor_errors(const RoSprMeta *meta) {
    if (meta->n_actions == 0 || meta->a[0].n == 0) return 1;
    int bad = 0, grounded = 0;
    for (int i = 0; i < meta->a[0].n; i++) {
        const RoSprFrame *frame = &meta->a[0].f[i];
        if (frame->ox < 0 || frame->ox > frame->w ||
            frame->oy < 0 || frame->oy > frame->h + 64) {
            bad++;
        } else if (frame->oy <= frame->h) {
            grounded = 1;
        }
    }
    return bad + !grounded;
}

#endif
