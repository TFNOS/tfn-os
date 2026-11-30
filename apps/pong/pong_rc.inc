// THE ROUND COURT OF PONG (the round panels: the AMOLED-1.75C 466 x 466, the Watcher 412 x 412). The play (the serve,
// the rally, the point) draws the court straight on the panel, sharp: the circle of the court (RC_CX, RC_CY, RC_R in the
// frame of the game) fills the circle of the panel. The round wall is the band at the edge between the two paddle
// lines; the arcs behind the paddle lines are the goals (dark, in the colour of each side). The names are in the top
// cap, the rally count in the bottom cap. rc_draw() uses the state of app_pong.c; the physics is rc_wall().
#if BOARD_ROUND
static float rc_k(void)
{
    return (float)gfx_w / (2 * RC_R);
}
static int rc_px(float x)
{
    return (int)floorf((x + s_ox - (RC_CX - RC_R)) * rc_k() + 0.5f);
}
static int rc_py(float y)
{
    return (int)floorf((y + s_oy - (RC_CY - RC_R)) * rc_k() + 0.5f);
}
static int rc_len(float v)
{
    int n = (int)(v * rc_k() + 0.5f);
    return n < 1 ? 1 : n;
}
static uint16_t rc_dim(uint8_t r, uint8_t g, uint8_t b, int k)
{
    return rgb((uint8_t)(r * k / 256), (uint8_t)(g * k / 256), (uint8_t)(b * k / 256));
}

// the span x0 .. x1 - 1 of the row y in the colour cl, and its mirror at the right in the colour cr
static void rc_span2(int x0, int x1, int y, uint16_t cl, uint16_t cr)
{
    if (x1 > x0) {
        gfx_fill_rect(x0, y, x1 - x0, 1, cl);
        gfx_fill_rect(gfx_w - x1, y, x1 - x0, 1, cr);
    }
}

// the floor, the grid, the goal arcs and the round wall (one pass over the rows of the circle)
static void rc_floor(void)
{
    int f = (int)(s_flash * 60);
    uint8_t fr = 0, fg = 0, fb = 0;
    if (f > 0) {
        const level_t *L = s_flash_side == 0 ? &P1 : rival();
        fr = (uint8_t)(s_flash_side == 0 ? 10 : L->r * f / 255);
        fg = (uint8_t)(s_flash_side == 0 ? f * 3 / 4 : L->g * f / 255);
        fb = (uint8_t)(s_flash_side == 0 ? f : L->b * f / 255);
    }
    uint16_t floor_c = rgb((uint8_t)(6 + fr), (uint8_t)(5 + fg), (uint8_t)(20 + fb));
    uint16_t goal_l = rgb(2, 8, 12), goal_r = rival_col(14), line_l = rgb(30, 110, 130), line_r = rival_col(120);
    uint16_t wall_a = rgb(24, 12, 60), wall_c = rgb(170, 140, 255);
    uint16_t arc_l = rgb(40, 150, 180), arc_r = rival_col(150);
    gfx_fill(0);
    float k = rc_k(), c = gfx_w * 0.5f, r0 = gfx_w * 0.5f;
    float r1 = r0 - RC_WALL * k, r2 = r1 - 1.6f * k;                  // the outer band, the bright edge in it
    int gl = (int)((P_X - 8 - (RC_CX - RC_R)) * k), gr = gfx_w - gl;  // the goal lines (panel x)
    int pl = (int)((P_X - (RC_CX - RC_R)) * k);  // the left paddle line (the right one: its mirror)
    for (int y = 0; y < gfx_h; y++) {
        float dy = y + 0.5f - c, h0 = r0 * r0 - dy * dy;
        if (h0 <= 0) {
            continue;
        }
        int a0 = (int)(c - sqrtf(h0)), b0 = gfx_w - a0;
        float h1 = r1 * r1 - dy * dy, h2 = r2 * r2 - dy * dy;
        int a1 = h1 > 0 ? (int)(c - sqrtf(h1)) : (int)c, a2 = h2 > 0 ? (int)(c - sqrtf(h2)) : (int)c;
        gfx_fill_rect(a0, y, b0 - a0, 1, floor_c);
        if (a0 < gl) {
            gfx_fill_rect(a0, y, gl - a0, 1, goal_l);
            gfx_fill_rect(gl - 1, y, 1, 1, line_l);
            gfx_fill_rect(gr, y, b0 - gr, 1, goal_r);
            gfx_fill_rect(gr, y, 1, 1, line_r);
        }
        // the band at the edge: behind a paddle line a thin arc in the colour of the side (the goal); between the
        // paddle lines the wall (dark, with a bright edge to the court)
        rc_span2(a0, a1 < pl ? a1 : pl, y, arc_l, arc_r);
        rc_span2(a0 > pl ? a0 : pl, a1, y, wall_a, wall_a);
        rc_span2(a1 > pl ? a1 : pl, a2, y, wall_c, wall_c);
    }
    // the grid: lines across, dots on them (in the circle)
    uint16_t grid = rgb(22, 18, 58), dot = rgb(60, 44, 130);
    for (int x = RC_CX - RC_R + 40; x < RC_CX + RC_R; x += 40) {
        float dx = x - RC_CX, hh = (RC_R - RC_WALL) * (RC_R - RC_WALL) - dx * dx;
        if (hh <= 0 || x <= P_X - 8 || x >= SCR_W - P_X + 8) {
            continue;
        }
        float h = sqrtf(hh);
        int px = (int)((x - (RC_CX - RC_R)) * k);
        int y0 = (int)((RC_R - h) * k) + 2, y1 = (int)((RC_R + h) * k) - 2;
        gfx_fill_rect(px, y0, 1, y1 - y0, grid);
        for (int yy = RC_CY - 104; yy <= RC_CY + 104; yy += 26) {
            if (yy > RC_CY - h + 4 && yy < RC_CY + h - 4) {
                int py = (int)((yy - (RC_CY - RC_R)) * k);
                gfx_fill_rect(px - 1, py - 1, 3, 3, dot);
            }
        }
    }
}

static void rc_scores(void)
{
    char buf[4];
    // (the digits are about a third of the court high, in the middle of each half between the paddles)
    int sc = (int)(5.5f * rc_k());
    int y = gfx_h / 2 - sc * 7 / 2, half = rc_px(RC_CX) - rc_px(P_X + PW);
    snprintf(buf, sizeof(buf), "%d", s_score[0]);
    gfx_text_center_in(rc_px(P_X + PW), half, y, buf, sc, rgb(18, 44, 70));
    snprintf(buf, sizeof(buf), "%d", s_score[1]);
    gfx_text_center_in(rc_px(RC_CX), half, y, buf, sc, rival_col(70));
}

static void rc_center_line(void)
{
    int w = rc_len(2), x = gfx_w / 2 - w / 2 + (int)(s_ox * rc_k());
    for (int y = RC_CY - RC_R + 8; y < RC_CY + RC_R - 12; y += 16) {
        gfx_fill_rect(x, rc_py(y), w, rc_len(8), rgb(60, 70, 140));
    }
}

// a paddle with a glow; hot = 0..1 after a hit (as draw_paddle)
static void rc_paddle(int x, float cy, uint8_t r, uint8_t g, uint8_t b, float hot)
{
    int px = rc_px(x), py = rc_py(cy - s_ph / 2), pw = rc_len(PW), ph = rc_len(s_ph);
    int gw = rc_len(5 + hot * 4), t = rc_len(2), u = rc_len(3);
    int k1 = 36 + (int)(hot * 50), k2 = 80 + (int)(hot * 60);
    gfx_fill_rect(px - gw, py - gw + t, pw + 2 * gw, ph + 2 * gw - 2 * t, rc_dim(r, g, b, k1));
    gfx_fill_rect(px - u, py - t, pw + 2 * u, ph + 2 * t, rc_dim(r, g, b, k2));
    gfx_fill_rect(px, py, pw, ph, rgb(r, g, b));
    uint8_t wr = (uint8_t)((r + 255 * 2) / 3), wg = (uint8_t)((g + 255 * 2) / 3), wb = (uint8_t)((b + 255 * 2) / 3);
    gfx_fill_rect(px + t, py + u, pw - 2 * t, ph - 2 * u, rgb(wr, wg, wb));
}

static void rc_ball(bool dim)
{
    for (int i = N_TRAIL - 1; i >= 1; i--) {
        int k = 256 * (N_TRAIL - i) / N_TRAIL;
        if (dim) {
            k /= 3;
        }
        float rad = 1 + (BR - 1) * (float)(N_TRAIL - i) / N_TRAIL;
        uint16_t c;
        if (s_tsmash[i]) {
            int t = i * 3 / N_TRAIL;
            c = t == 0 ? rgb(255, (uint8_t)(200 * k / 256 + 40), 60)
                       : (t == 1 ? rgb((uint8_t)(255 * k / 256 + 40), (uint8_t)(100 * k / 256), 10)
                                 : rgb((uint8_t)(200 * k / 256 + 30), (uint8_t)(20 * k / 256), 0));
        } else {
            c = rgb((uint8_t)(60 * k / 256), (uint8_t)(200 * k / 256), (uint8_t)(255 * k / 256));
        }
        gfx_fill_circle(rc_px(s_tx[i]), rc_py(s_ty[i]), rc_len(rad), c);
    }
    int bx = rc_px(s_ball.x), by = rc_py(s_ball.y);
    if (dim) {
        gfx_fill_circle(bx, by, rc_len(BR), rgb(70, 90, 120));
        return;
    }
    gfx_fill_circle(bx, by, rc_len(BR + 4), s_smash ? rgb(90, 30, 0) : rgb(10, 50, 70));
    gfx_fill_circle(bx, by, rc_len(BR + 2), s_smash ? rgb(230, 110, 20) : rgb(40, 150, 200));
    gfx_fill_circle(bx, by, rc_len(BR), s_smash ? rgb(255, 230, 120) : rgb(235, 250, 255));
    if (fabsf(s_ball.spin) > 60) {
        int d = rc_len(9), q = rc_len(3);
        for (int k = 0; k < 2; k++) {
            float a = s_spin_ang + k * 3.14159f;
            gfx_fill_rect(bx + (int)(fcos(a) * d) - q / 2, by + (int)(fsin(a) * d) - q / 2, q, q, rgb(255, 120, 230));
        }
    }
}

static void rc_parts(void)
{
    for (int i = 0; i < N_PART; i++) {
        const part_t *p = &s_part[i];
        if (p->life <= 0) {
            continue;
        }
        int k = (int)(p->life * 256);
        int n = rc_len(p->size);
        gfx_fill_rect(rc_px(p->x), rc_py(p->y), n, n, rc_dim(p->r, p->g, p->b, k));
    }
}

// a hint in a goal arc at the serve: the thumb rests here
static void rc_thumb_hint(bool right, uint16_t c)
{
    int cx = right ? gfx_w - gfx_w * 7 / 100 : gfx_w * 7 / 100, cy = gfx_h / 2;
    mf_text_c(&MF_SMALL, cx, cy - 6, "THUMB", c, 255, 0);
    mf_text_c(&MF_SMALL, cx, cy + 14, "HERE", c, 255, 0);
    int a = rc_len(26);
    for (int j = 0; j < 6; j++) {
        gfx_fill_rect(cx - j, cy - a + j, 2 * j + 1, 1, c);
        gfx_fill_rect(cx - j, cy + a - j, 2 * j + 1, 1, c);
    }
}

// the names in the top cap, the rally in the bottom cap, SMASH and the count in the middle
static void rc_hud(int64_t now)
{
    const level_t *L = rival();
    int c = gfx_w / 2, top = gfx_h * 15 / 100, gap = gfx_w * 13 / 100;
    ui_text_c(&KF_TEXT, c - gap, top, s_two && s_net == NET_OFF ? P1.name : "YOU", rgb(40, 150, 180));
    ui_text_c(&KF_TEXT, c + gap, top, L->name, rival_col(160));
    gfx_fill_rect(c, top - gfx_h * 4 / 100, 1, gfx_h * 4 / 100, rgb(60, 70, 140));
    if (s_two && s_net == NET_OFF && s_state == ST_SERVE && s_score[0] + s_score[1] == 0) {
        ui_text_c(&KF_LABEL, c - gfx_w / 5, gfx_h * 26 / 100, "A FINGER HERE", rgb(120, 240, 255));
        ui_text_c(&KF_LABEL, c + gfx_w / 5, gfx_h * 26 / 100, "A FINGER HERE", rgb(255, 140, 200));
    }
    char buf[24];
    if (s_state == ST_PLAY && s_rally >= 3) {
        snprintf(buf, sizeof(buf), "RALLY %d", s_rally);
        ui_text_c(&KF_TEXT, c, gfx_h * 90 / 100, buf, s_rally >= 10 ? rgb(255, 220, 60) : rgb(140, 150, 210));
    }
    if (s_smash_txt > 0) {
        uint16_t col = ((now / 80) & 1) ? rgb(255, 230, 80) : rgb(255, 110, 20);
        ui_text_c(&KF_TITLE, s_ball.vx > 0 ? c - gfx_w / 6 : c + gfx_w / 6, gfx_h * 30 / 100, "SMASH!", col);
    }
    if (s_state == ST_SERVE && s_count >= 1 && s_count <= 3) {
        snprintf(buf, sizeof(buf), "%d", s_count);
        float t = s_timer - (s_count - 1) * 0.5f;  // 0.5 .. 0
        int sc = (int)((5 + t * 4) * rc_k());
        gfx_text_center(gfx_h / 2 - sc * 7 / 2, buf, sc, rgb(255, 255, 255));
    }
}

// the play on the round panel
static void rc_draw(int64_t now)
{
    rc_floor();
    if (s_state == ST_SERVE) {
        rc_thumb_hint(false, rgb(120, 220, 240));
        if (s_two && s_net == NET_OFF) {
            rc_thumb_hint(true, rgb(255, 140, 200));
        }
    }
    rc_scores();
    rc_center_line();
    const level_t *L = rival();
    rc_paddle(P_X, s_py, 40, 230, 255, s_phit);
    rc_paddle(C_X, s_cy, L->r, L->g, L->b, s_chit);
    rc_parts();
    if (s_state != ST_POINT) {
        rc_ball(false);
    }
    rc_hud(now);
}
#endif
