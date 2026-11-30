// KEEPER: the special modes of nights 2 and 3 (included in keeper_world.inc, after the story).
// The chapter card, the cart ride, the generator, the tunnels, the flight of PIP, the guide of the
// ALBATROSS, the dawn, the end choice, the last shot and the credits; the start of each night and the
// resume of a saved game; the events (ev23) and the place parts (back23, still23, live23).

static float s_chap_t;  // the chapter card (seconds left)
static int s_chap_n;
static float s_help_t;  // a short help line of a new mode (seconds left)
static int s_g_said;    // the guide: the lines already said (by the progress)
#define RIDE_T 21.0f

static bool mode_on(void)
{
    return s_chap_t > 0 || s_ride_t >= 0 || s_fly || s_guide || s_dawn_on || s_final;
}
static void modes_reset(void)
{
    s_ride_t = -1;
    s_fly = false;
    s_fly_end = -1;
    s_guide = false;
    s_dawn_on = false;
    s_dawn_sky = false;
    s_land_t = -1;
    s_mira_t = -1;
    s_lift_t = -1;
    s_final = 0;
    s_chap_t = 0;
    s_help_t = 0;
    s_crank_kind = 0;
}
// the app closes in a special mode: a place that a CONTINUE can start from
static void modes_leave(void)
{
    if (s_title) {
        return;
    }
    if (s_place == P_CART) {
        s_place = flag(F_RIDE) ? P_TOWN : P_RIM;
    } else if (s_place == P_RING) {
        s_place = P_LAMP;
    } else if (s_guide) {
        s_place = P_LAMP;
    } else if (s_final) {
        s_place = P_DOCK;
    }
    if (s_place == P_TOWN && !flag(F_RIDE)) {
        s_place = P_RIM;
    }
    s_n.x = ARRIVE_X[s_place];
    modes_reset();
}

// ---------------------------------------------------------------- the start of a night
static void chapter(int n)
{
    s_chap_n = n;
    s_chap_t = 3.6f;
}
static void night2_open(void)
{
    op(OP_WAIT, 3400, 0);
    say(W_NOGA, L_N2_1);
    say(W_NOGA, L_N2_2);
    say(W_PIP, L_ANS3);
    say(W_NOGA, L_N2_3);
    flag_op(F_N2);
}
static void night3_open(void)
{
    op(OP_WAIT, 3400, 0);
    say(W_NOGA, L_N3_1);
    say(W_NOGA, L_N3_2);
    say(W_NOGA, L_N3_3);
    say(W_PIP, L_PIP1);
    say(W_NOGA, L_N3_4);
    flag_op(F_N3);
}
static void next_night(int n)
{
    modes_reset();
    s_qn = s_qi = 0;
    s_op_on = false;
    s_say_who = -1;
    s_title = false;
    s_shot = -1;
    if (n == 2) {
        s_flags |= F_NIGHT1 | F_PIP;
        s_inv &= ~((1u << IT_TAPE) | (1u << IT_WRENCH) | (1u << IT_CELL) | (1u << IT_TEA) | (1u << IT_PRISM));
        s_inv |= 1u << IT_CRANK;  // the crank of the storm: the generator needs it
    } else {
        s_flags |= F_NIGHT1 | F_NIGHT2 | F_PIP;
        s_inv &= ~((1u << IT_CRANK) | (1u << IT_KEY) | (1u << IT_FLOWER));
    }
    s_n.face = 1;
    enter_place(P_RIM, 300);
    s_fade = 1;
    s_fade_dir = -1;
    chapter(n);
    if (n == 2) {
        night2_open();
    } else {
        night3_open();
    }
    save();
}

// ---------------------------------------------------------------- the dawn and the end
static void start_dawn(bool choice_only)
{
    modes_reset();
    s_dawn_on = true;
    s_dawn_sky = true;
    s_bg_key = -1;
    s_qn = s_qi = 0;
    s_op_on = false;
    s_say_who = -1;
    s_flags |= F_GUIDED;
    s_n.face = 1;
    enter_place(P_DOCK, 580);
    s_n.face = 1;
    s_oren_x = 470;
    s_fade = 1;
    s_fade_dir = -1;
    if (choice_only) {
        s_land_t = 99;
        s_mira_t = 99;
        s_mira_x = 650;
        say(W_OREN, L_D10);
        op(OP_EVENT, EV_CHOICE, 0);
        return;
    }
    s_mira_x = 700;
    op(OP_SHOT, SH_LAND, 0);
    op(OP_WAIT, 600, 0);
    op(OP_EVENT, EV_LAND, 0);
    op(OP_WAIT, 6600, 0);
    say(W_NOGA, L_D1);
    op(OP_EVENT, EV_MIRA, 0);
    op(OP_WAIT, 3200, 0);
    op(OP_SHOT, -1, 0);
    say(W_MIRA, L_D2);
    say(W_NOGA, L_D3);
    say(W_MIRA, L_D4);
    say(W_NOGA, L_D5);
    say(W_PIP, L_D6);
    sfx_tone(220, 200, 120, W_NOISE, 25);
    say(W_AVRAM, L_AV2);
    say(W_MIRA, L_D7);
    say(W_OREN, L_D8);
    say(W_OREN, L_D9);
    say(W_OREN, L_D10);
    flag_op(F_DAWN);
    op(OP_EVENT, EV_CHOICE, 0);
}
static void end_stay(void)
{
    s_flags |= F_STAY;
    save();
    say(W_NOGA, L_E1);
    say(W_MIRA, L_E2);
    say(W_OREN, L_E3);
    say(W_OREN, L_E4);
    op(OP_EVENT, EV_LIFTOFF, 0);
    op(OP_SHOT, SH_LIFT, 0);
    op(OP_WAIT, 4500, 0);
    op(OP_EVENT, EV_FINALSHOT, 0);
    op(OP_WAIT, 1500, 0);
    say(W_NOGA, L_E5);
    say(W_MIRA, L_E6);
    say(W_PIP, L_PIP3);
    op(OP_WAIT, 2500, 0);
    op(OP_EVENT, EV_FINAL, 0);
}
static void end_leave(void)
{
    s_flags &= ~F_STAY;
    save();
    say(W_NOGA, L_E7);
    say(W_MIRA, L_E8);
    say(W_NOGA, L_E9);
    say(W_OREN, L_E10);
    op(OP_EVENT, EV_FINALSHOT, 0);
    op(OP_WAIT, 1500, 0);
    op(OP_EVENT, EV_LIFTOFF, 0);
    op(OP_WAIT, 9000, 0);
    op(OP_EVENT, EV_FINAL, 0);
}

// ---------------------------------------------------------------- saved games
static void resume_game(int p, float x)
{
    if (!flag(F_OPENED)) {
        enter_place(P_RIM, 300);
        opening();
        return;
    }
    if (flag(F_NIGHT1) && !flag(F_N2) && !flag(F_NIGHT2)) {
        next_night(2);
        return;
    }
    if (flag(F_NIGHT2) && !flag(F_N3)) {
        next_night(3);
        return;
    }
    if (flag(F_DONE) || flag(F_DAWN)) {
        start_dawn(true);
        return;
    }
    if (flag(F_GUIDED)) {
        start_dawn(false);
        return;
    }
    if (flag(F_SHIPCALL)) {
        enter_place(P_LAMP, 300);
        op(OP_EVENT, EV_CODE3, 0);
        return;
    }
    if (flag(F_FLIGHT)) {
        enter_place(P_SHIP, p == P_SHIP ? x : 120);
        return;
    }
    if (flag(F_SENT)) {
        enter_place(P_LAMP, 300);
        op(OP_EVENT, EV_FLY, 0);
        return;
    }
    if (p == P_CART || p == P_RING || p == P_SHIP) {
        p = flag(F_RIDE) ? P_TOWN : P_RIM;
    }
    enter_place(p, x);
}

// ---------------------------------------------------------------- the generator
static void power_on(void)
{
    s_crank = false;
    s_shot = -1;
    s_flags |= F_POWER;
    save();
    sfx_play(SFX_POWERUP);
    sfx_tone(110, 220, 600, W_SAW, 50);
    s_shake = 0.4f;
    say(W_NOGA, L_GEN_OK);
    say(W_PIP, L_PIPWAKE2);
}

// ---------------------------------------------------------------- the events of nights 2 and 3
static void ev23(int e)
{
    switch (e) {
    case EV_RIDE:
        s_go_place = P_CART;
        s_go_x = 0;
        s_fade_dir = 1;
        break;
    case EV_GEN:
        s_crank = true;
        s_crank_kind = 1;
        s_crank_p = 0;
        s_crank_spd = 0;
        s_crank_has = false;
        s_crank_done = false;
        s_crank_ang = s_crank_click = 0;
        s_prev_place = s_place;
        s_shot = SH_GEN;
        break;
    case EV_TUNNELS:
        s_panel = PANEL_TUNNEL;
        sfx_play(SFX_CLICK);
        break;
    case EV_DEEP:
        s_go_place = P_DEEP;
        s_go_x = 60;
        s_fade_dir = 1;
        break;
    case EV_SHTILA:
        s_shtila_x = 640;
        sfx_tone(880, 1320, 160, W_SINE, 60);
        break;
    case EV_END2:
        s_card = true;
        s_card_t = 0;
        s_card_night = 2;
        break;
    case EV_PIPCELL:
        sfx_play(SFX_POWERUP);
        s_shake = 0.3f;
        break;
    case EV_FLY:
        s_go_place = P_RING;
        s_go_x = 0;
        s_fade_dir = 1;
        break;
    case EV_SHIP:
        s_go_place = P_SHIP;
        s_go_x = 110;
        s_fade_dir = 1;
        break;
    case EV_SHIPCALL:
        s_flags |= F_SHIPCALL;
        save();
        sfx_tone(1320, 1320, 200, W_SINE, 70);
        break;
    case EV_TOLAMP:
        s_go_place = P_LAMP;
        s_go_x = 300;
        s_fade_dir = 1;
        break;
    case EV_CODE3:
        s_panel = PANEL_CODE;
        sfx_play(SFX_CLICK);
        break;
    case EV_GUIDE:
        s_go_place = P_RIM;
        s_go_x = 300;
        s_fade_dir = 1;
        s_guide = true;
        s_g_p = 0;
        s_g_t = 0;
        s_g_ang = s_g_tgt = -0.9f;
        s_g_on = 0;
        s_g_said = 0;
        s_help_t = 4;
        break;
    case EV_DAWN:
        start_dawn(false);
        break;
    case EV_LAND:
        s_land_t = 0;
        sfx_tone(90, 140, 1800, W_NOISE, 60);
        break;
    case EV_MIRA:
        s_mira_t = 0;
        s_mira_x = 700;
        sfx_tone(400, 300, 300, W_NOISE, 40);
        break;
    case EV_CHOICE:
        s_panel = PANEL_END;
        break;
    case EV_LIFTOFF:
        s_lift_t = 0;
        sfx_tone(70, 160, 2500, W_NOISE, 70);
        break;
    case EV_FINALSHOT:
        s_go_place = P_RIM;
        s_go_x = 300;
        s_fade_dir = 1;
        s_final = flag(F_STAY) ? 1 : 2;
        s_hide_noga = true;
        s_lift_t = flag(F_STAY) ? 99 : -1;
        break;
    case EV_FINAL:
        s_flags |= F_DONE;
        save();
        s_card = true;
        s_card_t = 0;
        s_card_night = 3;
        break;
    case EV_SHAKE:
        s_shake = 1;
        break;
    }
}

// ---------------------------------------------------------------- the input of the modes
static bool mode_input(const input_event_t *ev)
{
    if (s_panel) {
        return false;
    }
    if (s_chap_t > 0) {
        if (ev->kind == IN_TAP && s_chap_t < 3.0f) {
            s_chap_t = fminf(s_chap_t, 0.4f);
        }
        return true;
    }
    if (s_fly) {
        if (ev->kind == IN_DOWN || ev->kind == IN_MOVE) {
            s_fly_tgt = clampf((float)ev->y, SH * 0.08f, SH * 0.92f);
        }
        return true;
    }
    if (s_guide && s_place == P_RIM && s_fade_dir == 0) {
        if (ev->kind == IN_DOWN || ev->kind == IN_MOVE) {
            float lx, ly;
            guide_lamp(&lx, &ly);
            float a = atan2f(ev->y - ly, ev->x - lx);
            if (a > -0.05f) {
                a = a > PI_F / 2 ? -PI_F + 0.05f : -0.05f;
            }
            s_g_tgt = a;
        }
        return true;
    }
    if (s_ride_t >= 0 || s_dawn_on || s_final || s_guide) {
        if (ev->kind == IN_TAP && busy()) {
            return false;  // a tap skips the line
        }
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- the update of the modes
static void modes_update(float dt)
{
    if (s_chap_t > 0) {
        s_chap_t -= dt;
    }
    if (s_help_t > 0) {
        s_help_t -= dt;
    }
    // the greenhouse: AVSHALOM walks, SHTILA rolls between its plants
    {
        static int dir = 1;
        s_tort_x += dir * 3.2f * dt;
        if (s_tort_x > 520) {
            dir = -1;
        }
        if (s_tort_x < 160) {
            dir = 1;
        }
        s_shtila_x += (606 + 10 * sinf(s_t * 0.3f) - s_shtila_x) * (1 - expf(-dt));
    }
    // the cart ride
    if (s_place == P_CART && s_ride_t < 0 && s_fade_dir <= 0) {
        s_ride_t = 0;
        s_ride_x = 0;
        s_hide_noga = true;
        say(W_NOGA, L_RIDE1);
        op(OP_WAIT, 3500, 0);
        say(W_PIP, L_RIDE2);
        op(OP_WAIT, 4500, 0);
        say(W_NOGA, L_RIDE3);
    }
    if (s_ride_t >= 0 && s_place == P_CART) {
        s_ride_t += dt;
        float u = clampf(s_ride_t / RIDE_T, 0, 1);
        s_ride_x = 3000 * (u * u * (3 - 2 * u));
        if (s_ride_t > RIDE_T + 0.6f && s_fade_dir == 0) {
            s_flags |= F_RIDE;
            save();
            s_go_place = P_TOWN;
            s_go_x = 130;
            s_fade_dir = 1;
        }
    }
    if (s_ride_t >= 0 && s_place != P_CART && s_fade_dir == 0) {
        s_ride_t = -1;
        s_hide_noga = false;
    }
    // the flight
    if (s_place == P_RING && !s_fly && s_fade_dir <= 0 && !flag(F_FLIGHT)) {
        s_fly = true;
        s_fly_pos = 0;
        s_fly_y = s_fly_tgt = SH / 2.0f;
        s_fly_spd = 0.33f;
        s_fly_end = -1;
        s_fly_hit = 0;
        s_help_t = 4;
    }
    if (s_fly) {
        float k = SH / 172.0f;
        float tx, ty;
        imu_tilt_logical(&tx, &ty);
        if (fabsf(ty) > 0.02f) {
            s_fly_tgt = clampf(s_fly_tgt + ty * SH * 3 * dt, SH * 0.08f, SH * 0.92f);
        }
        s_fly_y += (s_fly_tgt - s_fly_y) * (1 - expf(-dt / 0.18f));
        s_fly_spd += (0.33f - s_fly_spd) * (1 - expf(-dt / 1.2f));
        if (s_fly_hit > 0) {
            s_fly_hit -= dt;
        }
        if (s_fly_end < 0) {
            s_fly_pos += s_fly_spd * dt;
            for (int i = 0; i < FLY_ROCKS; i++) {
                float pos, y, r;
                fly_rock(i, &pos, &y, &r);
                float x = PIP_FX + (pos - s_fly_pos) * SW, dx = x - PIP_FX, dy = y - s_fly_y, rr = r + 11 * k;
                if (dx * dx + dy * dy < rr * rr && s_fly_hit <= 0) {
                    s_fly_hit = 1;
                    s_fly_spd = 0.1f;
                    s_shake = 0.8f;
                    s_fly_tgt = clampf(s_fly_y + (dy > 0 ? -1 : 1) * SH * 0.18f, SH * 0.08f, SH * 0.92f);
                    sfx_tone(300, 120, 200, W_NOISE, 60);
                    sfx_tone(660, 440, 160, W_SINE, 50);
                }
            }
            if (s_fly_pos >= FLY_LEN) {
                s_fly_end = 0;
                say(W_NOGA, L_FLY_END);
            }
        } else {
            s_fly_end += dt;
            s_fly_pos += s_fly_spd * 0.5f * dt;
            s_fly_tgt = SH * 0.5f;
            if (s_fly_end > 3.5f && s_fade_dir == 0 && !busy()) {
                s_fly = false;
                s_flags |= F_FLIGHT;
                save();
                op(OP_EVENT, EV_SHIP, 0);
                op(OP_WAIT, 900, 0);
                say(W_NOGA, L_SHIP1);
                say(W_NOGA, L_SHIP2);
            }
        }
    }
    // the guide
    if (s_guide && s_place == P_RIM && s_fade_dir == 0) {
        s_hide_noga = true;
        s_g_t += dt;
        s_g_ang += (s_g_tgt - s_g_ang) * (1 - expf(-dt / 0.08f));
        float lx, ly, sx, sy;
        guide_lamp(&lx, &ly);
        guide_ship(&sx, &sy);
        float a = atan2f(sy - ly, sx - lx), d = a - s_g_ang;
        while (d > PI_F) {
            d -= 2 * PI_F;
        }
        while (d < -PI_F) {
            d += 2 * PI_F;
        }
        float dist = sqrtf((sx - lx) * (sx - lx) + (sy - ly) * (sy - ly));
        float tol = atanf(SH * 0.16f / fmaxf(dist, 1)) + 0.05f;
        bool on = fabsf(d) < tol;
        s_g_on += ((on ? 1 : 0) - s_g_on) * (1 - expf(-dt / 0.15f));
        if (on) {
            s_g_p += dt / 34.0f;
        }
        static const uint16_t GL[3] = {L_GD1, L_GD2, L_GD3};
        if (s_g_said < 3 && s_g_p > 0.25f * (s_g_said + 1) && !busy()) {
            say(s_g_said == 1 ? W_PIP : W_NOGA, GL[s_g_said]);
            s_g_said++;
        }
        if (s_g_p >= 1 && !busy()) {
            s_guide = false;
            s_go_place = -1;
            op(OP_EVENT, EV_DAWN, 0);
        }
    }
    // the dawn
    if (s_land_t >= 0 && s_land_t < 50) {
        s_land_t += dt;
    }
    if (s_mira_t >= 0 && s_mira_t < 50) {
        s_mira_t += dt;
        s_mira_x = fmaxf(650, 700 - s_mira_t * 17);
    }
    if (s_lift_t >= 0 && s_lift_t < 50) {
        s_lift_t += dt;
    }
    if (s_final && s_place == P_RIM) {
        s_hide_noga = true;
    }
}

// ---------------------------------------------------------------- the camera of the modes
static bool mode_cam(float dt, cam_t *t, float *w)
{
    float s0 = play_scale();
    if (s_place == P_CART) {
        static const float Z[5] = {0.55f, 1.55f, 0.5f, 0.95f, 0.7f};
        int sh = (int)(fmaxf(s_ride_t, 0) / 4.4f);
        if (sh > 4) {
            sh = 4;
        }
        float z = Z[sh], ahead = sh == 2 ? 160 : sh == 3 ? 90 : 30;
        *t = (cam_t){s_ride_x + ahead, sh == 1 ? -40 : -70, s0 * z, sh == 2 ? 0.03f : sh == 4 ? -0.02f : 0};
        *w = 2.6f;
        return true;
    }
    if (s_place == P_RING) {
        *t = (cam_t){0, 0, s0, 0};
        *w = 6;
        return true;
    }
    if (s_guide && s_place == P_RIM) {
        const float *d = SHOTDEF[SH_GUIDE];
        *t = (cam_t){d[0], d[1], s0 * d[2], 0};
        *w = 2.2f;
        return true;
    }
    if (s_final && s_place == P_RIM) {
        *t = (cam_t){s_final == 1 ? 350 : 380, s_final == 1 ? -80 : -140, s0 * (s_final == 1 ? 1.1f : 0.62f), 0.01f};
        *w = 1.2f;
        return true;
    }
    (void)dt;
    return false;
}

// ---------------------------------------------------------------- the panels: the tunnels and the end
static void tunnel_rect(int i, int *x, int *y, int *w, int *h)
{
#if K_RND
    *w = 90;
    *h = 90;
    *x = SW / 2 - 143 + i * 98;
    *y = SH / 2 - 45;  // (the round frame: in the middle of the circle)
#elif K_BAR
    *w = 120;
    *h = 86;
    *x = SW / 2 - 200 + i * 140;
    *y = 52 + K_DY;
#else
    *w = 96;
    *h = 90;
    *x = 8 + i * 104;
    *y = 84;
#endif
}
static void draw_tunnels(void)
{
    dim_screen(175);
    text_out(&KF_BIG, tr(L_TUNNELS), SW / 2.0f, K_BAR ? 40 + K_DY : 56 + K_RY, C_UIA, 255);
    screen_mat();
    s_sh = 0;
    for (int i = 0; i < 3; i++) {
        int x, y, w, h;
        tunnel_rect(i, &x, &y, &w, &h);
        rbox(x, y, w, h, 10, KC(0x0c1226), 240);
        rbox_edge(x, y, w, h, 10, C_UIA, 200);
        float cx = x + w / 2.0f, by = y + h - 10.0f, r = w * 0.32f;
        float a2[18];
        for (int k = 0; k <= 8; k++) {
            float a = PI_F + k / 8.0f * PI_F;
            a2[k * 2] = cx + cosf(a) * r;
            a2[k * 2 + 1] = by - h * 0.35f + sinf(a) * r * 1.2f;
        }
        float m[22] = {cx - r, by, cx - r, by - h * 0.35f};
        for (int k = 0; k < 8; k++) {
            m[4 + k * 2] = a2[k * 2 + 2];
            m[5 + k * 2] = a2[k * 2 + 3];
        }
        poly(m, 10, KC(0x04060c));
        pline(a2, 9, 2.5f, C_ICE);
        if (i == 2) {
            glow_s(cx, by - h * 0.3f, r * 0.8f, KC(0xfff0a0), (int)(40 + 30 * sinf(s_t * 3)));
        }
    }
    // the flower leans to the light (the right tunnel)
    float fx = SW / 2.0f,
          fy = K_BAR   ? SH - 4.0f
               : K_RND ? SH - 40.0f
                       : SH - 10.0f,
          lean = 0.75f + 0.08f * sinf(s_t * 2), L = 26;
    float st[8];
    for (int i = 0; i < 4; i++) {
        float u = i / 3.0f;
        st[i * 2] = fx + sinf(lean) * L * u * u;
        st[i * 2 + 1] = fy - 6 - cosf(lean * u) * L * u;
    }
    pline(st, 4, 2.4f, C_LEAFD);
    float hx = st[6], hy = st[7];
    for (int i = 0; i < 8; i++) {
        float a = i * PI_F / 4;
        ell(hx + cosf(a) * 7, hy + sinf(a) * 7, 3.6f, 3.6f, KC(0xfff0a0));
    }
    ell(hx, hy, 5, 5, KC(0xffb84d));
    glow_s(hx, hy, 24, KC(0xfff0a0), 170);
    float pot[8] = {fx - 9, fy - 8, fx + 9, fy - 8, fx + 7, fy + 4, fx - 7, fy + 4};
    poly(pot, 4, KC(0xb8643a));
}
static void tunnel_tap(int x, int y)
{
    for (int i = 0; i < 3; i++) {
        int bx, by, bw, bh;
        tunnel_rect(i, &bx, &by, &bw, &bh);
        if (x >= bx && x < bx + bw && y >= by && y < by + bh) {
            s_panel = PANEL_NONE;
            sfx_play(SFX_CLICK);
            if (i == 2) {
                say(W_NOGA, L_TUN_OK);
                flag_op(F_DEEP);
                op(OP_EVENT, EV_DEEP, 0);
            } else {
                say(W_NOGA, L_TUN_BAD);
                say(W_NOGA, L_TUN_BAD2);
            }
            return;
        }
    }
    s_panel = PANEL_NONE;
    sfx_play(SFX_BACK);
}
static void choice_rect(int i, int *x, int *y, int *w, int *h)
{
#if K_RND
    *w = 260;
    *h = 58;
    *x = SW / 2 - 130;
    *y = SH / 2 - 55 + i * 70;  // (the round frame: in the middle of the circle)
#elif K_BAR
    *w = 250;
    *h = 70;
    *x = SW / 2 - 262 + i * 274;
    *y = 70 + K_DY;
#else
    *w = 290;
    *h = 58;
    *x = 15;
    *y = 80 + i * 70;
#endif
}
static void draw_choice(void)
{
    dim_screen(150);
    text_out(&KF_BIG, tr(L_CHOICE), SW / 2.0f, K_BAR ? 46 + K_DY : K_RND ? SH / 2 - 75 : 60, KC(0xfff1d6), 255);
    for (int i = 0; i < 2; i++) {
        int x, y, w, h;
        choice_rect(i, &x, &y, &w, &h);
        rbox(x, y, w, h, 12, i == 0 ? KC(0x2a1c08) : KC(0x0c1226), 235);
        rbox_edge(x, y, w, h, 12, C_UIA, 220);
        text_at(&KF_NAME, tr(i == 0 ? L_STAY : L_LEAVE), x + w / 2.0f, y + h / 2 - 4, C_UIA, 255);
        text_at(&KF_LABEL, tr(i == 0 ? L_STAY2 : L_LEAVE2), x + w / 2.0f, y + h / 2 + 16, C_UIT, 230);
    }
}
static void choice_tap(int x, int y)
{
    for (int i = 0; i < 2; i++) {
        int bx, by, bw, bh;
        choice_rect(i, &bx, &by, &bw, &bh);
        if (x >= bx && x < bx + bw && y >= by && y < by + bh) {
            s_panel = PANEL_NONE;
            sfx_play(SFX_POWERUP);
            if (i == 0) {
                end_stay();
            } else {
                end_leave();
            }
            return;
        }
    }
}

// ---------------------------------------------------------------- the user interface of the modes
static void draw_mode_ui(void)
{
    if (s_chap_t > 0) {
        float a = clampf(fminf(s_chap_t * 2, (3.6f - s_chap_t) * 3), 0, 1);
        dim_screen((int)(220 * clampf(s_chap_t * 2, 0, 1)));
        text_out(&KF_TITLE, tr(s_chap_n == 2 ? L_N2 : L_N3), SW / 2.0f, K_BAR ? 76 + K_DY : 100 + K_RY, KC(0xfff1d6),
                 (int)(255 * a));
        text_out(&KF_TEXT, tr(s_chap_n == 2 ? L_N2S : L_N3S), SW / 2.0f, K_BAR ? 108 + K_DY : 136 + K_RY, KC(0xffd89a),
                 (int)(255 * a));
        return;
    }
    float k = SH / 172.0f;
    if (s_fly) {
        // the way to the ALBATROSS
        float x0 = SW * (K_RND ? 0.3f : 0.2f), x1 = SW - x0,
              y = K_RND ? 44 : 10 * k;  // (the round frame: in the circle)
        float u = clampf(s_fly_pos / FLY_LEN, 0, 1);
        screen_mat();
        s_sh = 0;
        seg(x0, y, x1, y, 3, KC(0x232b45));
        seg(x0, y, x0 + (x1 - x0) * u, y, 3, C_BLUEL);
        ell(x0 + (x1 - x0) * u, y, 4, 4, C_PIP);
        ell(x1, y, 5, 3, KC(0xd8d4cc));
        if (s_help_t > 0) {
            text_out(&KF_TEXT, tr(L_FLY_HELP), SW / 2.0f, K_RND ? SH - 44 : SH - 10, C_UIT,
                     (int)(255 * clampf(s_help_t, 0, 1)));
        }
    }
    if (s_guide && s_place == P_RIM) {
        float x0 = SW * (K_RND ? 0.3f : 0.2f), x1 = SW - x0, y = K_RND ? SH - 40 : SH - 8 * k;
        screen_mat();
        s_sh = 0;
        seg(x0, y, x1, y, 3, KC(0x232b45));
        seg(x0, y, x0 + (x1 - x0) * clampf(s_g_p, 0, 1), y, 3, s_g_on > 0.5f ? KC(0xfff0a0) : C_UIA);
        if (s_help_t > 0) {
            text_out(&KF_TEXT, tr(L_GUIDE_HELP), SW / 2.0f, K_RND ? SH - 56 : SH - 18 * k, C_UIT,
                     (int)(255 * clampf(s_help_t, 0, 1)));
        }
    }
}
// the credits after the end
static void draw_credits(void)
{
    dim_screen((int)clampf(s_card_t * 120, 0, 215));
    static const uint16_t CL[] = {L_CR0, L_CR1, L_CR2, L_CR3, L_CR4, L_CR5, L_CR6};
    int n = (int)(sizeof CL / sizeof CL[0]);
    float lh = K_BAR ? 30 : K_RND ? 30 : 34;
    float y0 = SH + 10 - s_card_t * (K_BAR ? 22 : 26);
    float end = SH * 0.5f - (n - 1) * lh * 0.5f;
    if (y0 < end) {
        y0 = end;
    }
    for (int i = 0; i < n; i++) {
        float y = y0 + i * lh;
        if (y < -10 || y > SH + 30) {
            continue;
        }
        const kfont_t *f = i == 0 ? &KF_BIG : i == 1 ? &KF_NAME : &KF_TEXT;
        int room = SW - 12;
#if K_RND
        room = (int)(2 * rnd_hw(y - 20, y + 4)) - 16;  // (the round frame: the width of the circle at the line)
#endif
        if (text_w(f, tr(CL[i]), (int)strlen(tr(CL[i]))) > room) {
            f = &KF_LABEL;  // (a long line on the CoreS3)
        }
        text_out(f, tr(CL[i]), SW / 2.0f, (int)y, i == 0 ? KC(0xfff1d6) : i == 1 ? C_UIA : KC(0xffe2b0), 255);
    }
    if (s_card_t > 8) {
        text_out(&KF_LABEL, tr(L_TAPON), SW / 2.0f, K_RND ? SH - 30 : SH - 6, KC(0xb8b0a0),
                 (int)clampf((s_card_t - 8) * 200, 0, 160));
    }
}

// ---------------------------------------------------------------- the parts of the places of nights 2 and 3
static void back23(float t)
{
    switch (s_place) {
    case P_CART:
        cart_back(t);
        break;
    case P_TOWN:
        town_back(t);
        break;
    case P_OFFICE:
        office_back(t);
        break;
    case P_GREEN:
        green_back(t);
        break;
    case P_RING:
        ring_back(t);
        break;
    case P_SHIP:
        ship_back(t);
        break;
    default:
        break;
    }
}
static bool still23(int p)
{
    switch (p) {
    case P_CART:
    case P_RING:
        return true;  // all live (the camera always moves)
    case P_TOWN:
        town_still();
        return true;
    case P_OFFICE:
        office_still();
        return true;
    case P_GREEN:
        green_still();
        return true;
    case P_CAVES:
        caves_still();
        return true;
    case P_DEEP:
        deep_still();
        return true;
    case P_SHIP:
        ship_still();
        return true;
    default:
        return false;
    }
}
static bool live23(float t)
{
    switch (s_place) {
    case P_CART:
        cart_live(t);
        return true;
    case P_TOWN:
        town_live(t);
        return true;
    case P_OFFICE:
        office_live(t);
        return true;
    case P_GREEN:
        green_live(t);
        return true;
    case P_CAVES:
        caves_live(t);
        return true;
    case P_DEEP:
        deep_live(t);
        return true;
    case P_RING:
        ring_live(t);
        return true;
    case P_SHIP:
        ship_live(t);
        return true;
    case P_DOCK:
        if (night() < 3 && !s_dawn_on) {
            return false;
        }
        dock3_live(t);
        return true;
    case P_RIM:
        if (!s_final) {
            return false;
        }
        rim_live(t);
        final_people(t);
        return true;
    default:
        return false;
    }
}
