// qeng, the quest engine of the 2D quests (one copy of the code that they share): the points of an ellipse, and the
// ellipse.
// Memory: no data.
// The users: STAND-IN, ROOM, FRAME, SIDE B, LAST SHOW, KEEPER. Each app includes this file at one place of its source
// file. The names that the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app
// compiles its own copy with its own values.
static int ell_pts(float cx, float cy, float rx, float ry)
{
    float r = (rx > ry ? rx : ry) * unit();
    int n = (int)(8 + r * 0.5f);
    if (n > 48) {
        n = 48;
    }
    for (int i = 0; i < n; i++) {
        float a = i * 2 * PI_F / n;
        s_ep[i * 2] = cx + cosf(a) * rx;
        s_ep[i * 2 + 1] = cy + sinf(a) * ry;
    }
    return n;
}
static void ell(float cx, float cy, float rx, float ry, kc_t c)
{
    if ((rx > ry ? rx : ry) * unit() < 0.4f) {
        return;
    }
    poly(s_ep, ell_pts(cx, cy, rx, ry), c);
}
