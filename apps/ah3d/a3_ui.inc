// AFTER HOURS 3D: the interface over the 3D frame (included by app_ah3d.c after a3_cu.inc), the same as AFTER HOURS:
// the buttons (the bag at the top left; the journal and the map at the top right in BEGINNER mode), the bag (a strip
// with the objects: tap one to hold it, then tap a thing), the documents, the journal (the documents seen and a hint of
// one step), the map of the tower (BEGINNER: a tap on a place that is open goes there), the title, the end, the
// feedback with no text (a ring at the finger, a sparkle where an action acted, an object that flies into the bag), the
// signs of the ways out, and the parts of a close-up that the board paints (the code of the keypad, the lamp of the
// stage, the modes of the BMS console).

static ah_spr_t s_icon[AH_NITEM], s_btn[3];

static void fb_dark(int x, int y, int w, int h, int k)  // darken a box of the frame (k/8 of the light stays)
{
    for (int yy = y < 0 ? 0 : y; yy < y + h && yy < VH; yy++) {
        for (int xx = x < 0 ? 0 : x; xx < x + w && xx < OW; xx++) {
            const uint16_t v = (uint16_t)(g_fb[yy * OW + xx] >> 8 | g_fb[yy * OW + xx] << 8);
            const int r = (v >> 11) * k / 8, g = ((v >> 5) & 63) * k / 8, b = (v & 31) * k / 8;
            const uint16_t o = (uint16_t)(r << 11 | g << 5 | b);
            g_fb[yy * OW + xx] = (uint16_t)(o >> 8 | o << 8);
        }
    }
}
static void fb_tint(int x, int y, int w, int h, uint16_t col, int a)
{
    if (a <= 0) {
        return;
    }
    if (a > 255) {
        a = 255;
    }
    const uint16_t c = (uint16_t)(col >> 8 | col << 8);
    const int cr = c >> 11, cg = (c >> 5) & 63, cb = c & 31;
    for (int yy = y < 0 ? 0 : y; yy < y + h && yy < VH; yy++) {
        for (int xx = x < 0 ? 0 : x; xx < x + w && xx < OW; xx++) {
            const uint16_t v = (uint16_t)(g_fb[yy * OW + xx] >> 8 | g_fb[yy * OW + xx] << 8);
            const int r = ((v >> 11) * (256 - a) + cr * a) >> 8, g = (((v >> 5) & 63) * (256 - a) + cg * a) >> 8;
            const int b = ((v & 31) * (256 - a) + cb * a) >> 8;
            const uint16_t o = (uint16_t)(r << 11 | g << 5 | b);
            g_fb[yy * OW + xx] = (uint16_t)(o >> 8 | o << 8);
        }
    }
}
// a text in lines that fit the width w (split at the spaces); base = the first baseline; returns the lines
static bool s_wrap_dry;  // (text_wrap counts the lines only: the hint fit)
static int text_wrap(const kfont_t *f, int cx, int base, int w, const char *text, uint16_t col, int line_h)
{
    char line[128] = "", word[64];
    int n = 0;
    const char *p = text;
    while (*p) {
        int k = 0;
        while (*p == ' ') {
            p++;
        }
        while (*p && *p != ' ' && k < 63) {
            word[k++] = *p++;
        }
        word[k] = 0;
        if (!k) {
            break;
        }
        char test[192];
        snprintf(test, sizeof test, "%s%s%s", line, line[0] ? " " : "", word);
        if (line[0] && ui_text_w(f, test) > w) {
            if (!s_wrap_dry) {
                ui_text_c(f, cx, base + n * line_h, line, col);
            }
            n++;
            snprintf(line, sizeof line, "%s", word);
        } else {
            size_t len = strlen(test);
            if (len >= sizeof line) {
                len = sizeof line - 1;
            }
            memcpy(line, test, len);
            line[len] = 0;
        }
    }
    if (line[0]) {
        if (!s_wrap_dry) {
            ui_text_c(f, cx, base + n * line_h, line, col);
        }
        n++;
    }
    return n;
}

// ---------------------------------------------------------------- the buttons and the bag
static void btn_xy(int i, int *x, int *y)
{
    *y = 26;
    *x = i == 0 ? 28 : i == 1 ? OW - 28 : OW - 80;
}
static void draw_buttons(void)
{
    for (int i = 0; i < 3; i++) {
        if (i && !s_beg) {
            continue;
        }
        int x, y;
        btn_xy(i, &x, &y);
        ui_circle(x, y, 23, rgb(14, 16, 22), 170);
        ui_ring(x, y, 23, 2, rgb(64, 214, 230), 200);
        if (s_btn[i].px) {
            spr_to_fb(&s_btn[i], x - 24, y - 24);
        }
        if (i == 0 && s_sel >= 0 && s_icon[s_sel].px) {  // (the object in the hand, small, on the bag)
            ui_circle(x + 16, y + 16, 13, rgb(64, 214, 230), 255);
            const ah_spr_t *ic = &s_icon[s_sel];
            for (int yy = 0; yy < 48; yy += 2) {
                for (int xx = 0; xx < 48; xx += 2) {
                    const int sx = xx - ic->x, sy = yy - ic->y;
                    if (sx < 0 || sy < 0 || sx >= ic->w || sy >= ic->h || !ic->px[sy * ic->w + sx]) {
                        continue;
                    }
                    const int fx_ = x + 4 + xx / 2, fy_ = y + 4 + yy / 2;
                    if (fx_ >= 0 && fy_ >= 0 && fx_ < OW && fy_ < VH) {
                        g_fb[fy_ * OW + fx_] = ic->px[sy * ic->w + sx];
                    }
                }
            }
        }
    }
}
static int btn_hit(int x, int y)
{
    for (int i = 0; i < 3; i++) {
        if (i && !s_beg) {
            continue;
        }
        int bx, by;
        btn_xy(i, &bx, &by);
        if ((x - bx) * (x - bx) + (y - by) * (y - by) < 30 * 30) {
            return i;
        }
    }
    return -1;
}
static int bag_items(int *out)
{
    int n = 0;
    for (int i = 0; i < AH_NITEM; i++) {
        if (has_item(i)) {
            out[n++] = i;
        }
    }
    return n;
}
static void bag_cell(int k, int *x, int *y)
{
    *x = 30 + k * 56 - s_bag_scroll;
    *y = VH - 32;
}
static void draw_bag(void)
{
    int it[AH_NITEM];
    const int n = bag_items(it);
    fb_dark(0, VH - 62, OW, 62, 2);
    for (int k = 0; k < n; k++) {
        int x, y;
        bag_cell(k, &x, &y);
        if (x < -30 || x > OW + 30) {
            continue;
        }
        if (it[k] == s_sel) {
            ui_circle(x, y, 26, rgb(64, 214, 230), 200);
        }
        ui_circle(x, y, 24, rgb(34, 30, 28), 230);
        if (s_icon[it[k]].px) {
            spr_to_fb(&s_icon[it[k]], x - 24, y - 24);
        }
    }
    if (s_sel >= 0) {
        ui_text_c(&KF_LABEL, OW / 2, VH - 66, AH_ITEM_NAME[s_sel][s_lang], rgb(200, 245, 250));
    }
}
static bool bag_tap(int px, int py)
{
    if (py < VH - 62) {
        s_bag = false;
        return false;
    }
    int it[AH_NITEM];
    const int n = bag_items(it);
    for (int k = 0; k < n; k++) {
        int x, y;
        bag_cell(k, &x, &y);
        if (abs(px - x) > 26) {
            continue;
        }
        const int i = it[k];
        s_sel = s_sel == i ? -1 : i;
        if (s_sel >= 0) {
            s_bag = false;  // (the object is in the hand: the bag closes)
        }
        tone(700, 900, 40, 10, W_TRI);
        return true;
    }
    return true;
}

// ---------------------------------------------------------------- the feedback and the signs of the ways out
static void draw_feedback(void)
{
    if (s_why_t > 0 && s_why[0]) {  // (a held object that cannot act yet: why)
        fb_dark(0, VH - 30, OW, 30, 3);
        ui_text_c(&KF_LABEL, OW / 2, VH - 10, s_why, rgb(240, 232, 214));
    }
    if (s_ring_t > 0) {
        ui_ring(s_tap_x, s_tap_y, (int)(10 + (0.35f - s_ring_t) * 40), 2, rgb(220, 250, 255), (int)(s_ring_t * 400));
    }
    if (s_spark_t > 0) {
        const float u = 1 - s_spark_t / 0.9f;
        for (int k = 0; k < 8; k++) {
            const float a = k * 0.785f + u;
            const int r0 = (int)(6 + u * 18), r1 = (int)(10 + u * 30);
            for (int r = r0; r < r1; r += 2) {
                ui_circle(s_spark_x + (int)(fcos(a) * r), s_spark_y + (int)(fsin(a) * r), 1, rgb(170, 245, 255),
                          (int)(220 * (1 - u)));
            }
        }
        ui_circle(s_spark_x, s_spark_y, (int)(6 + u * 10), rgb(220, 250, 255), (int)(140 * (1 - u)));
    }
    if (s_fly_item >= 0 && s_icon[s_fly_item].px) {
        int bx, by;
        btn_xy(0, &bx, &by);
        const float u = 1 - s_fly_t / 0.75f, e = u * u * (3 - 2 * u);
        const int x = (int)(s_fly_x0 + (bx - s_fly_x0) * e),
                  y = (int)(s_fly_y0 + (by - s_fly_y0) * e - fsin(u * 3.14f) * 30);
        spr_to_fb(&s_icon[s_fly_item], x - 24, y - 24);
    }
}
static void px_mix(int x, int y, int r, int g, int b, int a)
{
    if (a <= 0 || x < 0 || y < 0 || x >= OW || y >= VH) {
        return;
    }
    if (a > 255) {
        a = 255;
    }
    uint16_t *p = &g_fb[y * OW + x];
    const uint16_t v = (uint16_t)(*p >> 8 | *p << 8);
    const int r0 = (v >> 11) << 3, g0 = ((v >> 5) & 63) << 2, b0 = (v & 31) << 3;
    *p = rgb((uint8_t)(r0 + (r - r0) * a / 255), (uint8_t)(g0 + (g - g0) * a / 255),
             (uint8_t)(b0 + (b - b0) * a / 255));
}
static float seg_d(float x, float y, float ax, float ay, float bx, float by)
{
    const float vx = bx - ax, vy = by - ay;
    float u = ((x - ax) * vx + (y - ay) * vy) / (vx * vx + vy * vy);
    if (u < 0) {
        u = 0;
    }
    if (u > 1) {
        u = 1;
    }
    const float dx = x - ax - vx * u, dy = y - ay - vy * u;
    return fsqrt(dx * dx + dy * dy);
}
// (the shape of a chevron, once for each direction and size: two alpha masks, the dark edge and the light line; the
// blend of a mask is many times faster than the distances of each pixel)
#define CHEV_N 40
static uint8_t *s_chev[3][2][2];  // [down, left, right][1.05, 0.85][edge, line]
static const uint8_t *chev_mask(int dir, int big, int layer)
{
    if (!s_chev[dir][big][0]) {
        uint8_t *e = heap_caps_malloc(CHEV_N * CHEV_N, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        uint8_t *l = heap_caps_malloc(CHEV_N * CHEV_N, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!e || !l) {
            heap_caps_free(e);
            heap_caps_free(l);
            return NULL;
        }
        memset(e, 0, CHEV_N * CHEV_N);
        memset(l, 0, CHEV_N * CHEV_N);
        static const float D[3][2] = {{0, 1}, {-1, 0}, {1, 0}};
        const float ux = D[dir][0], uy = D[dir][1], k = big ? 1.05f : 0.85f, c0 = CHEV_N / 2.0f;
        const float px = -uy, py = ux;
        const float ax = c0 + px * -10 * k + ux * -4 * k, ay = c0 + py * -10 * k + uy * -4 * k;
        const float bx = c0 + ux * 6 * k, by = c0 + uy * 6 * k;
        const float qx = c0 + px * 10 * k + ux * -4 * k, qy = c0 + py * 10 * k + uy * -4 * k;
        for (int y = 0; y < CHEV_N; y++) {
            for (int x = 0; x < CHEV_N; x++) {
                const float d1 = seg_d((float)x, (float)y, ax, ay, bx, by),
                            d2 = seg_d((float)x, (float)y, bx, by, qx, qy);
                const float d = d1 < d2 ? d1 : d2;
                const float out = 4.6f * k - d, in = 2.4f * k - d;
                if (out <= -0.5f) {
                    continue;
                }
                if (in > -0.5f) {
                    e[y * CHEV_N + x] = 153;
                    l[y * CHEV_N + x] = (uint8_t)(255 * (in >= 0.5f ? 1 : in + 0.5f));
                } else {
                    e[y * CHEV_N + x] = (uint8_t)(153 * (out >= 0.5f ? 1 : out + 0.5f));
                }
            }
        }
        s_chev[dir][big][0] = e;
        s_chev[dir][big][1] = l;
    }
    return s_chev[dir][big][layer];
}
static void chev_free(void)
{
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 2; j++) {
            for (int k = 0; k < 2; k++) {
                heap_caps_free(s_chev[i][j][k]);
                s_chev[i][j][k] = NULL;
            }
        }
    }
}
static void chevron(float cx, float cy, float ux, float uy, float k, int alpha)
{
    const int dir = uy > 0.5f ? 0 : ux < 0 ? 1 : 2, big = k > 0.95f;
    const uint8_t *e = chev_mask(dir, big, 0), *l = chev_mask(dir, big, 1);
    if (!e || !l) {
        return;
    }
    const int x0 = (int)(cx + 0.5f) - CHEV_N / 2, y0 = (int)(cy + 0.5f) - CHEV_N / 2;
    for (int y = 0; y < CHEV_N; y++) {
        const int fy = y0 + y;
        if (fy < 0 || fy >= VH) {
            continue;
        }
        for (int x = 0; x < CHEV_N; x++) {
            const int a = e[y * CHEV_N + x];
            if (!a) {
                continue;
            }
            const int fx = x0 + x;
            if (fx < 0 || fx >= OW) {
                continue;
            }
            px_mix(fx, fy, 6, 10, 16, alpha * a / 255);
            const int b = l[y * CHEV_N + x];
            if (b) {
                px_mix(fx, fy, 214, 250, 255, alpha * b / 255);
            }
        }
    }
}
// a soft double chevron for each way out of the place (so the doorways, elevators and pathways are clear): over its door when the shot shows it (it points down at it), else at the left or the right edge (it
// points out, to the side of the way). An open way pulses; a closed way is faint and still. A tap on a sign walks the
// hero to its way out (s_sign of a3_game.inc: the signs of the last frame).
static void exit_signs(void)
{
    s_nsign = 0;
    if (!PL || s_bag || s_cut || s_go_exit >= 0 || s_gm != GM_PLAY) {
        return;
    }
    const shot_t *S = shot_now();
    if (!S) {
        return;
    }
    float sx[12], sy[12];
    int8_t side[12], st[12];
    int n = 0;
    // 1: the place of each sign: over its way out, or at the edge of its side (-1 left, 1 right) when the shot does not
    // show the way out
    for (int i = PL->e0; i < PL->e0 + PL->ne && n < 12; i++) {
        const a3_exit_t *e = &A3_EXIT[i];
        const int ps = path_state(e->to);
        if (ps < 0) {
            continue;
        }
        float ix, iy, z;
        const v3 c = V3(e->c[0], e->c[1] + 0.95f, e->c[2]);
        side[n] = 0;
        if (shot_proj(c, &ix, &iy, &z) && ix >= 0 && ix < S->w) {
            sx[n] = ix - s_vx;
            const float vy = iy - s_vy;
            sy[n] = vy < 22 ? 22 : vy > VH - 24 ? (float)(VH - 24) : vy;
            if (sx[n] < 24) {
                side[n] = -1;
            }
            if (sx[n] > OW - 24) {
                side[n] = 1;
            }
            if (sy[n] < 56 && (sx[n] < 60 || sx[n] > OW - 110)) {
                sy[n] = 56;  // (not under the buttons)
            }
        } else {
            // (behind the camera: at the edge of its side, after the other signs there, in the order of the ways out)
            side[n] = vdot(vsub(c, S->eye), S->R) < 0 ? -1 : 1;
            sx[n] = 0;
            sy[n] = (float)VH;
        }
        st[n] = (int8_t)ps;
        s_sign[n].e = (int16_t)i;
        n++;
    }
    // 2: the signs at each edge: spread evenly between the buttons and the bottom (in the order of their height)
    for (int sd = -1; sd <= 1; sd += 2) {
        int idx[12], m = 0;
        for (int k = 0; k < n; k++) {
            if (side[k] == sd) {
                idx[m++] = k;
            }
        }
        if (!m) {
            continue;
        }
        for (int i = 1; i < m; i++) {  // (sort by the height that they had)
            for (int j = i; j > 0 && (side[idx[j - 1]] && sy[idx[j - 1]] > sy[idx[j]]); j--) {
                const int t = idx[j];
                idx[j] = idx[j - 1];
                idx[j - 1] = t;
            }
        }
        const float y0 = 58, y1 = VH - 24;
        for (int i = 0; i < m; i++) {
            sx[idx[i]] = sd < 0 ? 24.0f : (float)(OW - 24);
            sy[idx[i]] = m == 1 ? VH * 0.55f : y0 + (y1 - y0) * i / (m - 1);
        }
    }
    // (signs over their doors that are too near each other: side by side)
    for (int k = 0; k < n; k++) {
        if (side[k]) {
            continue;
        }
        for (int q = 0, guard = 0; q < k && guard < 8; q++) {
            if (!side[q] && absf(sx[k] - sx[q]) < 36 && absf(sy[k] - sy[q]) < 36) {
                sx[k] = sx[q] + 40 <= OW - 64 ? sx[q] + 40 : sx[q] - 40;
                q = -1;
                guard++;
            }
        }
    }
    // 3: the drawing (an open way pulses; a closed way is faint and still); the signs of the frame for the taps
    for (int k = 0; k < n; k++) {
        const float x = sx[k], y = sy[k];
        const float ux = side[k] < 0 ? -1.0f : side[k] > 0 ? 1.0f : 0.0f, uy = side[k] ? 0.0f : 1.0f;
        s_sign[k].x = (int16_t)x;
        s_sign[k].y = (int16_t)y;
        if (st[k] == 1) {
            const float ph = fsin(s_rt * 3.2f + s_sign[k].e);
            const float bob = 3 + 3 * ph;
            const int a = (int)(190 + 55 * ph);
            ui_circle((int)x, (int)y, 22, rgb(120, 230, 255), 26 + (int)(12 * ph));
            chevron(x - ux * 6 + ux * bob, y - uy * 5 + uy * bob, ux, uy, 1.05f, a);
            chevron(x + ux * 7 + ux * bob, y + uy * 6 + uy * bob, ux, uy, 1.05f, a * 2 / 3);
        } else {
            chevron(x, y, ux, uy, 0.85f, 90);
        }
    }
    s_nsign = n;
}

// ---------------------------------------------------------------- the parts of a close-up that the board paints
static void part_glow(int k, uint16_t col, int a)
{
    const a3_part_t *p = &A3_PART[s_cpk[k]];
    const int cx = (p->x0 + p->x1) / 2, cy = (p->y0 + p->y1) / 2;
    const int r = ((p->x1 - p->x0) < (p->y1 - p->y0) ? (p->x1 - p->x0) : (p->y1 - p->y0)) / 2 + 4;
    ui_circle(cx, cy, r, col, a);
}
static void cu_draw(void)
{
    switch (s_cu_act) {
    case A_FDOOR: {
        const int d = cpart("display");
        if (d < 0) {
            break;
        }
        const a3_part_t *p = &A3_PART[s_cpk[d]];
        char b[12];
        snprintf(b, sizeof b, "%c %c %c %c", s_code[0] ? s_code[0] : '_', s_code[1] ? s_code[1] : '_',
                 s_code[2] ? s_code[2] : '_', s_code[3] ? s_code[3] : '_');
        mf_text_oc(&MF_N20, (p->x0 + p->x1) / 2, (p->y0 + p->y1) / 2 + 8, b,
                   s_err_t > 0 ? rgb(255, 90, 70) : rgb(110, 255, 160), rgb(10, 40, 20), 0, 2);
        break;
    }
    case A_BOOKS:
        // (a pulled book: a warm light on it and a bright frame round it)
        for (int k = 0; k < s_ncp; k++) {
            const a3_part_t *p = &A3_PART[s_cpk[k]];
            if (p->name[0] != 'b' || !s_pst[k]) {
                continue;
            }
            const int w = p->x1 - p->x0, h = p->y1 - p->y0;
            fb_tint(p->x0, p->y0, w, h, rgb(255, 214, 150), 70);
            fb_tint(p->x0 - 2, p->y0, 3, h, rgb(255, 236, 190), 230);
            fb_tint(p->x1 - 1, p->y0, 3, h, rgb(255, 236, 190), 230);
            fb_tint(p->x0 - 2, p->y0, w + 4, 3, rgb(255, 236, 190), 230);
            fb_tint(p->x0 - 2, p->y1 - 2, w + 4, 3, rgb(255, 236, 190), 230);
        }
        break;
    case A_STAGE: {
        const int k = cpart("lamp");
        const int r = pst("f0") * 127, g = pst("f1") * 127, b = pst("f2") * 127;
        if (k >= 0 && r + g + b > 0) {
            part_glow(k, rgb(r, g, b), 150);
            part_glow(k, rgb(r, g, b), 90);
        }
        break;
    }
    case A_SEEBMS: {
        static const uint16_t MCOL[4] = {0x7d1f, 0xfe8b, 0xfa26, 0xfd07};  // (RGB565: the colours of the modes)
        for (int m = 0; m < 4; m++) {
            char n[8];
            snprintf(n, sizeof n, "m%s", MODE_NAME[m]);
            const int k = cpart(n);
            if (k < 0) {
                continue;
            }
            const uint16_t c = (uint16_t)(MCOL[m] >> 8 | MCOL[m] << 8);
            if (m == T.mode) {
                part_glow(k, c, 80 + (int)(40 * fsin(s_rt * 3)));
            } else if (!mode_open(m)) {
                const a3_part_t *p = &A3_PART[s_cpk[k]];
                fb_dark(p->x0, p->y0, p->x1 - p->x0, p->y1 - p->y0, 3);
            }
        }
        const int sc = cpart("screen");
        if (sc >= 0) {
            const a3_part_t *p = &A3_PART[s_cpk[sc]];
            const uint16_t c = (uint16_t)(MCOL[T.mode] >> 8 | MCOL[T.mode] << 8);
            fb_tint(p->x0 + 2, p->y0 + 2, p->x1 - p->x0 - 4, p->y1 - p->y0 - 4, c, 90 + (int)(30 * fsin(s_rt * 2)));
        }
        if (s_reboot && s_solved_t > 0) {
            const float u = 1 - s_solved_t / 2.2f;
            fb_tint(0, 0, OW, VH, rgb(200, 255, 255), (int)(u * u * 255));
        }
        break;
    }
    default:
        break;
    }
    if (s_press_t > 0 && s_press_part >= 0) {
        part_glow(s_press_part, rgb(255, 255, 255), (int)(s_press_t * 240));
    }
    if (s_err_t > 0 && s_err_part >= 0) {
        part_glow(s_err_part, rgb(255, 40, 30), (int)(s_err_t * 300));
    }
    if (s_solved_t > 0 && !s_reboot) {
        ui_circle(OW / 2, VH / 2, (int)(120 * (1.1f - s_solved_t)), rgb(200, 250, 255), (int)(160 * s_solved_t));
    }
    // the clue button (bottom right) when the player saw the clue of this puzzle
    int dl[2];
    if (cu_clues(dl) && s_solved_t <= 0) {
        const int bx = OW - 30, by = VH - 30;
        ui_circle(bx, by, 22, rgb(10, 14, 20), 200);
        ui_ring(bx, by, 22, 2, rgb(64, 214, 230), 200 + (int)(55 * fsin(s_rt * 3)));
        if (s_btn[1].px) {
            spr_to_fb(&s_btn[1], bx - 24, by - 24);
        }
    }
    if (s_flash > 0) {
        fb_tint(0, 0, OW, VH, rgb(255, 255, 255), s_flash > 0.85f ? 255 : (int)(s_flash * 300));
    }
}
static bool cu_clue_hit(int x, int y)
{
    int dl[2];
    return cu_clues(dl) && x > OW - 60 && y > VH - 60;
}

// ---------------------------------------------------------------- the journal and the map (BEGINNER mode)
static int s_jpage, s_hint_lvl, s_map_sel = -1;
static int journal_pages(int *out)
{
    int n = 0;
    for (int i = 0; i < AH_NDOC; i++) {
        if (is_done(AH_DOCS[i].act)) {
            out[n++] = i;
        }
    }
    return n;
}
static int s_jdoc = -1;

// the hints of BEGINNER mode: the hand-written texts (a3_hints.inc) and the shared engine (libs/advhint)
#include "a3_hints.inc"
#define HN_ACT(a)      (&AH_ACTS[a])
#define HN_AMASK(A)    ((A)->mmask)
#define HN_NACT        AH_NACT
#define HN_NITEM       AH_NITEM
#define HN_NFACT       AH_NFACT
#define HN_NPLACE      AH_NPLACE
#define HN_FACTBIT(f)  AH_BIT_FACT(f)
#define HN_PLACE(p)    AH_PLACE_NAME[p][s_lang]
#define HN_ITEM(i)     AH_ITEM_NAME[i][s_lang]
#define HN_MODE_OK(m)  mode_ok(m)
#define HN_HAS_WAY     1
#define HN_PATH(i)     (&AH_PATHS[i])
#define HN_NPATH       AH_NPATH
#define HN_PMASK(P)    ((P)->mmask)
#define HN_CLUE_BIT(b) bit64(AH_CLUE_MASK, b)
#include "advhint/advhint.inc"

static void draw_journal(void)
{
    int pg[AH_NDOC];
    const int n = journal_pages(pg);
    const int total = n + 1;  // (the FIRST page: the hint)
    if (s_jpage >= total) {
        s_jpage = total - 1;
    }
    int hi = 0, hn = 0;
    if (s_jpage > 0) {
        const int d = pg[s_jpage - 1];
        if (s_jdoc != d) {
            if (!s_doc) {
                s_doc = heap_caps_malloc(640 * DOC_H * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
            }
            if (s_doc && doc_load(AH_DOCS[d].file[s_lang], s_doc)) {
                s_jdoc = d;
            }
        }
        if (s_doc && s_jdoc >= 0) {
            for (int y = 0; y < VH; y++) {
                memcpy(g_fb + y * OW, s_doc + (y + DOC_Y0) * 640 + (640 - OW) / 2, (size_t)OW * 2);
            }
        } else {
            gfx_fill(rgb(16, 20, 28));
        }
    } else {
        gfx_fill(rgb(16, 20, 28));
        char h[640];
        hint_text(s_hint_lvl, h, sizeof h, TR("HELIX is awake. Go out to the plaza.", "HELIX ער. צאו לרחבה."), &hi,
                  &hn);
        char t[40];
        if (hn > 1) {
            snprintf(t, sizeof t, "%s %d/%d", TR("A HINT", "רמז"), hi, hn);
        } else {
            snprintf(t, sizeof t, "%s", TR("A HINT", "רמז"));
        }
        ui_text_c(&KF_NAME, OW / 2, 30, t, rgb(110, 230, 240));
        hint_draw(h, OW / 2, 58, VH - 46, OW - 92, rgb(230, 236, 240), hi < hn);
    }
    char b[64];
    snprintf(b, sizeof b, "%d / %d", s_jpage + 1, total);
    fb_dark(0, VH - 22, OW, 22, 3);
    ui_text_c(&KF_LABEL, OW / 2, VH - 6, b, rgb(200, 220, 230));
    ui_circle(22, VH / 2, 16, rgb(14, 16, 22), 180);
    ui_text_c(&KF_NAME, 22, VH / 2 + 7, "<", rgb(110, 230, 240));
    ui_circle(OW - 22, VH / 2, 16, rgb(14, 16, 22), 180);
    ui_text_c(&KF_NAME, OW - 22, VH / 2 + 7, ">", rgb(110, 230, 240));
    ui_circle(OW - 26, 24, 18, rgb(14, 16, 22), 200);
    ui_text_c(&KF_LABEL, OW - 26, 29, "X", rgb(110, 230, 240));
}
static void journal_tap(int x, int y)
{
    int pg[AH_NDOC];
    const int total = journal_pages(pg) + 1;
    if (x > OW - 56 && y < 50) {
        s_gm = GM_PLAY;
        s_jdoc = -1;
        return;
    }
    if (x < OW / 4) {
        if (s_jpage > 0) {
            s_jpage--;
        }
        s_hint_lvl = 0;
    } else if (x > OW * 3 / 4) {
        if (s_jpage < total - 1) {
            s_jpage++;
        }
        s_hint_lvl = 0;
    } else if (s_jpage == 0 && s_hint_lvl < 4) {
        s_hint_lvl++;  // (the hint page: the next part of the hint)
    }
    tone(500, 600, 30, 8, W_TRI);
}
// the map: the floors of the tower from the roof to the basements (the places of AFTER HOURS)
static const int16_t MAP_X[AH_NPLACE] = {160,  300, 440,  240, 360, 580, 40,  480, 620, 760, 900, 900, 480, 340, 620,
                                         1000, 860, 1000, 480, 340, 620, 480, 340, 200, 620, 480, 340, 620, 200};
static const int16_t MAP_Y[AH_NPLACE] = {260, 260, 260, 350, 350, 260, 260, 350, 350, 350, 300, 400, 160, 160, 160,
                                         230, 60,  60,  470, 470, 470, 560, 560, 560, 560, 650, 650, 650, 470};
static void map_xy(int p, int *x, int *y)
{
    *x = 20 + MAP_X[p] * (OW - 40) / 1040;
    *y = 14 + MAP_Y[p] * (VH - 34) / 680;
}
static void draw_map(void)
{
    gfx_fill(rgb(12, 18, 28));
    for (int y = 0; y < VH; y += 12) {
        gfx_fill_rect(0, y, OW, 1, rgb(16, 26, 40));
    }
    for (int x = 0; x < OW; x += 12) {
        gfx_fill_rect(x, 0, 1, VH, rgb(16, 26, 40));
    }
    const uint32_t can = reachable_now();
    for (int i = 0; i < AH_NPATH; i++) {
        const ah_path_t *p = &AH_PATHS[i];
        if (!(T.seen >> p->a & 1) || !(T.seen >> p->b & 1)) {
            continue;
        }
        int x0, y0, x1, y1;
        map_xy(p->a, &x0, &y0);
        map_xy(p->b, &x1, &y1);
        const int n = abs(x1 - x0) + abs(y1 - y0);
        for (int k = 0; k <= n; k += 2) {
            gfx_fill_rect(x0 + (x1 - x0) * k / (n ? n : 1), y0 + (y1 - y0) * k / (n ? n : 1), 1, 1, rgb(60, 140, 160));
        }
    }
    for (int p = 0; p < AH_NPLACE; p++) {
        if (!(T.seen >> p & 1)) {
            continue;
        }
        int x, y;
        map_xy(p, &x, &y);
        const bool here = p == T.pos, go = can >> p & 1;
        if (p == s_map_sel) {
            ui_circle(x, y, 10, rgb(110, 230, 240), 255);
        }
        ui_circle(x, y, here ? 7 : 5, here ? rgb(255, 120, 80) : go ? rgb(150, 230, 240) : rgb(70, 90, 100), 255);
    }
    const int p = s_map_sel >= 0 ? s_map_sel : T.pos;
    const bool go = (can >> p & 1) && p != T.pos;
    char b[96];
    snprintf(b, sizeof b, "%s%s", AH_PLACE_NAME[p][s_lang],
             p == T.pos ? TR(" (HERE)", " (כאן)")
             : go       ? TR(": TAP AGAIN", ": הקישו שוב")
                        : TR(": NOT OPEN NOW", ": סגור עכשיו"));
    fb_dark(0, VH - 24, OW, 24, 4);
    ui_text_c(&KF_LABEL, OW / 2, VH - 7, b, go ? rgb(150, 240, 250) : rgb(180, 190, 200));
    ui_circle(OW - 26, 24, 18, rgb(30, 40, 54), 255);
    ui_text_c(&KF_LABEL, OW - 26, 29, "X", rgb(110, 230, 240));
}
static int s_map_to = -1;
static void map_go(void)
{
    // (in the black: the place of the map, in at the way from the place before it on the way there)
    const int from = T.pos, to = s_map_to;
    uint8_t way[AH_NPLACE];
    const int n = way_to(to, way, AH_NPLACE, true);
    T.pos = (uint8_t)to;
    T.seen |= 1u << T.pos;
    s_from = n >= 2 ? way[n - 2] : from;
    s_map_to = -1;
    enter_done();
}
static void map_tap(int x, int y)
{
    if (x > OW - 56 && y < 50) {
        s_gm = GM_PLAY;
        s_map_sel = -1;
        return;
    }
    const uint32_t can = reachable_now();
    int best = -1, bd = 22 * 22;
    for (int p = 0; p < AH_NPLACE; p++) {
        if (!(T.seen >> p & 1)) {
            continue;
        }
        int px, py;
        map_xy(p, &px, &py);
        const int d = (px - x) * (px - x) + (py - y) * (py - y);
        if (d < bd) {
            bd = d;
            best = p;
        }
    }
    if (best < 0) {
        return;
    }
    if (best == s_map_sel && best != T.pos && (can >> best & 1) && A3_PLACE[best]) {
        s_gm = GM_PLAY;
        s_map_sel = -1;
        s_map_to = best;
        cut_to(-1, map_go, 3.0f);
        return;
    }
    s_map_sel = best;
    tone(600, 700, 30, 8, W_TRI);
}

// ---------------------------------------------------------------- the title and the end
static bool s_has;
static int s_title_dn = -1;
static float s_new_t;
static void title_btn(int i, int *x, int *y)
{
    *y = VH - 34;
    *x = s_has ? OW / 2 + (i ? 1 : -1) * 70 : OW / 2;
}
static void draw_title_ui(void)
{
    mf_text_oc(&MF_N34, OW / 2, 46, "AFTER HOURS", rgb(240, 236, 255), rgb(30, 30, 60), 3, 4);
    mf_text_oc(&MF_N20, OW / 2, 76, "IN 3D", rgb(90, 230, 230), rgb(20, 40, 60), 2, 3);
    for (int i = 0; i < 2; i++) {
        if (i == 0 && !s_has) {
            continue;
        }
        int x, y;
        title_btn(i, &x, &y);
        const bool armed = i == 1 && s_title_dn == 1;
        ui_circle(x, y, 26, armed ? rgb(200, 90, 60) : rgb(10, 16, 24), 220);
        ui_ring(x, y, 26, 2, rgb(64, 214, 230), 150 + (int)(100 * fsin(s_rt * 3)));
        ui_text_c(&KF_LABEL, x, y + 5,
                  i == 0 || !s_has ? TR("PLAY", "שחק")
                  : armed          ? TR("AGAIN?", "שוב?")
                                   : TR("NEW", "חדש"),
                  rgb(220, 250, 255));
    }
}
static void draw_end_ui(void)
{
    if (s_gm_t > 2.0f) {
        fb_dark(0, 0, OW, 46, 2);
        text_wrap(&KF_TEXT, OW / 2, 20, OW - 40,
                  TR("HELIX wakes up. The doors open, and the morning comes in.",
                     "HELIX מתעורר. הדלתות נפתחות, והבוקר נכנס."),
                  rgb(230, 250, 255), 20);
    }
    if (s_gm_t > 3.5f) {
        fb_dark(0, VH - 34, OW, 34, 3);
        ui_text_c(&KF_TITLE, OW / 2, VH - 8, TR("THE END", "הסוף"), rgb(170, 245, 255));
    }
}
static void draw_nodata(void)
{
    gfx_fill(rgb(10, 14, 20));
    text_wrap(&KF_TEXT, OW / 2, VH / 2 - 10, OW - 40,
              TR("The pictures of the game are not on the SD card (the data pack of the game in /sdcard/ah3d).",
                 "תמונות המשחק אינן בכרטיס הזיכרון (חבילת הנתונים של המשחק ב-/sdcard/ah3d)."),
              rgb(170, 230, 240), 20);
}
