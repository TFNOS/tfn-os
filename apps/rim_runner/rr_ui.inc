// RIM RUNNER: the screens (the title with the level choice, the play with its camera and HUD, the cards of a clear,
// a fail and the end), the input and the effects of the events of the play.
enum {
    M_TITLE,
    M_PLAY,
    M_CLEAR,
    M_FAIL,
    M_END
};
static int s_mode;
static float s_mt;  // the time in the mode
static int s_pick;  // the level of the title
static int64_t s_last;
static float s_acc;     // the steps of the play that are left
static float s_ready;   // the still start of a level (s)
static float s_settle;  // the tilt takes its zero again in each frame while > 0
static float s_shake, s_bump;
static float s_cam_ang, s_cam_zoom = 1, s_cam_fx, s_cam_fy;
static float s_cam_from, s_cam_to;  // the turn of the view in a flight
static bool s_was_fly;
static int s_streak;  // the gems one after the other (the pitch of the sound)
static float s_streak_t;
static int s_new_stars;  // the stars of the clear card
static bool s_new_best;
static bool s_wheel_dn;  // the push of the Watcher wheel
static bool s_finger;    // a finger of the person is down in the play
static float s_open_t;   // the opening tune plays
static int64_t s_dt[8];  // (the cost of the parts of a frame: dbg_line)

static bool ui_in_level(void)
{
    return s_mode != M_TITLE && s_mode != M_END;
}
static void ui_tilt_zero(void)
{
    if (imu_ok()) {
        imu_set_level();
    }
    s_settle = 1.2f;
}
static void ui_music(void)
{
    if (!s_music) {
        return;
    }
    if (s_mode == M_TITLE || s_mode == M_END) {
        music_play(RRM_TITLE, true);
    } else if (s_mode == M_PLAY) {
        music_play(RRM_W0 + LEVELS[s_lv].world, true);
    }
}
static void ui_opening(void)
{
    static const tune_note_t OPEN[] = {
            JN(0, 110, J_E5, W_TRI, 30),
            JN(110, 110, J_B5, W_TRI, 30),
            JN(220, 110, J_E6, W_TRI, 32),
            JN(330, 560, J_G6, JHOLD(W_TRI), 28),
            JN(0, 330, J_E3, W_SINE, 50),
            JN(330, 620, J_B3, JHOLD(W_SINE), 44),
            JN(330, 620, J_E4, JHOLD(W_SQUARE), 12),
    };
    JPLAY(OPEN);
    s_open_t = 1.0f;
}

// ---------------------------------------------------------------- the modes
static void cam_snap(void)
{
    s_cam_ang = s_turn_view ? W.a + (W.surf == S_HUB ? PI_F : 0) : 0;
    s_cam_zoom = 1;
    s_cam_fx = s_wcx[W.wh];
    s_cam_fy = s_wcy[W.wh];
}
static void ui_title(int lv)
{
    s_mode = M_TITLE;
    s_mt = 0;
    s_pick = lv < 0 ? 0 : lv >= s_unlocked ? s_unlocked - 1 : lv;
    level_load(s_pick);
    P_ = &PAL[LEVELS[s_pick].world];
    bot_reset(true);
    clear_parts();
    cam_snap();
    s_ready = 0;
    s_finger = false;
    view_full();
    ui_music();
}
static void ui_start_level(int lv)
{
    level_load(lv);
    P_ = &PAL[LEVELS[lv].world];
    s_mode = M_PLAY;
    s_mt = 0;
    s_acc = 0;
    s_ready = 1.1f;
    s_streak = 0;
    s_finger = false;
    bot_reset(false);
    clear_parts();
    cam_snap();
    ui_tilt_zero();
    view_full();
    ui_music();
}
static void ui_enter(int64_t now)
{
    s_last = now;
    s_now = 0;
    s_mode = M_TITLE;
    ui_opening();
    ui_title(s_unlocked - 1);
}

// ---------------------------------------------------------------- the effects of the events
static void hero_world(float *x, float *y)
{
    float hx, hy;
    hero_local(&hx, &hy);
    *x = s_wcx[W.wh] + hx;
    *y = s_wcy[W.wh] + hy;
}
static void feet_world(float *x, float *y)
{
    float r = surf_r(W.surf);
    wpos(W.wh, r, W.a, x, y);
}
static void events(uint32_t ev)
{
    float hx, hy, fx, fy;
    hero_world(&hx, &hy);
    feet_world(&fx, &fy);
    uint16_t dust = pc(P_->rim, 200);
    if (ev & EV_HOP) {
        sfx(FX_HOP, 55, frange(0.95f, 1.08f));
        burst(fx, fy, 5, 50, 0.35f, 2.2f, dust);
    }
    if (ev & EV_CHARGE) {
        sfx(FX_CHARGE, 45, 1.0f);
    }
    if (ev & EV_LAUNCH) {
        sfx(FX_LAUNCH, 70, 1.0f);
        burst(hx, hy, 12, 110, 0.5f, 2.6f, pc(P_->acc, 256));
        s_bump = -0.05f;
    }
    if (ev & EV_LAND) {
        if (s_was_fly) {
            sfx(FX_LAND, 75, 1.0f);
            burst(fx, fy, 16, 120, 0.55f, 2.6f, dust);
            s_shake = fmx(s_shake, 2.5f);
            s_bump = 0.035f;
        } else {
            sfx(FX_LAND, 25, 1.35f);
            burst(fx, fy, 4, 40, 0.3f, 2, dust);
        }
    }
    if (ev & EV_GEM) {
        s_streak = s_streak_t > 0 ? s_streak + 1 : 0;
        s_streak_t = 1.4f;
        sfx(FX_GEM, 65, 1.0f + 0.06f * (s_streak > 8 ? 8 : s_streak));
        burst(hx, hy, 14, 130, 0.6f, 2.4f, pc(P_->gem, 256));
    }
    if (ev & EV_OPEN) {
        sfx(FX_OPEN, 80, 1.0f);
        for (int i = 0; i < s_nf; i++) {
            if (F[i].type == T_GATE) {
                float gx, gy;
                wpos(F[i].wheel, surf_r(F[i].surf), F[i].a, &gx, &gy);
                burst(gx, gy, 24, 160, 0.9f, 3, rgb(255, 225, 140));
            }
        }
    }
    if (ev & EV_HIT) {
        sfx(FX_HIT, 85, 1.0f);
        s_shake = 9;
        burst(hx, hy, 18, 170, 0.5f, 2.4f, rgb(255, 80, 80));
    }
    if (ev & EV_FALL) {
        sfx(FX_FALL, 75, 1.0f);
    }
    if (ev & EV_RESPAWN) {
        burst(hx, hy, 16, 100, 0.6f, 2.4f, pc(P_->rim, 256));
    }
    if (ev & (EV_FLIP | EV_HUB)) {
        sfx(FX_FLIP, 60, ev & EV_HUB ? 0.85f : 1.0f);
    }
    if (ev & EV_WIN) {
        sfx(FX_WIN, 75, 1.0f);
        burst(hx, hy, 26, 180, 0.8f, 3, pc(P_->acc, 256));
    }
}

// ---------------------------------------------------------------- the camera
static void camera_update(float dt)
{
    float tgt = 0, zt = 1.0f;
    float fx = s_wcx[W.wh], fy = s_wcy[W.wh];
    if (W.fly) {
        float u = smooth01(W.ft / W.fT);
        if (!s_was_fly) {
            s_cam_from = s_cam_ang;
            s_cam_to = W.to_a + (W.to_surf == S_HUB ? PI_F : 0);
        }
        tgt = s_cam_from + wrapf(s_cam_to - s_cam_from) * u;
        zt *= 1 + 0.10f * fsin(u * PI_F);  // (the hero grows a little in a big jump)
        if (W.via_win || W.to_w != W.wh) {
            fx = s_wcx[W.to_w];
            fy = s_wcy[W.to_w];
        }
    } else {
        tgt = W.a + (W.surf == S_HUB ? PI_F : 0);
    }
    if (!s_turn_view) {
        tgt = 0;
    }
    if (W.charge) {
        zt *= 1.10f;
        float hx, hy;
        hero_world(&hx, &hy);
        fx += (hx - fx) * 0.10f;
        fy += (hy - fy) * 0.10f;
    }
    float k = fmn(1, (W.fly ? 9.0f : 5.0f) * dt);
    s_cam_ang += wrapf(tgt - s_cam_ang) * k;
    s_cam_ang = wrapf(s_cam_ang);
    s_cam_zoom += (zt + s_bump - s_cam_zoom) * fmn(1, 6 * dt);
    s_bump *= fmx(0, 1 - 6 * dt);
    float kf = fmn(1, 3.0f * dt);
    s_cam_fx += (fx - s_cam_fx) * kf;
    s_cam_fy += (fy - s_cam_fy) * kf;
    cam_set(s_cam_ang, s_cam_zoom, s_cam_fx, s_cam_fy);
    if (s_shake > 0.2f) {
        V.shx = frange(-s_shake, s_shake);
        V.shy = frange(-s_shake, s_shake);
        s_shake *= fmx(0, 1 - 9 * dt);
    } else {
        V.shx = V.shy = 0;
        s_shake = 0;
    }
}

// ---------------------------------------------------------------- the update
static void tilt_read(void)
{
    if (s_settle > 0) {
        if (imu_ok()) {
            imu_set_level();
        }
        W.speed_k = 1;
        return;
    }
    if (!s_tilt_on || !imu_ok()) {
        W.speed_k = 1;
        return;
    }
    float tx, ty;
    imu_tilt_logical(&tx, &ty);
    float d = absf(tx) - 0.03f;  // (about 1.7 degrees of dead zone)
    d = d > 0 ? (tx > 0 ? d : -d) : 0;
    float want = 1 + clampf(d * 2.4f, -0.35f, 0.45f);
    W.speed_k += (want - W.speed_k) * 0.15f;
}
static void finger_down(void)
{
    if (s_mode == M_PLAY && s_ready <= 0) {
        play_press();
    }
}
static void finger_up(void)
{
    if (s_mode == M_PLAY) {
        play_release();
    }
}
static void play_update(float dt)
{
    if (s_ready > 0) {
        s_ready -= dt;
        return;
    }
    if (s_auto) {
        int a = bot_frame();
        if (a == 1) {
            finger_down();
        } else if (a == 2) {
            finger_up();
        }
    }
    s_acc += dt;
    int n = 0;
    while (s_acc >= STEP - 1e-4f && n < 14) {
        s_was_fly = W.fly;
        play_step();
        s_acc -= STEP;
        n++;
        if (W.ev) {
            events(W.ev);
            W.ev = 0;
        }
        if (W.fly) {
            s_was_fly = true;
        }
    }
    if (s_acc > STEP) {
        s_acc = 0;
    }
    s_run_ph += dt * s_speed * W.speed_k * (W.charge ? HOLD_SLOW : 1) * 0.11f;
    s_streak_t -= dt;
    if (W.fly && !s_sim) {  // the trail of the jump
        float hx, hy;
        hero_world(&hx, &hy);
        part_add(hx, hy, 0, 0, 0.45f, 3.4f, pc(P_->acc, 256));
        part_add(hx + frange(-4, 4), hy + frange(-4, 4), 0, 0, 0.3f, 2.2f, rgb(255, 255, 255));
    }
}
static void stars_save(void)
{
    s_new_stars = level_stars();
    s_new_best = s_new_stars > s_stars[s_lv];
    if (s_new_best) {
        s_stars[s_lv] = (uint8_t)s_new_stars;
    }
    if (s_lv + 2 > s_unlocked) {
        s_unlocked = s_lv + 2 > NLEV ? NLEV : s_lv + 2;
    }
    save_progress();
}
static void title_update(float dt)
{
    s_ready = 0;
    int a = bot_frame();
    if (a == 1) {
        play_press();
    } else if (a == 2) {
        play_release();
    }
    s_acc += dt;
    int n = 0;
    while (s_acc >= STEP - 1e-4f && n < 14) {
        s_was_fly = W.fly;
        bool sim0 = s_sim;
        s_sim = true;  // (the demo makes no sound)
        play_step();
        s_sim = sim0;
        W.ev = 0;
        s_acc -= STEP;
        n++;
    }
    s_run_ph += dt * s_speed * 0.11f;
    if (W.state != PS_RUN || W.t > 40) {
        level_load(s_pick);
        bot_reset(true);
        cam_snap();
    }
}
static void ui_update2(int64_t now);
static void ui_update(int64_t now)
{
    int64_t t = esp_timer_get_time();
    ui_update2(now);
    if (s_dbg) {
        s_dt[1] += esp_timer_get_time() - t;
    }
}
static void ui_update2(int64_t now)
{
    float dt = (now - s_last) / 1000.0f;
    s_last = now;
    dt = clampf(dt, 0, 0.1f);
    s_now += dt;
    s_mt += dt;
    midi_bg_service();
    if (s_open_t > 0) {
        s_open_t -= dt;
    }
    if (s_jingle_t > 0) {
        s_jingle_t -= dt;
        if (s_jingle_t <= 0) {
            s_music_track = -1;
            midi_bg_stop(200);
        }
    }
    if (s_settle > 0) {
        s_settle -= dt;
    }
#if BOARD_WHEEL
    bool wd = input_wheel_down();
    if (wd != s_wheel_dn) {
        s_wheel_dn = wd;
        if (wd) {
            finger_down();
        } else {
            finger_up();
        }
    }
    int steps = input_wheel();
    if (s_mode == M_TITLE && steps) {
        ui_title(s_pick + (steps > 0 ? 1 : -1));
    }
#endif
    if (s_mode == M_PLAY) {
        tilt_read();
        play_update(dt);
        if (W.state == PS_CLEAR) {
            stars_save();
            s_mode = M_CLEAR;
            s_mt = 0;
            music_play(RRM_CLEAR, false);
        } else if (W.state == PS_FAIL) {
            s_mode = M_FAIL;
            s_mt = 0;
            music_play(RRM_FAIL, false);
        }
    } else if (s_mode == M_TITLE) {
        title_update(dt);
    } else if (s_mode == M_CLEAR && s_mt < 1.6f) {
        s_run_ph += dt * s_speed * 0.05f;
    }
    if (s_mode == M_CLEAR) {
        static int shown;
        int k = (int)((s_mt - 0.5f) / 0.35f) + 1;
        if (s_mt < 0.1f) {
            shown = 0;
        }
        if (k > shown && k <= s_new_stars) {
            shown = k;
            sfx(FX_STAR, 70, 0.9f + 0.12f * k);
        }
    }
    camera_update(dt);
    parts_step(dt);
}

// ---------------------------------------------------------------- the title layout
typedef struct {
    float cx, cy, rx, ry;  // the wheel on the screen
    int title_y, card_y, play_y, pill_w, pill_h;
    const kfont_t *ft, *fc;
} tlay_t;
static void title_lay(tlay_t *T)
{
    T->cx = V.cx;
    T->cy = V.cy;
    T->rx = RIM * V.s0 * V.kx;
    T->ry = RIM * V.s0 * V.ky;
    if (V.ellipse) {
        T->title_y = (int)(T->cy - 22);
        T->card_y = (int)(T->cy + 14);
        T->play_y = (int)(T->cy + 50);
        T->pill_w = 150;
        T->pill_h = 40;
        T->fc = &KF_TEXT;
    } else {
        T->title_y = (int)(T->cy - 0.36f * T->ry);
        T->card_y = (int)(T->cy + 0.06f * T->ry);
        T->play_y = (int)(T->cy + 0.56f * T->ry);
        T->pill_w = (int)(T->rx * 0.86f);
        T->pill_h = (int)(T->ry * 0.32f);
        T->fc = T->rx > 150 ? &KF_NAME : &KF_TEXT;
    }
    T->ft = &KF_TITLE;
}
// ---------------------------------------------------------------- the input
static void title_tap(int x, int y)
{
    tlay_t T;
    title_lay(&T);
    bool in_pill = absf(x - T.cx) < T.pill_w * 0.6f && absf(y - T.play_y) < T.pill_h * 0.9f;
    if (!in_pill && x < T.cx - T.rx * 0.32f) {
        if (s_pick > 0) {
            sfx(FX_CLICK, 50, 1.0f);
            ui_title(s_pick - 1);
        }
    } else if (!in_pill && x > T.cx + T.rx * 0.32f) {
        if (s_pick + 1 < s_unlocked) {
            sfx(FX_CLICK, 50, 1.1f);
            ui_title(s_pick + 1);
        }
    } else {
        sfx(FX_CLICK, 60, 1.2f);
        ui_start_level(s_pick);
    }
}
static void ui_input(const input_event_t *ev)
{
    if (s_mode == M_PLAY) {
        if (ev->kind == IN_DOWN) {
            s_finger = true;
            finger_down();
        } else if (ev->kind == IN_UP) {
            s_finger = false;
            finger_up();
        }
        return;
    }
    if (ev->kind != IN_TAP) {
        return;
    }
    if (s_mode == M_TITLE) {
        if (s_mt > 0.3f) {
            title_tap(ev->x, ev->y);
        }
    } else if (s_mode == M_CLEAR && s_mt > 1.2f) {
        if (s_lv + 1 >= NLEV) {
            s_mode = M_END;
            s_mt = 0;
            ui_music();
        } else {
            ui_start_level(s_lv + 1);
        }
    } else if (s_mode == M_FAIL && s_mt > 0.8f) {
        ui_start_level(s_lv);
    } else if (s_mode == M_END && s_mt > 1.0f) {
        ui_title(NLEV - 1);
    }
}

// ---------------------------------------------------------------- the drawing of the UI
static void star_shape(float x, float y, float r, uint16_t c, int a)
{
    float p[20];
    for (int k = 0; k < 10; k++) {
        float an = k * (PI_F / 5) + PI_F, rr = (k & 1) ? r * 0.45f : r;
        p[2 * k] = x + rr * fsin(an);
        p[2 * k + 1] = y + rr * fcos(an);
    }
    d_poly(p, 10, c, a);  // (a star is not convex)
}
static void stars_row(float cx, float cy, float r, int n, int lit)
{
    for (int k = 0; k < n; k++) {
        float x = cx + (k - (n - 1) * 0.5f) * r * 2.6f;
        if (k < lit) {
            d_glow(x, cy, r * 2.2f, rgb(255, 200, 80), 110);
            star_shape(x, cy, r, rgb(255, 222, 110), 256);
        } else {
            star_shape(x, cy, r, rgb(70, 74, 92), 256);
        }
    }
}
static const char *tx(int k)
{
    static const char *const T[][2] = {
            {"RIM RUNNER", "רץ השפה"}, {"PLAY", "שחקו"},
            {"CLEAR!", "עברתם!"},      {"TAP TO GO ON", "הקישו להמשך"},
            {"TRY AGAIN", "נסו שוב"},  {"ALL WHEELS!", "כל הגלגלים!"},
            {"LEVEL", "שלב"},          {"NEW BEST", "שיא חדש"},
    };
    return T[k][s_he ? 1 : 0];
}
// a dark soft plate under a text (the play goes on behind it)
static void plate(int cx, int cy, int w, int h, int a)
{
    (void)a;  // (black over the black space: written, not mixed; the copy is fast)
    d_rrect(cx - w / 2, cy - h / 2, w, h, h / 2 > 24 ? 24 : h / 2, rgb(0, 0, 0), 256);
}
static void chevron(float x, float y, float s, int dir, uint16_t c, int a)
{
    d_line(x - dir * s * 0.4f, y - s, x + dir * s * 0.4f, y, s * 0.32f, c, a);
    d_line(x + dir * s * 0.4f, y, x - dir * s * 0.4f, y + s, s * 0.32f, c, a);
}
static void title_draw(void)
{
    tlay_t T;
    title_lay(&T);
    char line[48];
    const ldef_t *L = &LEVELS[s_pick];
    // the progress: a dot for each level round the inside of the rim
    if (!V.ellipse) {
        for (int i = 0; i < NLEV; i++) {
            float a = PI_F + (i - (NLEV - 1) * 0.5f) * (TWO_PI / 30), r = T.rx - 20 * V.os0;
            float x = T.cx + r * fsin(a), y = T.cy + r * fcos(a) * (T.ry / T.rx);
            uint16_t c = pc(PAL[LEVELS[i].world].rim, i < s_unlocked ? 256 : 70);
            d_disc(x, y, (i == s_pick ? 4.5f : 2.6f) * V.os0, c, 256);
            if (s_stars[i] == 3) {
                d_glow(x, y, 9 * V.os0, c, 90);
            }
        }
    }
    int tw = ui_text_w(T.ft, tx(0));
    plate((int)T.cx, T.title_y - T.ft->asc / 2 + 2, tw + 40, T.ft->asc + 22, 170);
    d_text(T.ft, (int)T.cx, T.title_y, tx(0), pc(P_->rim, 256));
    // the level card
    if (s_he) {  // (the line goes from the left: the Hebrew parts in the opposite order)
        snprintf(line, sizeof line, "%s  %d %s", L->name[1], s_pick + 1, tx(6));
    } else {
        snprintf(line, sizeof line, "%s %d  %s", tx(6), s_pick + 1, L->name[0]);
    }
    int lw = ui_text_w(T.fc, line);
    plate((int)T.cx, T.card_y - T.fc->asc / 2 + 4, lw + 30, T.fc->asc + 34, 160);
    d_text(T.fc, (int)T.cx, T.card_y, line, rgb(255, 255, 255));
    stars_row(T.cx, T.card_y + T.fc->asc * 0.55f + 4, 5.5f * (V.ellipse ? 1 : V.os0 * 1.1f), 3, s_stars[s_pick]);
    // the keys: the levels before and after, PLAY
    float as = V.ellipse ? 14 : 16 * V.os0;
    if (s_pick > 0) {
        chevron(T.cx - T.rx * 0.72f, T.card_y - 4, as, -1, rgb(255, 255, 255), 220);
    }
    if (s_pick + 1 < s_unlocked) {
        chevron(T.cx + T.rx * 0.72f, T.card_y - 4, as, 1, rgb(255, 255, 255), 220);
    }
    float pl = 0.5f + 0.5f * fsin(s_now * 3);
    d_glow(T.cx, T.play_y, T.pill_h * 1.1f, pc(P_->rim, 256), (int)(40 + 40 * pl));
    d_rrect((int)T.cx - T.pill_w / 2, T.play_y - T.pill_h / 2, T.pill_w, T.pill_h, T.pill_h / 2, pc(P_->rim, 230), 256);
    const kfont_t *pf = T.pill_h > 50 ? &KF_TITLE : &KF_BIG;
    d_text(pf, (int)T.cx, T.play_y + pf->asc / 2 - 2, tx(1), rgb(10, 14, 24));
}
static void hud_hearts(float x, float y, float s)
{
    for (int k = 0; k < HEARTS; k++) {
        float hx = x + (k - 1) * s * 2.6f;
        uint16_t c = k < W.hearts ? rgb(255, 90, 120) : rgb(60, 50, 70);
        d_disc(hx - s * 0.45f, y - s * 0.2f, s * 0.55f, c, 256);
        d_disc(hx + s * 0.45f, y - s * 0.2f, s * 0.55f, c, 256);
        float p[6] = {hx - s * 0.98f, y, hx + s * 0.98f, y, hx, y + s * 1.05f};
        d_convex(p, 3, c, 256);
    }
}
static void hud_draw(void)
{
    char line[16];
    snprintf(line, sizeof line, "%d/%d", W.gems < s_need ? W.gems : s_need, s_need);  // (more gems: the stars)
    uint16_t gc = W.open ? rgb(255, 230, 140) : pc(P_->gem, 256);
    if (V.hud == 0) {  // the middle of the wheel (inside the ring or the hub)
        float x = V.cx, y = V.cy, k = V.os0;
        if (s_nwheel > 1) {  // (two wheels: the middle of the screen moves; the HUD stays at the bottom)
            y = V.cy + RIM * V.s0 * 0.86f;
        }
        const mfont_t *f = k > 0.8f ? &MF_N28 : &MF_N20;
        d_num(f, (int)x, (int)(y + f->asc * 0.3f), line, gc, W.open ? 230 : 150);
        hud_hearts(x, y + f->asc * 0.3f + 16 * k, 6.5f * k);
    } else if (V.hud == 1) {  // the 320 x 240 frame: the sides
        d_num(&MF_N24, (int)(gfx_w - (gfx_w - gfx_h) / 4), gfx_h / 2 + 8, line, gc, 240);
        hud_hearts((gfx_w - gfx_h) / 4.0f, gfx_h / 2.0f, 5.5f);
    } else {  // the 3.49: the ends of the bar
        d_num(&MF_N20, 32, gfx_h / 2 + 8, line, gc, 240);
        hud_hearts(gfx_w - 32, gfx_h / 2.0f - 2, 4.2f);
    }
}
// the start of a level: the name, and an icon of the new skill (a tap or a hold) in the first levels of it
static void intro_draw(void)
{
    float t = s_mt;
    if (t > 2.6f) {
        return;
    }
    int a = t < 2.0f ? 256 : (int)(256 * (2.6f - t) / 0.6f);
    char line[48];
    const ldef_t *L = &LEVELS[s_lv];
    if (s_he) {
        snprintf(line, sizeof line, "%s  %d", L->name[1], s_lv + 1);
    } else {
        snprintf(line, sizeof line, "%d  %s", s_lv + 1, L->name[0]);
    }
    const kfont_t *f = V.ellipse || V.os0 < 0.8f ? &KF_TEXT : &KF_BIG;
    float y = V.ellipse ? V.cy - 30 : V.cy - RIM * V.s0 * 0.42f;
    uint16_t c = pc(P_->rim, a);
    plate((int)V.cx, (int)y - f->asc / 2 + 2, ui_text_w(f, line) + 24, f->asc + 14, a * 150 >> 8);
    d_text(f, (int)V.cx, (int)y, line, c);
    int hint = s_lv == 1 ? 1 : s_lv == 2 ? 2 : 0;
    if (hint && t < 4) {
        // a finger: a tap = two rings that go out; a hold = a ring that fills, then an arc
        float hx = V.cx, hy = V.ellipse ? V.cy + 18 : V.cy + RIM * V.s0 * 0.5f, s = V.ellipse ? 10 : 14 * V.os0;
        float ph = s_now * (hint == 1 ? 1.6f : 0.7f);
        ph -= (int)ph;
        d_disc(hx, hy, s, rgb(255, 255, 255), 200);
        if (hint == 1) {
            d_band(hx, hy, s * (1.2f + ph * 1.6f), s * (1.2f + ph * 1.6f), -1.2f, 1.2f, rgb(255, 255, 255),
                   (int)(220 * (1 - ph)));
        } else {
            for (int k = 0; k < 12; k++) {
                if (k > ph * 14) {
                    break;
                }
                float an = PI_F - k * (PI_F / 6);
                d_disc(hx + s * 1.9f * fsin(an), hy + s * 1.9f * fcos(an), s * 0.22f, pc(P_->acc, 256), 240);
            }
        }
    }
}
static void card_draw(void)
{
    char line[40];
    float cy = V.cy, ry = RIM * V.s0 * V.ky;
    const kfont_t *big = V.ellipse ? &KF_BIG : &KF_TITLE;
    const kfont_t *sm = V.ellipse || V.os0 < 0.8f ? &KF_TEXT : &KF_NAME;
    int pw = (int)(RIM * V.s0 * V.kx * (V.ellipse ? 0.9f : 1.25f)), ph = (int)(ry * (V.ellipse ? 1.5f : 0.95f));
    plate((int)V.cx, (int)cy, pw, ph, 200);
    if (s_mode == M_CLEAR) {
        d_text(big, (int)V.cx, (int)(cy - ph * 0.12f), tx(2), rgb(255, 230, 140));
        int lit = (int)((s_mt - 0.5f) / 0.35f) + 1;
        lit = lit < 0 ? 0 : lit > s_new_stars ? s_new_stars : lit;
        stars_row(V.cx, cy + ph * 0.12f, V.ellipse ? 7 : 10 * V.os0, 3, lit);
        if (s_mt > 1.2f) {
            snprintf(line, sizeof line, "%s", s_new_best && s_lv > 0 ? tx(7) : tx(3));
            d_text(sm, (int)V.cx, (int)(cy + ph * 0.36f), line, rgb(220, 230, 255));
        }
    } else if (s_mode == M_FAIL) {
        d_text(big, (int)V.cx, (int)(cy - ph * 0.05f), tx(4), rgb(255, 140, 150));
        if (s_mt > 0.8f) {
            d_text(sm, (int)V.cx, (int)(cy + ph * 0.3f), tx(3), rgb(220, 230, 255));
        }
    } else {
        int tot = 0;
        for (int i = 0; i < NLEV; i++) {
            tot += s_stars[i];
        }
        d_text(big, (int)V.cx, (int)(cy - ph * 0.12f), tx(5), rgb(255, 230, 140));
        snprintf(line, sizeof line, "%d / %d", tot, NLEV * 3);
        star_shape(V.cx - 50 * (V.ellipse ? 0.8f : V.os0), cy + ph * 0.17f, 9 * (V.ellipse ? 0.8f : V.os0),
                   rgb(255, 222, 110), 256);
        d_num(&MF_N24, (int)(V.cx + 16), (int)(cy + ph * 0.17f + 9), line, rgb(255, 255, 255), 256);
    }
}
// the cost of the parts of a frame (a test on a board: store key rimrun_dbg = 1): a log line each 60 frames
static int s_dn, s_dfull, s_dtiles, s_dall;
static int64_t s_dframe, s_dlast;
static void dbg_mark(int k, int64_t *t)
{
    int64_t n = esp_timer_get_time();
    s_dt[k] += n - *t;
    *t = n;
}
static void dbg_line(void)
{
    if (++s_dn < 60) {
        return;
    }
    ESP_LOGI("rimrun",
             "frame us: prepare+clear %d, rings %d, rim marks %d, things %d, hero %d, ui %d, update %d, frame %d; full "
             "%d, tiles %d, still again %d",
             (int)(s_dt[0] / 60), (int)(s_dt[6] / 60), (int)(s_dt[7] / 60), (int)(s_dt[2] / 60), (int)(s_dt[3] / 60),
             (int)(s_dt[4] / 60), (int)(s_dt[1] / 60), (int)(s_dframe / 60), s_dfull, s_dtiles / 60, s_dall);
    ESP_LOGI("rimrun", "things us: gems %d, spikes %d, gate and the rest %d, aim %d, particles %d", (int)(s_dx[0] / 60),
             (int)(s_dx[1] / 60), (int)(s_dx[2] / 60), (int)(s_dx[3] / 60), (int)(s_dx[4] / 60));
    memset(s_dx, 0, sizeof s_dx);
    memset(s_dt, 0, sizeof s_dt);
    s_dn = s_dfull = s_dtiles = s_dall = 0;
    s_dframe = 0;
}
static void ui_render(void)
{
    int64_t t = esp_timer_get_time();
    if (s_dbg) {
        s_dframe += s_dlast ? t - s_dlast : 0;
        s_dlast = t;
    }
    if (s_dbg) {
        s_dfull += s_full_n > 0 || sysui_panel_on() || sysui_active();
        for (int y = 0; y < s_nty; y++) {
            for (int x = 0; x < s_ntx; x++) {
                s_dtiles += s_tmask[s_fbi ^ 1][y][x];
            }
        }
    }
    uint32_t key = statics_prepare();
    view_begin(key);
    if (s_dbg) {
        s_dall += s_redo_all;
        dbg_mark(0, &t);
    }
    play_draw();
    if (s_dbg) {
        dbg_mark(5, &t);
    }
    if (s_dbg == 2) {
    } else if (s_mode == M_TITLE) {
        title_draw();
    } else {
        if (s_mode == M_PLAY) {
            hud_draw();
            intro_draw();
        } else {
            card_draw();
        }
    }
    view_end();
    if (s_dbg) {
        dbg_mark(4, &t);
        dbg_line();
    }
}

// ---------------------------------------------------------------- the icon of the menu: a neon wheel, a runner and
// the arc of a jump across
static void icon_draw(int x, int y, int s)
{
    gfx_fill_rect(x, y, s, s, rgb(4, 6, 14));
    tfd_screen();
    tfd_clip(x, y, x + s, y + s);
    float cx = x + s * 0.5f, cy = y + s * 0.5f, r = s * 0.40f, t = icon_time();
    tfd_ring(cx, cy, r + s * 0.03f, s * 0.07f, rgb(20, 90, 130), 256);
    tfd_ring(cx, cy, r, s * 0.035f, rgb(90, 235, 255), 256);
    for (int k = 0; k < 10; k++) {
        float a = k * 0.6283f + t * 0.9f;
        tfd_disc(cx + (r - s * 0.07f) * fsin(a), cy + (r - s * 0.07f) * fcos(a), s * 0.022f, rgb(255, 210, 120), 230);
    }
    float hx = cx, hy = cy + r - s * 0.12f;
    for (int k = 1; k < 9; k++) {
        float u = k / 9.0f, bx = hx + (s * 0.18f) * fsin(u * PI_F) - s * 0.1f * u, by = hy - (2 * r - s * 0.2f) * u;
        tfd_disc(bx, by, s * 0.012f + s * 0.01f * fsin(u * PI_F), rgb(255, 255, 255), 120 + 15 * k);
    }
    tfd_line(hx, hy, hx, hy - s * 0.07f, s * 0.05f, rgb(240, 250, 255), 256);
    tfd_disc(hx + s * 0.005f, hy - s * 0.1f, s * 0.035f, rgb(240, 250, 255), 256);
    tfd_glow(hx, hy - s * 0.06f, s * 0.12f, rgb(90, 235, 255), 120);
    tfd_noclip();
}
