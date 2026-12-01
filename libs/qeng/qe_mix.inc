// qeng, the quest engine of the 2D quests (one copy of the code that they share): the color mix, the added light and
// one pixel.
// Memory: no data.
// The users: STAND-IN, ROOM, FRAME, SIDE B, LAST SHOW, KEEPER. Each app includes this file at one place of its source
// file. The names that the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app
// compiles its own copy with its own values.
static inline kc_t mix(kc_t d, kc_t s, uint32_t a)  // a 0..255
{
    a = (a + 4) >> 3;
    uint32_t dd = (d | ((uint32_t)d << 16)) & 0x07E0F81F, ss = (s | ((uint32_t)s << 16)) & 0x07E0F81F;
    uint32_t r = (dd + (((ss - dd) * a) >> 5)) & 0x07E0F81F;
    return (kc_t)(r | (r >> 16));
}
static inline kc_t addc(kc_t d, int cr, int cg, int cb, int f)  // add a color (components) times f/256
{
    int r = (d >> 11) + ((cr * f) >> 8), g = ((d >> 5) & 63) + ((cg * f) >> 8), b = (d & 31) + ((cb * f) >> 8);
    return (kc_t)(((r > 31 ? 31 : r) << 11) | ((g > 63 ? 63 : g) << 5) | (b > 31 ? 31 : b));
}
static inline void r_plot(rc_t *RC, int x, int y, kc_t c, int a)
{
    if (x < s_cx0 || x >= s_cx1 || y < s_cy0 || y >= s_cy1 || a <= 0) {
        return;
    }
    uint16_t *p = PX(x, y);
    *p = WRV(a >= 255 ? c : mix(RDP(p), c, (uint32_t)a));
}
