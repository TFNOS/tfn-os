// THE VIBRATION (haptic.h, tfn/haptic.h): the patterns, the settings, the map of the sound effects.
// A low task plays a pattern as a list of steps (ms, strength) with board_haptic(); a board with no motor
// (BOARD_HAPTIC 0) has no task, and each call returns at once.
#include "haptic.h"
#include <stdint.h>
#include <string.h>
#include "board.h"
#include "settings.h"
#include "tfn/audio.h"

#if BOARD_HAPTIC

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"

static const char *TAG = "haptic";

#define STEPS 6
typedef struct {
    uint16_t ms[STEPS];
    uint8_t pc[STEPS];  // the strength of each step (0 = a pause)
    uint8_t n;
    uint8_t rank;  // the strongest step: a weaker pattern does not cut it
} pattern_t;

// (ms, strength) of each pattern; the strength is a part of the level of the user. The motor of the StopWatch (an
// ERM) needs about 30 ms to turn: no step is shorter (steps of 12-35 ms gave no feel in a test), and each pulse
// starts with KICK_MS at full power (task()).
#define KICK_MS 15
static const pattern_t PAT[HAPTIC_COUNT] = {
        [HAPTIC_TICK] = {{30}, {70}, 1, 70},
        [HAPTIC_KEY] = {{40}, {85}, 1, 85},
        [HAPTIC_TAP] = {{45}, {85}, 1, 85},
        [HAPTIC_BUMP] = {{70}, {95}, 1, 95},
        [HAPTIC_HIT] = {{110}, {100}, 1, 100},
        [HAPTIC_BOOM] = {{110, 110, 130, 150}, {100, 90, 70, 50}, 4, 100},
        [HAPTIC_SUCCESS] = {{60, 90, 90}, {95, 0, 100}, 3, 100},
        [HAPTIC_FAIL] = {{180, 180, 220}, {100, 80, 60}, 3, 100},
        [HAPTIC_ALERT] = {{120, 130, 120}, {100, 0, 100}, 3, 100},
        [HAPTIC_ALARM] = {{250, 170, 250, 170, 550}, {100, 0, 100, 0, 100}, 5, 100},
};

static QueueHandle_t s_q;
static int s_level = -1, s_ui = -1;
static bool s_quiet;
static volatile uint8_t s_rank;      // the rank of the pattern that plays now (0 = none)
static volatile int64_t s_until_us;  // the end of that pattern

int haptic_level(void)
{
    if (s_level < 0) {
        s_level = store_get("hap", 2);
        s_level = s_level < 0 ? 0 : s_level > 3 ? 3 : s_level;
    }
    return s_level;
}
void haptic_set_level(int level)
{
    s_level = level < 0 ? 0 : level > 3 ? 3 : level;
    store_set("hap", s_level);
}
bool haptic_ui_on(void)
{
    if (s_ui < 0) {
        s_ui = store_get("hap_ui", 1) != 0;
    }
    return s_ui != 0;
}
void haptic_set_ui(bool on)
{
    s_ui = on;
    store_set("hap_ui", on ? 1 : 0);
}
void haptic_quiet(bool quiet)
{
    s_quiet = quiet;
    if (quiet) {
        haptic_stop();
    }
}
bool haptic_ready(void)
{
    return haptic_level() > 0 && !s_quiet;
}

static void task(void *arg)
{
    pattern_t p;
    for (;;) {
        xQueueReceive(s_q, &p, portMAX_DELAY);
        // the level: LIGHT 60 %, NORMAL 85 %, STRONG 100 %
        static const uint8_t SCALE[4] = {0, 60, 85, 100};
        bool cut = false, on = false;
        for (int i = 0; i < p.n && !cut; i++) {
            const int lv = haptic_level(), pc = lv && !s_quiet ? p.pc[i] * SCALE[lv] / 100 : 0;
            if (pc && !on) {
                board_haptic(100);  // (the kick: the motor starts to turn at once)
                vTaskDelay(pdMS_TO_TICKS(KICK_MS));
            }
            on = pc > 0;
            board_haptic(pc);
            // (a new pattern in the queue cuts this one at the end of the step)
            cut = xQueuePeek(s_q, &(pattern_t){0}, pdMS_TO_TICKS(p.ms[i])) == pdTRUE;
        }
        board_haptic(0);
        if (!cut) {
            s_rank = 0;
        }
    }
}

static void play(const pattern_t *p)
{
    if (!haptic_ready() || !p->n) {
        return;
    }
    if (!s_q) {
        s_q = xQueueCreate(1, sizeof(pattern_t));
        if (!s_q || xTaskCreatePinnedToCore(task, "haptic", 2560, NULL, 3, NULL, 0) != pdPASS) {
            ESP_LOGE(TAG, "no task");
            return;
        }
    }
    const int64_t now = esp_timer_get_time();
    if (s_rank > p->rank && now < s_until_us) {
        return;  // (a stronger pattern plays now)
    }
    int ms = 0;
    for (int i = 0; i < p->n; i++) {
        ms += p->ms[i];
    }
    s_rank = p->rank;
    s_until_us = now + (int64_t)ms * 1000;
    xQueueOverwrite(s_q, p);
}

void haptic_play(haptic_t h)
{
    if ((unsigned)h < HAPTIC_COUNT) {
        play(&PAT[h]);
    }
}
void haptic_pulse(int ms, int strength)
{
    pattern_t p = {{0}, {0}, 1, 0};
    p.ms[0] = (uint16_t)(ms < 1 ? 1 : ms > 2000 ? 2000 : ms);
    p.pc[0] = (uint8_t)(strength < 1 ? 1 : strength > 100 ? 100 : strength);
    p.rank = p.pc[0];
    play(&p);
}
void haptic_stop(void)
{
    s_rank = 0;
    if (s_q) {
        const pattern_t off = {{1}, {0}, 1, 0};
        xQueueOverwrite(s_q, &off);
    }
}

// THE SOUND EFFECTS (tfn/audio.h): the vibration that fits each one (none for the frequent small sounds: a beep of a
// count, the tick of a clock, a fall, the voices). The clicks of the UI follow TOUCH VIBRATION.
void haptic_sfx(int sfx)
{
    haptic_t h;
    switch (sfx) {
    case SFX_CLICK:
    case SFX_BACK:
    case SFX_SWITCH:
    case SFX_MOVE:
    case SFX_ROTATE:
        if (!haptic_ui_on()) {
            return;
        }
        h = HAPTIC_TICK;
        break;
    case SFX_JUMP:
    case SFX_JUMP2:
    case SFX_SPRING:
    case SFX_BOING:
    case SFX_FLAP:
    case SFX_COIN:
        h = HAPTIC_TICK;
        break;
    case SFX_START:
    case SFX_GO:
    case SFX_PLACE:
    case SFX_SHOOT:
    case SFX_LOCK:
    case SFX_LINE1:
        h = HAPTIC_TAP;
        break;
    case SFX_HARD_DROP:
    case SFX_BUMP:
    case SFX_STOMP:
    case SFX_CUT:
    case SFX_CRUMBLE:
        h = HAPTIC_BUMP;
        break;
    case SFX_SHIELD_HIT:
        h = HAPTIC_HIT;
        break;
    case SFX_CRASH:
    case SFX_4LINES:
        h = HAPTIC_BOOM;
        break;
    case SFX_LINE2:
    case SFX_LINE3:
    case SFX_LEVEL_UP:
    case SFX_POWERUP:
    case SFX_CHECKPOINT:
    case SFX_WIN:
    case SFX_STAR:
        h = HAPTIC_SUCCESS;
        break;
    case SFX_DIE:
    case SFX_GAME_OVER:
    case SFX_HOLE:
        h = HAPTIC_FAIL;
        break;
    default:
        return;
    }
    haptic_play(h);
}
void haptic_ui(void)
{
    if (haptic_ui_on()) {
        haptic_play(HAPTIC_TICK);
    }
}
void haptic_alert(int ms)
{
    haptic_play(ms >= 900 ? HAPTIC_ALARM : HAPTIC_ALERT);
}

#else  // no motor: each call does nothing

int haptic_level(void)
{
    return 0;
}
void haptic_set_level(int level)
{
    (void)level;
}
bool haptic_ui_on(void)
{
    return false;
}
void haptic_set_ui(bool on)
{
    (void)on;
}
void haptic_quiet(bool quiet)
{
    (void)quiet;
}
bool haptic_ready(void)
{
    return false;
}
void haptic_play(haptic_t h)
{
    (void)h;
}
void haptic_pulse(int ms, int strength)
{
    (void)ms;
    (void)strength;
}
void haptic_stop(void)
{
}
void haptic_sfx(int sfx)
{
    (void)sfx;
}
void haptic_ui(void)
{
}
void haptic_alert(int ms)
{
    (void)ms;
}

#endif  // BOARD_HAPTIC
