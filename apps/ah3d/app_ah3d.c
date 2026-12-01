// AFTER HOURS 3D (GAMES): the whole of AFTER HOURS as "a painted stage with live 3D actors". Each place of the tower is a Blender scene: the
// pictures come from the PC (real light, the city, the glow of the screens) in each mode of the building, with the depth
// of each pixel and a map of the things to tap; the board draws on them in 3D only the things that move: the hero, the
// cleaning robot, the doors, the lids, the things to take, the moving parts of the puzzles, with the z-buffer started
// from the depth of the picture. The play is AFTER HOURS: a tap on a place or a thing, the hero walks there with no
// help and acts; the rules, the bag, the documents, the journal, the map and the hint are those of AFTER HOURS.
// - The data pack: /sdcard/ah3d/ (the shots of the places, the save file, and the documents and the icons of AFTER
//   HOURS; the music files m_*.mp3 are optional).
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "tfn/app.h"
#include "tfn/audio.h"
#include "tfn/board.h"
#include "tfn/gfx.h"
#include "tfn/imu.h"
#include "tfn/input.h"
#include "tfn/kfont.h"
#include "tfn/mfont.h"
#include "miniz.h"
#include "tfn/settings.h"
#include "tfn/sysui.h"
#include "tfn/uikit.h"
#include "slowtap/slowtap.h"
#include "tfsfx/tfsfx.h"
#include "a3_sfx.h"
#include "a3_rules.h"
#include "a3_scene.h"
#ifdef ESP_PLATFORM
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#endif

static const char *TAG = "ah3d";

static int64_t s_pf[2][16];
#define PF_T() esp_timer_get_time()

#include "a3_r3d.inc"
#include "a3_mesh.inc"
#include "a3_hud.inc"
#include "a3_pack.inc"
#include "a3_logic.inc"
#include "a3_stream.inc"

// small helpers of the play
static inline float approach(float v, float to, float d)
{
    return v < to ? (v + d > to ? to : v + d) : (v - d < to ? to : v - d);
}
static float fatan2_(float y, float x)
{
    float ax = absf(x), ay = absf(y);
    if (ax < 1e-9f && ay < 1e-9f) {
        return 0;
    }
    float a = ax > ay ? ay / ax : ax / ay, s = a * a;
    float r = ((-0.0464964749f * s + 0.15931422f) * s - 0.327622764f) * s * a + a;
    if (ay > ax) {
        r = 1.57079637f - r;
    }
    if (x < 0) {
        r = PI_F - r;
    }
    if (y < 0) {
        r = -r;
    }
    return r;
}
static float frand(void)
{
    return (esp_random() & 0xFFFF) / 65535.0f;
}

#include "a3_actor.inc"
#include "a3_game.inc"
#include "a3_cu.inc"
#include "a3_ui.inc"
#include "a3_anim.inc"

static bool s_ok, s_data;
static int64_t s_last;

// ---------------------------------------------------------------- the list of a frame (the actors on the shot)
static float s_hero_light = 1;
static float s_hero_fill = 0;     // the fill toward white of the hero now (smooth)
static float s_local_lum = 0.3f;  // the light of the floor under the hero (0 .. 1), from local_light()
// the light of the place under the hero: the light of the floor in the picture there, against the mean of the floor
static float local_light(v3 p)
{
    const shot_t *S = shot_now();
    float ix, iy, z;
    if (!S || !shot_proj(V3(p.x, 0.02f, p.z), &ix, &iy, &z)) {
        return 1;
    }
    int x0 = (int)ix - 5, y0 = (int)iy - 2;
    float sum = 0;
    int n = 0;
    for (int y = y0; y < y0 + 4; y++) {
        for (int x = x0; x < x0 + 10; x++) {
            if (x < 0 || y < 0 || x >= S->w || y >= S->h) {
                continue;
            }
            const uint32_t c = S->px[y * S->w + x] & 0xFFFF;
            sum += ((c >> 11) * 8.2f) * 0.3f + (((c >> 5) & 63) * 4.0f) * 0.55f + ((c & 31) * 8.2f) * 0.15f;
            n++;
        }
    }
    if (n) {
        s_local_lum = sum / n / 255.0f;
    }
    if (!n || S->floor_lum <= 0.01f) {
        return 1;
    }
    return clampf(sum / n / 255.0f / S->floor_lum, 0.8f, 1.45f);  // (in a dark corner the hero still reads)
}
static void list_build(void)
{
    s_glb->n = 0;
    s_lframe++;
    lanes_reset();
    if (!PL || s_shot < 0) {
        return;
    }
    const bool cu = A3_SHOT[s_shot].cu != 255;
    xf_t x;
    if (!cu) {
        // the hero (the title: still in the pod; the intro: the wake-up)
        if (s_gm == GM_TITLE) {
            rig_wake(0.0f);
        } else if (s_gm == GM_INTRO) {
            rig_wake(s_gm_t);
        } else {
            rig_make();
        }
        s_hero_light += (local_light(V3(s_rig.hip.x, 0, s_rig.hip.z)) - s_hero_light) * 0.15f;
        s_rig.light = s_hero_light;
        // (on a dark floor a fill toward white: the hero reads against the dark, as a lamp near the camera)
        s_hero_fill += (clampf((0.24f - s_local_lum) * 0.9f, 0, 0.16f) - s_hero_fill) * 0.15f;
        s_rig.fill = s_hero_fill;
        hero_draw(&s_rig);
        if (s_gm == GM_PLAY || s_gm == GM_END) {
            dl_shadow(V3(H.p.x, 0.012f, H.p.z), 0.34f, 0.26f, H.yaw, 0.5f);
        }
        // the cleaning robot and its blue light
        if (PL->nrobot >= 2) {
            xf_make(&x, V3(s_rb_x, 0, s_rb_z), s_rb_yaw, 0, 0, V3(1, 1, 1));
            dl_model_s(&s_hpart[PT_ROBOT], &x, 1, 0, 11);
            dl_shadow(V3(s_rb_x, 0.01f, s_rb_z), 0.22f, 0.22f, 0, 0.45f);
            dl_glow(V3(s_rb_x + fsin(s_rb_yaw) * 0.12f, 0.09f, s_rb_z + fcos(s_rb_yaw) * 0.12f), 0.06f, AC_CYAN,
                    (int)(150 + 80 * fsin(s_rt * 5)));
        }
    }
    // the actors of the place on its shots; the moving parts of the close-up on it
    for (int k = 0; k < PL->na && k < A3_PMAX; k++) {
        const a3_actor_t *A = &A3_ACTOR[PL->a0 + k];
        if (cu ? A->cu != s_shot : A->cu != 255) {
            continue;
        }
        if (!actor_here(k)) {
            continue;
        }
        float amt = s_aamt[k];
        v3 off = V3(0, 0, 0);
        if (A->kind == MO_GANTRY && s_gantry >= 0) {
            const float *c = A3_PART[s_cpk[s_gantry]].c;
            off = V3((c[0] - A->px) * amt, 0, (c[2] - A->pz) * amt);
        }
        if (s_rattle_t > 0 && s_rattle_exit >= 0 &&
            (A3_EXIT[s_rattle_exit].leaf[0] == k || A3_EXIT[s_rattle_exit].leaf[1] == k)) {
            amt = 0.05f * fsin(s_rt * 45) * s_rattle_t;
        }
        actor_xf(A, amt, s_rt, off, &x);
        dl_model_s(&s_amod[k], &x, 1, 0, 12 + k);
        if (A->haspane) {
            const v3 c[4] = {xf_pt(&x, V3(A->pane[0], A->pane[1], A->pane[2])),
                             xf_pt(&x, V3(A->pane[3], A->pane[1], A->pane[5])),
                             xf_pt(&x, V3(A->pane[3], A->pane[4], A->pane[5])),
                             xf_pt(&x, V3(A->pane[0], A->pane[4], A->pane[2]))};
            glass_quad(c, 70, 60);
        }
    }
}

// ---------------------------------------------------------------- the tiles of the two cores
static uint32_t *s_tbuf[2];
static void *s_tbuf_mem[2];
static bool s_tint_ram;
static int s_draw_ox, s_draw_oy;  // the view in the picture of the frame (the pan + the tilt)
// tile k: the picture and its depth of the shot, the gentle animation, the actors, the shadows, the lights, the soft
// edges -> the frame
static void tile_render(int k, int core)
{
    tile_t t;
    t.p = s_tbuf[core];
    t.core = core;
    t.x0 = (k % TCOLS) * TLW;
    t.y0 = (k / TCOLS) * TLH;
    t.x1 = t.x0 + TLW < VW ? t.x0 + TLW : VW;
    t.y1 = t.y0 + TLH < VH ? t.y0 + TLH : VH;
    const shot_t *S = shot_now();
    const int w = t.x1 - t.x0;
    if (S) {
        for (int y = t.y0; y < t.y1; y++) {
            memcpy(t.p + (y - t.y0) * TLW, S->px + (size_t)(y + s_draw_oy) * S->w + s_draw_ox + t.x0, (size_t)w * 4);
        }
    } else {
        for (int y = t.y0; y < t.y1; y++) {
            memset(t.p + (y - t.y0) * TLW, 0, (size_t)w * 4);
        }
    }
    anim_tile(&t, s_draw_ox, s_draw_oy);
    memset(t.e, 0, sizeof t.e);
    dl_draw(&t, k, DK_SOLID, DK_SOLID_NM);
    dl_draw(&t, k, DK_DARK, DK_DARK);
    dl_draw(&t, k, DK_ADD, DK_ADD);
    for (int q = 0; q < s_gld->n; q++) {
        const glow_t *g = &s_gld->g[q];
        glow_add(&t, g->x, g->y, g->r, g->z, ADD_COL[g->col][0], ADD_COL[g->col][1], ADD_COL[g->col][2], g->a);
    }
    edges_soften(&t);
    tile_out_hud(&t);
}
static int s_share = 8;
static inline bool tile_core0(int k)
{
    return ((k * 7) & 15) < s_share;
}
static void tiles_of(int core)
{
    for (int k = 0; k < NTILE; k++) {
        if (tile_core0(k) == (core == 0)) {
            tile_render(k, core);
        }
    }
}
static int64_t s_t1_us, s_tl_us, s_tb_us;
#ifdef ESP_PLATFORM
static TaskHandle_t s_wk_task;
static SemaphoreHandle_t s_wk_go, s_wk_done;
static volatile bool s_wk_quit;
static int s_wk_frames;
// (each WK_REST_FR frames a rest of WK_REST_MS: the idle task of core 1 must run, or the task watchdog warns)
#define WK_REST_FR 20
#define WK_REST_MS 3
static void worker(void *arg)
{
    (void)arg;
    for (;;) {
        xSemaphoreTake(s_wk_go, portMAX_DELAY);
        if (s_wk_quit) {
            break;
        }
        int64_t t0 = esp_timer_get_time();
        tiles_of(1);
        s_t1_us = esp_timer_get_time() - t0;
        if (++s_wk_frames % WK_REST_FR == 0) {
            vTaskDelay(WK_REST_MS);
        }
        xSemaphoreGive(s_wk_done);
    }
    xSemaphoreGive(s_wk_done);
    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}
#endif
#define WORKER_STACK 3072
static void worker_start(void)
{
#ifdef ESP_PLATFORM
    if (s_wk_task) {
        return;
    }
    s_wk_quit = false;
    if (!s_wk_go) {
        s_wk_go = xSemaphoreCreateBinary();
    }
    if (!s_wk_done) {
        s_wk_done = xSemaphoreCreateBinary();
    }
    bool istack = heap_caps_get_free_size(MALLOC_CAP_INTERNAL) >= WORKER_STACK + 14000;
    if (!s_wk_go || !s_wk_done ||
        xTaskCreatePinnedToCoreWithCaps(worker, "ah3d", WORKER_STACK, NULL, 3, &s_wk_task, 1,
                                        istack ? MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT
                                               : MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        s_wk_task = NULL;
    }
#endif
}
static void worker_stop(void)
{
#ifdef ESP_PLATFORM
    if (s_wk_task) {
        s_wk_quit = true;
        xSemaphoreGive(s_wk_go);
        xSemaphoreTake(s_wk_done, pdMS_TO_TICKS(500));
        vTaskDeleteWithCaps(s_wk_task);
        s_wk_task = NULL;
    }
    if (s_wk_go) {
        vSemaphoreDelete(s_wk_go);
        s_wk_go = NULL;
    }
    if (s_wk_done) {
        vSemaphoreDelete(s_wk_done);
        s_wk_done = NULL;
    }
#endif
}
// a frame: the list of the actors (core 0), the bins, then the tiles on both cores
static void frame_draw(void)
{
    int64_t t0 = esp_timer_get_time();
    s_draw_ox = (int)(s_vx + 0.5f);
    s_draw_oy = (int)(s_vy + 0.5f);
    cam_shot();
    // (the camera of the frame: the pan in whole pixels, so the picture and the actors move together)
    const shot_t *S = shot_now();
    if (S) {
        cam_set_basis(C.eye, C.R, C.U, C.F, C.f, S->w * 0.5f - s_draw_ox, S->h * 0.5f - s_draw_oy);
    }
    if (s_an_shot != s_shot) {
        anim_enter();
    }
    list_build();
    bins_build();
    int64_t t1 = esp_timer_get_time();
    s_tl_us += t1 - t0;
#ifdef ESP_PLATFORM
    if (s_wk_task) {
        xSemaphoreGive(s_wk_go);
        tiles_of(0);
        int64_t t_0 = esp_timer_get_time() - t1;
        if (xSemaphoreTake(s_wk_done, pdMS_TO_TICKS(500)) != pdTRUE) {
            ESP_LOGW(TAG, "core 1 is slow");
            xSemaphoreTake(s_wk_done, portMAX_DELAY);
        }
        if (t_0 + 1500 < s_t1_us && s_share < 14) {
            s_share++;
        } else if (s_t1_us + 1500 < t_0 && s_share > 2) {
            s_share--;
        }
        s_tb_us += esp_timer_get_time() - t1;
        return;
    }
#endif
    tiles_of(0);
    tiles_of(1);
    s_tb_us += esp_timer_get_time() - t1;
}

// ---------------------------------------------------------------- the HUD of the tiles
#define UIX 30
#define UIY 28
#define UIR 22
static void hud_back(void)
{
    hud_disc(UIX, UIY, UIR, 0x182030, 130);
    hud_ring(UIX, UIY, UIR, 2.5f, 0xFFFFFF, 210);
    hud_line(UIX + 7, UIY, UIX - 7, UIY, 3.5f, 0xFFFFFF, 255);
    hud_line(UIX - 7, UIY, UIX - 1, UIY - 6, 3.5f, 0xFFFFFF, 255);
    hud_line(UIX - 7, UIY, UIX - 1, UIY + 6, 3.5f, 0xFFFFFF, 255);
}
static void hud_shapes(void)
{
    s_hudb->n = 0;
    if (s_gm == GM_CU && !s_cut) {
        hud_back();
    }
    if (s_gm == GM_END) {
        hud_dark(0, 0, OW, VH, (int)(110 * clampf((s_gm_t - 1.5f) / 1.2f, 0, 1)));
    }
    if (s_fade > 0.01f) {
        hud_dark(0, 0, OW, VH, (int)(255 * s_fade));
    }
}

// ---------------------------------------------------------------- the flow of the game
static void enter_done(void)
{
    // (in the black: the place T.pos, the hero at the way back to s_from, its shot)
    if (!place_load()) {
        s_gm = GM_NODATA;
        return;
    }
    arrive(s_from);
    s_shot = shot_pick(H.p.x, H.p.z);
    pan_to_hero();
    robot_reset();
    s_an_shot = -1;
    if (T.pos == AH_GOAL) {
        s_gm = GM_END;
        s_gm_t = 0;
        // (the hero walks out into the morning)
        H.np = 1;
        H.pi = 0;
        H.path[0][0] = H.p.x + fsin(H.yaw) * 3.0f;
        H.path[0][1] = H.p.z + fcos(H.yaw) * 3.0f;
        ah_forget();
        ESP_LOGI(TAG, "the end: HELIX is awake");
    } else {
        s_gm = GM_PLAY;
        ah_save();
    }
}
static void title_load(void)
{
    // (the title: the nap room at night, the hero asleep in the pod)
    const uint8_t keep_pos = T.pos, keep_mode = T.mode;
    T.pos = P_NAP;
    T.mode = MO_NI;
    s_pack_err = 0;
    const bool ok = place_load();
    T.pos = keep_pos;
    T.mode = keep_mode;
    s_shot = ok ? s_svk[0] : -1;
    s_ox = s_ox_go = 0;
    s_gm = ok && s_pack_err == 0 ? GM_TITLE : GM_NODATA;
}
static void title_go(void)
{
    s_doc_cu = -1;
    s_has = ah_load();
    if (!s_has) {
        ah_new();
    }
    s_gm_t = 0;
    s_title_dn = -1;
    s_sel = -1;
    s_bag = false;
    title_load();
}
static void new_game(void)
{
    imu_set_level();  // (the tilt view: the zero is the position of the board now)
    ah_new();
    s_sel = -1;
    title_load();  // (the nap room at night)
    if (s_gm == GM_NODATA) {
        return;
    }
    s_loaded_mode = T.mode;
    memset(&H, 0, sizeof H);
    s_gm = GM_INTRO;
    s_gm_t = 0;
    fx(FX_WAKE, 55, 0.8f);
    ah_save();
}
static void continue_go(void)
{
    s_from = -1;
    enter_done();
}
static void continue_game(void)
{
    imu_set_level();
    s_gm = GM_PLAY;
    cut_to(-1, continue_go, 4.0f);
}
static void title_tap(int x, int y)
{
    if (s_gm_t < 0.4f) {
        return;
    }
    for (int i = 0; i < 2; i++) {
        if (i == 0 && !s_has) {
            continue;
        }
        int bx, by;
        title_btn(i, &bx, &by);
        if ((x - bx) * (x - bx) + (y - by) * (y - by) > 34 * 34) {
            continue;
        }
        if (i == 0 && s_has) {
            continue_game();
            tone(600, 800, 120, 16, W_TRI);
        } else if (!s_has || (s_title_dn == 1 && s_new_t > 0)) {
            new_game();
            tone(600, 800, 120, 16, W_TRI);
        } else {
            s_title_dn = 1;
            s_new_t = 2.0f;
            tone(500, 500, 60, 12, W_TRI);
        }
        return;
    }
}

// ---------------------------------------------------------------- the panel (the values are in the save file)
enum {
    PI_LANG,
    PI_SND,
    PI_MUS,
    PI_BEG,
    PI_NEWG,
    PI_TITLE
};
static const char *const BEG_V[] = {"OFF", "כבוי", "ON", "פועל"};
static const char *const LANG_V[] = {"ENGLISH", "אנגלית", "HEBREW", "עברית"};
static const char *const ONOFF_V[] = {"ON", "פועל", "OFF", "כבוי"};
static const pitem_t ITEMS[] = {
        {PI_PICK, PI_LANG, 2, 0, {"LANGUAGE", "שפה"}, LANG_V, NULL},
        {PI_PICK, PI_SND, 2, 0, {"SOUND", "צלילים"}, ONOFF_V, NULL},
        {PI_PICK, PI_MUS, 2, 0, {"MUSIC", "מוזיקה"}, ONOFF_V, NULL},
        {PI_PICK, PI_BEG, 2, 0, {"BEGINNER (JOURNAL, MAP)", "מתחילים (יומן, מפה)"}, BEG_V, NULL},
        {PI_ACT2, PI_NEWG, 0, 0, {"NEW GAME", "משחק חדש"}, NULL, NULL},
        {PI_ACT, PI_TITLE, 0, 0, {"THE TITLE", "המסך הראשי"}, NULL, NULL},
};
static bool item_shown(int id)
{
    return (id != PI_NEWG && id != PI_TITLE) || (s_gm != GM_TITLE && s_gm != GM_NODATA);
}
static int item_get(int id)
{
    switch (id) {
    case PI_LANG:
        return s_lang;
    case PI_SND:
        return s_sound ? 0 : 1;
    case PI_MUS:
        return s_music ? 0 : 1;
    case PI_BEG:
        return s_beg ? 1 : 0;
    }
    return 0;
}
static void item_set(int id, int v)
{
    if (!s_ok) {
        return;
    }
    switch (id) {
    case PI_LANG:
        s_lang = v & 1;
        s_file.lang = (uint8_t)s_lang;
        file_write();
        if (s_gm == GM_DOC && s_doc_i >= 0) {
            const int back = s_gm_back;
            open_doc(s_doc_i);
            s_gm_back = back;
        }
        s_jdoc = -1;
        break;
    case PI_SND:
        s_sound = v == 0;
        s_file.snd = (uint8_t)v;
        file_write();
        break;
    case PI_MUS:
        s_music = v == 0;
        s_file.mus = (uint8_t)v;
        file_write();
        break;
    case PI_BEG:
        s_beg = v == 1;
        s_file.beg = (uint8_t)v;
        file_write();
        if (!s_beg && (s_gm == GM_JOURNAL || s_gm == GM_MAP)) {
            s_gm = GM_PLAY;
        }
        break;
    case PI_NEWG:
        new_game();
        break;
    case PI_TITLE:
        title_go();
        break;
    }
}
static void item_resume(void)
{
    s_last = 0;
}
static const pitems_t PANEL = {ITEMS,      sizeof ITEMS / sizeof ITEMS[0], item_shown, item_get, item_set, NULL,
                               item_resume};

// ---------------------------------------------------------------- the app
static void *a3_alloc(size_t n)
{
    void *p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (p) {
        memset(p, 0, n);
    }
    return p;
}
static void a3_free_all(void)
{
    hmask_free();
    heap_caps_free(s_binm[0]);
    s_binm[0] = NULL;
    heap_caps_free(s_pvm[0]);
    s_pvm[0] = NULL;
    heap_caps_free(s_dtm[0]);
    s_dtm[0] = NULL;
    s_bin = s_bind = NULL;
    s_pv = s_pvd = NULL;
    s_dt = s_dtd = NULL;
    heap_caps_free(s_dq_mem);
    s_dq_mem = NULL;
    DQ = DQ_PS;
    for (int k = 0; k < 2; k++) {
        heap_caps_free(s_tbuf_mem[k]);
        s_tbuf_mem[k] = NULL;
        s_tbuf[k] = NULL;
    }
    heap_caps_free(s_bv);
    s_bv = NULL;
    heap_caps_free(s_bt);
    s_bt = NULL;
    heap_caps_free(s_mv);
    s_mv = NULL;
    heap_caps_free(s_mt);
    s_mt = NULL;
    places_free();
    heap_caps_free(s_doc);
    s_doc = NULL;
    for (int i = 0; i < AH_NITEM; i++) {
        spr_free(&s_icon[i]);
    }
    for (int i = 0; i < 3; i++) {
        spr_free(&s_btn[i]);
    }
    chev_free();
}
static int s_fps_n;
static int64_t s_fps_t0;
static void a3_enter(int64_t now)
{
    s_ok = s_data = false;
    s_binm[0] = a3_alloc(sizeof(uint16_t) * BINMAX);
    s_pvm[0] = a3_alloc(sizeof(pv_t) * PMAXV);
    s_dtm[0] = a3_alloc(sizeof(dt_t) * DMAXT);
    s_pv = s_pvd = s_pvm[0];
    s_dt = s_dtd = s_dtm[0];
    s_bin = s_bind = s_binm[0];
    s_bin_at = s_bin_atd = s_bin_atm[0];
    s_glb = s_gld = &s_gls[0];
    s_hudb = s_hudd = &s_huds[0];
    s_tint_ram = false;
#ifdef ESP_PLATFORM
    // (the tiles in the internal RAM make the frame about 40 % faster; 16 KB stays for the system, as in the proof)
    if (heap_caps_get_free_size(MALLOC_CAP_INTERNAL) >= 2 * (TLW * TLH * 4 + 32) + 16000) {
        s_tbuf_mem[0] = heap_caps_malloc(TLW * TLH * 4 + 32, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        s_tbuf_mem[1] = heap_caps_malloc(TLW * TLH * 4 + 32, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
        s_tint_ram = s_tbuf_mem[0] && s_tbuf_mem[1];
    }
#endif
    for (int k = 0; k < 2; k++) {
        if (!s_tbuf_mem[k]) {
            s_tbuf_mem[k] = a3_alloc(TLW * TLH * 4 + 32);
        }
        if (s_tbuf_mem[k]) {
            s_tbuf[k] = (uint32_t *)(((uintptr_t)s_tbuf_mem[k] + 31) & ~(uintptr_t)31);
        }
    }
    s_bv = a3_alloc(sizeof(bv_t) * BMAXV);
    s_bt = a3_alloc(sizeof(tri_t) * BMAXT);
    s_mv = a3_alloc(sizeof(mv_t) * MMAXV);
    s_mt = a3_alloc(sizeof(tri_t) * MMAXT);
    if (!s_binm[0] || !s_pvm[0] || !s_dtm[0] || !s_tbuf[0] || !s_tbuf[1] || !s_bv || !s_bt || !s_mv || !s_mt) {
        ESP_LOGE(TAG, "no memory");
        a3_free_all();
        return;
    }
    int64_t t0 = esp_timer_get_time();
    (void)t0;
    tone_init();
    s_dq_mem = heap_caps_malloc(sizeof(dq_t) * 8, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    DQ = s_dq_mem ? (dq_t *)s_dq_mem : DQ_PS;
    dq_init();
    s_mnv = s_mnt = 0;
    parts_load();
    heap_caps_free(s_bv);
    s_bv = NULL;
    heap_caps_free(s_bt);
    s_bt = NULL;
    file_read();
    s_lang = s_file.lang & 1;
    s_sound = s_file.snd == 0;
    s_music = s_file.mus == 0;
    s_beg = s_file.beg == 1;
    s_pack_err = 0;
    for (int i = 0; i < AH_NITEM; i++) {
        pk_sprite(AH_ITEM_ICON[i], &s_icon[i]);
    }
    pk_sprite("i_b_bag.ahl", &s_btn[0]);
    pk_sprite("i_b_journal.ahl", &s_btn[1]);
    pk_sprite("i_b_map.ahl", &s_btn[2]);
    static const char *const *names = FX_NAMES;
    tfsfx_load_mem(A3_SFX_DATA, A3_SFX_LEN, names, FX_N < A3_SFX_N ? FX_N : A3_SFX_N, 46);
    mu_start();
    sysui_panel_items(&PANEL);
    s_shot = -1;
    s_cut = false;
    s_fade = 0;
    s_go_exit = -1;
    s_arr_exit = -1;
    s_doc_next = -1;
    s_doc_i = -1;
    s_cu_act = -1;
    title_go();
    s_data = s_gm != GM_NODATA;
    ESP_LOGI(TAG, "loaded in %d ms%s, actors %d corners %d triangles", (int)((esp_timer_get_time() - t0) / 1000),
             s_data ? "" : " (NO DATA)", s_mnv, s_mnt);
    s_rt = 0;
    s_last = now;
    s_fps_n = 0;
    s_fps_t0 = 0;
    s_tl_us = s_tb_us = 0;
    worker_start();
    ESP_LOGI(TAG, "tiles in %s", s_tint_ram ? "internal RAM" : "PSRAM");
    s_ok = true;
}
static void a3_leave(void)
{
    worker_stop();
    mu_end();
    tfsfx_free();
    a3_free_all();
    s_ok = false;
}
static void a3_input_ev(const input_event_t *ev)
{
    if (!s_ok) {
        return;
    }
    const int x = ev->x, y = ev->y;
    if (ev->kind == IN_DOWN) {
        s_tap_armed = true;
        return;
    }
    if (ev->kind != IN_TAP || !s_tap_armed) {
        return;
    }
    const bool corner = (x - UIX) * (x - UIX) + (y - UIY) * (y - UIY) < (UIR + 14) * (UIR + 14);
    switch (s_gm) {
    case GM_TITLE:
        title_tap(x, y);
        return;
    case GM_NODATA:
    case GM_INTRO:
        return;
    case GM_END:
        if (s_gm_t > 4.0f) {
            title_go();
        }
        return;
    case GM_JOURNAL:
        journal_tap(x, y);
        return;
    case GM_MAP:
        map_tap(x, y);
        return;
    case GM_DOC:
        if (s_gm_t < 0.3f) {
            return;
        }
        if (s_doc_cu >= 0) {  // (from a close-up: its next clue, or back to it)
            int dl[2];
            const int n = cu_clues(dl);
            if (++s_doc_k < n) {
                open_doc(dl[s_doc_k]);
                return;
            }
            s_doc_cu = -1;
        }
        s_gm = s_gm_back;
        s_gm_t = 0;
        s_tap_armed = false;
        return;
    case GM_CU:
        if (s_cut) {
            return;
        }
        if (corner) {
            close_cu();
            return;
        }
        if (cu_clue_hit(x, y) && s_solved_t <= 0) {
            int dl[2];
            cu_clues(dl);
            s_doc_cu = s_shot;
            s_doc_k = 0;
            open_doc(dl[0]);
            return;
        }
        cu_tap(x + (int)(s_vx + 0.5f), y + (int)(s_vy + 0.5f));
        return;
    case GM_PLAY: {
        s_tap_x = x;
        s_tap_y = y;
        s_ring_t = 0.35f;
        const int b = btn_hit(x, y);
        if (b == 0) {
            s_bag = !s_bag;
            tone(400, 520, 40, 10, W_TRI);
            return;
        }
        if (b == 1) {
            s_gm = GM_JOURNAL;
            s_jpage = 0;
            s_hint_lvl = 0;
            s_jdoc = -1;
            tone(400, 520, 40, 10, W_TRI);
            return;
        }
        if (b == 2) {
            s_gm = GM_MAP;
            s_map_sel = -1;
            tone(400, 520, 40, 10, W_TRI);
            return;
        }
        if (s_bag && bag_tap(x, y)) {
            return;
        }
        tap_play(x, y);
        return;
    }
    default:
        return;
    }
}
// a slow tap (a press of 350 - 900 ms) on each screen (the quest has no holds) acts as a tap (libs/slowtap)
static slowtap_t s_slowtap;
static void a3_input(const input_event_t *ev)
{
    input_event_t tap;
    const bool slow = st_slow(&s_slowtap, ev, &tap);
    a3_input_ev(ev);
    if (slow) {
        a3_input_ev(&tap);
    }
}
static void a3_update(int64_t now)
{
    if (!s_ok) {
        return;
    }
    float dt = s_last ? (now - s_last) * 0.001f : 0.016f;
    s_last = now;
    if (dt > 0.1f) {
        dt = 0.1f;
    }
    if (dt < 0) {
        dt = 0;
    }
    s_rt += dt;
    s_gm_t += dt;
    s_an_t += dt;
    s_breath += dt * 1.6f;
    if (s_new_t > 0 && (s_new_t -= dt) <= 0) {
        s_title_dn = -1;
    }
    if (s_ring_t > 0) {
        s_ring_t -= dt;
    }
    if (s_why_t > 0) {
        s_why_t -= dt;
    }
    if (s_spark_t > 0) {
        s_spark_t -= dt;
    }
    if (s_fly_t > 0 && (s_fly_t -= dt) <= 0) {
        s_fly_item = -1;
    }
    if (s_gm == GM_INTRO && s_gm_t > WAKE_T) {
        s_gm = GM_PLAY;
        s_gm_t = 0;
        H.p = V3(PL->start[0], 0, PL->start[1]);
        H.yaw = PL->start[2];
        s_shot = shot_pick(H.p.x, H.p.z);
        ah_save();
    }
    if (s_gm == GM_PLAY || s_gm == GM_END) {
        hero_step(dt);
    }
    if (s_gm == GM_PLAY && s_doc_next >= 0 && (s_doc_wait -= dt) <= 0) {
        const int d = s_doc_next;
        s_doc_next = -1;
        open_doc(d);
    }
    if (s_gm == GM_CU) {
        cu_step(dt);
    } else if (s_flash > 0) {
        s_flash -= dt * 0.5f;  // (the white of the dawn after the reboot goes in about 2 s)
    }
    actors_step(dt);
    robot_step(dt);
    cut_step(dt);
    shot_follow(dt);
    view_step(dt);
    // (a line in the log each time the game comes to rest and waits for a tap: the board tests wait for it; the rest
    // must hold 0.25 s, so a short rest in a change gives no line)
    static bool was_idle;
    static float idle_t;
    const bool idle = (s_gm == GM_PLAY && H.np == 0 && !H.act && (!H.anim || H.anim == AN_SHAKE) && !s_cut &&
                       s_fade < 0.01f && absf(s_ox - s_ox_go) < 0.5f && s_doc_next < 0) ||
                      (s_gm == GM_CU && !s_cut && s_fade < 0.01f && s_solved_t <= 0 && s_gantry < 0 && s_err_t <= 0) ||
                      (s_gm == GM_DOC && s_gm_t > 0.3f) || (s_gm == GM_TITLE && s_gm_t > 0.4f) ||
                      (s_gm == GM_END && s_gm_t > 4.0f);
    idle_t = idle ? idle_t + dt : 0;
    if (idle_t >= 0.25f && !was_idle) {
        ESP_LOGI(TAG, "idle gm %d place %d shot %d", s_gm, T.pos, s_shot);
    }
    was_idle = idle_t >= 0.25f;
    // the music: the night piece on the title, the piece of the mode in the tower, the day piece at the end
    mu_play(!s_music || s_gm == GM_NODATA ? -1
            : s_gm == GM_TITLE            ? AHM_NIGHT
            : s_gm == GM_END              ? AHM_DAY
                                          : AHM_NIGHT + T.mode);
}
static void a3_render(int64_t now)
{
    if (!s_ok || s_gm == GM_NODATA) {
        if (s_ok) {
            draw_nodata();
        } else {
            gfx_fill(rgb(16, 18, 30));
            gfx_text_center(VH / 2 - 10, "NO MEMORY", 2, rgb(255, 255, 255));
        }
        return;
    }
    if (s_gm == GM_DOC && s_doc) {
        for (int y = 0; y < VH; y++) {
            memcpy(g_fb + y * OW, s_doc + (y + DOC_Y0) * 640 + (640 - OW) / 2, (size_t)OW * 2);
        }
        return;
    }
    if (s_gm == GM_JOURNAL) {
        draw_journal();
        return;
    }
    if (s_gm == GM_MAP) {
        draw_map();
        return;
    }
    hud_shapes();
    frame_draw();
    switch (s_gm) {
    case GM_TITLE:
        draw_title_ui();
        break;
    case GM_CU:
        if (!s_cut) {
            cu_draw();
        }
        break;
    case GM_PLAY:
        exit_signs();
        draw_feedback();
        if (s_bag) {
            draw_bag();
        }
        if (!s_cut) {
            draw_buttons();
        }
        if (s_flash > 0) {
            fb_tint(0, 0, OW, VH, rgb(255, 255, 255), s_flash > 1.0f ? 200 : (int)(s_flash * 200));
        }
        break;
    case GM_END:
        draw_end_ui();
        break;
    default:
        break;
    }
    s_fps_n++;
    if (!s_fps_t0) {
        s_fps_t0 = now;
    }
    if (now - s_fps_t0 >= 5000) {
        float sec = (now - s_fps_t0) * 0.001f;
        int n = s_fps_n > 0 ? s_fps_n : 1;
        (void)sec;
        (void)n;
        ESP_LOGI(TAG, "AH3D: %.1f fps, list %.1f ms, tiles %.1f ms, %d triangles, %d bins, %d lost, place %d shot %d",
                 s_fps_n / sec, s_tl_us / 1000.0f / n, s_tb_us / 1000.0f / n, s_lane[0].dn, s_bin_at[NTILE],
                 s_lane[0].dropped + s_bin_lost, T.pos, s_shot);
        s_fps_n = 0;
        s_fps_t0 = now;
        s_tl_us = s_tb_us = 0;
    }
}
#include "tfdraw/tfdraw.h"
// ---------------------------------------------------------------- the icon: smooth shapes (tfdraw) in a round tile
// (the same small set in each app; all static and unused is no warning)
#define IC_FN static __attribute__((unused))
static struct {
    uint16_t *fb;
    int w, h, c[4];
} ic_keep __attribute__((unused));
// start an icon: tfdraw draws on the screen and only in the box; ic_end gives tfdraw its old target and clip back
IC_FN void ic_begin(int x, int y, int s)
{
    ic_keep.fb = tfd_fb;
    ic_keep.w = tfd_w;
    ic_keep.h = tfd_h;
    ic_keep.c[0] = tfd_cx0;
    ic_keep.c[1] = tfd_cy0;
    ic_keep.c[2] = tfd_cx1;
    ic_keep.c[3] = tfd_cy1;
    tfd_screen();
    tfd_clip(x, y, x + s, y + s);
}
IC_FN void ic_end(void)
{
    tfd_target(ic_keep.fb, ic_keep.w, ic_keep.h);
    tfd_clip(ic_keep.c[0], ic_keep.c[1], ic_keep.c[2], ic_keep.c[3]);
}
// the rows j0 .. j1 - 1 of the round tile (the corner radius of the menu frame), a gradient from c0 to c1
IC_FN void ic_band(int x, int y, int s, int j0, int j1, uint16_t c0, uint16_t c1)
{
    int r = s / 8 + 2;
    if (j0 < 0) {
        j0 = 0;
    }
    if (j1 > s) {
        j1 = s;
    }
    for (int j = j0; j < j1; j++) {
        uint16_t c = tfd_mix(c0, c1, j1 - j0 > 1 ? (j - j0) * 256 / (j1 - j0 - 1) : 0);
        float dy = j < r ? r - (j + 0.5f) : j >= s - r ? (j + 0.5f) - (s - r) : 0;
        if (dy <= 0) {
            tfd_hspan(x, x + s, y + j, c, 256);
            continue;
        }
        int in = tfd_ce(r - sqrtf(tfd_max(0, r * r - dy * dy)));
        tfd_hspan(x + in + 1, x + s - in - 1, y + j, c, 256);
        for (int k = 0; k <= in; k++) {
            float dx = r - (k + 0.5f), cov = r + 0.5f - sqrtf(dx * dx + dy * dy);
            if (cov <= 0) {
                continue;
            }
            int a = cov >= 1 ? 256 : (int)(256 * cov);
            tfd_px(x + k, y + j, c, a);
            tfd_px(x + s - 1 - k, y + j, c, a);
        }
    }
}
// the box inside the round corners (a shape in it does not cover a corner)
IC_FN void ic_inner(int x, int y, int s)
{
    int k = (s / 8 + 2) * 3 / 10 + 1;
    tfd_clip(x + k, y + k, x + s - k, y + s - k);
}
// a filled ellipse with a smooth edge
IC_FN void ic_oval(float cx, float cy, float rx, float ry, uint16_t c, int a)
{
    if (rx < 0.5f || ry < 0.5f) {
        return;
    }
    for (int yy = tfd_fl(cy - ry); yy <= tfd_ce(cy + ry); yy++) {
        float d = fabsf(yy + 0.5f - cy), v = ry + 0.5f - d;
        if (v <= 0) {
            continue;
        }
        float q = d < ry ? d / ry : 1, hw = rx * sqrtf(1 - q * q), l = cx - hw, r = cx + hw;
        int aa = v >= 1 ? a : (int)(a * v);
        int il = tfd_ce(l), ir = tfd_fl(r);
        if (il > ir) {
            tfd_px(ir, yy, c, (int)(aa * (r - l)));
            continue;
        }
        tfd_hspan(il, ir, yy, c, aa);
        tfd_px(il - 1, yy, c, (int)(aa * (il - l)));
        tfd_px(ir, yy, c, (int)(aa * (r - ir)));
    }
}
// a ball in the light from the upper left: the dark rim, the body, the shine
IC_FN void ic_ball(float cx, float cy, float r, uint16_t dark, uint16_t body, uint16_t shine)
{
    tfd_disc(cx, cy, r, dark, 256);
    tfd_disc(cx - r * 0.1f, cy - r * 0.12f, r * 0.84f, body, 256);
    tfd_disc(cx - r * 0.34f, cy - r * 0.38f, r * 0.27f, shine, 200);
}
// a shape of n points (x, y pairs round 0, 0), turned by ang, k times bigger, at cx, cy
IC_FN void ic_shape(const float *p, int n, float cx, float cy, float k, float ang, uint16_t c, int a)
{
    float q[64], cs = fcos(ang) * k, sn = fsin(ang) * k;
    if (n > 32) {
        n = 32;
    }
    for (int i = 0; i < n; i++) {
        q[2 * i] = cx + p[2 * i] * cs - p[2 * i + 1] * sn;
        q[2 * i + 1] = cy + p[2 * i] * sn + p[2 * i + 1] * cs;
    }
    tfd_poly(q, n, c, a);
}
// A store app shows the frames of icon.bin, with at most 255 colours for all 16 frames: mk_app.py drops the low bits
// of each colour until they fit (most icons: 3 bits of red, 4 of green, 3 of blue). A colour on that grid stays as it
// is: ic_g gives the nearest one. ic_dband makes a gradient of grid colours with an ordered dither (few colours, no
// bands).
IC_FN uint16_t ic_g(int r, int g, int b)
{
    r = (r + 16) / 32 * 32;
    g = (g + 8) / 16 * 16;
    b = (b + 16) / 32 * 32;
    return rgb((uint8_t)(r > 224 ? 224 : r), (uint8_t)(g > 240 ? 240 : g), (uint8_t)(b > 224 ? 224 : b));
}
IC_FN void ic_dband(int x, int y, int s, int j0, int j1, uint16_t c0, uint16_t c1)
{
    static const uint8_t IC_BAYER[16] = {0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5};
    int r0, g0, b0, r1, g1, b1, r = s / 8 + 2;
    tfd_unrgb(c0, &r0, &g0, &b0);
    tfd_unrgb(c1, &r1, &g1, &b1);
    if (j0 < 0) {
        j0 = 0;
    }
    if (j1 > s) {
        j1 = s;
    }
    for (int j = j0; j < j1; j++) {
        int yy = y + j;
        if (yy < tfd_cy0 || yy >= tfd_cy1 || (unsigned)yy >= (unsigned)tfd_h) {
            continue;
        }
        // (the colour of the row in 1/16 steps of a colour value; a grid step is 32 = 512 for red and blue, 16 = 256
        // for green)
        int t = j1 - j0 > 1 ? (j - j0) * 256 / (j1 - j0 - 1) : 0;
        int fr = r0 * 16 + ((r1 - r0) * 16 * t >> 8), fg = g0 * 16 + ((g1 - g0) * 16 * t >> 8),
            fb = b0 * 16 + ((b1 - b0) * 16 * t >> 8);
        float dy = j < r ? r - (j + 0.5f) : j >= s - r ? (j + 0.5f) - (s - r) : 0;
        int in = dy > 0 ? tfd_ce(r - sqrtf(tfd_max(0, r * r - dy * dy))) : -1;
        uint16_t *row = tfd_fb + yy * tfd_w;
        for (int i = in + 1; i < s - in - 1; i++) {
            int xx = x + i;
            if (xx < tfd_cx0 || xx >= tfd_cx1 || (unsigned)xx >= (unsigned)tfd_w) {
                continue;
            }
            int th = IC_BAYER[(j & 3) * 4 + (i & 3)];
            int lr = (fr >> 9) + (((fr >> 5) & 15) > th), lg = (fg >> 8) + (((fg >> 4) & 15) > th),
                lb = (fb >> 9) + (((fb >> 5) & 15) > th);
            row[xx] = rgb((uint8_t)(lr > 7 ? 224 : lr * 32), (uint8_t)(lg > 15 ? 240 : lg * 16),
                          (uint8_t)(lb > 7 ? 224 : lb * 32));
        }
        uint16_t c = ic_g(fr >> 4, fg >> 4, fb >> 4);
        for (int k = 0; k <= in; k++) {
            float dx = r - (k + 0.5f), cov = r + 0.5f - sqrtf(dx * dx + dy * dy);
            if (cov <= 0) {
                continue;
            }
            int a = cov >= 1 ? 256 : (int)(256 * cov);
            tfd_px(x + k, yy, c, a);
            tfd_px(x + s - 1 - k, yy, c, a);
        }
    }
}
// a span of one row from l to r (in pixels, with soft ends)
IC_FN void ic_span(float l, float r, int yy, uint16_t c, int a)
{
    if (r <= l) {
        return;
    }
    int il = tfd_ce(l), ir = tfd_fl(r);
    if (il > ir) {
        tfd_px(ir, yy, c, (int)(a * (r - l)));
        return;
    }
    tfd_hspan(il, ir, yy, c, a);
    tfd_px(il - 1, yy, c, (int)(a * (il - l)));
    tfd_px(ir, yy, c, (int)(a * (r - ir)));
}
// the ring of an ellipse (rx, ry: the outer radii; w: its width), made of spans: cheap also when it is big
IC_FN void ic_ering(float cx, float cy, float rx, float ry, float w, uint16_t c, int a)
{
    float ix = rx - w, iy = ry - w;
    for (int yy = tfd_fl(cy - ry); yy <= tfd_ce(cy + ry); yy++) {
        float d = yy + 0.5f - cy, qo = d / ry;
        if (qo * qo >= 1) {
            continue;
        }
        float ho = rx * sqrtf(1 - qo * qo), qi = iy > 0 ? d / iy : 2;
        if (qi * qi >= 1) {
            ic_span(cx - ho, cx + ho, yy, c, a);
            continue;
        }
        float hi = ix * sqrtf(1 - qi * qi);
        ic_span(cx - ho, cx - hi, yy, c, a);
        ic_span(cx + hi, cx + ho, yy, c, a);
    }
}
// the icon: the HELIX tower in 3D: the camera goes round it (a quarter turn in 2 s), the light falls on its faces and
// its lit windows, the ring of HELIX turns over the roof
static void a3_icon(int x, int y, int s)
{
    ic_begin(x, y, s);
    float u = s / 100.0f, ph = fmodf(icon_time(), 2.0f) * 0.5f, th = ph * 1.5707963f;
    ic_dband(x, y, s, 0, s, ic_g(32, 16, 96), ic_g(96, 64, 128));
    for (int k = 0; k < 7; k++) {
        tfd_disc(x + (12 + k * 13) * u, y + (8 + (k * 37) % 30) * u, 0.9f * u + 0.3f, ic_g(224, 224, 224), 256);
    }
    float cx = x + 50 * u, R = 24 * u, e = 0.32f, yt = y + 24 * u, yb = y + 90 * u;
    ic_oval(cx, yb + 2 * u, R * 1.25f, R * e * 1.25f, ic_g(16, 0, 48), 200);
    // the corners of the square tower (k = 0..3) at the angle th + 45 + k x 90 degrees
    float px[4], pz[4];
    for (int k = 0; k < 4; k++) {
        float a = th + 0.7853982f + k * 1.5707963f;
        px[k] = cx + R * fsin(a);
        pz[k] = R * fcos(a);
    }
    // the faces that look to the camera (their middle is near; they do not cover each other)
    for (int k = 0; k < 4; k++) {
        int k2 = (k + 1) & 3;
        float mz = (pz[k] + pz[k2]) * 0.5f;
        if (mz <= 0) {
            continue;
        }
        float lr = px[k2] - px[k];
        if (lr <= 0) {
            continue;
        }
        // the light comes from the left: the face that looks left is bright
        float nx = fsin(th + 0.7853982f + k * 1.5707963f + 0.7853982f);
        int li = (int)(128 + 110 * nx);
        uint16_t face = tfd_mix(ic_g(96, 128, 192), ic_g(32, 32, 96), li < 0 ? 0 : li > 256 ? 256 : li);
        float q[8] = {px[k], yt + e * pz[k], px[k2], yt + e * pz[k2], px[k2], yb + e * pz[k2], px[k], yb + e * pz[k]};
        tfd_poly(q, 4, face, 256);
        // the windows: 3 x 8 on the face
        for (int r = 0; r < 8; r++) {
            for (int c = 0; c < 3; c++) {
                float f0 = 0.16f + c * 0.26f, f1 = f0 + 0.16f, v0 = 0.06f + r * 0.115f, v1 = v0 + 0.07f;
                float ax = px[k] + lr * f0, bx = px[k] + lr * f1;
                float az = pz[k] + (pz[k2] - pz[k]) * f0, bz = pz[k] + (pz[k2] - pz[k]) * f1;
                float h = yb - yt;
                float w[8] = {ax, yt + h * v0 + e * az, bx, yt + h * v0 + e * bz,
                              bx, yt + h * v1 + e * bz, ax, yt + h * v1 + e * az};
                bool on = (r * 7 + c * 5) % 6 != 1;
                uint16_t wc = !on ? ic_g(16, 16, 64) : (r + c) % 4 == 0 ? ic_g(96, 192, 224) : ic_g(224, 192, 96);
                tfd_poly(w, 4, wc, 256);
            }
        }
        tfd_line(px[k], yt + e * pz[k], px[k], yb + e * pz[k], 1.2f * u, ic_g(160, 192, 224), 200);
    }
    // the roof
    float roof[8];
    for (int k = 0; k < 4; k++) {
        roof[2 * k] = px[k];
        roof[2 * k + 1] = yt + e * pz[k];
    }
    tfd_poly(roof, 4, ic_g(128, 160, 224), 256);
    // HELIX: a ring over the roof with three lights that go round with the tower
    float hx = cx, hy = yt - 11 * u;
    for (int k = 0; k < 20; k++) {
        float a0 = k * 0.31416f, a1 = a0 + 0.31416f;
        bool front = fsin(a0 + 0.157f) > 0;
        tfd_line(hx + fcos(a0) * 17 * u, hy + fsin(a0) * 5 * u, hx + fcos(a1) * 17 * u, hy + fsin(a1) * 5 * u,
                 (front ? 2.6f : 1.6f) * u, front ? ic_g(96, 224, 224) : ic_g(32, 128, 160), 256);
    }
    for (int k = 0; k < 3; k++) {
        float a = th * 4 + k * 2.0943951f;
        if (fsin(a) > 0) {
            tfd_disc(hx + fcos(a) * 17 * u, hy + fsin(a) * 5 * u, 2.6f * u, ic_g(224, 240, 224), 256);
        }
    }
    ic_end();
}
static bool a3_awake(void)
{
    return s_gm != GM_TITLE;
}

const app_t app_ah3d = {
        .name = "AFTER HOURS 3D",
        .landscape = true,
        .enter = a3_enter,
        .leave = a3_leave,
        .input = a3_input,
        .update = a3_update,
        .render = a3_render,
        .draw_icon = a3_icon,
        .awake = a3_awake,
};
