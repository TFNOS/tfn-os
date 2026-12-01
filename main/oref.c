// HOME FRONT ALERTS: the watch of the alerts of Pikud HaOref (oref.h).
//
// THE PARTS:
// - the poll task (8 KB stack in the PSRAM, made at the first "on"): each 2 s one GET of alerts.json on a link that
//   stays open (keep-alive), the reader and the match (libs/oref/oref_core.inc). It does no flash work: the flash cannot be used
//   by a task whose stack is in the PSRAM (no XIP from the PSRAM in this firmware).
// - oref_tick() in the main loop (the internal stack): it reads the settings file when the key "oref_ver" changes,
//   writes the alert into /data/oref_last.txt and the key "oref_seq", wakes the screen, opens HOME FRONT with the
//   argument "alert" (no app: a notice) and plays the siren each 3.2 s for 90 s (the app stops it with the key
//   "oref_stop" = the seq of the alert).
// OFF (no settings file, or "on 0", or no place): no task, no network; the key "oref_ver" is read only at the start
// and while HOME FRONT is open. Also only while the app is open: "oref_ping" (the service writes the same value into
// "oref_pong": the app knows that this firmware has the service) and "oref_test" (a new value: a TEST alert for the
// chosen places, with no network: the whole chain of an alert).
// The same alert comes again in each answer while it lasts: an alert acts once for its id and its places of this
// board. A fault of the link: a new link after 5 s. A running watch keeps the board from the automatic POWER OFF.
#include "tfn_util.h"
#include "oref.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "app.h"
#include "audio.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "notify.h"
#include "power.h"
#include "settings.h"
#include "tfn_app.h"
#include "wifi.h"
#include "../libs/oref/oref_core.inc"

#define TAG      "oref"
#define POLL_MS  2000
#define SIREN_MS 90000
#define APP_NAME "HOME FRONT"

static SemaphoreHandle_t s_lock;
static TaskHandle_t s_task;
static oref_cfg_t s_cfg;   // the settings (the main task writes them under the lock)
static oref_cfg_t s_rd;    // the main task reads the file into this one
static oref_alert_t s_al;  // the poll task: the last answer
static char *s_body;       // the answer (PSRAM)
#define BODY_MAX (24 * 1024)
static int s_body_n;
// the alert for the main task
static volatile bool s_fire;
static int s_fire_kind;
static char s_fire_txt[3072];
static char s_main_txt[3072];
static char s_seen[48];  // the id and the hash of the places of the last alert
// the counters (the console)
static int s_polls, s_fails, s_status, s_alerts;
static int64_t s_ok_at;
// the main task
static uint32_t s_ver = 0xFFFFFFFFu, s_seq, s_test;
static int64_t s_ver_at;
static bool s_app_open, s_hold;
static int64_t s_siren_until, s_siren_next;
static int s_siren_vol;

static void lock(void)
{
    xSemaphoreTake(s_lock, portMAX_DELAY);
}
static void unlock(void)
{
    xSemaphoreGive(s_lock);
}

// ---------------------------------------------------------------- the sounds
// the siren: a rise and a fall (3 s); an update: a chime up; the end: two soft notes down
static const tune_note_t WAIL[] = {
        {0, 1500, 72, 12, W_SAW | TUNE_HOLD, 90},
        {1500, 1500, 84, -12, W_SAW | TUNE_HOLD, 90},
};
static const tune_note_t CHIME[] = {
        {0, 500, 79, 0, W_SINE | TUNE_HOLD, 80},    {250, 500, 84, 0, W_SINE | TUNE_HOLD, 80},
        {500, 900, 88, 0, W_SINE | TUNE_HOLD, 85},  {1600, 500, 79, 0, W_SINE | TUNE_HOLD, 80},
        {1850, 500, 84, 0, W_SINE | TUNE_HOLD, 80}, {2100, 900, 88, 0, W_SINE | TUNE_HOLD, 85},
};
static const tune_note_t ENDT[] = {
        {0, 700, 84, 0, W_SINE | TUNE_HOLD, 70},
        {450, 1100, 79, 0, W_SINE | TUNE_HOLD, 70},
};

// ---------------------------------------------------------------- the poll task
static esp_err_t on_event(esp_http_client_event_t *e)
{
    if (e->event_id == HTTP_EVENT_ON_DATA && s_body) {
        const int room = BODY_MAX - 1 - s_body_n, k = e->data_len < room ? e->data_len : room;
        if (k > 0) {
            memcpy(s_body + s_body_n, e->data, (size_t)k);
            s_body_n += k;
        }
    }
    return ESP_OK;
}
static esp_http_client_handle_t client_new(const char *url)
{
    esp_http_client_config_t c = {
            .url = url,
            .timeout_ms = 6000,
            .event_handler = on_event,
            .crt_bundle_attach = esp_crt_bundle_attach,
            .buffer_size = 4096,  // (2 KB or more: malloc puts them in the PSRAM; the internal RAM is short)
            .buffer_size_tx = 2048,
            .keep_alive_enable = true,
            .user_agent = "Mozilla/5.0 (TFN OS)",
    };
    esp_http_client_handle_t h = esp_http_client_init(&c);
    if (h) {
        // (the site answers only requests of its own page)
        esp_http_client_set_header(h, "Referer", "https://www.oref.org.il/");
        esp_http_client_set_header(h, "X-Requested-With", "XMLHttpRequest");
        esp_http_client_set_header(h, "Accept", "application/json");
    }
    return h;
}
static uint32_t fnv(uint32_t h, const char *s)
{
    for (; *s; s++) {
        h = (h ^ (uint8_t)*s) * 16777619u;
    }
    return h;
}
// one answer: an alert with places of this board goes to the main task (once for its id and places)
static void handle(void)
{
    s_body[s_body_n] = 0;
    if (!oref_parse(s_body, s_body_n, &s_al)) {
        return;
    }
    static int m[OREF_MAXP];
    lock();
    const int nm = oref_match(&s_al, &s_cfg, m, OREF_MAXP);
    const bool upd = s_cfg.updates;
    unlock();
    if (!nm) {
        return;
    }
    const int kind = oref_kind(&s_al);
    if (kind != OREF_ALERT && !upd) {
        return;
    }
    uint32_t h = 2166136261u;
    for (int i = 0; i < nm; i++) {
        h = fnv(h, oref_place(&s_al, m[i]));
    }
    char key[sizeof s_seen];
    snprintf(key, sizeof key, "%.36s/%08lx", s_al.id, (unsigned long)h);
    if (!strcmp(key, s_seen)) {
        return;
    }
    snprintf(s_seen, sizeof s_seen, "%s", key);
    lock();
    int p = snprintf(s_fire_txt, sizeof s_fire_txt, "kind %d\ncat %d\nid %s\ntitle %s\ndesc %s\n", kind, s_al.cat,
                     s_al.id, s_al.title, s_al.desc);
    for (int i = 0; i < nm && p < (int)sizeof s_fire_txt - OREF_LABEL * 2; i++) {
        p += snprintf(s_fire_txt + p, sizeof s_fire_txt - (size_t)p, "place %s\n", oref_place(&s_al, m[i]));
    }
    s_fire_kind = kind;
    s_fire = true;
    unlock();
    s_alerts++;
    ESP_LOGW(TAG, "an alert for this board: kind %d, cat %d, %d of its places", kind, s_al.cat, nm);
}
static void task(void *arg)
{
    (void)arg;
    esp_http_client_handle_t h = NULL;
    char url[sizeof s_cfg.url] = "";
    for (;;) {
        lock();
        const bool on = s_cfg.on && s_cfg.n > 0;
        char want[sizeof s_cfg.url];
        snprintf(want, sizeof want, "%s", s_cfg.url[0] ? s_cfg.url : OREF_URL);
        unlock();
        if (h && (!on || strcmp(url, want))) {
            esp_http_client_cleanup(h);
            h = NULL;
        }
        if (!on) {
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);  // (oref_tick wakes it at a new setting)
            continue;
        }
        if (wifi_state() != WIFI_CONNECTED) {
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(3000));
            continue;
        }
        const int64_t t0 = tfn_now_ms();
        if (!h) {
            snprintf(url, sizeof url, "%s", want);
            h = client_new(url);
        }
        esp_err_t err = ESP_FAIL;
        int st = -1;
        if (h) {
            s_body_n = 0;
            err = esp_http_client_perform(h);
            st = esp_http_client_get_status_code(h);
        }
        s_polls++;
        s_status = st;
        if (err != ESP_OK || st != 200) {
            if (s_fails++ % 30 == 0) {
                ESP_LOGW(TAG, "no answer (%s, %d)", esp_err_to_name(err), st);
            }
            if (h) {
                esp_http_client_cleanup(h);
            }
            h = NULL;
            ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(5000));
            continue;
        }
        s_ok_at = tfn_now_ms();
        handle();
        const int64_t el = tfn_now_ms() - t0;
        ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(el < POLL_MS - 200 ? POLL_MS - el : 200));
    }
}
static void task_start(void)
{
    if (s_task) {
        return;
    }
    if (!s_body) {
        s_body = heap_caps_malloc(BODY_MAX, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }
    if (!s_body) {
        return;
    }
    if (xTaskCreatePinnedToCoreWithCaps(task, "oref", 8192, NULL, 3, &s_task, 1, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) !=
        pdPASS) {
        s_task = NULL;
    }
}

// ---------------------------------------------------------------- the main task
static void cfg_load(void)
{
    oref_cfg_read(OREF_CFG, &s_rd);
    lock();
    memcpy(&s_cfg, &s_rd, sizeof s_cfg);
    unlock();
    const bool on = s_rd.on && s_rd.n > 0;
    ESP_LOGI(TAG, "the watch: %s, %d places%s", on ? "ON" : "OFF", s_rd.n, s_rd.url[0] ? " (a test address)" : "");
    if (on) {
        task_start();
    }
    if (s_task) {
        xTaskNotifyGive(s_task);
    }
    if (on != s_hold) {
        s_hold = on;
        power_oref_hold(on);
    }
}
void oref_init(void)
{
    s_lock = xSemaphoreCreateMutex();
    oref_cfg_default(&s_cfg);
    s_ver = store_get("oref_ver", 0);
    s_seq = store_get("oref_seq", 0);
    s_test = store_get("oref_test", 0);
    cfg_load();
}
static void fire(int64_t t)
{
    lock();
    memcpy(s_main_txt, s_fire_txt, sizeof s_main_txt);
    const int kind = s_fire_kind;
    s_fire = false;
    const bool sound = s_cfg.sound;
    const int vol = s_cfg.vol;
    unlock();
    s_seq = store_get("oref_seq", 0) + 1;
    store_set("oref_seq", s_seq);
    FILE *f = fopen(OREF_LAST, "w");
    if (f) {
        fprintf(f, "seq %lu\ntime %lld\n%s", (unsigned long)s_seq, (long long)time(NULL), s_main_txt);
        fclose(f);
    }
    app_screen_wake();
    const app_t *a = tfn_find(APP_NAME);
    if (a) {
        if (app_current() != a) {
            app_open_arg(a, "alert");
        }
    } else {
        // no app: a notice with the title and the first place
        char title[96] = "", place[96] = "";
        const char *p = strstr(s_main_txt, "\ntitle ");
        if (p) {
            sscanf(p + 7, "%95[^\n]", title);
        }
        p = strstr(s_main_txt, "\nplace ");
        if (p) {
            sscanf(p + 7, "%95[^\n]", place);
        }
        notify_post(APP_NAME, title[0] ? title : "ALERT", place, "");
    }
    if (!sound) {
        return;
    }
    if (kind == OREF_ALERT) {
        s_siren_until = t + SIREN_MS;
        s_siren_next = t;
        s_siren_vol = vol;
    } else {
        s_siren_until = 0;
        if (kind == OREF_END) {
            audio_alert(ENDT, sizeof ENDT / sizeof ENDT[0], vol);
        } else {
            audio_alert(CHIME, sizeof CHIME / sizeof CHIME[0], vol);
        }
    }
}
void oref_tick(int64_t t)
{
    if (!s_lock) {
        return;
    }
    // the settings: while HOME FRONT is open (each 1 s) and once after it closes
    const app_t *cur = app_current();
    const bool open = cur && cur->name && !strcmp(cur->name, APP_NAME);
    if ((open && t - s_ver_at >= 1000) || (s_app_open && !open)) {
        s_ver_at = t;
        const uint32_t v = store_get("oref_ver", 0);
        if (v != s_ver) {
            s_ver = v;
            cfg_load();
        }
        if (open) {
            const uint32_t ping = store_get("oref_ping", 0);
            if (ping && ping != store_get("oref_pong", 0)) {
                store_set("oref_pong", ping);
            }
            const uint32_t tv = store_get("oref_test", 0);
            if (tv != s_test) {
                s_test = tv;
                lock();
                int p = snprintf(s_fire_txt, sizeof s_fire_txt,
                                 "kind %d\ncat 0\nid test\ntitle TEST\ndesc TEST\ntest 1\n", OREF_ALERT);
                for (int i = 0; i < s_cfg.n && p < (int)sizeof s_fire_txt - OREF_LABEL * 2; i++) {
                    p += snprintf(s_fire_txt + p, sizeof s_fire_txt - (size_t)p, "place %s\n", s_cfg.place[i]);
                }
                s_fire_kind = OREF_ALERT;
                s_fire = true;
                unlock();
                ESP_LOGI(TAG, "a TEST alert");
            }
        }
    }
    s_app_open = open;
    if (s_fire) {
        fire(t);
    }
    if (s_siren_until) {
        if (t >= s_siren_until) {
            s_siren_until = 0;
        } else if (t >= s_siren_next) {
            if (store_get("oref_stop", 0) == s_seq) {
                s_siren_until = 0;  // (STOP in the app)
            } else {
                audio_alert(WAIL, sizeof WAIL / sizeof WAIL[0], s_siren_vol);
                s_siren_next = t + 3200;
            }
        }
    }
}
void oref_log(void)
{
    lock();
    const bool on = s_cfg.on && s_cfg.n > 0;
    const int n = s_cfg.n;
    const bool test = s_cfg.url[0] != 0;
    unlock();
    printf("OREF %s places %d%s polls %d faults %d status %d alerts %d last ok %lld s ago seq %lu siren %s\n",
           on ? "ON" : "OFF", n, test ? " (test address)" : "", s_polls, s_fails, s_status, s_alerts,
           s_ok_at ? (long long)((tfn_now_ms() - s_ok_at) / 1000) : -1LL, (unsigned long)s_seq,
           s_siren_until ? "on" : "off");
}
