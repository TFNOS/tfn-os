// qeng, the quest engine of the 2D quests (one copy of the code that they share): the gradient of the next shapes (33
// colors) and the gradient polygon.
// Memory: no data (the table is in the raster context).
// The users: STAND-IN, SIDE B, LAST SHOW. Each app includes this file at one place of its source file. The names that
// the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app compiles its own copy with
// its own values.
static void grad_set(rc_t *RC, int mode, float gx, float gy, float gux, float guy, kc_t c0, kc_t c1, kc_t c2)
{
    RC->gm = mode;
    RC->gx = gx;
    RC->gy = gy;
    RC->gux = gux;
    RC->guy = guy;
    for (int i = 0; i <= 32; i++) {
        float u = i / 32.0f;
        RC->glut[i] = u < 0.44f ? mix(c0, c1, (uint32_t)(u / 0.44f * 255))
                                : mix(c1, c2, (uint32_t)((u - 0.44f) / 0.56f * 255));
    }
    RC->glut[14] = c1;
}
// a polygon (world points) in a clay gradient: lit at the top left, dark at the bottom right of its box
static void gpoly(const float *xy, int n, kc_t c, int light, int dark)
{
    n = xfp(xy, n);
    if (n < 3) {
        return;
    }
    float x0 = s_pt[0], x1 = s_pt[0], y0 = s_pt[1], y1 = s_pt[1];
    for (int i = 1; i < n; i++) {
        float x = s_pt[i * 2], y = s_pt[i * 2 + 1];
        if (x < x0) {
            x0 = x;
        }
        if (x > x1) {
            x1 = x;
        }
        if (y < y0) {
            y0 = y;
        }
        if (y > y1) {
            y1 = y;
        }
    }
    float w = x1 - x0 + 0.5f, h = y1 - y0 + 0.5f, l2 = w * w * 0.25f + h * h;  // (mostly down: the light from above)
    grad_set(RC, 0, x0, y0, w * 0.5f / l2, h / l2, tone(c, light), c, tone(c, dark));
    if (s_sh) {
        shadow_of(n);
    }
    s_pm = PM_GRAD;
    s_pa = 255;
    s_pc = c;
    fill_s(s_pt, n);
}
