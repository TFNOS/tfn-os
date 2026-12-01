// qeng, the quest engine of the 2D quests (one copy of the code that they share): added light: a soft disc (screen
// coordinates).
// Memory: no data.
// The users: STAND-IN, ROOM, FRAME, SIDE B, LAST SHOW, KEEPER. Each app includes this file at one place of its source
// file. The names that the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app
// compiles its own copy with its own values.
static void r_glow_s(rc_t *RC, float cx, float cy, float r, kc_t col, int a)
{
    if (r < 1 || a <= 0 || cx + r < s_cx0 || cx - r > s_cx1 || cy + r < s_cy0 || cy - r > s_cy1) {
        return;
    }
    float ir2 = 1.0f / (r * r);
    int cr = col >> 11, cg = (col >> 5) & 63, cb = col & 31;
    int y0 = (int)(cy - r), y1 = (int)(cy + r) + 1;
    if (y0 < s_cy0) {
        y0 = s_cy0;
    }
    if (y1 > s_cy1) {
        y1 = s_cy1;
    }
    for (int y = y0; y < y1; y++) {
        float dy = y + 0.5f - cy, dy2 = dy * dy * ir2;
        if (dy2 >= 1) {
            continue;
        }
        float hw = r * sqrtf(1 - dy2);
        int xa = (int)(cx - hw), xb = (int)(cx + hw) + 1;
        if (xa < s_cx0) {
            xa = s_cx0;
        }
        if (xb > s_cx1) {
            xb = s_cx1;
        }
        uint16_t *p = PX(xa, y);
        float dx = xa + 0.5f - cx;
        int32_t D = (int32_t)((dx * dx * ir2 + dy2) * 65536), DD = (int32_t)((2 * dx + 1) * ir2 * 65536),
                D2 = (int32_t)(2 * ir2 * 65536);
        for (int x = xa; x < xb; x++, p++, D += DD, DD += D2) {
            if (D >= 65536 || D < 0) {
                continue;
            }
            int32_t u = (65536 - D) >> 8;  // 0 .. 256
            int32_t f = (u * u >> 8) * a >> 8;
            if (f > 1) {
                *p = WRV(addc(RDP(p), cr, cg, cb, f));
            }
        }
    }
}
