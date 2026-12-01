// qeng, the quest engine of the 2D quests (one copy of the code that they share): the points of a shape through the
// world matrix.
// Memory: s_pt, s_sp, s_ep (PMAX * 6 + 100 floats) and s_sh.
// The users: STAND-IN, ROOM, FRAME, SIDE B, LAST SHOW. Each app includes this file at one place of its source file. The
// names that the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app compiles its
// own copy with its own values.
#define PMAX 160
static float s_pt[PMAX * 2], s_sp[PMAX * 4], s_ep[100];
static int s_sh;  // the paper shadow of the next shapes, in screen pixels (0: none)
static inline void xf(float x, float y, float *ox, float *oy)
{
    if (s_warp) {
        x = warp(x);
    }
    *ox = M.a * x + M.c * y + M.e;
    *oy = M.b * x + M.d * y + M.f;
}
static inline float unit(void)
{
    return sqrtf(fabsf(M.a * M.d - M.b * M.c));
}
static int xfp(const float *xy, int n)
{
    if (n > PMAX) {
        n = PMAX;
    }
    for (int i = 0; i < n; i++) {
        xf(xy[i * 2], xy[i * 2 + 1], &s_pt[i * 2], &s_pt[i * 2 + 1]);
    }
    return n;
}
