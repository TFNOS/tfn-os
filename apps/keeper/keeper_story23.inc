// KEEPER: the story of nights 2 and 3 (included in keeper_world.inc, after the art). The hooks that
// keeper_world.inc calls: the looks, the goals, the hints, the actions and the events.
//
// Night 2, THE OLD MINE: OREN gives the key of the rail cart; the ride to the mine town; the office has
// no power: the crank of night 1 turns the hand generator; the search files (MIRA, the ALBATROSS, the
// orbit study in the ice caves); the caves are dark at the fork; in the greenhouse PIP talks to SHTILA,
// and SHTILA gives a light flower; the flower leans to the right tunnel; the orbit chart: the ship comes
// near once in forty years, tomorrow night.
// Night 3, THE LAST LIGHT: OREN gives a ship cell; PIP gets it and flies from the lamp room into the
// ring (the player steers him); on the ALBATROSS (PIP is the hero) MIRA sleeps in her pod, her log, the
// autopilot needs a guide light, the beacon flashes the code; NOGA answers with the light code and
// guides the ship home with the beam; dawn at the dock; MIRA; the player selects the end.

static void enter_place(int p, float x);
static void walk_to(float x);
static float play_scale(void);
static float floor_cam_y(float s);
static void next_night(int n);
static void power_on(void);

static int night(void)
{
    return flag(F_NIGHT2) ? 3 : flag(F_NIGHT1) ? 2 : 1;
}
// PIP is with NOGA (not asleep, not on the ALBATROSS)
static bool pip_here(void)
{
    if (!pip_awake() || s_place == P_SHIP || s_place == P_RING) {
        return false;
    }
    if (flag(F_SENT) && !flag(F_GUIDED)) {
        return false;
    }
    if (s_ride_t >= 0 || s_final) {
        return false;
    }
    return true;
}
static bool hot_on23(int h, bool *on)
{
    if (h == H_OREN && s_dawn_on) {
        *on = false;
        return true;
    }
    if (h == H_PIP && s_place == P_SHIP) {
        *on = false;
        return true;
    }
    return false;
}
static int hot_verb(int h)
{
    if (h == H_CART && night() >= 2) {
        return flag(F_RIDE) ? V_GO : flag(F_KEY) ? V_USE : V_LOOK;
    }
    return HOTS[h].verb;
}
static void hot_dest(int h, int *to, float *x)
{
    if (h == H_CART) {
        *to = P_TOWN;
        *x = 130;
        return;
    }
    *to = HOTS[h].to;
    *x = HOTS[h].to_x;
}
static bool speaker_pos(int who, float *x, float *y)
{
    if (s_ride_t >= 0 && (who == W_NOGA || who == W_PIP)) {
        *x = s_ride_x;
        *y = -50;
        return true;
    }
    if (s_place == P_SHIP) {
        if (who == W_NOGA || who == W_PIP) {
            *x = s_n.x;
            *y = -42;
            return true;
        }
        if (who == W_MIRA) {
            *x = 358;
            *y = -80;
            return true;
        }
        if (who == W_FILE) {
            *x = 521;
            *y = -65;
            return true;
        }
    }
    if (s_final == 1) {
        if (who == W_NOGA) {
            *x = 296;
            *y = -52;
            return true;
        }
        if (who == W_MIRA) {
            *x = 338;
            *y = -56;
            return true;
        }
        if (who == W_PIP) {
            *x = 317;
            *y = -78;
            return true;
        }
    }
    if (who == W_MIRA) {
        *x = s_mira_x;
        *y = -56;
        return true;
    }
    if (who == W_OREN && s_dawn_on) {
        *x = s_oren_x;
        *y = -56;
        return true;
    }
    if (who == W_SHTILA) {
        *x = s_shtila_x;
        *y = -73;
        return true;
    }
    if (who == W_FILE) {
        *x = 448;
        *y = -68;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- the looks
static int look23(int h)
{
    int n = night();
    switch (h) {
    case H_CART:
        return n < 2 ? -1 : flag(F_RIDE) ? L_K_CART3 : flag(F_KEY) ? L_K_CART2 : -1;
    case H_PHOTO:
        return n < 2 ? -1 : L_K_PHOTO2;
    case H_LOGBOOK:
        return n < 2 ? -1 : n == 2 ? L_K_LOGBOOK3 : L_K_LOGBOOK4;
    case H_VIEW:
        return n < 3 ? -1 : L_K_VIEW3;
    case H_PAD:
        return n < 3 ? -1 : L_K_PAD3;
    case H_PIP:
        return flag(F_PIPCELL) && !flag(F_SENT) ? L_K_PIP3 : -1;
    case H_STATION:
        return L_K_STATION;
    case H_NOTICE:
        return L_K_NOTICE;
    case H_ODOOR:
        return L_K_ODOOR;
    case H_GDOOR:
        return L_K_GDOOR;
    case H_HEADFRAME:
        return L_K_HEADFRAME;
    case H_MINE:
        return L_K_MINE;
    case H_OEXIT:
    case H_GEXIT:
        return L_K_TOTOWN;
    case H_CEXIT:
        return L_K_TOTOWN;
    case H_DEXIT:
        return L_K_TOCAVES;
    case H_OWINDOW:
        return L_K_OWINDOW;
    case H_STAFF:
        return L_K_STAFF;
    case H_TERMINAL:
        return !flag(F_POWER) ? L_K_TERM : flag(F_FILES) ? L_K_TERM3 : L_K_TERM2;
    case H_CABINET:
        return L_K_CABINET;
    case H_GENERATOR:
        return flag(F_POWER) ? L_K_GEN2 : L_K_GEN;
    case H_GLAMPS:
        return L_K_GLAMPS;
    case H_TORTOISE:
        return L_K_TORTOISE;
    case H_SHTILA:
        return L_K_SHTILA;
    case H_FLOWER:
        return flag(F_FLOWER) ? L_K_FLOWER2 : L_K_FLOWER;
    case H_ICE:
        return L_K_ICE;
    case H_DRILL:
        return L_K_DRILL;
    case H_FORK:
        return flag(F_DEEP) ? L_K_FORK3 : has(IT_FLOWER) ? L_K_FORK2 : L_K_FORK;
    case H_LAKE:
        return L_K_LAKE;
    case H_CHART:
        return L_K_CHART2;
    case H_SWINDOW:
        return L_K_SWINDOW;
    case H_SHIPLOG:
        return flag(F_MLOG) ? L_K_SHIPLOG2 : L_K_SHIPLOG;
    case H_POD:
        return L_K_POD2;
    case H_CONSOLE:
        return flag(F_AUTO) ? L_K_CONSOLE2 : L_K_CONSOLE;
    case H_BEACON:
        return flag(F_SHIPCALL) ? L_K_BEACON2 : L_K_BEACON;
    }
    return -1;
}

// ---------------------------------------------------------------- the goal and the hint
static int goal23(void)
{
    if (night() == 2) {
        if (!flag(F_KEY)) {
            return L_G7;
        }
        if (!flag(F_RIDE)) {
            return L_G8;
        }
        if (!flag(F_POWER)) {
            return L_G9;
        }
        if (!flag(F_FILES)) {
            return L_G9B;
        }
        if (!flag(F_DEEP)) {
            return flag(F_FORK) && !flag(F_FLOWER) ? L_G11 : L_G10;
        }
        return L_G12;
    }
    if (!flag(F_BIGCELL)) {
        return L_G13;
    }
    if (!flag(F_PIPCELL)) {
        return L_G14;
    }
    if (!flag(F_SENT)) {
        return L_G15;
    }
    if (!flag(F_FLIGHT)) {
        return L_G16;
    }
    if (!flag(F_SHIPCALL)) {
        return flag(F_AUTO) ? L_G18 : L_G17;
    }
    if (!flag(F_GUIDED)) {
        return L_G19;
    }
    if (!flag(F_DAWN)) {
        return L_G20;
    }
    return L_G21;
}
static int hint23(void)
{
    if (night() == 2) {
        if (!flag(F_KEY)) {
            return L_HT2_OREN;
        }
        if (!flag(F_RIDE)) {
            return L_HT2_CART;
        }
        if (!flag(F_POWER)) {
            return has(IT_CRANK) ? L_HT2_POWER : L_HT2_POWER0;
        }
        if (!flag(F_FILES)) {
            return L_HT2_FILES;
        }
        if (!flag(F_FORK)) {
            return L_HT2_CAVES;
        }
        if (!flag(F_FLOWER)) {
            return L_HT2_FLOWER;
        }
        if (!flag(F_DEEP)) {
            return L_HT2_FORK;
        }
        return L_HT2_CHART;
    }
    if (!flag(F_BIGCELL)) {
        return L_HT3_OREN;
    }
    if (!flag(F_PIPCELL)) {
        return L_HT3_CELL;
    }
    if (!flag(F_SENT)) {
        return L_HT3_SEND;
    }
    if (!flag(F_POD)) {
        return L_HT3_POD;
    }
    if (!flag(F_AUTO)) {
        return L_HT3_CONSOLE;
    }
    if (!flag(F_SHIPCALL)) {
        return L_HT3_BEACON;
    }
    if (!flag(F_GUIDED)) {
        return L_HT3_CODE;
    }
    return L_HT3_DAWN;
}

// ---------------------------------------------------------------- the talks
static void talk_oren2(void)
{
    if (!flag(F_KEY)) {
        say(W_NOGA, L_O2_1);
        say(W_OREN, L_O2_2);
        say(W_OREN, L_O2_3);
        say(W_NOGA, L_O2_4);
        say(W_OREN, L_O2_5);
        say(W_OREN, L_O2_6);
        op(OP_GIVE, IT_KEY, 0);
        flag_op(F_KEY);
        say(W_OREN, L_O2_7);
    } else {
        say(W_OREN, L_O2_8);
    }
}
static void talk_oren3(void)
{
    if (!flag(F_BIGCELL)) {
        say(W_OREN, L_O3_1);
        say(W_NOGA, L_O3_2);
        say(W_OREN, L_O3_3);
        say(W_NOGA, L_O3_4);
        say(W_OREN, L_O3_5);
        say(W_OREN, L_O3_6);
        op(OP_GIVE, IT_BIGCELL, 0);
        flag_op(F_BIGCELL);
    } else {
        say(W_OREN, L_O3_7);
    }
}
static void talk_shtila(void)
{
    say(W_SHTILA, L_SH1);
    say(W_NOGA, L_SH2);
    if (!flag(F_FLOWER)) {
        say(W_NOGA, flag(F_FORK) ? L_SH3 : L_SH3B);
    }
}
// PIP talks to SHTILA in notes: robots hear robots. SHTILA gives a small light flower.
static void pip_shtila(void)
{
    say(W_NOGA, L_PS1);
    say(W_PIP, L_PS2);
    say(W_SHTILA, L_PS3);
    say(W_SHTILA, L_PS4);
    op(OP_EVENT, EV_SHTILA, 0);
    op(OP_GIVE, IT_FLOWER, 0);
    flag_op(F_FLOWER);
    say(W_NOGA, L_PS5);
}
static void read_files(void)
{
    sfx_tone(1200, 1200, 60, W_SQUARE, 30);
    say(W_FILE, L_F1);
    say(W_FILE, L_F2);
    say(W_FILE, L_F3);
    say(W_NOGA, L_F4);
    say(W_FILE, L_F5);
    say(W_NOGA, L_F6);
    flag_op(F_FILES);
}
static void chart_reveal(void)
{
    op(OP_SHOT, SH_CHART, 0);
    op(OP_WAIT, 900, 0);
    say(W_NOGA, L_C1);
    say(W_NOGA, L_C2);
    say(W_NOGA, L_C3);
    say(W_PIP, L_C4);
    say(W_NOGA, L_C5);
    op(OP_WAIT, 600, 0);
    op(OP_SHOT, -1, 0);
    flag_op(F_NIGHT2);
    op(OP_EVENT, EV_END2, 0);
}
static void pod_reveal(void)
{
    say(W_NOGA, L_POD1);
    say(W_NOGA, L_POD2);
    say(W_NOGA, L_POD3);
    say(W_PIP, L_POD4);
    flag_op(F_POD);
}
static void mira_log(void)
{
    sfx_tone(220, 200, 120, W_NOISE, 25);
    say(W_MIRA, L_ML1);
    say(W_MIRA, L_ML2);
    say(W_MIRA, L_ML3);
    say(W_NOGA, L_ML4);
    flag_op(F_MLOG);
}
static void autopilot(void)
{
    sfx_tone(660, 990, 120, W_SQUARE, 30);
    say(W_FILE, L_AU1);
    say(W_FILE, L_AU2);
    say(W_NOGA, L_AU3);
    flag_op(F_AUTO);
}
static void ship_call(void)
{
    say(W_PIP, L_BC1);
    op(OP_EVENT, EV_SHIPCALL, 0);
    op(OP_WAIT, 2500, 0);
    say(W_NOGA, L_BC2);
    say(W_NOGA, L_BC3);
    op(OP_EVENT, EV_TOLAMP, 0);
    op(OP_WAIT, 900, 0);
    say(W_NOGA, L_BC4);
    op(OP_EVENT, EV_CODE3, 0);
}
static void send_pip(void)
{
    say(W_NOGA, L_SEND1);
    say(W_PIP, L_SEND2);
    say(W_NOGA, L_SEND3);
    flag_op(F_SENT);
    op(OP_EVENT, EV_FLY, 0);
}
static void give_cell(void)
{
    op(OP_TAKE, IT_BIGCELL, 0);
    say(W_NOGA, L_CELL1);
    op(OP_EVENT, EV_PIPCELL, 0);
    say(W_PIP, L_CELL2);
    say(W_NOGA, L_CELL3);
    flag_op(F_PIPCELL);
}
static void start_ride(void)
{
    say(W_NOGA, L_RIDE0);
    op(OP_EVENT, EV_RIDE, 0);
}
static void start_gen(void)
{
    say(W_NOGA, L_GEN_GO);
    op(OP_EVENT, EV_GEN, 0);
}
static void fork_dark(void)
{
    say(W_NOGA, L_K_FORK);
    if (!flag(F_FORK)) {
        say(W_NOGA, L_FORK2);
        flag_op(F_FORK);
    }
}

// ---------------------------------------------------------------- the actions
// -1: not a night 2 or 3 action (the usual answer); 0 or 1: done
static int act23(int verb, int h)
{
    int n = night();
    if (n < 2) {
        return -1;
    }
    if (s_place == P_SHIP) {
        if (verb == V_TALK) {
            say(W_PIP, L_PIP1);
            say(W_NOGA, hint23());
            return 1;
        }
        if (h == H_POD && (verb == V_LOOK || verb == V_USE)) {
            if (!flag(F_POD)) {
                pod_reveal();
            } else {
                say(W_NOGA, L_K_POD2);
            }
            return 1;
        }
        if (h == H_SHIPLOG && (verb == V_USE || verb == V_LOOK) && !flag(F_MLOG)) {
            mira_log();
            return 1;
        }
        if (h == H_CONSOLE && verb == V_USE) {
            if (!flag(F_AUTO)) {
                autopilot();
            } else {
                say(W_NOGA, L_K_CONSOLE2);
            }
            return 1;
        }
        if (h == H_BEACON && verb == V_USE) {
            if (!flag(F_AUTO)) {
                say(W_NOGA, L_BC0);
            } else if (!flag(F_SHIPCALL)) {
                ship_call();
            } else {
                say(W_NOGA, L_K_BEACON2);
            }
            return 1;
        }
        if (verb == V_TAKE) {
            say(W_NOGA, L_SHIP_TAKE);
            return 1;
        }
        return -1;
    }
    if (h == H_OREN && verb == V_TALK) {
        if (n == 2) {
            talk_oren2();
        } else {
            talk_oren3();
        }
        return 1;
    }
    // the lamp room, PIP is ready: TALK (to any thing) or the view of the ring sends him (PIP floats near the lens)
    if (n == 3 && s_place == P_LAMP && flag(F_PIPCELL) && !flag(F_SENT) && (verb == V_TALK || h == H_VIEW)) {
        send_pip();
        return 1;
    }
    if (h == H_PIP && verb == V_TALK) {
        if (n == 2 && s_place == P_GREEN && !flag(F_FLOWER)) {
            pip_shtila();
            return 1;
        }
        if (n == 3 && s_place == P_LAMP && flag(F_PIPCELL) && !flag(F_SENT)) {
            send_pip();
            return 1;
        }
        return -1;
    }
    if (h == H_CART) {
        if (verb == V_LOOK) {
            return -1;
        }
        if (flag(F_RIDE)) {
            hot_dest(h, &s_go_place, &s_go_x);
            s_fade_dir = 1;
            return 1;
        }
        if (flag(F_KEY)) {
            start_ride();
            return 1;
        }
        say(W_NOGA, L_K_CART);
        return 1;
    }
    if (h == H_TERMINAL && (verb == V_USE || verb == V_LOOK)) {
        if (!flag(F_POWER)) {
            say(W_NOGA, L_K_TERM);
            if (verb == V_USE) {
                say(W_NOGA, hint23());
            }
        } else if (!flag(F_FILES)) {
            read_files();
        } else {
            say(W_NOGA, L_K_TERM3);
        }
        return 1;
    }
    if (h == H_GENERATOR && verb == V_USE) {
        if (flag(F_POWER)) {
            say(W_NOGA, L_K_GEN2);
        } else if (has(IT_CRANK)) {
            start_gen();
        } else {
            say(W_NOGA, L_K_GEN);
        }
        return 1;
    }
    if (h == H_SHTILA && verb == V_TALK) {
        talk_shtila();
        return 1;
    }
    if (h == H_SHTILA && verb == V_TAKE) {
        say(W_SHTILA, L_SH_NO);
        return 1;
    }
    if (h == H_FLOWER && verb == V_TAKE) {
        if (flag(F_FLOWER)) {
            say(W_NOGA, L_K_FLOWER2);
        } else {
            say(W_SHTILA, L_SH_NO);
            say(W_NOGA, L_SH_NO2);
        }
        return 1;
    }
    if (h == H_TORTOISE && verb == V_TALK) {
        say(W_NOGA, L_TORT1);
        return 1;
    }
    if (h == H_TORTOISE && verb == V_TAKE) {
        say(W_NOGA, L_TORT2);
        return 1;
    }
    if (h == H_FORK && (verb == V_USE || verb == V_LOOK)) {
        if (flag(F_DEEP)) {
            s_go_place = P_DEEP;
            s_go_x = 60;
            s_fade_dir = 1;
            return 1;
        }
        if (has(IT_FLOWER)) {
            if (verb == V_LOOK) {
                say(W_NOGA, L_K_FORK2);
            } else {
                op(OP_EVENT, EV_TUNNELS, 0);
            }
            return 1;
        }
        fork_dark();
        return 1;
    }
    if (h == H_CHART && verb == V_LOOK && !flag(F_NIGHT2)) {
        chart_reveal();
        return 1;
    }
    if (h == H_MOTOR && verb == V_USE && n == 3 && flag(F_SHIPCALL) && !flag(F_GUIDED)) {
        s_panel = PANEL_CODE;
        sfx_play(SFX_CLICK);
        return 1;
    }
    if (h == H_MOTOR && verb == V_USE) {
        say(W_NOGA, L_K_MOTOR);
        return 1;
    }
    if ((h == H_PRISM || h == H_LENS) && verb == V_USE) {
        say(W_NOGA, L_K_PRISM2);
        return 1;
    }
    return -1;
}
static bool use23(int it, int h)
{
    if (it == IT_KEY && h == H_CART) {
        if (!flag(F_RIDE)) {
            start_ride();
        } else {
            hot_dest(h, &s_go_place, &s_go_x);
            s_fade_dir = 1;
        }
        return true;
    }
    if (it == IT_CRANK && h == H_GENERATOR && !flag(F_POWER)) {
        start_gen();
        return true;
    }
    if (it == IT_FLOWER && h == H_FORK && !flag(F_DEEP)) {
        op(OP_EVENT, EV_TUNNELS, 0);
        return true;
    }
    if (it == IT_FLOWER && h == H_SHTILA) {
        say(W_SHTILA, L_SH_GOOD);
        return true;
    }
    if (it == IT_BIGCELL && pip_here()) {
        give_cell();
        return true;
    }  // PIP floats near other things: any target
    return false;
}
// the light code in night 3: the answer to the ALBATROSS
static bool code23(int i)
{
    if (night() != 3 || !flag(F_SHIPCALL) || flag(F_GUIDED)) {
        return false;
    }
    if (i != 1) {
        sfx_play(SFX_BACK);
        say(W_NOGA, L_CODE_BAD3);
        return true;
    }
    sfx_play(SFX_POWERUP);
    say(W_NOGA, L_G3_1);
    op(OP_WAIT, 800, 0);
    say(W_NOGA, L_G3_2);
    op(OP_EVENT, EV_GUIDE, 0);
    return true;
}
