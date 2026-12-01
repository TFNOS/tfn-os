// WINE HELPER: the photos of the data pack. Each photo is two files in the pack folder: <name>_s.wnp (200 x 150) and
// <name>_l.wnp (480 x 360); a file is "WNP1", the width and the height (2 bytes each, low byte first), then the
// RGB565 pixels with the bytes swapped (the order of g_fb). The app scales a photo once to the size of its box (a
// "cover" fit: the middle part, an area average) into a cache in PSRAM, and draws the copy with round corners. A
// frame loads at most one photo from the card (the others come in the next frames, with a fade in).

#define WN_NIMG   48
#define WN_IMG_KB 3000  // the cache budget (KB of PSRAM)
#define WN_PACK_V "1"   // the version of the pack (the file v<version>.txt in the pack folder)

typedef struct {
    int16_t pic;
    uint16_t w, h;
    uint16_t *px;
    uint32_t used;   // the frame of the last draw (the oldest goes first)
    int64_t t_load;  // the time of the load (the fade in)
} wn_img_t;

static wn_img_t s_img[WN_NIMG];
static char s_pack[64];   // the folder of the pack, with a "/" at the end ("" = no pack)
static uint32_t s_frame;  // the count of the frames (for the cache)
static int s_loads;       // the loads that this frame can still do
static int64_t s_tnow;    // the time of this frame (ms)
static uint32_t s_img_bytes;

static bool wn_file_ok(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        return false;
    }
    fclose(f);
    return true;
}

// find the pack: the SD card first, then /data (a board with no card); s_pack = "" if none
static void wn_pack_find(void)
{
    char p[96];
    s_pack[0] = 0;
#ifndef ESP_PLATFORM
    const char *env = getenv("WINE_PACK");
    if (env) {
        snprintf(p, sizeof p, "%s/v" WN_PACK_V ".txt", env);
        if (wn_file_ok(p)) {
            snprintf(s_pack, sizeof s_pack, "%s/", env);
        }
        return;
    }
#endif
    if (board_sd_mounted() || board_sd_mount()) {
        snprintf(p, sizeof p, "%s/wine/v" WN_PACK_V ".txt", BOARD_SD_ROOT);
        if (wn_file_ok(p)) {
            snprintf(s_pack, sizeof s_pack, "%s/wine/", BOARD_SD_ROOT);
            return;
        }
    }
    if (wn_file_ok("/data/wine/v" WN_PACK_V ".txt")) {
        snprintf(s_pack, sizeof s_pack, "/data/wine/");
    }
}

static void wn_img_free(wn_img_t *e)
{
    if (e->px) {
        heap_caps_free(e->px);
        s_img_bytes -= (uint32_t)e->w * e->h * 2;
    }
    memset(e, 0, sizeof *e);
    e->pic = -1;
}
static void wn_img_clear(void)
{
    for (int i = 0; i < WN_NIMG; i++) {
        wn_img_free(&s_img[i]);
    }
    s_img_bytes = 0;
}

// read a pack file into PSRAM (the caller frees it); a read fault of the card: try again for about 2 s
static uint16_t *wn_read(const char *path, int *w, int *h)
{
    for (int tr = 0; tr < 8; tr++) {
        FILE *f = fopen(path, "rb");
        if (f) {
            uint8_t hd[8];
            uint16_t *px = NULL;
            if (fread(hd, 1, 8, f) == 8 && memcmp(hd, "WNP1", 4) == 0) {
                *w = hd[4] | hd[5] << 8;
                *h = hd[6] | hd[7] << 8;
                size_t n = (size_t)*w * (size_t)*h;
                if (n > 0 && n <= 640 * 480) {
                    px = heap_caps_malloc(n * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
                    if (px && fread(px, 2, n, f) != n) {
                        heap_caps_free(px);
                        px = NULL;
                    }
                }
            }
            fclose(f);
            if (px) {
                return px;
            }
        }
#ifdef ESP_PLATFORM
        vTaskDelay(pdMS_TO_TICKS(250));
#else
        break;
#endif
    }
    return NULL;
}

// scale the source (sw x sh) to w x h: the middle part with the aspect of the box, an area average
static void wn_scale(const uint16_t *src, int sw, int sh, uint16_t *dst, int w, int h)
{
    // the part of the source: the same aspect as the box
    int cw = sw, ch = sh;
    if ((long)sw * h > (long)sh * w) {
        cw = (int)((long)sh * w / h);
    } else {
        ch = (int)((long)sw * h / w);
    }
    int ox = (sw - cw) / 2, oy = (sh - ch) / 2;
    for (int y = 0; y < h; y++) {
        int y0 = oy + y * ch / h, y1 = oy + (y + 1) * ch / h;
        if (y1 <= y0) {
            y1 = y0 + 1;
        }
        for (int x = 0; x < w; x++) {
            int x0 = ox + x * cw / w, x1 = ox + (x + 1) * cw / w;
            if (x1 <= x0) {
                x1 = x0 + 1;
            }
            int r = 0, g = 0, b = 0, n = 0;
            for (int j = y0; j < y1; j++) {
                const uint16_t *row = src + j * sw;
                for (int i = x0; i < x1; i++) {
                    uint16_t c = wn_sw(row[i]);
                    r += c >> 11;
                    g += (c >> 5) & 63;
                    b += c & 31;
                    n++;
                }
            }
            dst[y * w + x] = wn_sw((uint16_t)(((r / n) << 11) | ((g / n) << 5) | (b / n)));
        }
    }
}

// make room in the cache for b bytes (the oldest copies go)
static void wn_img_room(uint32_t b)
{
    while (s_img_bytes + b > WN_IMG_KB * 1024u) {
        int old = -1;
        for (int i = 0; i < WN_NIMG; i++) {
            if (s_img[i].px && s_img[i].used != s_frame && (old < 0 || s_img[i].used < s_img[old].used)) {
                old = i;
            }
        }
        if (old < 0) {
            return;
        }
        wn_img_free(&s_img[old]);
    }
}

// the copy of the photo pic at w x h (NULL: not loaded yet, or no file)
static wn_img_t *wn_img(int pic, int w, int h)
{
    if (pic < 0 || w < 4 || h < 4 || !s_pack[0]) {
        return NULL;
    }
    int freei = -1;
    for (int i = 0; i < WN_NIMG; i++) {
        wn_img_t *e = &s_img[i];
        if (e->px && e->pic == pic && e->w == w && e->h == h) {
            e->used = s_frame;
            return e;
        }
        if (!e->px && freei < 0) {
            freei = i;
        }
    }
    if (s_loads <= 0) {
        return NULL;
    }
    s_loads--;
    uint32_t b = (uint32_t)w * h * 2;
    wn_img_room(b);
    if (freei < 0) {
        int old = -1;
        for (int i = 0; i < WN_NIMG; i++) {
            if (s_img[i].used != s_frame && (old < 0 || s_img[i].used < s_img[old].used)) {
                old = i;
            }
        }
        if (old < 0) {
            return NULL;
        }
        wn_img_free(&s_img[old]);
        freei = old;
    }
    char path[112];
    bool big = w > 180 || h > 135;  // (the small file would be scaled up)
    snprintf(path, sizeof path, "%s%s_%c.wnp", s_pack, WN_PIC[pic], big ? 'l' : 's');
    int sw = 0, sh = 0;
    uint16_t *src = wn_read(path, &sw, &sh);
    if (!src) {
        return NULL;
    }
    uint16_t *px = heap_caps_malloc(b, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (px) {
        wn_scale(src, sw, sh, px, w, h);
        wn_img_t *e = &s_img[freei];
        e->pic = (int16_t)pic;
        e->w = (uint16_t)w;
        e->h = (uint16_t)h;
        e->px = px;
        e->used = s_frame;
        e->t_load = s_tnow;
        s_img_bytes += b;
    }
    heap_caps_free(src);
    return px ? &s_img[freei] : NULL;
}

// the inset of a round corner of radius r at row j of a box of height h
static int wn_corner(int j, int h, int r)
{
    int d = j < r ? r - j : j >= h - r ? j - (h - r) + 1 : 0;
    if (!d) {
        return 0;
    }
    float t = (float)(r * r - (r - d) * (r - d));
    return (int)(r - (t > 0 ? sqrtf(t) : 0) + 0.5f);
}

// draw the copy at (x, y) with round corners r, in the rows cy0..cy1 only; a = 0..255 (with the fade in)
static void wn_img_draw(const wn_img_t *e, int x, int y, int r, int cy0, int cy1, int a)
{
    int64_t age = s_tnow - e->t_load;
    if (age < 220) {
        a = a * (int)(age < 0 ? 0 : age) / 220;
    }
    for (int j = 0; j < e->h; j++) {
        int yy = y + j;
        if (yy < cy0 || yy >= cy1 || (unsigned)yy >= (unsigned)gfx_h) {
            continue;
        }
        int in = r ? wn_corner(j, e->h, r) : 0;
        const uint16_t *s = e->px + j * e->w;
        uint16_t *d = g_fb + yy * gfx_w;
        for (int i = in; i < e->w - in; i++) {
            int xx = x + i;
            if ((unsigned)xx < (unsigned)gfx_w) {
                d[xx] = a >= 255 ? s[i] : wn_blend(d[xx], s[i], a);
            }
        }
    }
}
