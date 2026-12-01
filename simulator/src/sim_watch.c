// The simulator: the background services of the watchers (watch.h) and the alerts (tfn_notify_alert, notify.h).
// The board loads watch.elf of an installed app; here each app of the build with a watcher ("watch" of main/apps.json)
// has its watcher built in (simulator/build.py writes the list into sim_watch.inc). The watch task calls init() of each
// watcher, then runs the service ticks with the rules of main/watch_svc.c (the same file as the board). There are no
// background rounds (check()) here: the simulator has no network for them.
// An alert does what notify.c does on the board: the wake of the screen, the alert sound, the open of the app (the log
// line "alert of <app>" tells the tests about it).
#include <stdio.h>
#include <string.h>
#include "app.h"
#include "audio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "notify.h"
#include "watch.h"

typedef struct {
    const char *name;  // the menu name of the app
    const watch_t *w;
} sim_watch_t;
#define SIM_WATCH(name, sym) {name, &sym},
#if __has_include("sim_watch.inc")
#include "sim_watch.inc"  // (simulator/build.py: SIM_WATCH_DECL lines, then SIM_WATCH_LIST)
static const sim_watch_t WATCHERS[] = {SIM_WATCH_LIST{NULL, NULL}};
#else
static const sim_watch_t WATCHERS[] = {{NULL, NULL}};
#endif

static const char *TAG = "watch";
static volatile int s_cur = -1;  // the watcher that runs now on the watch task
static TaskHandle_t s_task;

static int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

bool watch_service(uint32_t period_ms, void (*tick)(void))
{
    if (s_cur < 0 || xTaskGetCurrentTaskHandle() != s_task) {
        return false;
    }
    const char *name = WATCHERS[s_cur].name;
    const int i = watch_svc_add(s_cur, name, name, 1, period_ms, tick, now_ms());
    if (i >= 0) {
        ESP_LOGI(TAG, "%s: a background service, a tick each %lu ms", name, (unsigned long)watch_svc_tab[i].period);
    }
    return i >= 0;
}

int watch_service_state(void)
{
    if (s_cur >= 0 && xTaskGetCurrentTaskHandle() == s_task) {
        return watch_svc_state(WATCHERS[s_cur].name, 1);
    }
    const app_t *a = app_current();
    return a && a->name ? watch_svc_state(a->name, 1) : WATCH_SVC_NONE;
}

bool watch_busy(void)
{
    return watch_service_active();
}

static void task(void *arg)
{
    (void)arg;
    for (int i = 0; WATCHERS[i].name; i++) {
        if (WATCHERS[i].w->init) {
            s_cur = i;
            WATCHERS[i].w->init();
            s_cur = -1;
        }
    }
    for (;;) {
        const int64_t w = watch_svc_wait(now_ms(), 1000);
        vTaskDelay(pdMS_TO_TICKS(w < 10 ? 10 : w));
        int i;
        while ((i = watch_svc_due(now_ms())) >= 0) {
            watch_svc_t *S = &watch_svc_tab[i];
            const int64_t t0 = now_ms();
            s_cur = S->slot;
            S->tick();
            s_cur = -1;
            const int64_t t1 = now_ms();
            const char *why = NULL;
            if (!watch_svc_done(i, t1, (int)(t1 - t0), &why)) {
                ESP_LOGE(TAG, "the service of %s is off: %s", S->id, why);
            }
        }
    }
}

void watch_init(void)
{
    if (!WATCHERS[0].name || s_task) {
        return;
    }
    xTaskCreatePinnedToCore(task, "watch", 8192, NULL, 1, &s_task, 1);
}

// ---------------------------------------------------------------- the alerts (as main/notify.c)
static volatile uint32_t s_al_flags;
static char s_al_app[NT_NAME], s_al_link[NT_LINK];
static const tune_note_t AL_TUNE[] = {
        {0, 600, 76, 12, W_SQUARE | TUNE_HOLD, 70},
        {650, 600, 76, 12, W_SQUARE | TUNE_HOLD, 70},
};

uint32_t tfn_notify_alert(const char *title, const char *text, const char *link, uint32_t flags)
{
    const bool w = s_cur >= 0 && xTaskGetCurrentTaskHandle() == s_task;
    const app_t *a = app_current();
    const char *app = w ? WATCHERS[s_cur].name : a && a->name ? a->name : NULL;
    if (!app) {
        return 0;
    }
    ESP_LOGW(TAG, "alert of %s: %s / %s", app, title ? title : "", text ? text : "");
    flags &= TFN_NOTIFY_WAKE | TFN_NOTIFY_SOUND | TFN_NOTIFY_OPEN;
    if (!w) {
        flags &= ~TFN_NOTIFY_OPEN;
    }
    snprintf(s_al_app, sizeof s_al_app, "%s", app);
    snprintf(s_al_link, sizeof s_al_link, "%s", link ? link : "");
    s_al_flags = flags;
    return 1;
}

void notify_alert_tick(int64_t now)
{
    (void)now;
    const uint32_t f = s_al_flags;
    if (!f) {
        return;
    }
    s_al_flags = 0;
    if (f & TFN_NOTIFY_WAKE) {
        app_screen_wake();
    }
    if (f & TFN_NOTIFY_SOUND) {
        audio_alert(AL_TUNE, sizeof AL_TUNE / sizeof AL_TUNE[0], 80);
    }
    if (f & TFN_NOTIFY_OPEN) {
        const app_t *a = app_find(s_al_app);
        if (a && app_current() != a) {
            app_open_arg(a, s_al_link);
        }
    }
}
