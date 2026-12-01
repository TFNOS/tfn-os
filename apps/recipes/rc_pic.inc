// RECIPES: the pictures of the data pack on the SD card (RC_DIR). A picture (RCP1): "RCP1", u16 w, u16 h, u32 the zlib
// length, then w x h RGB565 values in the byte order of the frame buffer, packed with zlib. tools/mk_pack.py makes them
// at the exact size of each place of each layout (no scale on the board).
// A cache in PSRAM (least recently used, a budget of bytes) and a loader task on core 0: the screen asks for a picture
// with pic_get() in each frame; it gets NULL until the picture is in (it draws a soft placeholder). On the PC the load is
// at once. Included by app_recipes.c.
#ifndef RC_DIR
#define RC_DIR "/sdcard/recipes/"
#endif
#define PIC_N 56

enum {
    PIC_FREE,
    PIC_WAIT,  // asked: the task loads it
    PIC_LOAD,  // the task works on it
    PIC_OK,
    PIC_BAD  // no file or a bad file (no new try in this visit)
};
typedef struct {
    char name[24];
    volatile uint8_t st;
    uint16_t w, h;
    uint16_t *px;
    uint32_t used;  // the frame of the last use
    uint32_t asked;
} pic_t;
static pic_t s_pic[PIC_N];
static uint32_t s_frame;  // the frame counter (the age of the pictures)
static size_t s_pic_bytes, s_pic_budget;
static int s_pic_err, s_pic_loads;
static volatile bool s_pic_stop;
static bool s_pack;  // the pack is on the card

static inline uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}
static inline uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void pic_wait_ms(int ms)
{
#ifdef ESP_PLATFORM
    vTaskDelay(pdMS_TO_TICKS(ms));
#else
    (void)ms;
#endif
}

// open a file of the pack; a card read can fail for a moment (the WiFi takes the RAM of the DMA buffer): try for 3 s
static FILE *pack_fopen(const char *name, bool retry)
{
    char path[64];
    snprintf(path, sizeof path, RC_DIR "%s", name);
    for (int k = 0; k < (retry ? 10 : 1); k++) {
        FILE *f = fopen(path, "rb");
        if (f) {
            return f;
        }
        if (s_pic_stop) {
            break;
        }
        pic_wait_ms(300);
    }
    return NULL;
}

static bool pic_inflate(const uint8_t *z, size_t zn, uint8_t *out, size_t n)
{
    tinfl_decompressor *d = malloc(sizeof(tinfl_decompressor));
    if (!d) {
        return false;
    }
    tinfl_init(d);
    size_t in = zn, got = n;
    const int st = tinfl_decompress(d, z, &in, out, out, &got,
                                    TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    free(d);
    return st == TINFL_STATUS_DONE && got == n;
}

// the load of one picture (the task, or the PC at once)
static void pic_load(pic_t *p)
{
    p->st = PIC_LOAD;
    FILE *f = pack_fopen(p->name, s_pack);
    bool ok = false;
    if (f) {
        uint8_t h[12];
        if (fread(h, 1, 12, f) == 12 && !memcmp(h, "RCP1", 4)) {
            const int w = rd16(h + 4), hh = rd16(h + 6);
            const uint32_t zn = rd32(h + 8);
            uint8_t *z = zn < (4u << 20) ? heap_caps_malloc(zn, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : NULL;
            uint16_t *px =
                    w > 0 && hh > 0 ? heap_caps_malloc((size_t)w * hh * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : NULL;
            if (z && px && fread(z, 1, zn, f) == zn && pic_inflate(z, zn, (uint8_t *)px, (size_t)w * hh * 2)) {
                p->w = (uint16_t)w;
                p->h = (uint16_t)hh;
                p->px = px;
                px = NULL;
                ok = true;
            }
            heap_caps_free(z);
            heap_caps_free(px);
        }
        fclose(f);
    }
    if (ok) {
        s_pic_loads++;
        p->st = PIC_OK;
    } else {
        s_pic_err++;
        ESP_LOGW(TAG, "no picture %s", p->name);
        p->st = PIC_BAD;
    }
}

#ifdef ESP_PLATFORM
static TaskHandle_t s_pic_task;
static volatile bool s_pic_task_on;
static void pic_task(void *arg)
{
    (void)arg;
    while (!s_pic_stop) {
        pic_t *best = NULL;
        for (int i = 0; i < PIC_N; i++) {
            if (s_pic[i].st == PIC_WAIT && (!best || s_pic[i].asked > best->asked)) {
                best = &s_pic[i];  // the newest ask first: the screen now
            }
        }
        if (best) {
            pic_load(best);
        } else {
            vTaskDelay(pdMS_TO_TICKS(8));
        }
    }
    s_pic_task_on = false;
    vTaskDeleteWithCaps(NULL);
}
#endif

static void pic_start(void)
{
    memset(s_pic, 0, sizeof s_pic);
    s_pic_bytes = 0;
    s_pic_stop = false;
    const size_t fr = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    s_pic_budget = fr / 3;
    if (s_pic_budget > (BOARD_UI_TABLET ? 7u << 20 : 3u << 20)) {
        s_pic_budget = BOARD_UI_TABLET ? 7u << 20 : 3u << 20;
    }
#ifdef ESP_PLATFORM
    s_pic_task_on = true;
    if (xTaskCreatePinnedToCoreWithCaps(pic_task, "rc_pic", 4096, NULL, 3, &s_pic_task, 0,
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        s_pic_task_on = false;
        ESP_LOGW(TAG, "no picture task");
    }
#endif
}
static void pic_stop(void)
{
    s_pic_stop = true;
#ifdef ESP_PLATFORM
    for (int k = 0; k < 400 && s_pic_task_on; k++) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
#endif
    for (int i = 0; i < PIC_N; i++) {
        heap_caps_free(s_pic[i].px);
    }
    memset(s_pic, 0, sizeof s_pic);
    s_pic_bytes = 0;
}

// free the oldest pictures (not of this frame) until the bytes are under the budget, or a slot is free
static pic_t *pic_slot(void)
{
    for (;;) {
        pic_t *free_p = NULL, *old = NULL;
        size_t bytes = 0;
        for (int i = 0; i < PIC_N; i++) {
            pic_t *p = &s_pic[i];
            if (p->st == PIC_FREE) {
                if (!free_p) {
                    free_p = p;
                }
                continue;
            }
            if (p->st == PIC_OK) {
                bytes += (size_t)p->w * p->h * 2;
            }
            if ((p->st == PIC_OK || p->st == PIC_BAD) && p->used + 1 < s_frame && (!old || p->used < old->used)) {
                old = p;
            }
        }
        s_pic_bytes = bytes;
        if (free_p && bytes < s_pic_budget) {
            return free_p;
        }
        if (!old) {
            return free_p;
        }
        heap_caps_free(old->px);
        memset(old, 0, sizeof *old);
    }
}

// the picture (NULL while it loads, or when there is none)
static const pic_t *pic_get(const char *name)
{
    if (!s_pack) {
        return NULL;
    }
    for (int i = 0; i < PIC_N; i++) {
        pic_t *p = &s_pic[i];
        if (p->st != PIC_FREE && !strcmp(p->name, name)) {
            p->used = s_frame;
            if (p->st == PIC_WAIT) {
                p->asked = s_frame;
            }
            return p->st == PIC_OK ? p : NULL;
        }
    }
    pic_t *p = pic_slot();
    if (!p) {
        return NULL;
    }
    strlcpy(p->name, name, sizeof p->name);
    p->used = p->asked = s_frame;
    p->px = NULL;
#ifdef ESP_PLATFORM
    __sync_synchronize();
    p->st = PIC_WAIT;
    return NULL;
#else
    pic_load(p);
    return p->st == PIC_OK ? p : NULL;
#endif
}
// ask for a picture that the next screen needs (no draw)
static void pic_want(const char *name)
{
    (void)pic_get(name);
}

// the names of the pictures: a dish (d_<id>_<v>) and the picture of a step (k_<tech>_<v>)
static const char *pic_dish(int d, const char *v)
{
    static char b[4][24];
    static int k;
    k = (k + 1) & 3;
    snprintf(b[k], sizeof b[k], "d_%s_%s.rcp", RC_DISH[d].id, v);
    return b[k];
}
static const char *pic_tech(int t, const char *v)
{
    static char b[2][24];
    static int k;
    k = (k + 1) & 1;
    snprintf(b[k], sizeof b[k], "k_%s_%s.rcp", RC_TECH[t], v);
    return b[k];
}

// the pack on the card: its index file
#ifndef ESP_PLATFORM
static int s_pack_off;  // (the PC test: a card with no pack)
#endif
static bool pack_check(void)
{
#ifndef ESP_PLATFORM
    if (s_pack_off) {
        return false;
    }
#else
    if (!board_sd_mounted() && !board_sd_mount()) {
        return false;
    }
#endif
    FILE *f = pack_fopen("pack.txt", false);
    if (!f) {
        return false;
    }
    fclose(f);
    return true;
}
