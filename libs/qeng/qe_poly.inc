// qeng, the quest engine of the 2D quests (one copy of the code that they share): the soft shadow of a shape, and the
// solid and the alpha polygons.
// Memory: no data.
// The users: STAND-IN, FRAME, SIDE B, LAST SHOW. Each app includes this file at one place of its source file. The names
// that the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app compiles its own copy
// with its own values.
static void shadow_of(int n)
{
    if (lay_flat()) {
        return;
    }
    // two soft steps down and to the right: the sheet stands a little above the one behind it
    static const float K[1][3] = {{0.6f, 1.1f, 72}};
    for (int k = 0; k < 1; k++) {
        float dx = s_sh * K[k][0], dy = s_sh * K[k][1];
        for (int i = 0; i < n; i++) {
            s_sp[i * 2] = s_pt[i * 2] + dx;
            s_sp[i * 2 + 1] = s_pt[i * 2 + 1] + dy;
        }
        set_pm(PM_ALPHA, C_SHADOW, (int)K[k][2]);
        fill_s(s_sp, n);
    }
}
static void poly(const float *xy, int n, kc_t c)
{
    n = xfp(xy, n);
    if (s_sh) {
        shadow_of(n);
    }
    set_pm(PM_SOLID, lay_c(c), 255);
    fill_s(s_pt, n);
}
static void poly_a(const float *xy, int n, kc_t c, int a)
{
    if (a <= 0) {
        return;
    }
    if (lay_flat()) {
        if (a < 160) {
            return;
        }
        c = lay_c(c);
        a = 255;
    }
    n = xfp(xy, n);
    set_pm(a >= 255 ? PM_SOLID : PM_ALPHA, c, a);
    fill_s(s_pt, n);
}
