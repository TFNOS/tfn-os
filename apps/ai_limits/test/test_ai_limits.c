// The host test of AI LIMITS: the helpers (base64, SHA-256 and PKCE, the JSON reader, the times, the URL texts), the
// parsers of the two usage APIs, the logins through the setup page, the rounds (a renewal on the clock, 429, a refused
// renewal), the files, damaged answers, and a picture of each screen on the 3.49 (640 x 172) and on the 320 x 240 frame.
// A fake server (http_fake) answers in place of Anthropic and OpenAI and checks each request.
// Build and run: sh apps/ai_limits/test/build.sh (the pictures: apps/ai_limits/test/out/*.png).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "esp_timer.h"
#include "tfn/app.h"
#include "tfn/audio.h"
#include "tfn/settings.h"
#include "tfn/storage.h"
#include "tfn/sysui.h"
#include "gfx.h"  // (the OS part: gfx_init of the test)

// ---------------------------------------------------------------- the stubs (the app needs only these)
static int64_t s_t_us = 1000000;            // the clock of the test
int64_t esp_timer_get_time(void) { return s_t_us; }

#define NFILES 6
static struct { char path[64]; char data[16384]; size_t len; bool on; } s_files[NFILES];
static int s_writes;
bool storage_ok(void) { return true; }
static int file_of(const char *path)
{
    for (int i = 0; i < NFILES; i++)
        if (s_files[i].on && !strcmp(s_files[i].path, path)) return i;
    return -1;
}
bool storage_write(const char *path, const void *data, size_t len)
{
    int i = file_of(path);
    for (int k = 0; i < 0 && k < NFILES; k++)
        if (!s_files[k].on) i = k;
    if (i < 0 || len > sizeof s_files[i].data) return false;
    snprintf(s_files[i].path, sizeof s_files[i].path, "%s", path);
    memset(s_files[i].data, 0, sizeof s_files[i].data);         // (a shorter file: no old bytes after its end)
    memcpy(s_files[i].data, data, len);
    s_files[i].len = len;
    s_files[i].on = true;
    s_writes++;
    return true;
}
bool storage_read(const char *path, void *data, size_t max, size_t *len)
{
    const int i = file_of(path);
    if (i < 0) return false;
    const size_t n = s_files[i].len < max ? s_files[i].len : max;
    memcpy(data, s_files[i].data, n);
    if (len) *len = n;
    return true;
}
static int test_remove(const char *path)
{
    const int i = file_of(path);
    if (i < 0) return -1;
    s_files[i].on = false;
    return 0;
}
static int test_rename(const char *a, const char *b)
{
    const int i = file_of(a);
    if (i < 0 || file_of(b) >= 0) return -1;
    snprintf(s_files[i].path, sizeof s_files[i].path, "%s", b);
    return 0;
}
#define remove(p) test_remove(p)
#define rename(a, b) test_rename(a, b)
static void files_clear(void) { memset(s_files, 0, sizeof s_files); }

static uint32_t s_store_scr, s_store_ivl = 1, s_store_alm, s_store_avol = 1;
uint32_t store_get(const char *key, uint32_t def)
{
    if (!strcmp(key, "ai_limits_scr")) return s_store_scr;
    if (!strcmp(key, "ai_limits_ivl")) return s_store_ivl;
    if (!strcmp(key, "ai_limits_alm")) return s_store_alm;
    if (!strcmp(key, "ai_limits_avol")) return s_store_avol;
    return def;
}
void store_set(const char *key, uint32_t val)
{
    if (!strcmp(key, "ai_limits_alm")) s_store_alm = val;
}
// the sound and the screen: counted
static int s_alerts, s_alert_vol, s_alert_n, s_wakes, s_clicks;
void audio_alert(const tune_note_t *notes, int n, int vol)
{
    (void)notes;
    s_alerts++;
    s_alert_vol = vol;
    s_alert_n = n;
}
void sfx_play(sfx_t sfx) { s_clicks += sfx == SFX_CLICK; }
void app_screen_wake(void) { s_wakes++; }
static bool s_hold;
void app_standby_hold(bool on) { s_hold = on; }
void sysui_panel_items(const pitems_t *set) { (void)set; }
void alarm_tz_get(char *out, int max)
{
    snprintf(out, (size_t)max, "IST-2IDT,M3.4.4/26,M10.5.0");     // (a home zone with a summer time)
}

#include "tfn/device_guard.h"
static bool s_owner_setup = true;
static bool test_owner_setup_allowed(void) { return s_owner_setup; }
#define device_guard_setup_allowed test_owner_setup_allowed
#include "../app_ai_limits.c"
#undef device_guard_setup_allowed

// ---------------------------------------------------------------- the checks
static int s_fail, s_checks;
#define CHECK(c) do { s_checks++; if (!(c)) { s_fail++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
#define CHECK_STR(a, b) do { s_checks++; if (strcmp((a), (b))) { s_fail++; printf("FAIL %s:%d: \"%s\" != \"%s\"\n", __FILE__, __LINE__, (a), (b)); } } while (0)
#define CHECK_HAS(a, b) do { s_checks++; if (!strstr((a), (b))) { s_fail++; printf("FAIL %s:%d: \"%.200s\" has no \"%s\"\n", __FILE__, __LINE__, (a), (b)); } } while (0)

static void hex(const uint8_t *d, int n, char *out)
{
    for (int i = 0; i < n; i++) snprintf(out + 2 * i, 3, "%02x", d[i]);
}

static void test_helpers(void)
{
    char b[128];
    uint8_t raw[64];
    // base64 (RFC 4648 section 10), the URL alphabet, a JWT part with no '='
    b64_enc((const uint8_t *)"foobar", 6, b, sizeof b, false);
    CHECK_STR(b, "Zm9vYmFy");
    b64_enc((const uint8_t *)"fooba", 5, b, sizeof b, false);
    CHECK_STR(b, "Zm9vYmE=");
    b64_enc((const uint8_t *)"fo", 2, b, sizeof b, true);
    CHECK_STR(b, "Zm8");
    const uint8_t hi[3] = {0xfb, 0xff, 0xbf};
    b64_enc(hi, 3, b, sizeof b, true);
    CHECK_STR(b, "-_-_");
    CHECK(b64_dec("-_-_", 4, raw, sizeof raw) == 3 && !memcmp(raw, hi, 3));
    CHECK(b64_dec("Zm9vYmE=", 8, raw, sizeof raw) == 5 && !memcmp(raw, "fooba", 5));
    CHECK(b64_dec("Zm9v*", 5, raw, sizeof raw) == -1);
    CHECK(b64_enc(raw, 30, b, 8, false) == -1);              // (the output does not fit)
    // SHA-256 (FIPS 180-4 examples: 0, 3, 56 and 64 bytes: the two cases of the padding)
    uint8_t d[32];
    sha256("", 0, d);
    hex(d, 32, b);
    CHECK_STR(b, "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    sha256("abc", 3, d);
    hex(d, 32, b);
    CHECK_STR(b, "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    sha256("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", 56, d);
    hex(d, 32, b);
    CHECK_STR(b, "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    sha256("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", 64, d);
    hex(d, 32, b);
    CHECK_STR(b, "ffe054fe7ae0cb6dc65c3af9b61d5209f439851db43d0ba5997337df154668eb");
    // PKCE: the example of RFC 7636 appendix B
    pkce_challenge("dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk", b, sizeof b);
    CHECK_STR(b, "E9Melhoa2OwvFrEMTJguCHaoeK1t8URWbuGJSstw-cM");
    al_acct_t a;
    pkce_new(&a);
    CHECK(strlen(a.pkv) == 43 && strlen(a.pks) == 32 && !strchr(a.pkv, '=') && !strchr(a.pkv, '+'));
    // the times
    CHECK(iso_epoch("\"2026-10-20T09:39:59.888521+00:00\"") == 1792489199);
    CHECK(iso_epoch("2026-10-20T09:39:59Z") == 1792489199);
    CHECK(iso_epoch("2026-10-20T12:39:59+03:00") == 1792489199);
    CHECK(iso_epoch("2019-10-20 09:39") == 1571564340);
    CHECK(iso_epoch("null") == 0 && iso_epoch("20261020") == 0 && iso_epoch(NULL) == 0);
    CHECK(http_date("Tue, 20 Oct 2026 10:02:28 GMT") == 1792490548);
    CHECK(http_date("garbage") == 0 && http_date("Tue, 20 Xyz 2026 10:02:28 GMT") == 0);
    // the URL texts
    url_enc("http://localhost:1455/auth/callback", b, sizeof b);
    CHECK_STR(b, "http%3A%2F%2Flocalhost%3A1455%2Fauth%2Fcallback");
    url_enc("user:profile user:inference", b, sizeof b);
    CHECK_STR(b, "user%3Aprofile%20user%3Ainference");
    char q[64];
    CHECK(query_get("http://localhost:1455/auth/callback?code=ac_1%2B2&scope=openid+profile&state=XyZ", "code", q, sizeof q));
    CHECK_STR(q, "ac_1+2");
    CHECK(query_get("http://x/cb?code=A&state=XyZ#frag", "state", q, sizeof q));
    CHECK_STR(q, "XyZ");
    CHECK(query_get("code=A&scope=openid+profile", "scope", q, sizeof q));
    CHECK_STR(q, "openid profile");
    CHECK(!query_get("http://x/cb?xcode=1", "code", q, sizeof q));
    char t[32] = "  \r\n CODE#STATE \n";
    trim(t);
    CHECK_STR(t, "CODE#STATE");
}

static void test_json(void)
{
    const char *js = "{ \"a\" : 1, \"s\":\"x\\\"y\\\\z\\u0041\\u00e9\", \"o\":{\"n\":null,\"t\":true,\"arr\":[1,{\"k\":\"v\"},"
                     "[2,3]],\"f\":-12.5e1},\"last\":\"[}{]\" }";
    double v;
    char s[32];
    CHECK(j_num(j_get(js, "a"), &v) && v == 1);
    CHECK(j_str(j_get(js, "s"), s, sizeof s));
    CHECK_STR(s, "x\"y\\zA?");
    CHECK(j_null(j_path(js, "o.n")) && j_true(j_path(js, "o.t")));
    CHECK(j_num(j_path(js, "o.f"), &v) && v == -125);
    const char *arr = j_path(js, "o.arr");
    CHECK(j_num(j_at(arr, 0), &v) && v == 1);
    CHECK(j_str(j_get(j_at(arr, 1), "k"), s, sizeof s));
    CHECK_STR(s, "v");
    CHECK(j_num(j_at(j_at(arr, 2), 1), &v) && v == 3);
    CHECK(!j_at(arr, 3));
    CHECK(j_str(j_get(js, "last"), s, sizeof s));
    CHECK_STR(s, "[}{]");
    CHECK(!j_get(js, "nope") && !j_get("[1]", "a") && !j_path(js, "o.x.y"));
    CHECK(j_num(j_get("{\"b\":\"12.50\"}", "b"), &v) && v == 12.5);
    CHECK(j_i64(j_get("{\"e\":1792489199}", "e"), 0) == 1792489199);
    j_esc("a\"b\\c\n", s, sizeof s);
    CHECK_STR(s, "a\\\"b\\\\c\\u000a");
    // broken texts: no crash, no value
    CHECK(!j_get("{\"a\":", "a") || 1);
    CHECK(!j_get("{\"a\" 1}", "a") && !j_get("", "a") && !j_get("{\"a\":1", "b"));
}

// the answer of api.anthropic.com/api/oauth/usage (sample values, the shape of cachedUsageUtilization)
static const char *CLAUDE_USAGE =
    "{\"five_hour\":{\"utilization\":66,\"resets_at\":\"2026-10-20T09:39:59.888521+00:00\",\"limit_dollars\":null},"
    "\"seven_day\":{\"utilization\":33.4,\"resets_at\":\"2026-10-25T23:59:59.888540+00:00\"},\"seven_day_oauth_apps\":null,"
    "\"seven_day_opus\":null,\"seven_day_sonnet\":null,\"iguana_necktie\":{\"utilization\":0,\"resets_at\":"
    "\"2026-11-05T07:59:00+00:00\",\"limit_dollars\":100},\"extra_usage\":{\"is_enabled\":false,\"monthly_limit\":4000,"
    "\"used_credits\":4624,\"utilization\":100,\"currency\":\"USD\",\"decimal_places\":2},\"limits\":[{\"kind\":\"session\","
    "\"group\":\"session\",\"percent\":66,\"severity\":\"normal\",\"resets_at\":\"2026-10-20T09:39:59.888521+00:00\","
    "\"scope\":null,\"is_active\":true},{\"kind\":\"weekly_all\",\"group\":\"weekly\",\"percent\":33,\"severity\":\"normal\","
    "\"resets_at\":\"2026-10-25T23:59:59.888540+00:00\",\"scope\":null,\"is_active\":true}]}";
static const char *CLAUDE_MAX =
    "{\"limits\":[{\"kind\":\"session\",\"percent\":12,\"resets_at\":null},{\"kind\":\"weekly_all\",\"percent\":47,"
    "\"resets_at\":\"2026-10-25T23:59:59Z\"},{\"kind\":\"weekly_scoped\",\"percent\":61.6,\"resets_at\":\"2026-10-25T23:59:59Z\","
    "\"scope\":{\"model\":{\"id\":\"claude-opus\",\"display_name\":\"Opus\"}}},{\"kind\":\"spend\",\"percent\":5}],"
    "\"extra_usage\":{\"is_enabled\":true,\"monthly_limit\":4000,\"used_credits\":1250,\"utilization\":31,\"decimal_places\":2}}";
static const char *CLAUDE_OLD =                // (no "limits": the windows)
    "{\"five_hour\":{\"utilization\":20,\"resets_at\":\"2026-10-20T09:39:59Z\"},\"seven_day\":{\"utilization\":40,"
    "\"resets_at\":null},\"seven_day_opus\":{\"utilization\":5,\"resets_at\":null},\"seven_day_sonnet\":null}";
// the answer of chatgpt.com/backend-api/wham/usage (the fields of the Codex binary)
static const char *OPENAI_USAGE =
    "{\"plan_type\":\"plus\",\"rate_limit\":{\"allowed\":true,\"limit_reached\":false,\"primary_window\":{\"used_percent\":"
    "12,\"limit_window_seconds\":18000,\"reset_after_seconds\":3600,\"reset_at\":1792480457},\"secondary_window\":{"
    "\"used_percent\":0,\"limit_window_seconds\":604800,\"reset_after_seconds\":604800,\"reset_at\":1793081657}},"
    "\"credits\":{\"has_credits\":false,\"unlimited\":false,\"balance\":\"0\"}}";

static void test_parsers(void)
{
    al_src_t s;
    CHECK(parse_claude(CLAUDE_USAGE, &s) == 2 && s.nn == 0);
    CHECK_STR(s.m[0].label, "5 HOURS");
    CHECK(s.m[0].pct == 66 && s.m[0].resets == 1792489199 && s.m[0].win == 300);
    CHECK_STR(s.m[1].label, "WEEK");
    CHECK(s.m[1].pct == 33 && s.m[1].win == 10080);
    CHECK(parse_claude(CLAUDE_MAX, &s) == 4 && s.nn == 1);
    CHECK(s.m[0].pct == 12 && s.m[0].resets == 0);
    CHECK_STR(s.m[2].label, "WEEK OPUS");
    CHECK(s.m[2].pct == 62);
    CHECK_STR(s.m[3].label, "EXTRA USAGE");
    CHECK(s.m[3].pct == 31 && s.m[3].win == 0);
    CHECK_STR(s.note[0], "EXTRA $13 OF $40");
    CHECK(parse_claude(CLAUDE_OLD, &s) == 3);
    CHECK_STR(s.m[2].label, "WEEK OPUS");
    CHECK(s.m[1].resets == 0 && s.m[0].pct == 20);
    CHECK(parse_claude("{\"error\":{\"type\":\"rate_limit_error\"}}", &s) == 0);
    char plan[16] = "";
    CHECK(parse_openai(OPENAI_USAGE, 1792476857, &s, plan, sizeof plan) == 2);
    CHECK_STR(plan, "PLUS");
    CHECK(s.m[0].pct == 12 && s.m[0].resets == 1792480457 && s.m[0].win == 300);
    CHECK_STR(s.m[1].label, "WEEK");
    CHECK(s.m[1].resets == 0);              // (a window that nobody used)
    CHECK(parse_openai("{\"rate_limit\":{\"limit_reached\":true,\"primary_window\":{\"used_percent\":100,"
                       "\"limit_window_seconds\":18000,\"reset_after_seconds\":600}},\"credits\":{\"has_credits\":true,"
                       "\"balance\":\"12.50\"}}", 1000, &s, plan, sizeof plan) == 1);
    CHECK(s.m[0].resets == 1600 && s.nn == 2);
    CHECK_STR(s.note[0], "LIMIT REACHED");
    CHECK_STR(s.note[1], "CREDITS 12.50");
    CHECK(parse_openai("{\"detail\":\"Unauthorized\"}", 1000, &s, plan, sizeof plan) == 0);

    // the texts of a meter: the reset (whole and short), the percent after the reset time, the ages, the colours
    al_meter_t m = {.pct = 40, .resets = 100000, .win = 300};
    snprintf(m.day, sizeof m.day, "MON");
    snprintf(m.hm, sizeof m.hm, "02:00");
    char t[40];
    reset_text(&m, 100000 - 41 * 60 - 30, t, sizeof t, true);
    CHECK_STR(t, "IN 42M  02:00");
    reset_text(&m, 100000 - (2 * 3600 + 41 * 60), t, sizeof t, true);
    CHECK_STR(t, "IN 2H 41M  02:00");
    reset_text(&m, 100000 - (5 * 86400 + 14 * 3600 + 100), t, sizeof t, true);
    CHECK_STR(t, "IN 5D 14H  MON 02:00");
    reset_text(&m, 100000 - (5 * 86400 + 14 * 3600 + 100), t, sizeof t, false);
    CHECK_STR(t, "IN 5D 14H");
    reset_text(&m, 100000, t, sizeof t, true);
    CHECK_STR(t, "NEW WINDOW");
    CHECK(shown_pct(&m, 100000) == 0 && shown_pct(&m, 99999) == 40 && shown_pct(&m, 0) == 40);
    reset_text(&m, 0, t, sizeof t, false);
    CHECK_STR(t, "RESETS MON 02:00");       // (no clock: the local time, also in a narrow box)
    m.resets = 0;
    reset_text(&m, 5000, t, sizeof t, true);
    CHECK_STR(t, "NOT STARTED");
    reset_text(&m, 5000, t, sizeof t, false);
    CHECK_STR(t, "IDLE");
    m.win = 0;
    reset_text(&m, 5000, t, sizeof t, true);
    CHECK_STR(t, "THIS MONTH");
    m.pct = 100;
    reset_fit(&m, 100, 5000, 300, t, sizeof t);
    CHECK_STR(t, "LIMIT REACHED");
    char a[24];
    age_text(42, a, sizeof a);
    CHECK_STR(a, "42 S AGO");
    age_text(25 * 60 + 3, a, sizeof a);
    CHECK_STR(a, "25 MIN AGO");
    age_text(3 * 86400, a, sizeof a);
    CHECK_STR(a, "3 DAYS AGO");
    CHECK(level_col(95, C_CLAUDE) == C_RED && level_col(80, C_CLAUDE) == C_AMBER && level_col(10, C_CODEX) == C_CODEX);
}

// the roots: the CA callback finds the root of each certificate that the four hosts sent (al_chains.inc), and no root
// for the certificates whose issuer is not a root (WE1, YE1, YE2, Root YE: mbedtls then takes the next one of the chain)
#include "al_chains.inc"
static void test_roots(void)
{
    for (int i = 0; i < AL_NROOTS; i++) {
        const al_root_t *r = &AL_ROOTS[i];
        CHECK(r->der[0] == 0x30 && r->der[r->subj_off] == 0x30 && r->subj_off + r->subj_len < r->len);
        CHECK(root_for_issuer(r->der + r->subj_off, r->subj_len) == i);             // (a root is its own issuer)
    }
    int found = 0;
    for (int k = 0; k < AL_NVEC; k++) {
        const int i = root_for_issuer(AL_VEC[k], (size_t)AL_VEC_LEN[k]);
        bool want = false;
        for (int j = 0; j < AL_NROOTS; j++) want |= !strcmp(AL_ROOTS[j].name, AL_VEC_ISSUER[k]);
        CHECK(want ? i >= 0 && !strcmp(AL_ROOTS[i].name, AL_VEC_ISSUER[k]) : i < 0);
        found += i >= 0;
    }
    CHECK(AL_NVEC >= 12 && found >= 6);
    // a name with one byte more or less is no match
    const al_root_t *r = &AL_ROOTS[0];
    CHECK(root_for_issuer(r->der + r->subj_off, r->subj_len - 1) < 0);
}

// ---------------------------------------------------------------- the fake servers

#define NOW0 1792476857                     // a fixed time in UTC (Oct 2026)
static int64_t s_srv_epoch;                 // the time of the servers
static int s_calls, s_c_token, s_c_usage, s_c_profile, s_o_token, s_o_usage;
static int s_usage_status = 200, s_refresh_status = 200, s_retry_after;
static char s_last_body[8192], s_last_bearer[4200], s_last_hk[40], s_last_hv[80];
static char s_c_rt[64] = "rt-claude-1", s_o_rt[64] = "rt-openai-1";
static char s_jwt_at[2048];
static const char *s_claude_usage_ans;

static void mk_jwt(char *out, int cap, const char *payload)
{
    char p[1024];
    const int n = b64_enc((const uint8_t *)payload, (int)strlen(payload), p, sizeof p, true);
    snprintf(out, (size_t)cap, "eyJhbGciOiJSUzI1NiJ9.%.*s.c2lnbmF0dXJl", n, p);
}

static void fake_date(al_resp_t *r)
{
    static const char *const D[] = {"Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed"};
    static const char *const M[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const int64_t t = s_srv_epoch + (s_t_us / 1000000);
    tz_tm_t m;
    tz_split(t, &m);
    char h[64];
    snprintf(h, sizeof h, "%s, %02d %s %d %02d:%02d:%02d GMT", D[(t / 86400) % 7], m.d, M[m.mo - 1], m.y, m.h, m.mi, m.s);
    r->date = http_date(h);                 // (the real way: the header text through http_date)
}

static int http_fake(bool post, const char *url, const char *ctype, const char *body, const char *bearer, const char *hk,
                     const char *hv, al_resp_t *r)
{
    s_calls++;
    snprintf(s_last_body, sizeof s_last_body, "%s", body ? body : "");
    snprintf(s_last_bearer, sizeof s_last_bearer, "%s", bearer ? bearer : "");
    snprintf(s_last_hk, sizeof s_last_hk, "%s", hk ? hk : "");
    snprintf(s_last_hv, sizeof s_last_hv, "%s", hv ? hv : "");
    fake_date(r);
    r->retry_after = 0;
    if (!strcmp(url, C_TOKEN)) {
        s_c_token++;
        CHECK(post && !strcmp(ctype, "application/json") && !bearer);
        if (strstr(body, "\"grant_type\":\"refresh_token\"")) {
            char want[96];
            snprintf(want, sizeof want, "\"refresh_token\":\"%s\"", s_c_rt);
            CHECK_HAS(body, want);
            CHECK_HAS(body, "\"scope\":\"user:profile user:inference\"");
            if (s_refresh_status != 200) {
                snprintf(r->body, (size_t)r->cap, "{\"error\": \"invalid_grant\", \"error_description\": \"Refresh token not found or invalid\"}");
                return s_refresh_status;
            }
            snprintf(s_c_rt, sizeof s_c_rt, "rt-claude-%d", s_c_token + 1);                   // (each renewal turns it)
        }
        snprintf(r->body, (size_t)r->cap, "{\"token_type\":\"Bearer\",\"access_token\":\"sk-ant-oat01-board%d\","
                 "\"expires_in\":28800,\"refresh_token\":\"%s\",\"scope\":\"user:inference user:profile\"}", s_c_token, s_c_rt);
        return 200;
    }
    if (!strcmp(url, O_TOKEN)) {
        s_o_token++;
        CHECK(post && !bearer);
        if (strstr(body, "grant_type=authorization_code")) {
            CHECK(!strcmp(ctype, "application/x-www-form-urlencoded"));
        } else {
            CHECK(!strcmp(ctype, "application/json"));
            char want[96];
            snprintf(want, sizeof want, "\"refresh_token\":\"%s\"", s_o_rt);
            CHECK_HAS(body, want);
            if (s_refresh_status != 200) {
                snprintf(r->body, (size_t)r->cap, "{\"error\":{\"message\":\"Your refresh token was already used\",\"code\":\"refresh_token_reused\"}}");
                return s_refresh_status;
            }
            snprintf(s_o_rt, sizeof s_o_rt, "rt-openai-%d", s_o_token + 1);
        }
        char p[400];
        snprintf(p, sizeof p, "{\"exp\":%lld,\"https://api.openai.com/auth\":{\"chatgpt_account_id\":\"acc-1234-5678\","
                 "\"chatgpt_plan_type\":\"plus\"},\"sub\":\"user\"}", (long long)(r->date + 864000));
        mk_jwt(s_jwt_at, sizeof s_jwt_at, p);
        char idt[1024];
        mk_jwt(idt, sizeof idt, "{\"email\":\"x@y.z\",\"https://api.openai.com/auth\":{\"chatgpt_account_id\":\"acc-1234-5678\"}}");
        snprintf(r->body, (size_t)r->cap, "{\"id_token\":\"%s\",\"access_token\":\"%s\",\"refresh_token\":\"%s\"}", idt,
                 s_jwt_at, s_o_rt);
        return 200;
    }
    if (!strcmp(url, C_USAGE)) {
        s_c_usage++;
        CHECK(!post && !strcmp(hk, "anthropic-beta") && !strcmp(hv, C_BETA));
        CHECK(!strncmp(bearer, "sk-ant-oat01-board", 18));
        if (s_usage_status != 200) {
            r->retry_after = s_retry_after;
            snprintf(r->body, (size_t)r->cap, "{\"type\":\"error\",\"error\":{\"type\":\"rate_limit_error\"}}");
            return s_usage_status;
        }
        snprintf(r->body, (size_t)r->cap, "%s", s_claude_usage_ans);
        return 200;
    }
    if (!strcmp(url, C_PROFILE)) {
        s_c_profile++;
        snprintf(r->body, (size_t)r->cap, "{\"account\":{\"uuid\":\"u\"},\"organization\":{\"uuid\":\"o\",\"organization_type\":"
                 "\"claude_max\",\"rate_limit_tier\":\"default_claude_max_20x\"}}");
        return 200;
    }
    if (!strcmp(url, O_USAGE)) {
        s_o_usage++;
        CHECK(!post && !strcmp(hk, "ChatGPT-Account-Id") && !strcmp(hv, "acc-1234-5678"));
        CHECK(!strcmp(bearer, s_jwt_at));
        snprintf(r->body, (size_t)r->cap, "%s", OPENAI_USAGE);
        return 200;
    }
    return 404;
}

// ---------------------------------------------------------------- the pictures

static const char *s_out = "out";
static const char *s_tag = "349";

static void shot(const char *name)
{
    char path[256];
    snprintf(path, sizeof path, "%s/%s_%s_%dx%d.raw", s_out, s_tag, name, gfx_w, gfx_h);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fwrite(g_fb, 2, (size_t)gfx_w * gfx_h, f);
    fclose(f);
}

static void frames(int n, int ms)
{
    for (int i = 0; i < n; i++) {
        s_t_us += (int64_t)ms * 1000;
        app_ai_limits.update(s_t_us / 1000);
        gfx_clip_reset();
        app_ai_limits.render(s_t_us / 1000);
    }
}

static void tap(input_kind_t k)
{
    input_event_t ev = {.kind = k, .x = 300, .y = 90, .t_ms = s_t_us / 1000};
    if (s_box[AC_CLAUDE].w && !s_setup) {   // (a tap away from the cards: a new round, not a chime)
        ev.x = (int16_t)(gfx_w - 2);
        ev.y = (int16_t)(gfx_h - 2);
    }
    app_ai_limits.input(&ev);
}

static void tap_card(int ac)
{
    input_event_t ev = {.kind = IN_TAP, .x = (int16_t)(s_box[ac].x + s_box[ac].w / 2),
                        .y = (int16_t)(s_box[ac].y + s_box[ac].h / 2), .t_ms = s_t_us / 1000};
    app_ai_limits.input(&ev);
}

// a request to the setup page; the answer in s_wout
static int page(char m, const char *path, const char *body)
{
    static char b[2048];
    snprintf(b, sizeof b, "%s", body ? body : "");
    const char *ct;
    int n = 0;
    const int st = web_route(m, path, b, &ct, &n);
    s_wout[n] = 0;
    return st;
}

static void STEP(const char *n)
{
    printf("  flows %s\n", n);
    fflush(stdout);
}

static void test_flows(void)
{
    files_clear();
    al_http_hook = http_fake;
    s_srv_epoch = NOW0 - 1;
    s_claude_usage_ans = CLAUDE_USAGE;
    gfx_set_orient(ORIENT_LAND_A);

    STEP("1");
    // 1. no login: the setup view; no call to a server
    app_ai_limits.enter(s_t_us / 1000);
    frames(20, 16);
    CHECK(s_setup && !any_conn() && s_calls == 0);
    shot("1_setup");
    CHECK(page('G', "/", NULL) == 200);
    CHECK_HAS(s_wout, "<title>AI LIMITS</title>");
    CHECK(page('G', "/s", NULL) == 200);
    CHECK_STR(s_wout, "{\"c\":{\"conn\":0,\"plan\":\"\"},\"o\":{\"conn\":0,\"plan\":\"\"}}");
    CHECK(page('G', "/nope", NULL) == 404);

    STEP("2");
    // 2. the login of Claude: the link (PKCE), then the paste "CODE#STATE"
    CHECK(page('P', "/c/start", "") == 200);
    char url[900];
    CHECK(j_str(j_get(s_wout, "url"), url, sizeof url));
    const char *pre = "https://claude.com/cai/oauth/authorize?code=true&client_id=9d1c250a-e61b-44d9-88ed-5944d1962f5e"
                      "&response_type=code&redirect_uri=https%3A%2F%2Fplatform.claude.com%2Foauth%2Fcode%2Fcallback"
                      "&scope=user%3Aprofile%20user%3Ainference&code_challenge=";
    CHECK(!strncmp(url, pre, strlen(pre)));
    char ch[64], q[64];
    pkce_challenge(s_ac[AC_CLAUDE].pkv, ch, sizeof ch);
    CHECK(query_get(url, "code_challenge", q, sizeof q));
    CHECK_STR(q, ch);
    CHECK(query_get(url, "state", q, sizeof q));
    CHECK_STR(q, s_ac[AC_CLAUDE].pks);
    frames(2, 16);
    CHECK(file_of(ACCT_FILE) >= 0);         // (the verifier is in the file: a login survives a close of the app)
    char paste[200];
    CHECK(page('P', "/c/code", "CODE123#WRONGSTATE") == 200);
    CHECK_HAS(s_wout, "\"ok\":false");
    CHECK_HAS(s_wout, "another login link");
    CHECK(s_c_token == 0);
    snprintf(paste, sizeof paste, "  CODE123#%s\n", s_ac[AC_CLAUDE].pks);
    char pkv[48];
    snprintf(pkv, sizeof pkv, "%s", s_ac[AC_CLAUDE].pkv);
    CHECK(page('P', "/c/code", paste) == 200);
    CHECK_HAS(s_wout, "\"ok\":true");
    CHECK(s_c_token == 1);
    CHECK_HAS(s_last_body, "\"grant_type\":\"authorization_code\",\"code\":\"CODE123\"");
    CHECK_HAS(s_last_body, "\"redirect_uri\":\"https://platform.claude.com/oauth/code/callback\"");
    char want[512];
    snprintf(want, sizeof want, "\"code_verifier\":\"%s\"", pkv);
    CHECK_HAS(s_last_body, want);
    CHECK_STR(s_ac[AC_CLAUDE].rt, "rt-claude-1");
    CHECK(!s_ac[AC_CLAUDE].pkv[0] && s_ac[AC_CLAUDE].expires == s_ac[AC_CLAUDE].renewed + 28800);
    // the first round: the usage, the plan (profile)
    frames(30, 16);
    CHECK(s_c_usage == 1 && s_c_profile == 1);
    CHECK(!s_setup && s_d.s[0].conn == 1 && s_d.s[0].n == 2 && !s_d.s[1].conn);
    CHECK_STR(s_d.s[0].plan, "MAX 20X");
    CHECK_STR(s_d.s[0].state, "ok");
    CHECK_STR(s_d.s[0].m[0].hm, "12:40");   // (09:39:59 UTC in Israel, summer time; to the nearest minute)
    CHECK_STR(s_d.s[0].m[1].day, "MON");    // (23:59:59 UTC on Sunday 25 Oct 2026: winter time from that day)
    CHECK_STR(s_d.s[0].m[1].hm, "02:00");   // (as Claude Code's /usage: "resets Oct 26, 2am")
    CHECK_HAS(s_files[file_of(ACCT_FILE)].data, "c.rt=rt-claude-1\n");
    CHECK_HAS(s_files[file_of(ACCT_FILE)].data, "c.plan=MAX 20X\n");
    shot("2_claude_only");

    STEP("3");
    // 3. the login of ChatGPT: the paste of the whole address of localhost:1455
    CHECK(page('P', "/o/start", "") == 200);
    CHECK(j_str(j_get(s_wout, "url"), url, sizeof url));
    CHECK_HAS(url, "https://auth.openai.com/oauth/authorize?response_type=code&client_id=app_EMoamEEZ73f0CkXaXp7hrann");
    CHECK_HAS(url, "redirect_uri=http%3A%2F%2Flocalhost%3A1455%2Fauth%2Fcallback");
    CHECK_HAS(url, "scope=openid%20profile%20email%20offline_access");
    CHECK_HAS(url, "&code_challenge_method=S256&id_token_add_organizations=true&codex_cli_simplified_flow=true&state=");
    snprintf(paste, sizeof paste, "http://localhost:1455/auth/callback?code=ac_Zq-9.x&scope=openid+profile+email+offline_access"
             "&state=%s", s_ac[AC_OPENAI].pks);
    snprintf(pkv, sizeof pkv, "%s", s_ac[AC_OPENAI].pkv);
    CHECK(page('P', "/o/code", paste) == 200);
    CHECK_HAS(s_wout, "\"ok\":true");
    snprintf(want, sizeof want, "grant_type=authorization_code&code=ac_Zq-9.x&redirect_uri="
             "http%%3A%%2F%%2Flocalhost%%3A1455%%2Fauth%%2Fcallback&client_id=app_EMoamEEZ73f0CkXaXp7hrann&code_verifier=%s", pkv);
    CHECK_STR(s_last_body, want);
    CHECK_STR(s_ac[AC_OPENAI].acct, "acc-1234-5678");
    CHECK_STR(s_ac[AC_OPENAI].plan, "PLUS");
    CHECK(s_ac[AC_OPENAI].expires > s_ac[AC_OPENAI].renewed + 800000);
    frames(30, 16);
    CHECK(s_o_usage == 1 && s_d.s[1].conn == 1 && s_d.s[1].n == 2);
    CHECK(page('G', "/s", NULL) == 200);
    CHECK_STR(s_wout, "{\"c\":{\"conn\":1,\"plan\":\"MAX 20X\"},\"o\":{\"conn\":1,\"plan\":\"PLUS\"}}");
    CHECK(!strstr(s_wout, "rt-") && !strstr(s_wout, "sk-ant"));        // (the page never gets a token)
    shot("3_live");

    STEP("4");
    // 4. the rounds: each 5 minutes; a tap: a new round, but not two in a minute
    const int cu = s_c_usage;
    frames(60, 1000);
    CHECK(s_c_usage == cu);
    frames(250, 1000);
    CHECK(s_c_usage == cu + 1);
    tap(IN_TAP);
    frames(5, 16);
    CHECK(s_c_usage == cu + 1);             // (the last round was less than a minute ago)
    frames(70, 1000);
    tap(IN_TAP);
    frames(5, 16);
    CHECK(s_c_usage == cu + 2);

    STEP("5");
    // 5. the renewal on the clock: a day after the last one
    s_t_us += 86400 * 1000000LL;             // (a day later: the clocks of the board and of the servers)
    const int ct = s_c_token;
    s_run[AC_CLAUDE].next_ms = 0;
    frames(5, 16);
    CHECK(s_c_token == ct + 1);
    CHECK_STR(s_ac[AC_CLAUDE].rt, s_c_rt);  // (the turned refresh token)
    frames(5, 2100);                        // (the app task writes the logins)
    char want2[96];
    snprintf(want2, sizeof want2, "c.rt=%s\n", s_c_rt);
    CHECK_HAS(s_files[file_of(ACCT_FILE)].data, want2);

    STEP("6");
    // 6. 429 of Claude: a renewal (more than a minute after the last), one more try, still 429: wait (Retry-After)
    s_usage_status = 429;
    s_retry_after = 180;
    s_t_us += 120 * 1000000LL;
    const int ct2 = s_c_token, cu2 = s_c_usage;
    s_run[AC_CLAUDE].next_ms = 0;
    frames(5, 16);
    CHECK(s_c_token == ct2 + 1 && s_c_usage == cu2 + 2);
    CHECK_STR(s_d.s[0].state, "stale");
    CHECK_STR(s_d.s[0].note[0], "RATE LIMITED");
    CHECK(s_run[AC_CLAUDE].next_ms - now_ms() > 170000 && s_run[AC_CLAUDE].next_ms - now_ms() <= 180000);   // (Retry-After)
    CHECK(s_d.s[0].n == 2);                 // (the old values stay)
    shot("4_rate_limited");
    frames(100, 1000);
    CHECK(s_c_usage == cu2 + 2);            // (it waits)
    s_usage_status = 200;
    frames(100, 1000);
    CHECK(s_c_usage == cu2 + 3);
    CHECK_STR(s_d.s[0].state, "ok");

    STEP("7");
    // 7. high values on both
    s_claude_usage_ans = CLAUDE_MAX;
    s_run[AC_CLAUDE].next_ms = 0;
    frames(5, 16);
    CHECK(s_d.s[0].n == 4);
    shot("5_max");

    STEP("8");
    // 8. no WiFi: no round, the old values stay
    s_pc_net = false;
    const int calls = s_calls;
    s_run[AC_CLAUDE].next_ms = s_run[AC_OPENAI].next_ms = 0;
    frames(10, 1000);
    CHECK(s_calls == calls);
    shot("6_no_wifi");
    s_pc_net = true;

    STEP("9");
    // 9. a refused renewal (the refresh token is dead): SIGN IN AGAIN, no more rounds
    s_refresh_status = 400;
    s_t_us += 2 * 86400 * 1000000LL;
    s_t_us += 120 * 1000000LL;
    s_run[AC_CLAUDE].next_ms = 0;
    s_run[AC_OPENAI].next_ms = 0;
    frames(5, 16);
    CHECK(s_ac[AC_CLAUDE].rejected && s_d.s[0].conn == 2);
    CHECK_HAS(s_d.s[0].note[0], "invalid_grant");
    const int calls2 = s_calls;
    frames(400, 1000);
    CHECK(s_calls - calls2 <= 1);           // (ChatGPT: one round; Claude: none)
    shot("7_sign_in_again");
    CHECK(page('G', "/s", NULL) == 200);
    CHECK_HAS(s_wout, "\"c\":{\"conn\":2");
    s_refresh_status = 200;

    STEP("10");
    // 10. the app closes and opens: the logins and the last values come from the files
    app_ai_limits.leave();
    CHECK(!s_save_ready);
    app_ai_limits.enter(s_t_us / 1000);
    CHECK(s_d.s[0].conn == 2 && s_d.s[1].conn == 1 && s_d.s[1].n == 2 && !s_live);
    CHECK_STR(s_ac[AC_OPENAI].acct, "acc-1234-5678");
    gfx_clip_reset();
    app_ai_limits.render(s_t_us / 1000);
    shot("8_saved");
    // a new login of Claude takes the place of the dead one
    CHECK(page('P', "/c/start", "") == 200);
    snprintf(paste, sizeof paste, "https://platform.claude.com/oauth/code/callback?code=NEWCODE&state=%s", s_ac[AC_CLAUDE].pks);
    CHECK(page('P', "/c/code", paste) == 200);
    CHECK_HAS(s_wout, "\"ok\":true");
    CHECK(!s_ac[AC_CLAUDE].rejected);
    s_claude_usage_ans = CLAUDE_USAGE;
    frames(40, 16);
    CHECK(s_d.s[0].conn == 1 && s_d.s[0].n == 2);
    // the hold: the setup view; a tap: back
    tap(IN_LONG);
    frames(3, 16);
    CHECK(s_setup);
    shot("9_setup_connected");
    tap(IN_TAP);
    frames(3, 16);
    CHECK(!s_setup);

    STEP("11");
    // 11. disconnect ChatGPT: one wide card
    CHECK(page('P', "/o/off", "") == 200);
    frames(5, 2100);
    CHECK(!s_ac[AC_OPENAI].rt[0] && s_d.s[1].conn == 0);
    CHECK(!strstr(s_files[file_of(ACCT_FILE)].data, "rt-openai"));
    shot("10_one_plan");

    STEP("12");
    // 12. the chime: Claude at its limit; a tap on its card sets the chime (kept over a close), the screen may go off
    // (background); after the reset time a round each minute until the server says it is under the limit
    static char lim[400];
    const int64_t srv = s_srv_epoch + s_t_us / 1000000;
    tz_tm_t rm;
    tz_split(srv + 1800, &rm);
    snprintf(lim, sizeof lim, "{\"limits\":[{\"kind\":\"session\",\"percent\":100,\"resets_at\":\"%04d-%02d-%02dT%02d:%02d:%02dZ\"},"
             "{\"kind\":\"weekly_all\",\"percent\":40,\"resets_at\":\"2026-11-25T23:59:59Z\"}]}", rm.y, rm.mo, rm.d, rm.h, rm.mi, rm.s);
    s_claude_usage_ans = lim;
    s_run[AC_CLAUDE].next_ms = 0;
    frames(5, 16);
    CHECK(limited(&s_d.s[0]) && limit_end(&s_d.s[0])->resets == srv + 1800);
    CHECK(!app_ai_limits.background() && s_alarm == 0);
    shot("12_limit");
    tap(IN_TAP);                            // (away from the card: no chime)
    frames(2, 16);
    CHECK(s_alarm == 0);
    tap_card(AC_CLAUDE);
    CHECK(s_alarm == 1 && s_store_alm == 1 && s_clicks == 1 && s_hold);
    CHECK(!app_ai_limits.background());     // (30 min before the reset: the light sleep of STANDBY, no power off)
    frames(2, 16);
    shot("13_chime_set");
    tap_card(AC_CLAUDE);                    // (again: off)
    CHECK(s_alarm == 0 && s_store_alm == 0 && !app_ai_limits.background() && !s_hold);
    tap_card(AC_CLAUDE);
    CHECK(s_alarm == 1);
    app_ai_limits.leave();
    app_ai_limits.enter(s_t_us / 1000);
    CHECK(s_alarm == 1 && s_hold && app_ai_limits.background());       // (only saved values: awake until a round)
    frames(40, 16);
    CHECK(s_live && limited(&s_d.s[0]) && s_alerts == 0 && !app_ai_limits.background());
    // 30 s before the reset: awake (update() and the sound with the screen off)
    const int64_t rs = limit_end(&s_d.s[0])->resets;
    while (epoch_now() < rs - 31) frames(1, 1000);
    CHECK(!app_ai_limits.background());
    frames(2, 1000);
    CHECK(app_ai_limits.background());
    // the reset time comes, the server still says 100 %: a round in the minute, no chime
    frames(60, 1000);
    CHECK(s_alerts == 0);
    const int cu3 = s_c_usage;
    frames(130, 1000);
    CHECK(s_c_usage >= cu3 + 2 && s_alerts == 0 && s_alarm == 1);   // (each minute, not each 5 minutes)
    // the server: under the limit; the next round chimes, the screen wakes, the chime goes
    s_claude_usage_ans = CLAUDE_USAGE;
    for (int i = 0; i < 70 && !s_alerts; i++) frames(1, 1000);
    CHECK(s_alerts == 1 && s_alert_vol == 50 && s_alert_n == BACK_N && s_wakes == 1);
    CHECK(s_alarm == 0 && s_store_alm == 0 && s_back == AC_CLAUDE && !s_hold);
    CHECK(app_ai_limits.background());      // (the chime plays: the sound stays on 4 s)
    shot("14_back");
    frames(5, 1000);
    CHECK(!app_ai_limits.background());
    tap(IN_TAP);
    frames(2, 16);
    CHECK(s_back == -1 && s_alerts == 1);
    tap_card(AC_CLAUDE);                    // (a plan under its limit: no chime to set)
    CHECK(s_alarm == 0);
    // the volume of the chime (the panel): 100
    s_store_avol = 3;
    app_ai_limits.leave();
    app_ai_limits.enter(s_t_us / 1000);
    alarm_test();
    CHECK(s_alerts == 2 && s_alert_vol == 100);
    s_store_avol = 1;
    app_ai_limits.leave();

    // the icon
    gfx_fill(0);
    app_ai_limits.draw_icon(0, 0, gfx_h < 128 ? gfx_h : 128);
    shot("11_icon");
    al_http_hook = NULL;
}

// the files: the logins and the last values, there and back; a damaged file
static void test_files(void)
{
    memset(s_ac, 0, sizeof s_ac);
    snprintf(s_ac[0].at, sizeof s_ac[0].at, "sk-ant-oat01-abc");
    snprintf(s_ac[0].rt, sizeof s_ac[0].rt, "sk-ant-ort01-def");
    snprintf(s_ac[0].plan, sizeof s_ac[0].plan, "MAX 5X");
    s_ac[0].renewed = 1792476857;
    s_ac[0].expires = 1792505657;
    s_ac[1].rejected = 1;
    snprintf(s_ac[1].pkv, sizeof s_ac[1].pkv, "verifier");
    static char txt[sizeof s_save_buf];
    const int n = acct_text(txt, sizeof txt);
    CHECK(n > 0);
    al_acct_t keep[AC_N];
    memcpy(keep, s_ac, sizeof keep);
    acct_parse(txt);
    CHECK(!memcmp(keep, s_ac, sizeof keep));
    char bad[] = "AILIM-ACCT 2\nc.rt=x\n";
    acct_parse(bad);
    CHECK(!s_ac[0].rt[0]);
    al_data_t d = {0}, e;
    d.now = 1792476857;
    d.seq = 7;
    d.n = 2;
    snprintf(d.s[0].id, sizeof d.s[0].id, "claude");
    snprintf(d.s[0].title, sizeof d.s[0].title, "CLAUDE");
    snprintf(d.s[0].state, sizeof d.s[0].state, "ok");
    snprintf(d.s[0].plan, sizeof d.s[0].plan, "MAX 20X");
    d.s[0].n = 1;
    d.s[0].m[0] = (al_meter_t){"5 HOURS", 66, 1792489199, 300, "TUE", "12:39"};
    d.s[0].nn = 1;
    snprintf(d.s[0].note[0], sizeof d.s[0].note[0], "EXTRA $13 OF $40");
    char t[AL_TXT_MAX];
    CHECK(al_format(&d, t, sizeof t) > 0);
    CHECK(al_parse(t, (int)strlen(t), &e));
    CHECK(e.now == d.now && e.seq == 7 && e.n == 1);            // (a plan with no meter is not in the file)
    CHECK_STR(e.s[0].plan, "MAX 20X");
    CHECK_STR(e.s[0].title, "CLAUDE");
    CHECK(!memcmp(&e.s[0].m[0], &d.s[0].m[0], sizeof e.s[0].m[0]));
    CHECK_STR(e.s[0].note[0], "EXTRA $13 OF $40");
    CHECK(!al_parse("TFNL 1\n", 7, &e) && !al_parse("", 0, &e));
}

// damaged answers of the servers, damaged files: no crash (UBSan), no meter more than the room
static void test_fuzz(void)
{
    static char b[4096];
    const char *src[] = {CLAUDE_USAGE, CLAUDE_MAX, OPENAI_USAGE};
    srand(11);
    for (int k = 0; k < 30000; k++) {
        const char *s0 = src[k % 3];
        int n = (int)strlen(s0);
        memcpy(b, s0, (size_t)n + 1);
        const int edits = 1 + rand() % 8;
        for (int e = 0; e < edits; e++) b[rand() % n] = (char)(rand() % 3 ? "{}[]\",:\\0123456789enul"[rand() % 23] : rand());
        if (k % 4 == 0) b[rand() % n] = 0;
        al_src_t s;
        char plan[16];
        static int trace = -1;
        if (trace < 0) trace = getenv("AL_TRACE") != NULL;
        if (trace) {
            fprintf(stderr, "fuzz %d: %s\n", k, b);
            fflush(stderr);
        }
        if (parse_claude(b, &s)) CHECK(s.n <= AL_MET && s.nn <= AL_NOTE);
        if (parse_openai(b, 1000, &s, plan, sizeof plan)) CHECK(s.n <= AL_MET);
        char x[64];
        j_str(j_path(b, "rate_limit.primary_window"), x, sizeof x);
        iso_epoch(b);
        http_date(b);
        char t[200];
        snprintf(t, sizeof t, "%.199s", b);
        acct_parse(t);
        al_data_t d;
        al_parse(b, n, &d);
    }
}

int main(int argc, char **argv)
{
    if (argc > 1) s_out = argv[1];
    if (argc > 2) s_tag = argv[2];
    gfx_init();
    // A locked device must not reveal setup state or change either login.
    s_owner_setup=false;
    static const char *const locked_paths[]={"/","/s","/c/start","/c/code","/c/off","/o/start","/o/code","/o/off"};
    for (unsigned i=0;i<sizeof locked_paths/sizeof locked_paths[0];i++) {
        char body[]="untrusted request";const char *ct;int n=0;
        CHECK(web_route(i<2?'G':'P',locked_paths[i],body,&ct,&n)==403);
        CHECK(n>0 && !strcmp(ct,"application/json"));
        CHECK(!s_ac[0].rt[0] && !s_ac[1].rt[0]);
    }
    s_owner_setup=true;
    tz_parse("IST-2IDT,M3.4.4/26,M10.5.0", &s_tz);
    static void (*const STEPS[])(void) = {test_helpers, test_json, test_parsers, test_roots, test_files, test_fuzz, test_flows};
    static const char *const NAMES[] = {"helpers", "json", "parsers", "roots", "files", "fuzz", "flows"};
    for (int i = 0; i < 7; i++) {
        printf("%s: %s\n", s_tag, NAMES[i]);            // (a trap of UBSan stops the program: the last name is the place)
        fflush(stdout);
        STEPS[i]();
    }
    printf("%s: %d checks, %d failed\n", s_tag, s_checks, s_fail);
    if (!s_fail) printf("AI LIMITS OK (%s)\n", s_tag);
    return s_fail ? 1 : 0;
}
