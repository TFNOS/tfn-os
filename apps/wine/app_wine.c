// WINE HELPER (UTIL): a wine selection helper with pictures. A short flow of questions with big picture cards (the
// food, the occasion, the colour, the weight, the sweetness, the price), then 1-3 wine STYLES (grape + region) with the
// reason, the serving temperature, the glass and what to look for on the label; a LEARN part (the grapes, the regions,
// how to taste). The 3.49 is portrait (172 x 640); the other boards are in their natural position. The photos come
// from a data pack on the SD card (/sdcard/wine).
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "tfn/app.h"
#include "tfn/audio.h"
#include "tfn/board.h"
#include "tfn/gfx.h"
#include "tfn/input.h"
#include "tfn/kfont.h"
#include "tfn/mfont.h"
#include "tfn/settings.h"
#include "tfn/sysui.h"
#include "tfn/uikit.h"
#include "kscroll/kscroll.h"
#include "tfsfx/tfsfx.h"
#include "wn_data.h"
#include "wn_sfx.h"
#ifdef ESP_PLATFORM
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#endif

#include "wn_rules.inc"
#include "wn_ui.inc"
#include "wn_art.inc"
#include "wn_lay.inc"
#include "wn_pics.inc"
#include "wn_page.inc"
#include "wn_screens.inc"
#include "wn_flow.inc"

static void icon(int x, int y, int s)
{
    float t = icon_time();
    static const uint8_t A[3] = {58, 18, 34}, B[3] = {24, 8, 16};
    for (int j = 0; j < s; j++) {
        gfx_fill_rect(x, y + j, s, 1, wn_lerp3(A, B, j * 255 / s));
    }
    gfx_fill_circle(x + s / 2, y + s * 2 / 5, s * 2 / 5, rgb(70, 24, 40));
    gfx_fill_circle(x + s / 2, y + s * 2 / 5, s * 3 / 10, rgb(96, 32, 52));
    // the swirl of the glass has a period of 0.625 s of its time: 3 periods in the loop of 2 s of the icon
    wn_glass(x + s / 2, y + s - s / 10, s * 8 / 10, WN_GL_BURGUNDY, WN_RED, 0.55f, 0.8f, false, t * 2.94524f);
}

const app_t app_wine = {
        .name = "WINE HELPER",
        .landscape = !(BOARD_BAR_SCREEN || BOARD_ROUND),  // the 3.49: portrait; the round panels: their own frame
        .enter = enter,
        .leave = leave,
        .input = input,
        .update = update,
        .render = render,
        .draw_icon = icon,
        .round = APP_ROUND_HI,
};
