// HOME FRONT: the watch of this app while it is open. Each answer of the live view (net_tick) goes through the same
// match as the background service (hf_svc.c): an alert for the chosen places writes /data/oref_last.txt and the key
// "oref_seq" (as the service does), wakes the screen, shows the ALERT screen and plays the siren each 3.2 s for 90 s
// (STOP THE SIREN stops it). TEST does the same with no network. The app and the service share the key "oref_seen"
// (the hash of the id and the places of the last alert): an alert acts once. When this app is closed, the service
// watches (also in another app and with the screen off) and opens this app with the argument "alert".
#define HF_SIREN_MS 3200

// the siren: a rise and a fall (3 s); an update: a chime up; the end: two soft notes down (the sounds of the service)
static const tune_note_t HF_WAIL[] = {
        {0, 1500, 72, 12, W_SAW | TUNE_HOLD, 90},
        {1500, 1500, 84, -12, W_SAW | TUNE_HOLD, 90},
};
static const tune_note_t HF_CHIME[] = {
        {0, 500, 79, 0, W_SINE | TUNE_HOLD, 80},    {250, 500, 84, 0, W_SINE | TUNE_HOLD, 80},
        {500, 900, 88, 0, W_SINE | TUNE_HOLD, 85},  {1600, 500, 79, 0, W_SINE | TUNE_HOLD, 80},
        {1850, 500, 84, 0, W_SINE | TUNE_HOLD, 80}, {2100, 900, 88, 0, W_SINE | TUNE_HOLD, 85},
};
static const tune_note_t HF_ENDT[] = {
        {0, 700, 84, 0, W_SINE | TUNE_HOLD, 70},
        {450, 1100, 79, 0, W_SINE | TUNE_HOLD, 70},
};

static char s_hf_seen[48];    // the id and the hash of the places of the last alert of this app
static int64_t s_siren_next;  // the next siren (0 = no siren)
static char s_hf_txt[3072];   // the alert text (the lines of /data/oref_last.txt)

static uint32_t hf_fnv(uint32_t h, const char *s)
{
    for (; *s; s++) {
        h = (h ^ (uint8_t)*s) * 16777619u;
    }
    return h;
}

// the sound of an alert of this kind (the setting SOUND): the siren of an alert, else one tune
static void hf_sound(int kind)
{
    s_siren_next = 0;
    if (!s_cfg.sound) {
        return;
    }
    if (kind == OREF_ALERT) {
        s_siren_next = s_now;
    } else if (kind == OREF_END) {
        audio_alert(HF_ENDT, sizeof HF_ENDT / sizeof HF_ENDT[0], s_cfg.vol);
    } else {
        audio_alert(HF_CHIME, sizeof HF_CHIME / sizeof HF_CHIME[0], s_cfg.vol);
    }
}

// an alert: the file and the key (as the service), the ALERT screen, the sound
static void hf_fire(int kind)
{
    const uint32_t seq = store_get("oref_seq", 0) + 1;
    store_set("oref_seq", seq);
    static char b[sizeof s_hf_txt + 64];
    const int n = snprintf(b, sizeof b, "seq %lu\ntime %lld\n%s", (unsigned long)seq, (long long)time(NULL), s_hf_txt);
    FILE *f = fopen(OREF_LAST, "wb");
    if (f) {
        fwrite(b, 1, (size_t)(n < (int)sizeof b ? n : (int)sizeof b - 1), f);
        fclose(f);
    }
    s_seq_seen = seq;
    open_alert();
    app_screen_wake();
    hf_sound(kind);
}

// a new answer of the live view: an alert with places of this board acts once for its id and its places
static void hf_watch_check(void)
{
    static int m[OREF_MAXP];
    if (!s_cfg.on || !s_cfg.n) {
        return;
    }
    const int nm = oref_match(&s_live, &s_cfg, m, OREF_MAXP);
    if (!nm) {
        return;
    }
    const int kind = oref_kind(&s_live);
    if (kind != OREF_ALERT && !s_cfg.updates) {
        return;
    }
    uint32_t h = 2166136261u;
    for (int i = 0; i < nm; i++) {
        h = hf_fnv(h, oref_place(&s_live, m[i]));
    }
    char key[sizeof s_hf_seen];
    snprintf(key, sizeof key, "%.36s/%08lx", s_live.id, (unsigned long)h);
    const uint32_t hk = hf_fnv(2166136261u, key) | 1;  // (the key of the app and its service)
    if (!strcmp(key, s_hf_seen) || store_get("oref_seen", 0) == hk) {
        return;
    }
    snprintf(s_hf_seen, sizeof s_hf_seen, "%s", key);
    store_set("oref_seen", hk);
    int p = snprintf(s_hf_txt, sizeof s_hf_txt, "kind %d\ncat %d\nid %s\ntitle %s\ndesc %s\n", kind, s_live.cat,
                     s_live.id, s_live.title, s_live.desc);
    for (int i = 0; i < nm && p < (int)sizeof s_hf_txt - OREF_LABEL * 2; i++) {
        p += snprintf(s_hf_txt + p, sizeof s_hf_txt - (size_t)p, "place %s\n", oref_place(&s_live, m[i]));
    }
    hf_fire(kind);
}

// TEST with no service: a TEST alert for the chosen places (the whole chain, no network)
static void hf_watch_test(void)
{
    int p = snprintf(s_hf_txt, sizeof s_hf_txt, "kind %d\ncat 0\nid test\ntitle TEST\ndesc TEST\ntest 1\n", OREF_ALERT);
    for (int i = 0; i < s_cfg.n && p < (int)sizeof s_hf_txt - OREF_LABEL * 2; i++) {
        p += snprintf(s_hf_txt + p, sizeof s_hf_txt - (size_t)p, "place %s\n", s_cfg.place[i]);
    }
    hf_fire(OREF_ALERT);
}

// each update: the siren of an alert of this app, until STOP THE SIREN or the end of its 90 s
static void hf_watch_siren(void)
{
    if (!s_siren_next || s_now < s_siren_next) {
        return;
    }
    if (!siren_may_run()) {
        s_siren_next = 0;
        return;
    }
    audio_alert(HF_WAIL, sizeof HF_WAIL / sizeof HF_WAIL[0], s_cfg.vol);
    s_siren_next = s_now + HF_SIREN_MS;
}
