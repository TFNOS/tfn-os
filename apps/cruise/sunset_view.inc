// SUNSET VIEW: not a game, just the animation of SUNSET in a bottle: the
// promenade of SUNSET with no story and no hero. The sun goes down slowly into the sea, the dusk comes, then the night;
// after SV_NIGHT_S of night the picture fades to black and all starts again.
// - The music: the hand-made MIDI pieces (SV_TUNES), one in a loop; the first is the first piece of the play of
//   SUNSET. A tap: the next piece (after SV_TAP2_MS, so that a double tap is not two taps).
// - A double tap: start again (a short fade to black; the same piece from its start).
// - A tilt to the left or to the right moves the view a little (the sun goes the other way); the sun stays in the
//   picture. The round panels (the 1.75C): no tilt look; the picture turns so that its down is the real down.
// - A slide moves along the promenade (with a fling); the sun stays where it is (the sky does not move).
// - The panel: MUSIC - and MUSIC +: the music volume of SUNSET VIEW, on top of the balance of
//   each piece (SV_GAIN) and before the volume of the board: 25 % .. 300 % in steps of 25 %, 100 % at the start (store
//   key sv_mvol2). Over 200 % needs a firmware where midi_bg_volume takes more than 200.
//   100 % = each piece at its master level: its loudest sum of notes under full scale and no note over 100 %. Over
//   100 % the limiter of the board works.
// It uses the code of SUNSET (sunset_quest.inc): sunset_enter / sunset_leave, q_low_begin / q_low_end.

#define SV_SET_S   420.0f  // the golden hour to the night (s)
#define SV_NIGHT_S 180.0f  // the night before the fade (s)
#define SV_OUT_S   5.0f    // the fade to black at the end of the loop (s)
#define SV_IN_S    4.0f    // the fade from black at the start (s)
#define SV_QUICK_S 0.8f    // the fade to black after a double tap (s)
#define SV_LIGHT0  0.15f   // the light at the start (q_light_t: 0 = the golden hour, 1.05 = the sun in the
#define SV_LIGHT1  3.15f   // sea, 3.15 = the night)
#define SV_TAP2_MS 350     // two taps in this time = a double tap

#include "sv_music.h"

// The hand-made MIDI pieces (in this order: the first piece of the play of SUNSET, the rest of SUNSET, then
// the hand-made pieces of the other games). The pieces composed for a game by a tool are not in it.
typedef struct {
    const bg_track_t *t;
    const int *n;
    uint8_t i;
} sv_tune_t;
#define SVT(tab, cnt, k) {tab, &cnt, k}
#define SVC(k)           SVT(CRUISE_TRACKS, CRUISE_TRACK_COUNT, k)
#define SVK(k)           SVT(SV_KEEPER_TRACKS, SV_KEEPER_TRACK_COUNT, k)
#define SVS(k)           SVT(SV_SCENES_TRACKS, SV_SCENES_TRACK_COUNT, k)
static const sv_tune_t SV_TUNES[] = {
        SVT(SUNSET_TRACKS, SUNSET_TRACK_COUNT, 1),  // srhythm (the first piece of the play)
        SVT(SUNSET_TRACKS, SUNSET_TRACK_COUNT, 2),  // smotif
        SVT(SUNSET_TRACKS, SUNSET_TRACK_COUNT, 3),  // ssad
        SVT(SUNSET_TRACKS, SUNSET_TRACK_COUNT, 0),  // snogah (the title and the end)
        SVC(0),
        SVC(1),
        SVC(2),
        SVC(3),
        SVC(4),
        SVC(5),
        SVC(6),
        SVC(7),  // CRUISE: the MIDI files
        SVC(8),
        SVC(9),
        SVC(10),
        SVC(11),
        SVC(12),
        SVC(13),
        SVC(14),
        SVK(0),
        SVK(1),
        SVK(2),
        SVK(3),
        SVK(4),
        SVK(5),
        SVK(6),
        SVK(7),
        SVK(8),  // KEEPER: the pieces
        SVT(SV_QUEST_TRACKS, SV_QUEST_TRACK_COUNT, 0),
        SVT(SV_QUEST_TRACKS, SV_QUEST_TRACK_COUNT, 1),  // QUEST: the pieces
        SVT(SV_QUEST_TRACKS, SV_QUEST_TRACK_COUNT, 2),
        SVS(0),
        SVS(1),
        SVS(2),
        SVS(3),
        SVS(4),
        SVS(5),
        SVS(6),  // SCENES: the 14 pieces
        SVS(7),
        SVS(8),
        SVS(9),
        SVS(10),
        SVS(11),
        SVS(12),
        SVS(13),
        SVT(SV_FRAME_TRACKS, SV_FRAME_TRACK_COUNT, 0),      // THE LAST FRAME: the piano piece (the desk)
        SVT(SV_TM_TRACKS, SV_TM_TRACK_COUNT, 0),
        SVT(SV_TM_TRACKS, SV_TM_TRACK_COUNT, 1),  // THE MODEL: the loops of the
        SVT(SV_TM_TRACKS, SV_TM_TRACK_COUNT, 2),  // piano file
};
#define SV_NTUNES ((int)(sizeof SV_TUNES / sizeof SV_TUNES[0]))
// the volume of each piece, percent (THE MASTER LEVEL, made by a script from the meters of the
// mixer in the simulator: the loudest sum of the notes of each piece at 90 % of full scale or less, and no note over
// 100 %; so the limiter of the board does not work on the music at MUSIC 100 %)
static const uint16_t SV_GAIN[] = {
#include "sv_gain.inc"
};
_Static_assert(sizeof SV_GAIN / sizeof SV_GAIN[0] == SV_NTUNES, "SV_GAIN: one value for each piece of SV_TUNES");
static int sv_tune;  // the piece that plays (SV_TUNES)
// (sv_tune_k: the volume of the piece = its balance; a track level over 100 % plays at 100 %)

static bool s_sv;               // SUNSET VIEW runs (not SUNSET)
static float sv_t;              // the time in the loop (s)
static float sv_quick = -1;     // >= 0: the short fade after a double tap (its time)
static float sv_x;              // the world x of the middle of the view
static float sv_vx;             // the fling (world px a second)
static float sv_tilt, sv_look;  // the tilt (filtered), the look offset (view px)
static bool sv_drag;
static int sv_drag_x, sv_last_x;
static int sv_last_y;
static int64_t sv_last_ms, sv_tap_ms = -9999;
#if BOARD_ROUND
static float sv_rot;  // the turn of the picture (radians): its down = the real down
#endif
static float sv_fade = 1;  // the light of the picture (0 = black, 1 = all)

static float sv_ease(float u)
{
    u = clampf(u, 0, 1);
    return u * u * (3 - 2 * u);
}

// the music volume of the panel (percent): on top of the balance of each piece
#define SV_MV_DEF  100
#define SV_MV_MIN  25
#define SV_MV_MAX  300
#define SV_MV_STEP 25
static int sv_mv = SV_MV_DEF;
static char sv_mv_txt[8];
static const char *const sv_mv_vals[4] = {sv_mv_txt, sv_mv_txt, sv_mv_txt, sv_mv_txt};
static void sv_mv_text(void)
{
    snprintf(sv_mv_txt, sizeof sv_mv_txt, "%d%%", sv_mv);
}
enum {
    SVI_DOWN,
    SVI_UP
};
static const pitem_t SV_ITEMS[] = {
        {PI_PICK, SVI_DOWN, 2, 0, {"MUSIC -", "×××××§× ×¤×××ª"}, sv_mv_vals, NULL},
        {PI_PICK, SVI_UP, 2, 0, {"MUSIC +", "×××××§× ×××ª×¨"}, sv_mv_vals, NULL},
};
static float sv_tune_k = 1;
static void sv_item_set(int id, int v)
{
    (void)v;
    int old = sv_mv;
    sv_mv += id == SVI_UP ? SV_MV_STEP : -SV_MV_STEP;
    if (sv_mv < SV_MV_MIN) {
        sv_mv = SV_MV_MIN;
    }
    if (sv_mv > SV_MV_MAX) {
        sv_mv = SV_MV_MAX;
    }
    store_set("sv_mvol2", (uint32_t)sv_mv);
    sv_mv_text();
    // (the app stops under the panel: the new volume goes to the music at once)
    s_mus_vol = s_mus_vol * (float)sv_mv / (float)old;
    s_mus_target = s_mus_target * (float)sv_mv / (float)old;
    midi_bg_volume((int)(s_mus_vol + 0.5f));
    ESP_LOGI(TAG, "sunset view: music %d %% (the piece: %d %%)", sv_mv, (int)(sv_tune_k * (float)sv_mv + 0.5f));
}
// the panel went away: the position of the board now is the middle of the tilt look again (a pull of the panel can
// move the board)
static void sv_item_resume(void)
{
    if (s_imu) {
        imu_set_level();
    }
}
#define SV_N_ITEMS (sizeof SV_ITEMS / sizeof SV_ITEMS[0])
static const pitems_t SV_PANEL = {SV_ITEMS, SV_N_ITEMS, NULL, NULL, sv_item_set, NULL, sv_item_resume};

// the piece sv_tune from its start, in a loop (its table and its place; music_update fades it in)
static void sv_tune_play(void)
{
    music_reset();
    const sv_tune_t *u = &SV_TUNES[sv_tune];
    if (u->i >= *u->n) {
        return;
    }
    midi_bg_init(u->t, *u->n, MUSIC_VOICES);
    midi_bg_volume(0);
    midi_bg_start();
    // (avar2 starts with about 5 s of silence: it starts at its entry)
    midi_bg_play_track(u->i, strcmp(u->t[u->i].name, "avar2") ? 0 : u->t[u->i].entry, true);
    int lv = u->t[u->i].level;
    sv_tune_k = (lv > 100 ? 100.0f / (float)lv : 1.0f) * (float)SV_GAIN[sv_tune] / 100.0f;
    s_mus_on = true;
    s_mus_vol = 0;
    ESP_LOGI(TAG, "sunset view: piece %d of %d (%s), the volume %d %% (its balance x the music %d %%)", sv_tune + 1,
             SV_NTUNES, u->t[u->i].name, (int)(sv_tune_k * (float)sv_mv + 0.5f), sv_mv);
}

static void sv_restart(void)
{
    sv_t = 0;
    sv_quick = -1;
    sv_vx = 0;
    sv_tune_play();
}

static void sv_enter(int64_t now)
{
    s_noplayer = true;  // (before sunset_enter: q_loop_start plays no opening chord then)
    sunset_enter(now);
    s_sv = true;
    for (int i = 0; i < N_PEOPLE; i++) {
        s_p[i].on = false;  // (no actors of the story)
    }
    sv_x = (float)(QX_MIN + QX_MAX) * 0.5f;
    sv_tilt = sv_look = 0;
    sv_drag = false;
    sv_tap_ms = -9999;
    sv_mv = (int)store_get("sv_mvol2", SV_MV_DEF);  // (sv_mvol2: 100 = the master level now)
    if (sv_mv < SV_MV_MIN || sv_mv > SV_MV_MAX) {
        sv_mv = SV_MV_DEF;
    }
    sv_mv_text();
    sysui_panel_items(&SV_PANEL);
    sv_tune = 0;
    sv_restart();
    sv_t = (float)store_get("sv_t0",
                            0);  // (the tests: a start later in the loop, console "store sv_t0 <s>"; 0 = the start)
    if (s_imu) {
        imu_set_level();  // (the position at the start is the middle of the tilt)
    }
}

static void sv_leave(void)
{
    s_sv = false;
    s_noplayer = false;
    sunset_leave();
}

// the light of the time in the loop, and the fade
static float sv_light(float t, float *fade)
{
    float f = 1;
    if (t < SV_IN_S) {
        f = sv_ease(t / SV_IN_S);
    }
    float end = SV_SET_S + SV_NIGHT_S;
    if (t > end) {
        f = 1 - sv_ease((t - end) / SV_OUT_S);
    }
    *fade = f;
    // slow at the start (the golden hour) and at the end (the last light), as a real sunset seems
    return SV_LIGHT0 + (SV_LIGHT1 - SV_LIGHT0) * sv_ease(t / SV_SET_S);
}

static void sv_update(int64_t now)
{
    float dt = (float)(now - s_last) / 1000.0f;
    s_last = now;
    if (dt > 0.1f) {
        dt = 0.1f;
    }
    if (dt < 0) {
        dt = 0;
    }
    if (!s_blob_ok) {
        return;
    }
    s_anim_t += dt;
    // (a new piece comes in about 2 s: the fade of music_update is slow for a loud piece)
    if (s_mus_on && s_mus_vol < s_mus_target) {
        s_mus_vol = fminf(s_mus_target, s_mus_vol + dt * 60);
    }
    music_update(dt);
    sv_t += dt;
    float fade;
    float light = sv_light(sv_t, &fade);
    if (sv_quick >= 0) {
        sv_quick += dt;
        fade = fminf(fade, 1 - sv_ease(sv_quick / SV_QUICK_S));
        if (sv_quick >= SV_QUICK_S) {
            sv_restart();
        }
    }
    if (sv_t >= SV_SET_S + SV_NIGHT_S + SV_OUT_S) {
        sv_restart();
    }
    sv_fade = fade;
    // the music follows the light of the picture
    s_mus_target = MUSIC_VOL * fade * sv_tune_k * (float)sv_mv * 0.01f;
    // one tap (no second tap in SV_TAP2_MS): the next piece
    if (sv_tap_ms > 0 && esp_timer_get_time() / 1000 - sv_tap_ms > SV_TAP2_MS) {
        sv_tap_ms = -9999;
        sv_tune = (sv_tune + 1) % SV_NTUNES;
        sv_tune_play();
    }
    // the slide and the fling (a soft stop at the ends of the promenade)
    if (!sv_drag) {
        sv_x += sv_vx * dt;
        sv_vx *= expf(-dt * 2.2f);
        if (fabsf(sv_vx) < 2) {
            sv_vx = 0;
        }
    }
    if (sv_x < QX_MIN) {
        sv_x = QX_MIN;
        sv_vx = 0;
    }
    if (sv_x > QX_MAX) {
        sv_x = QX_MAX;
        sv_vx = 0;
    }
    s_scroll = sv_x - (float)CRU_VIEW_W * 0.5f;
    s_quest_px = sv_x;
    // the camera: the title view, a little closer, so that a tilt can move it
#if BOARD_UI_TABLET
    // (the Tab5: a frame of 360 rows and the art of the CoreS3 (240 rows): zoom 2, as the ride, whole art pixels)
    float z = 2.0f, hw = (float)SCR_W / (2 * z);
#else
    float z = Q_TITLE_Z * 1.15f, hw = (float)SCR_W / (2 * z);
#endif
    float tx = 0, ty;
#if BOARD_ROUND
    // (the round panels: the picture turns to the real down; a tilt look would fight with it)
    if (s_imu) {
        float gx, gy;
        imu_gravity_logical(&gx, &gy);
        if (gx * gx + gy * gy > 0.45f * 0.45f) {  // (a board that lies flat keeps the last turn)
            float d = atan2f(gx, gy) - sv_rot;
            while (d > (float)M_PI) {
                d -= 2 * (float)M_PI;
            }
            while (d < -(float)M_PI) {
                d += 2 * (float)M_PI;
            }
            sv_rot += d * (1 - expf(-dt / 0.2f));
            if (sv_rot > (float)M_PI) {
                sv_rot -= 2 * (float)M_PI;
            }
            if (sv_rot < -(float)M_PI) {
                sv_rot += 2 * (float)M_PI;
            }
        }
    }
    {
        // (the tests: the console "store sv_turn <deg>" turns the picture by that angle; 0 or no key = the gravity)
        static int64_t chk;
        static uint32_t tdeg;
        if (now - chk > 1000) {
            chk = now;
            tdeg = store_get("sv_turn", 0);
        }
        if (tdeg) {
            sv_rot = (float)(int)tdeg / 57.2958f;
        }
    }
#else
    if (s_imu) {
        imu_tilt_logical(&tx, &ty);
    }
#endif
    (void)ty;
    sv_tilt += (tx - sv_tilt) * (1 - expf(-dt / 0.15f));
    float tu = clampf((fabsf(sv_tilt) - 0.02f) / (0.12f - 0.02f), 0, 1);
    // (a tilt to the left = the view goes to the left (the south side): the sun goes to the right)
    float look = (sv_tilt > 0 ? 1.0f : -1.0f) * sv_ease(tu) * hw * 0.45f;
    sv_look += (look - sv_look) * (1 - expf(-dt * 2.4f));
    float cx = (float)CRU_VIEW_W * 0.5f + sv_look;
    // the sun stays in the picture: at most 0.8 of half the view from the middle
    float lim = hw * 0.8f;
    cx = clampf(cx, SUN_VIEW_X - lim, SUN_VIEW_X + lim);
    cam_set(z, cx, (float)CRU_VIEW_TOP + (float)CRU_VIEW_H * 0.5f);
    s_t = light;
    make_palettes(s_t, (int)floorf(s_anim_t * 10));
    // the fade: all the colours of the art go to black together
    if (fade < 0.999f) {
        int k = (int)(fade * 256);
        for (int i = 0; i < 256; i++) {
            uint16_t c = swap16(s_lut_bg[i]);
            int r = (c >> 11) * k >> 8, g = ((c >> 5) & 63) * k >> 8, b = (c & 31) * k >> 8;
            s_lut_bg[i] = swap16((uint16_t)(r << 11 | g << 5 | b));
            c = swap16(s_lut_spr[i]);
            r = (c >> 11) * k >> 8;
            g = ((c >> 5) & 63) * k >> 8;
            b = (c & 31) * k >> 8;
            s_lut_spr[i] = swap16((uint16_t)(r << 11 | g << 5 | b));
        }
    }
}

#if BOARD_ROUND
// as q_low_end (the half-size picture doubled into the circle), but turned by sv_rot: the screen point d (from the
// middle) shows the picture point R^T d, with R the turn that takes the down of the screen (0, 1) to the gravity
// (sin a, cos a): px = cos a dx - sin a dy, py = sin a dx + cos a dy (16.16 fixed point, one step for each pixel)
static void sv_low_end(void)
{
    if (fabsf(sv_rot) < 0.004f) {
        q_low_end();
        return;
    }
    int d = q_lo_d, h = d / 2;
    g_fb = q_lo_real;
    gfx_w = gfx_h = d;
    s_scr_w = s_scr_h = d;
    gfx_clip_reset();
    s_cam.z = q_lo_z;
    float c = cosf(sv_rot), sn = sinf(sv_rot), r = d * 0.5f + 1;
    int32_t du = (int32_t)(c * 0.5f * 65536), dv = (int32_t)(sn * 0.5f * 65536);
    const int32_t hmax = (h - 1) << 16;
    for (int y = 0; y < d; y++) {
        float dy = y + 0.5f - d * 0.5f, hh = r * r - dy * dy;
        int hw = hh > 0 ? (int)ceilf(sqrtf(hh)) : 0, x0 = d / 2 - hw, x1 = d / 2 + hw;
        if (x0 < 0) {
            x0 = 0;
        }
        if (x1 > d) {
            x1 = d;
        }
        float dx = x0 + 0.5f - d * 0.5f;
        int32_t u = (int32_t)((h * 0.5f + (c * dx - sn * dy) * 0.5f) * 65536);
        int32_t v = (int32_t)((h * 0.5f + (sn * dx + c * dy) * 0.5f) * 65536);
        uint16_t *dst = g_fb + (size_t)y * d;
        for (int x = x0; x < x1; x++, u += du, v += dv) {
            int32_t uu = u < 0 ? 0 : u > hmax ? hmax : u, vv = v < 0 ? 0 : v > hmax ? hmax : v;
            dst[x] = q_lo[(vv >> 16) * h + (uu >> 16)];
        }
    }
}
#endif

static void sv_render(int64_t now)
{
#ifdef ESP_PLATFORM
    static int64_t t0;
    static int nf;
    nf++;
    if (now - t0 > 5000) {
#if BOARD_ROUND
        ESP_LOGI(TAG, "sunset view: %.1f fps, t %.0f s, light %.2f, turn %.0f deg", nf * 1000.0f / (float)(now - t0),
                 sv_t, s_t, sv_rot * 57.3f);
#else
        ESP_LOGI(TAG, "sunset view: %.1f fps, t %.0f s, light %.2f", nf * 1000.0f / (float)(now - t0), sv_t, s_t);
#endif
        t0 = now;
        nf = 0;
    }
#else
    (void)now;
#endif
    if (!s_blob_ok) {
        gfx_fill(rgb(30, 20, 40));
        text_center_sh(SCR_H / 2 - 4, "NOT ENOUGH MEMORY FOR THE ART", 1, rgb(255, 220, 200));
        return;
    }
    if (sv_fade < 0.02f) {
        gfx_fill(0);
        return;
    }
    gfx_clip_reset();
#if BOARD_ROUND
    s_scr_w = gfx_w;
    s_scr_h = gfx_h;
    bool low = q_low_begin();
#endif
    render_side();
    fx_overlay();
    // (the things that have their own colours (the sun disc, the glows) follow the fade too)
    if (sv_fade < 0.5f) {
        gfx_darken_rect(0, 0, SCR_W, SCR_H, sv_fade < 0.2f ? 2 : 1);
    }
#if BOARD_ROUND
    if (low) {
        sv_low_end();
    }
#endif
}

static void sv_input(const input_event_t *ev)
{
    if (!s_blob_ok) {
        return;
    }
    int64_t t = esp_timer_get_time() / 1000;
    float z = s_cam.z > 0 ? s_cam.z : 1;
    switch (ev->kind) {
    case IN_DOWN:
        sv_drag = true;
        sv_drag_x = sv_last_x = ev->x;
        sv_last_y = ev->y;
        sv_last_ms = t;
        sv_vx = 0;
        break;
    case IN_MOVE:
        if (sv_drag) {
            float d = (float)(ev->x - sv_last_x) / z;
#if BOARD_ROUND
            // (a turned picture: the move along the x of the picture, (cos a, -sin a) on the screen)
            d = ((float)(ev->x - sv_last_x) * cosf(sv_rot) - (float)(ev->y - sv_last_y) * sinf(sv_rot)) / z;
#endif
            sv_last_y = ev->y;
            sv_x -= d;  // (the promenade follows the finger)
            float ms = (float)(t - sv_last_ms);
            if (ms > 0) {
                sv_vx = sv_vx * 0.5f + (-d * 1000.0f / ms) * 0.5f;
            }
            sv_last_x = ev->x;
            sv_last_ms = t;
        }
        break;
    case IN_UP:
        sv_drag = false;
        if (t - sv_last_ms > 120) {
            sv_vx = 0;  // (a finger that stopped before it came off: no fling)
        }
        sv_vx = clampf(sv_vx, -900, 900);
        break;
    case IN_TAP:
        if (t - sv_tap_ms < SV_TAP2_MS) {
            sv_tap_ms = -9999;
            if (sv_quick < 0) {
                sv_quick = 0;  // the double tap: start again
            }
        } else {
            sv_tap_ms = t;
        }
        sv_vx = 0;
        break;
    default:
        break;
    }
}

static bool sv_keep_on(void)
{
    return true;
}  // (a view to look at: the screen stays on)

static void sv_icon(int x, int y, int s)
{
    sunset_icon(x, y, s);
}

const app_t app_sunview = {
        .name = "SUNSET VIEW",
        .landscape = true,
        .needs = 0,
        .enter = sv_enter,
        .leave = sv_leave,
        .input = sv_input,
        .update = sv_update,
        .render = sv_render,
        .draw_icon = sv_icon,
        .keep_on = sv_keep_on,
        .round = APP_ROUND_HI,
};
