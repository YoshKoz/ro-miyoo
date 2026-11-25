/* Camera view transform: screen = rotate(world - pivot) - view centre, scaled.
 *
 * The camera turns in sixteen 22.5-degree steps (the RO client turns freely; 16 steps is smooth enough on the
 * D-pad shoulder buttons). Sprites and decor views only exist for the eight 45-degree directions, so they use the
 * nearest one below (ro_view_dir8). The renderer and its tests share this so a step means the same thing
 * everywhere. World axes: +x east, +y south. */
#ifndef RO_VIEW_H
#define RO_VIEW_H

#include <math.h>

#define RO_VIEW_STEPS 16

/* cos/sin of step * 22.5 degrees. Rotation with screen y down is clockwise. */
static const float RO_VIEW_COS[RO_VIEW_STEPS] = { 1.00000000f, 0.92387953f, 0.70710678f, 0.38268343f, 0.0f, -0.38268343f, -0.70710678f, -0.92387953f, -1.00000000f, -0.92387953f, -0.70710678f, -0.38268343f, 0.0f, 0.38268343f, 0.70710678f, 0.92387953f };
static const float RO_VIEW_SIN[RO_VIEW_STEPS] = { 0.0f, 0.38268343f, 0.70710678f, 0.92387953f, 1.00000000f, 0.92387953f, 0.70710678f, 0.38268343f, 0.0f, -0.38268343f, -0.70710678f, -0.92387953f, -1.00000000f, -0.92387953f, -0.70710678f, -0.38268343f };

/* The 45-degree direction (0..7) a camera step shows sprites and decor views from. */
static inline int ro_view_dir8(int step)
{
    return (step & (RO_VIEW_STEPS - 1)) >> 1;
}

/* Rotate the world offset (x, y) into view space. */
static inline void ro_view_rot(int step, float x, float y, float *ox, float *oy)
{
    int s = step & (RO_VIEW_STEPS - 1);
    *ox = x * RO_VIEW_COS[s] - y * RO_VIEW_SIN[s];
    *oy = x * RO_VIEW_SIN[s] + y * RO_VIEW_COS[s];
}

/* Inverse of ro_view_rot. */
static inline void ro_view_unrot(int step, float x, float y, float *ox, float *oy)
{
    ro_view_rot((RO_VIEW_STEPS - (step & (RO_VIEW_STEPS - 1))) & (RO_VIEW_STEPS - 1), x, y, ox, oy);
}

/* Engine facing angles in 45-degree quarters, and back. Engine facings are
 * 0 down, 1 right, 2 up, 3 left, 4 down-right, 5 up-right, 6 up-left, 7 down-left. */
static const int RO_VIEW_Q_OF_FACE[8] = { 2, 0, 6, 4, 1, 7, 5, 3 };
static const int RO_VIEW_FACE_OF_Q[8] = { 1, 4, 0, 7, 3, 6, 2, 5 };

/* The facing a world direction shows as once the camera has turned by step. */
static inline int ro_view_facing(int step, int facing)
{
    int q = RO_VIEW_Q_OF_FACE[facing & 7];
    return RO_VIEW_FACE_OF_Q[(q + ro_view_dir8(step)) & 7];
}

/* RO sprite action direction (0 S, 1 SW, 2 W ... 7 SE, clockwise) seen after a turn. */
static inline int ro_view_ro_dir(int step, int ro_dir)
{
    return (ro_dir + ro_view_dir8(step)) & 7;
}

/* Screen-relative D-pad (sx, sy in -1..1, y down) to the world direction that moves the character that way on
 * screen after a turn: the inverse rotation, snapped to the nearest of the 8 world directions. At the odd steps a
 * D-pad direction sits exactly between two of them; the tiny bias always picks the clockwise one, so a held
 * direction never flips between the two. */
static inline void ro_view_input(int step, int sx, int sy, int *wx, int *wy)
{
    *wx = *wy = 0;
    if (!sx && !sy) return;
    float fx, fy;
    ro_view_unrot(step, (float)sx, (float)sy, &fx, &fy);
    float a = atan2f(fy, fx) + 1e-3f;
    int oct = (int)floorf(a / 0.78539816f + 0.5f);
    static const int DX[8] = { 1, 1, 0, -1, -1, -1, 0, 1 }, DY[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };
    *wx = DX[oct & 7];
    *wy = DY[oct & 7];
}

#endif
