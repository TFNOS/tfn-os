// AFTER HOURS 3D: the data packs on the SD card. The shots (A3_DIR <place>_<shot>_<mode>.a3s, made by
// a bake script from the Blender places): the picture, the depth of each pixel (the z-buffer value ZK / z
// of the board), the tap map (the object index of each pixel), the camera and the light of the actors. The files of
// AFTER HOURS (AH_DIR, in the same pack): the documents (AHP1 pictures), the icons of the objects (AHL1 sprites), the
// music (m_*.mp3: not in the pack of the store; with no file, the game has no music). Included by app_ah3d.c.
#if BOARD_UI_TABLET
// (the Tab5: one pack of its own for the 640 x 360 frame: the shots, the documents, the icons, the music)
#define A3_DIR_K "/sdcard/ah3d5/"
#define AH_DIR_K "/sdcard/ah3d5/"
#else
#define A3_DIR_K "/sdcard/ah3d/"
#define AH_DIR_K "/sdcard/ah3d/"
#endif
#ifndef A3_DIR
#define A3_DIR A3_DIR_K
#endif
#ifndef AH_DIR
#define AH_DIR AH_DIR_K
#endif

typedef struct {
    bool ok;
    int w, h;
    float f;
    v3 eye, R, U, F;  // the camera (the engine frame)
    float light[16];  // the key direction, the key colour, the sky, the ground, the strengths, the exposure
    float floor_lum;  // the mean light of the floor in the picture (the local light of the hero)
    uint32_t *px;     // w x h words: the colour (RGB565, the low half) and the depth (the high half)
    uint8_t *ids;     // w x h: the tap map
} shot_t;
static int s_pack_err;  // the files that did not load (the log names each one)
static bool s_pk_seen;  // a pack file opened: from now on a failed open is a fault of the card

// a short wait before the card tries again
static void pk_wait(int ms)
{
#ifdef ESP_PLATFORM
    vTaskDelay(pdMS_TO_TICKS(ms));
#else
    (void)ms;
#endif
}
// fopen of a pack file. The SD driver needs a 512-byte DMA buffer in the internal RAM for each read (the FATFS buffers
// are in PSRAM); the WiFi can take all of that RAM for a moment, then the read of the folder fails and the open says "no
// file". After the first pack file opened, a failed open waits and tries again for about 3 s. (The ABI of the app files
// has no errno, so the code cannot tell a missing file from a fault of the card.)
static FILE *pk_open(const char *path)
{
    FILE *f = fopen(path, "rb");
    for (int t = 1; !f && s_pk_seen && t <= 40; t++) {
        if (t == 1) {
            ESP_LOGW(TAG, "the card does not open %s: it tries again", path);
        }
        pk_wait(75);
        f = fopen(path, "rb");
    }
    if (f) {
        s_pk_seen = true;
    }
    return f;
}
// the whole file into PSRAM (free it with heap_caps_free)
static uint8_t *pk_read(const char *dir, const char *name, size_t *len)
{
    char path[96];
    snprintf(path, sizeof path, "%s%s", dir, name);
    FILE *f = pk_open(path);
    if (!f) {
        ESP_LOGW(TAG, "no file %s", path);
        s_pack_err++;
        return NULL;
    }
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = n > 0 ? heap_caps_malloc((size_t)n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) : NULL;
    // (a read fault of the card, the same cause: the file opens again and the read tries again, for about 3 s)
    for (int t = 0; b && t < 25; t++) {
        if (t) {
            fclose(f);
            pk_wait(120);
            f = pk_open(path);
            if (!f) {
                break;
            }
            if (t == 1) {
                ESP_LOGW(TAG, "read %s again", path);
            }
        }
        if (fread(b, 1, (size_t)n, f) == (size_t)n) {
            break;
        }
        if (t == 24) {
            heap_caps_free(b);
            b = NULL;
        }
    }
    if (!f && b) {
        heap_caps_free(b);
        b = NULL;
    }
    if (f) {
        fclose(f);
    }
    if (!b) {
        ESP_LOGW(TAG, "cannot read %s", path);
        s_pack_err++;
        return NULL;
    }
    *len = (size_t)n;
    return b;
}
static inline uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}
static inline uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
static inline float rdf(const uint8_t *p)
{
    float f;
    memcpy(&f, p, 4);
    return f;
}
static inline v3 rdv(const uint8_t *p)
{
    return V3(rdf(p), rdf(p + 4), rdf(p + 8));
}

// inflate zlib data into out (n bytes); true when all of it came out
static bool pk_inflate(const uint8_t *z, size_t zn, uint8_t *out, size_t n)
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

static void shot_free(shot_t *S)
{
    heap_caps_free(S->px);
    heap_caps_free(S->ids);
    memset(S, 0, sizeof *S);
}
// a shot of the pack (A3S1): the file of shot k (A3_SHOT) in mode m (the shot of a place with one mode: that mode)
static bool shot_load(shot_t *S, int k, int m)
{
    shot_free(S);
    const a3_shot_t *D = &A3_SHOT[k];
    if (!(D->modes >> m & 1)) {
        for (m = 0; m < 4 && !(D->modes >> m & 1); m++) {
        }
    }
    char name[48];
    snprintf(name, sizeof name, "%s%c.a3s", D->file, "ndrs"[m & 3]);
    size_t len;
    uint8_t *b = pk_read(A3_DIR, name, &len);
    if (!b) {
        return false;
    }
    bool ok = false;
    if (len > 136 && !memcmp(b, "A3S1", 4)) {
        S->w = b[4] | b[5] << 8;
        S->h = b[6] | b[7] << 8;
        S->f = rdf(b + 8);
        S->eye = rdv(b + 12);
        S->R = rdv(b + 24);
        S->U = rdv(b + 36);
        S->F = rdv(b + 48);
        for (int i = 0; i < 16; i++) {
            S->light[i] = rdf(b + 60 + i * 4);
        }
        S->floor_lum = rdf(b + 124);
        const uint32_t zw = rd32(b + 128), zi = rd32(b + 132);
        const size_t n = (size_t)S->w * S->h;
        S->px = heap_caps_malloc(n * 4, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        S->ids = heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        ok = S->h >= VH && S->h <= VH + 64 && S->w >= OW && S->px && S->ids && 136 + (size_t)zw + zi <= len &&
             pk_inflate(b + 136, zw, (uint8_t *)S->px, n * 4) && pk_inflate(b + 136 + zw, zi, S->ids, n);
    }
    heap_caps_free(b);
    if (!ok) {
        ESP_LOGW(TAG, "bad shot %s", name);
        s_pack_err++;
        shot_free(S);
        return false;
    }
    S->ok = true;
    return true;
}

// a picture of AFTER HOURS (AHP1, 640 x DOC_H, RGB565 in the byte order of the frame) into dst
static bool doc_load(const char *name, uint16_t *dst)
{
    size_t len;
#if BOARD_UI_TABLET
    // (the Tab5: the document of the taller layout, <name>_t.ahp of the pack of the Tab5)
    char tn[48];
    snprintf(tn, sizeof tn, "%s", name);
    const size_t tl = strlen(tn);
    if (tl > 6 && !strcmp(tn + tl - 6, "_w.ahp")) {
        tn[tl - 5] = 't';
    }
    name = tn;
#endif
    uint8_t *b = pk_read(AH_DIR, name, &len);
    if (!b) {
        return false;
    }
    bool ok = false;
    if (len > 12 && !memcmp(b, "AHP1", 4)) {
        const int w = rd16(b + 4), h = rd16(b + 6);
        const uint32_t zn = rd32(b + 8);
        ok = w == 640 && h == DOC_H && 12 + (size_t)zn <= len &&
             pk_inflate(b + 12, zn, (uint8_t *)dst, (size_t)w * h * 2);
    }
    heap_caps_free(b);
    if (!ok) {
        ESP_LOGW(TAG, "bad document %s", name);
        s_pack_err++;
    }
    return ok;
}

// a sprite of AFTER HOURS (AHL1: x, y, w, h and its RGB565 values in the byte order of the frame; 0 = clear)
typedef struct {
    int16_t x, y, w, h;
    uint16_t *px;
} ah_spr_t;
static void spr_free(ah_spr_t *s)
{
    heap_caps_free(s->px);
    memset(s, 0, sizeof *s);
}
static bool pk_sprite(const char *name, ah_spr_t *s)
{
    memset(s, 0, sizeof *s);
    size_t len;
    uint8_t *b = pk_read(AH_DIR, name, &len);
    if (!b) {
        return false;
    }
    bool ok = false;
    if (len > 16 && !memcmp(b, "AHL1", 4)) {
        s->x = (int16_t)rd16(b + 4);
        s->y = (int16_t)rd16(b + 6);
        s->w = (int16_t)rd16(b + 8);
        s->h = (int16_t)rd16(b + 10);
        const uint32_t zn = rd32(b + 12);
        const size_t np = (size_t)s->w * s->h;
        s->px = heap_caps_malloc(np * 2 + 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        ok = s->px && 16 + (size_t)zn <= len && pk_inflate(b + 16, zn, (uint8_t *)s->px, np * 2);
    }
    heap_caps_free(b);
    if (!ok) {
        ESP_LOGW(TAG, "bad sprite %s", name);
        s_pack_err++;
        spr_free(s);
    }
    return ok;
}
// a sprite onto the frame, its picture place moved by (dx, dy)
static void spr_to_fb(const ah_spr_t *s, int dx, int dy)
{
    if (!s->px) {
        return;
    }
    for (int y = 0; y < s->h; y++) {
        const int by = s->y + dy + y;
        if (by < 0 || by >= VH) {
            continue;
        }
        const uint16_t *src = s->px + y * s->w;
        uint16_t *dst = g_fb + by * OW;
        for (int x = 0; x < s->w; x++) {
            const int bx = s->x + dx + x;
            if (bx < 0 || bx >= OW || !src[x]) {
                continue;
            }
            dst[bx] = src[x];
        }
    }
}
