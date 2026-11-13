/* Camera view transform: screen = rotate(world - pivot) - view centre, scaled.
 *
 * The camera turns in the eight 45-degree steps the RO client uses. Everything
 * here is integer-step arithmetic on floats; the renderer and its tests share
 * it so a step means the same thing everywhere. World axes: +x east, +y south. */
#ifndef RO_VIEW_H
#define RO_VIEW_H

#define RO_VIEW_STEPS 8

/* cos/sin of step * 45 degrees. Rotation with screen y down is clockwise. */
static const float RO_VIEW_COS[RO_VIEW_STEPS] = { 1.0f, 0.70710678f, 0.0f, -0.70710678f,
                                                  -1.0f, -0.70710678f, 0.0f, 0.70710678f };
static const float RO_VIEW_SIN[RO_VIEW_STEPS] = { 0.0f, 0.70710678f, 1.0f, 0.70710678f,
                                                  0.0f, -0.70710678f, -1.0f, -0.70710678f };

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
    return RO_VIEW_FACE_OF_Q[(q + step) & (RO_VIEW_STEPS - 1)];
}

/* RO sprite action direction (0 S, 1 SW, 2 W ... 7 SE, clockwise) seen after a turn. */
static inline int ro_view_ro_dir(int step, int ro_dir)
{
    return (ro_dir + step) & (RO_VIEW_STEPS - 1);
}

#endif
