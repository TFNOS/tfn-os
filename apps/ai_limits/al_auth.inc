// AI LIMITS: the logins and the usage of the two plans, all on the board (no PC).
//
// Each plan gets a login of the board itself (OAuth 2 with PKCE, the public clients of the two command-line
// tools): the board makes the login link, the user signs in on a phone or a PC, and pastes back what the
// login gives. Then the board has its own access token and refresh token (the PC keeps its own login: a
// refresh token works one time, so the board must not take a copy of the login of the PC).
//   Claude: the "manual" login of Claude Code. claude.com shows a code ("CODE#STATE") at the end.
//   ChatGPT: the login of the Codex CLI. At the end the browser goes to
//   http://localhost:1455/auth/callback?code=...
//            (a page that does not load on a phone or on a PC with no Codex): the user pastes that address.
// The values come from the binaries of Claude Code 2.1.296 and Codex 0.153.2, and the probes of the
// hosts. The rules of the tokens: renew on a clock (a
// refresh token that nobody uses dies), at most one renewal a minute (each one turns the refresh token), a
// 4xx of the renewal = sign in again, and the usage API of Claude answers 429 (not 401) to an old access
// token: renew once, then believe the 429.

enum {
    AC_CLAUDE,
    AC_OPENAI,
    AC_N
};

#define C_CLIENT    "9d1c250a-e61b-44d9-88ed-5944d1962f5e"
#define C_AUTHORIZE "https://claude.com/cai/oauth/authorize"
#define C_TOKEN     "https://platform.claude.com/v1/oauth/token"
#define C_REDIRECT  "https://platform.claude.com/oauth/code/callback"
#define C_SCOPES    "user:profile user:inference"
#define C_USAGE     "https://api.anthropic.com/api/oauth/usage"
#define C_PROFILE   "https://api.anthropic.com/api/oauth/profile"
#define C_BETA                                                                                                         \
    "oauth-2025-04"                                                                                                    \
    "-20"  // (the name of the beta of the OAuth usage API)
#define O_CLIENT    "app_EMoamEEZ73f0CkXaXp7hrann"
#define O_AUTHORIZE "https://auth.openai.com/oauth/authorize"
#define O_TOKEN     "https://auth.openai.com/oauth/token"
#define O_REDIRECT  "http://localhost:1455/auth/callback"
#define O_SCOPES    "openid profile email offline_access"
#define O_USAGE     "https://chatgpt.com/backend-api/wham/usage"
#define AL_UA       "TFN-AI-LIMITS/1.0 (esp32; TFN OS)"

#define AT_MAX   4096  // an OpenAI access token is a JWT of about 2 KB
#define RT_MAX   512
#define BODY_MAX 16384  // the answers (the usage of Claude: about 3 KB)
// The logins. Not a text for FILES (.key: it shows only the INFO). No name with a '.' at the start: the PC
// tool of the USB install (wl_fatfsgen) gives it the short name ".AI_LI~1", and the FAT of the board hides
// such an entry (as "." and
// "..") - such a file is lost at a USB install.
#define ACCT_FILE "/data/ai_limits.key"
#define ACCT_NEW  "/data/ai_limits.kew"
#define RENEW_C_S (24 * 3600)  // Claude: a renewal each day (the access token lives about 8 h)
#define RENEW_O_S (5 * 86400)  // ChatGPT: each 5 days (the access token lives 10 days)

typedef struct {
    char at[AT_MAX], rt[RT_MAX];
    char acct[64];  // ChatGPT: the account id (the header ChatGPT-Account-Id)
    char plan[16];
    int64_t renewed, expires, plan_at;  // Unix s (0 = not known)
    char pkv[48], pks[48];              // a login that runs: the PKCE verifier and the state
    int rejected;                       // the server refused the refresh token: sign in again
} al_acct_t;

typedef struct {
    int64_t next_ms, last_ms, renew_ms;  // the next round, the last round, the last renewal (local ms)
    int fails;                           // faults in a row (the waits get longer)
    bool ever;                           // a good round since the start
    al_src_t src;                        // what the card shows
} al_run_t;

typedef struct {
    int status;  // the HTTP status; -1 = no answer (no connection, TLS, time out)
    char *body;
    int len, cap;
    int64_t date;     // the Date header (Unix s), 0 = none
    int retry_after;  // the Retry-After header (s), 0 = none
} al_resp_t;

static al_acct_t s_ac[AC_N];
static al_run_t s_run[AC_N];
static char s_body[BODY_MAX];
static al_resp_t s_r = {.body = s_body, .cap = BODY_MAX};
static char s_req_body[AT_MAX + 1024];   // the body of a POST
static char s_jwt[4096];                 // a decoded JWT part
static int64_t s_wclk_epoch, s_wclk_ms;  // the clock of the worker: the Date of the last answer
static volatile int s_ivl_min = 5;       // the time between two rounds (the panel)

// the hand-over of the logins to the app task, which writes the file (a task with its stack in PSRAM must not
// write the flash: behave.md)
static char s_save_buf[2 * (AT_MAX + RT_MAX) + 1024];
static volatile int s_save_len;
static volatile bool s_save_ready;
static volatile bool s_tok_busy;  // a token exchange or a renewal runs (leave() waits for its save)
static volatile bool s_quit;

static int64_t w_epoch(void)
{
    if (s_wclk_ms) {
        return s_wclk_epoch + (now_ms() - s_wclk_ms) / 1000;
    }
    const time_t t = time(NULL);
    return t > 1700000000 ? (int64_t)t : 0;
}

static bool ieq(const char *a, const char *b)
{
    for (; *a && *b; a++, b++) {
        char x = *a, y = *b;
        if (x >= 'A' && x <= 'Z') {
            x += 32;
        }
        if (y >= 'A' && y <= 'Z') {
            y += 32;
        }
        if (x != y) {
            return false;
        }
    }
    return !*a && !*b;
}

// ---------------------------------------------------------------- HTTPS

// The root whose subject name is this issuer name (DER, the bytes of the certificate), -1 = none. (The CA
// callback: only that root is parsed. A list of all roots in cert_pem is parsed at each connection into
// blocks of internal RAM, and on the board the internal RAM ran out: mbedtls_ssl_setup -0x008D,
// PSA_ERROR_INSUFFICIENT_MEMORY.)
static int root_for_issuer(const uint8_t *name, size_t n)
{
    for (int i = 0; i < AL_NROOTS; i++) {
        if (AL_ROOTS[i].subj_len == n && !memcmp(AL_ROOTS[i].der + AL_ROOTS[i].subj_off, name, n)) {
            return i;
        }
    }
    return -1;
}

#ifdef ESP_PLATFORM
// The trusted CA of a certificate of the server (mbedtls asks for each one, from the server certificate up):
// the root of the list with its issuer as subject, parsed in place (the DER stays in the app), else none
// (mbedtls then looks at the next certificate of the chain). mbedtls frees the candidate
// (mbedtls_x509_crt_free, mbedtls_free): so mbedtls_calloc, not the calloc of the app (the system would free
// it a second time when the app closes).
static int al_ca_cb(void *ctx, mbedtls_x509_crt const *child, mbedtls_x509_crt **cand)
{
    (void)ctx;
    *cand = NULL;
    const int i = root_for_issuer(child->issuer_raw.p, child->issuer_raw.len);
    if (i < 0) {
        return 0;
    }
    mbedtls_x509_crt *c = mbedtls_calloc(1, sizeof *c);
    if (!c) {
        return MBEDTLS_ERR_X509_ALLOC_FAILED;
    }
    mbedtls_x509_crt_init(c);
    if (mbedtls_x509_crt_parse_der_nocopy(c, AL_ROOTS[i].der, AL_ROOTS[i].len) != 0) {
        mbedtls_x509_crt_free(c);
        mbedtls_free(c);
        return 0;
    }
    *cand = c;
    return 0;
}

// (esp_http_client calls it with the TLS config, as it calls esp_crt_bundle_attach; esp_tls sets
// VERIFY_REQUIRED)
static esp_err_t al_attach(void *conf)
{
    mbedtls_ssl_conf_ca_cb((mbedtls_ssl_config *)conf, al_ca_cb, NULL);
    return ESP_OK;
}

static esp_err_t al_evt(esp_http_client_event_t *e)
{
    al_resp_t *r = e->user_data;
    if (e->event_id == HTTP_EVENT_ON_HEADER && e->header_key && e->header_value) {
        if (ieq(e->header_key, "Date")) {
            r->date = http_date(e->header_value);
        } else if (ieq(e->header_key, "Retry-After")) {
            r->retry_after = atoi(e->header_value);
        }
    } else if (e->event_id == HTTP_EVENT_ON_DATA && e->data_len > 0) {
        int n = e->data_len;
        if (r->len + n > r->cap - 1) {
            n = r->cap - 1 - r->len;
        }
        if (n > 0) {
            memcpy(r->body + r->len, e->data, (size_t)n);
            r->len += n;
            r->body[r->len] = 0;
        }
    }
    return ESP_OK;
}

// One HTTPS call (in the worker task: it blocks up to 15 s). bearer: the access token (NULL: none); hk/hv:
// one more header; body (a POST): its type ctype.
static int al_http(bool post, const char *url, const char *ctype, const char *body, const char *bearer, const char *hk,
                   const char *hv, al_resp_t *r)
{
    r->status = -1;
    r->len = 0;
    r->body[0] = 0;
    r->date = 0;
    r->retry_after = 0;
    esp_http_client_config_t c = {
            .url = url,
            .method = post ? HTTP_METHOD_POST : HTTP_METHOD_GET,
            .crt_bundle_attach = al_attach,  // (the roots of the app: the bundle of the firmware is not in the ABI)
            .timeout_ms = 15000,
            .buffer_size = 4096,     // (the headers of Cloudflare are long)
            .buffer_size_tx = 4096,  // (the header Authorization of ChatGPT: about 2 KB)
            .disable_auto_redirect = true,
            .event_handler = al_evt,
            .user_data = r,
    };
    esp_http_client_handle_t h = esp_http_client_init(&c);
    if (!h) {
        return -1;
    }
    esp_http_client_set_header(h, "User-Agent", AL_UA);
    esp_http_client_set_header(h, "Accept", "application/json");
    if (bearer) {
        static char ab[AT_MAX + 16];
        snprintf(ab, sizeof ab, "Bearer %s", bearer);
        esp_http_client_set_header(h, "Authorization", ab);
    }
    if (hk) {
        esp_http_client_set_header(h, hk, hv);
    }
    if (body) {
        esp_http_client_set_header(h, "Content-Type", ctype);
        esp_http_client_set_post_field(h, body, (int)strlen(body));
    }
    if (esp_http_client_perform(h) == ESP_OK) {
        r->status = esp_http_client_get_status_code(h);
    }
    esp_http_client_cleanup(h);
    if (r->date) {
        s_wclk_epoch = r->date;
        s_wclk_ms = now_ms();
    }
    return r->status;
}
#else
// the PC (the host test): a function of the test answers in place of the servers (NULL: no network)
static int (*al_http_hook)(bool post, const char *url, const char *ctype, const char *body, const char *bearer,
                           const char *hk, const char *hv, al_resp_t *r);
static int al_http(bool post, const char *url, const char *ctype, const char *body, const char *bearer, const char *hk,
                   const char *hv, al_resp_t *r)
{
    r->status = -1;
    r->len = 0;
    r->body[0] = 0;
    r->date = 0;
    r->retry_after = 0;
    if (al_http_hook) {
        r->status = al_http_hook(post, url, ctype, body, bearer, hk, hv, r);
    }
    r->len = (int)strlen(r->body);
    if (r->date) {
        s_wclk_epoch = r->date;
        s_wclk_ms = now_ms();
    }
    return r->status;
}
#endif

// ---------------------------------------------------------------- the file of the logins

static int acct_text(char *out, int cap)
{
    int o = snprintf(out, (size_t)cap, "AILIM-ACCT 1\n");
    for (int i = 0; i < AC_N && o < cap; i++) {
        const al_acct_t *a = &s_ac[i];
        const char p = i == AC_CLAUDE ? 'c' : 'o';
        o += snprintf(out + o, (size_t)(cap - o),
                      "%c.at=%s\n%c.rt=%s\n%c.acct=%s\n%c.plan=%s\n%c.ren=%lld\n%c.exp=%lld\n"
                      "%c.plat=%lld\n%c.pkv=%s\n%c.pks=%s\n%c.rej=%d\n",
                      p, a->at, p, a->rt, p, a->acct, p, a->plan, p, (long long)a->renewed, p, (long long)a->expires, p,
                      (long long)a->plan_at, p, a->pkv, p, a->pks, p, a->rejected);
    }
    return o < cap ? o : -1;
}

static int64_t dec64(const char *s)
{
    int64_t v = 0;
    bool neg = *s == '-';
    if (neg) {
        s++;
    }
    while (*s >= '0' && *s <= '9') {
        v = v * 10 + (*s++ - '0');
    }
    return neg ? -v : v;
}

// the text of the file into s_ac (it changes txt)
static void acct_parse(char *txt)
{
    memset(s_ac, 0, sizeof s_ac);
    if (strncmp(txt, "AILIM-ACCT 1\n", 13)) {
        return;
    }
    for (char *line = txt; line && *line;) {
        char *nl = strchr(line, '\n');
        if (nl) {
            *nl = 0;
        }
        char *eq = strchr(line, '=');
        if (eq && (line[0] == 'c' || line[0] == 'o') && line[1] == '.') {
            al_acct_t *a = &s_ac[line[0] == 'c' ? AC_CLAUDE : AC_OPENAI];
            *eq = 0;
            const char *k = line + 2, *v = eq + 1;
#define AL_STR(name, field) else if (!strcmp(k, name)) snprintf(a->field, sizeof a->field, "%s", v)
            if (0) {
            }
            AL_STR("at", at);
            AL_STR("rt", rt);
            AL_STR("acct", acct);
            AL_STR("plan", plan);
            AL_STR("pkv", pkv);
            AL_STR("pks", pks);
            else if (!strcmp(k, "ren")) a->renewed = dec64(v);
            else if (!strcmp(k, "exp")) a->expires = dec64(v);
            else if (!strcmp(k, "plat")) a->plan_at = dec64(v);
            else if (!strcmp(k, "rej")) a->rejected = (int)dec64(v);
#undef AL_STR
        }
        line = nl ? nl + 1 : NULL;
    }
}

// (the app task) the file: first a new file, then it takes the place of the old one. A refresh token that the
// server turned is the only key to the login: a save that fails stays in s_save_buf and goes again.
static bool acct_write(const char *txt, int n)
{
    int vault = device_guard_accounts_write(txt, (size_t)n);
    if (vault != -2) {
        return vault == 1;
    }
    if (!storage_ok() || !storage_write(ACCT_NEW, txt, (size_t)n)) {
        return false;
    }
    remove(ACCT_FILE);
    return rename(ACCT_NEW, ACCT_FILE) == 0;
}

static void acct_load(void)
{
    static char txt[sizeof s_save_buf];
    size_t n = 0;
    int vault = device_guard_accounts_read(txt, sizeof txt - 1);
    if (vault != -2) {
        if (vault > 0) {
            txt[vault] = 0;
            acct_parse(txt);
            memset(txt, 0, sizeof txt);
        } else {
            memset(s_ac, 0, sizeof s_ac);
        }
        return;
    }
    if (!(storage_read(ACCT_FILE, txt, sizeof txt - 1, &n) && n) &&
        !(storage_read(ACCT_NEW, txt, sizeof txt - 1, &n) && n)) {
        memset(s_ac, 0, sizeof s_ac);
        return;
    }
    txt[n] = 0;
    acct_parse(txt);
}

static volatile bool s_save_again;  // the logins changed while the app task still had the last text

// (the worker) the logins changed: give their text to the app task. The buffer changes only while the app
// task does not hold it (s_save_ready false); else the next step of the worker gives the newest text (s_ac
// always holds it).
static void queue_save(void)
{
    if (s_save_ready) {
        s_save_again = true;
        return;
    }
    const int n = acct_text(s_save_buf, sizeof s_save_buf);
    if (n <= 0) {
        return;
    }
    s_save_len = n;
    __sync_synchronize();
    s_save_ready = true;
}

// ---------------------------------------------------------------- PKCE and the login links

static void rand_bytes(uint8_t *b, int n)
{
#ifdef ESP_PLATFORM
    esp_fill_random(b, (size_t)n);
#else
    for (int i = 0; i < n; i++) {
        b[i] = (uint8_t)rand();
    }
#endif
}

static void pkce_new(al_acct_t *a)
{
    uint8_t r[32];
    rand_bytes(r, 32);
    b64_enc(r, 32, a->pkv, sizeof a->pkv, true);  // (43 characters: RFC 7636)
    rand_bytes(r, 24);
    b64_enc(r, 24, a->pks, sizeof a->pks, true);
}

static void pkce_challenge(const char *verifier, char *out, int cap)
{
    uint8_t d[32];
    sha256(verifier, strlen(verifier), d);
    b64_enc(d, 32, out, cap, true);
}

// a new login of the account: its link into out
static bool auth_link(int ac, char *out, int cap)
{
    al_acct_t *a = &s_ac[ac];
    pkce_new(a);
    char ch[48], red[96], sc[96];
    pkce_challenge(a->pkv, ch, sizeof ch);
    int n;
    if (ac == AC_CLAUDE) {
        url_enc(C_REDIRECT, red, sizeof red);
        url_enc(C_SCOPES, sc, sizeof sc);
        n = snprintf(out, (size_t)cap,
                     C_AUTHORIZE "?code=true&client_id=" C_CLIENT "&response_type=code&redirect_uri=%s"
                                 "&scope=%s&code_challenge=%s&code_challenge_method=S256&state=%s",
                     red, sc, ch, a->pks);
    } else {
        url_enc(O_REDIRECT, red, sizeof red);
        url_enc(O_SCOPES, sc, sizeof sc);
        n = snprintf(out, (size_t)cap,
                     O_AUTHORIZE "?response_type=code&client_id=" O_CLIENT "&redirect_uri=%s&scope=%s"
                                 "&code_challenge=%s&code_challenge_method=S256&id_token_add_organizations=true"
                                 "&codex_cli_simplified_flow=true&state=%s&originator=codex_cli_rs",
                     red, sc, ch, a->pks);
    }
    queue_save();  // (the verifier stays when the app closes during the login)
    return n > 0 && n < cap;
}

// ---------------------------------------------------------------- the tokens

// the payload of a JWT into s_jwt (a JSON text); false: not a JWT
static bool jwt_payload(const char *jwt)
{
    const char *a = strchr(jwt, '.');
    const char *b = a ? strchr(a + 1, '.') : NULL;
    if (!b) {
        return false;
    }
    const int n = b64_dec(a + 1, (int)(b - a - 1), (uint8_t *)s_jwt, sizeof s_jwt - 1);
    if (n <= 0) {
        return false;
    }
    s_jwt[n] = 0;
    return true;
}

static void plan_name(const char *raw, char *out, int cap)
{
    // "claude_pro" -> PRO, "plus" -> PLUS, "default_claude_max_20x" -> MAX 20X
    const char *p = raw;
    if (!strncmp(p, "claude_", 7)) {
        p += 7;
    }
    int o = 0;
    for (; *p && o < cap - 1; p++) {
        out[o++] = *p == '_' ? ' ' : (*p >= 'a' && *p <= 'z' ? (char)(*p - 32) : *p);
    }
    out[o] = 0;
}

// An answer of the token endpoint: keep the tokens. The rules: a missing refresh token keeps the old one
// (Claude can keep it); ChatGPT: the account id and the plan from the claims of the tokens.
static bool take_tokens(int ac, const char *js, int64_t now)
{
    al_acct_t *a = &s_ac[ac];
    static char at[AT_MAX];
    if (!j_str(j_get(js, "access_token"), at, sizeof at) || !at[0]) {
        return false;
    }
    snprintf(a->at, sizeof a->at, "%s", at);
    char rt[RT_MAX];
    if (j_str(j_get(js, "refresh_token"), rt, sizeof rt) && rt[0]) {
        snprintf(a->rt, sizeof a->rt, "%s", rt);
    }
    const int64_t ei = j_i64(j_get(js, "expires_in"), 0);
    a->expires = now && ei > 0 ? now + ei : 0;
    a->renewed = now;
    a->rejected = 0;
    if (ac == AC_OPENAI) {
        // the claims of OpenAI: {"https://api.openai.com/auth": {"chatgpt_account_id": ...,
        // "chatgpt_plan_type": ...}}
        static char idt[AT_MAX];
        const bool has_id = j_str(j_get(js, "id_token"), idt, sizeof idt);
        for (int k = 0; k < 2; k++) {
            if (!jwt_payload(k == 0 ? a->at : (has_id ? idt : ""))) {
                continue;
            }
            const char *auth = j_get(s_jwt, "https://api.openai.com/auth");
            char v[64];
            if (j_str(j_get(auth, "chatgpt_account_id"), v, sizeof v) && v[0]) {
                snprintf(a->acct, sizeof a->acct, "%s", v);
            }
            if (j_str(j_get(auth, "chatgpt_plan_type"), v, sizeof v) && v[0]) {
                plan_name(v, a->plan, sizeof a->plan);
            }
            const int64_t exp = j_i64(j_get(s_jwt, "exp"), 0);
            if (k == 0 && exp) {
                a->expires = exp;
            }
        }
    }
    return true;
}

// the reason of a refused answer ("invalid_grant", the message of an error object)
static void err_text(const char *js, int status, char *out, int cap)
{
    char e[64] = "";
    const char *v = j_get(js, "error");
    if (!j_str(v, e, sizeof e)) {
        j_str(j_get(v, "message"), e, sizeof e);
    }
    if (!e[0]) {
        j_str(j_get(js, "detail"), e, sizeof e);
    }
    if (status < 0) {
        snprintf(out, (size_t)cap, "NO ANSWER (THE NETWORK?)");
    } else {
        snprintf(out, (size_t)cap, "HTTP %d%s%.60s", status, e[0] ? ": " : "", e);
    }
}

// The paste of the user after the login (Claude: "CODE#STATE" or the address of the page; ChatGPT: the
// address of localhost:1455 or the code). The exchange for the tokens. msg: the result for the page.
static bool auth_finish(int ac, char *paste, char *msg, int mcap)
{
    al_acct_t *a = &s_ac[ac];
    trim(paste);
    if (!a->pkv[0]) {
        snprintf(msg, (size_t)mcap, "No login runs: get a new login link first.");
        return false;
    }
    static char code[1024];
    char state[96] = "", e[96] = "";
    if (query_get(paste, "error", e, sizeof e)) {
        snprintf(msg, (size_t)mcap, "The login gave an error: %s", e);
        return false;
    }
    if (strstr(paste, "code=")) {
        query_get(paste, "code", code, sizeof code);
        query_get(paste, "state", state, sizeof state);
    } else {
        snprintf(code, sizeof code, "%s", paste);
        char *h = strchr(code, '#');
        if (h) {
            *h = 0;
            snprintf(state, sizeof state, "%s", h + 1);
        }
    }
    trim(code);
    if (!code[0] || strchr(code, ' ')) {
        snprintf(msg, (size_t)mcap, "That is not a code. Paste the code (Claude) or the whole address (ChatGPT).");
        return false;
    }
    if (state[0] && strcmp(state, a->pks)) {
        snprintf(msg, (size_t)mcap, "This code is from another login link. Get a new link and sign in again.");
        return false;
    }
    s_tok_busy = true;
    __sync_synchronize();
    if (s_quit) {
        s_tok_busy = false;
        return false;
    }
    int st;
    if (ac == AC_CLAUDE) {
        static char c[sizeof code * 2], v[96], s[96];  // (static: the worker stack also holds a TLS handshake)
        j_esc(code, c, sizeof c);
        j_esc(a->pkv, v, sizeof v);
        j_esc(a->pks, s, sizeof s);
        snprintf(s_req_body, sizeof s_req_body,
                 "{\"grant_type\":\"authorization_code\",\"code\":\"%s\",\"redirect_uri\":\"" C_REDIRECT
                 "\",\"client_id\":\"" C_CLIENT "\",\"code_verifier\":\"%s\",\"state\":\"%s\"}",
                 c, v, s);
        st = al_http(true, C_TOKEN, "application/json", s_req_body, NULL, NULL, NULL, &s_r);
    } else {
        static char c[sizeof code * 3], r[96], v[160];
        url_enc(code, c, sizeof c);
        url_enc(O_REDIRECT, r, sizeof r);
        url_enc(a->pkv, v, sizeof v);
        snprintf(s_req_body, sizeof s_req_body,
                 "grant_type=authorization_code&code=%s&redirect_uri=%s&client_id=" O_CLIENT "&code_verifier=%s", c, r,
                 v);
        st = al_http(true, O_TOKEN, "application/x-www-form-urlencoded", s_req_body, NULL, NULL, NULL, &s_r);
    }
    bool ok = st == 200 && take_tokens(ac, s_r.body, w_epoch());
    if (ok) {
        a->pkv[0] = a->pks[0] = 0;  // (a code works one time)
        if (ac == AC_CLAUDE) {
            a->plan[0] = 0, a->plan_at = 0;  // (the next round reads the plan)
        }
        s_run[ac].renew_ms = now_ms();
        snprintf(msg, (size_t)mcap, "Connected.");
    } else {
        char why[96];
        err_text(s_r.body, st, why, sizeof why);
        snprintf(msg, (size_t)mcap, "The exchange failed (%s). Get a new link and try again.", why);
    }
    queue_save();
    s_tok_busy = false;
    return ok;
}

// The renewal of the access token: 1 = good, 0 = not now (a fault of the network, or one try a minute), -1 =
// the server refused the refresh token (sign in again).
static int renew(int ac)
{
    al_acct_t *a = &s_ac[ac];
    al_run_t *u = &s_run[ac];
    if (!a->rt[0]) {
        return -1;
    }
    if (a->rejected) {
        return -1;
    }
    if (u->renew_ms && now_ms() - u->renew_ms < 60000) {
        return 0;
    }
    s_tok_busy = true;
    __sync_synchronize();
    if (s_quit) {  // (no new turn of the token while the app closes)
        s_tok_busy = false;
        return 0;
    }
    u->renew_ms = now_ms();
    static char rt[RT_MAX * 2];
    j_esc(a->rt, rt, sizeof rt);
    int st;
    if (ac == AC_CLAUDE) {
        snprintf(s_req_body, sizeof s_req_body,
                 "{\"grant_type\":\"refresh_token\",\"refresh_token\":\"%s\",\"client_id\":\"" C_CLIENT
                 "\",\"scope\":\"" C_SCOPES "\"}",
                 rt);
        st = al_http(true, C_TOKEN, "application/json", s_req_body, NULL, NULL, NULL, &s_r);
    } else {
        snprintf(s_req_body, sizeof s_req_body,
                 "{\"client_id\":\"" O_CLIENT "\",\"grant_type\":\"refresh_token\","
                 "\"refresh_token\":\"%s\",\"scope\":\"openid profile email\"}",
                 rt);
        st = al_http(true, O_TOKEN, "application/json", s_req_body, NULL, NULL, NULL, &s_r);
    }
    int res = 0;
    if (st == 200 && take_tokens(ac, s_r.body, w_epoch())) {
        res = 1;
        queue_save();
    } else if (st >= 400 && st < 500 && st != 408 && st != 429) {
        // the server threw the refresh token away: no wait makes it work
        a->rejected = 1;
        err_text(s_r.body, st, u->src.note[0], sizeof u->src.note[0]);
        queue_save();
        res = -1;
    }
    s_tok_busy = false;
    return res;
}

// ---------------------------------------------------------------- the usage

static void add_meter(al_src_t *s, const char *label, double pct, int64_t resets, int win)
{
    if (s->n >= AL_MET) {
        return;
    }
    al_meter_t *m = &s->m[s->n++];
    memset(m, 0, sizeof *m);
    snprintf(m->label, sizeof m->label, "%s", label);
    m->pct = pct < 0 ? 0 : pct > 999 ? 999 : (int)(pct + 0.5);  // (no cast of a value out of range)
    m->resets = resets > 0 && resets < 2147483647LL ? (int32_t)resets : 0;
    m->win = win;
    snprintf(m->day, sizeof m->day, "-");
    snprintf(m->hm, sizeof m->hm, "-");
}

static void add_note(al_src_t *s, const char *t)
{
    if (s->nn < AL_NOTE) {
        snprintf(s->note[s->nn++], sizeof s->note[0], "%s", t);
    }
}

static void upper_cut(const char *in, char *out, int cap)
{
    int o = 0;
    for (; *in && o < cap - 1; in++) {
        out[o++] = *in >= 'a' && *in <= 'z' ? (char)(*in - 32) : (*in >= 32 && *in < 127 ? *in : ' ');
    }
    out[o] = 0;
}

// /api/oauth/usage of Claude. The newer "limits" list (kind session / weekly_all / weekly_scoped with its
// model), else the windows five_hour, seven_day, seven_day_opus, seven_day_sonnet ({"utilization": %,
// "resets_at": ISO or null}).
static int parse_claude(const char *js, al_src_t *s)
{
    s->n = s->nn = 0;
    const char *lim = j_get(js, "limits");
    for (int i = 0; lim && i < 12; i++) {
        const char *it = j_at(lim, i);
        if (!it) {
            break;
        }
        char kind[32] = "", lab[24], nm[32] = "";
        double pct = 0;
        if (!j_str(j_get(it, "kind"), kind, sizeof kind) || !j_num(j_get(it, "percent"), &pct)) {
            continue;
        }
        const int64_t r = iso_epoch(j_get(it, "resets_at"));
        if (!strcmp(kind, "session")) {
            add_meter(s, "5 HOURS", pct, r, 300);
        } else if (!strcmp(kind, "weekly_all")) {
            add_meter(s, "WEEK", pct, r, 10080);
        } else if (!strcmp(kind, "weekly_scoped")) {
            j_str(j_path(it, "scope.model.display_name"), nm, sizeof nm);
            char u[16];
            upper_cut(nm[0] ? nm : "MODEL", u, 11);
            snprintf(lab, sizeof lab, "WEEK %s", u);
            add_meter(s, lab, pct, r, 10080);
        }
    }
    if (!s->n) {
        static const char *const K[] = {"five_hour", "seven_day", "seven_day_opus", "seven_day_sonnet"};
        static const char *const L[] = {"5 HOURS", "WEEK", "WEEK OPUS", "WEEK SONNET"};
        for (int i = 0; i < 4; i++) {
            const char *w = j_get(js, K[i]);
            double pct;
            if (w && !j_null(w) && j_num(j_get(w, "utilization"), &pct)) {
                add_meter(s, L[i], pct, iso_epoch(j_get(w, "resets_at")), i ? 10080 : 300);
            }
        }
    }
    const char *ex = j_get(js, "extra_usage");
    double lim_c, used_c = 0, pct = 0;
    if (j_true(j_get(ex, "is_enabled")) && j_num(j_get(ex, "monthly_limit"), &lim_c) && lim_c > 0) {
        double dp = 0;
        j_num(j_get(ex, "decimal_places"), &dp);
        j_num(j_get(ex, "used_credits"), &used_c);
        j_num(j_get(ex, "utilization"), &pct);
        double div = 1;
        for (int i = 0; i < dp && i < 6; i++) {
            div *= 10;
        }
        add_meter(s, "EXTRA USAGE", pct, 0, 0);
        const double u = used_c / div, l = lim_c / div;
        char t[40];
        snprintf(t, sizeof t, "EXTRA $%d OF $%d", u < 0 || u > 1e8 ? 0 : (int)(u + 0.5), l > 1e8 ? 0 : (int)(l + 0.5));
        add_note(s, t);
    }
    return s->n;
}

// /backend-api/wham/usage of ChatGPT: {"plan_type", "rate_limit": {"limit_reached", "primary_window",
// "secondary_window": {"used_percent", "limit_window_seconds", "reset_after_seconds", "reset_at"}},
// "credits"}
static int parse_openai(const char *js, int64_t now, al_src_t *s, char *plan, int pcap)
{
    s->n = s->nn = 0;
    char p[24];
    if (j_str(j_get(js, "plan_type"), p, sizeof p) && p[0]) {
        plan_name(p, plan, pcap);
    }
    const char *rl = j_get(js, "rate_limit");
    static const char *const W[] = {"primary_window", "secondary_window"};
    for (int i = 0; i < 2; i++) {
        const char *w = j_get(rl, W[i]);
        double used;
        if (!w || j_null(w) || !j_num(j_get(w, "used_percent"), &used)) {
            continue;
        }
        const int64_t lws = j_i64(j_get(w, "limit_window_seconds"), 0),
                      ras = j_i64(j_get(w, "reset_after_seconds"), -1);
        int64_t r = j_i64(j_get(w, "reset_at"), 0);
        if (!r && ras >= 0 && now) {
            r = now + ras;
        }
        if (used < 0.5 && lws && ras >= lws - 120) {
            r = 0;  // (a window that nobody used: "a whole window from now")
        }
        const int win = (int)(lws / 60);
        char lab[16];
        if (win == 300) {
            snprintf(lab, sizeof lab, "5 HOURS");
        } else if (win == 10080) {
            snprintf(lab, sizeof lab, "WEEK");
        } else if (win && win % 1440 == 0) {
            snprintf(lab, sizeof lab, "%d DAYS", win / 1440);
        } else {
            snprintf(lab, sizeof lab, "%d HOURS", win / 60);
        }
        add_meter(s, lab, used, r, win);
    }
    if (j_true(j_get(rl, "limit_reached"))) {
        add_note(s, "LIMIT REACHED");
    }
    const char *cr = j_get(js, "credits");
    char bal[24] = "";
    j_str(j_get(cr, "balance"), bal, sizeof bal);
    if (j_true(j_get(cr, "unlimited"))) {
        add_note(s, "UNLIMITED CREDITS");
    } else if (j_true(j_get(cr, "has_credits")) && bal[0] && strcmp(bal, "0")) {
        char t[40];
        snprintf(t, sizeof t, "CREDITS %s", bal);
        add_note(s, t);
    }
    return s->n;
}

// the plan of Claude (/api/oauth/profile: organization.organization_type and rate_limit_tier)
static void claude_plan(void)
{
    al_acct_t *a = &s_ac[AC_CLAUDE];
    if (al_http(false, C_PROFILE, NULL, NULL, a->at, "anthropic-beta", C_BETA, &s_r) != 200) {
        return;
    }
    char t[40] = "", tier[48] = "";
    const char *org = j_get(s_r.body, "organization");
    if (!j_str(j_get(org, "organization_type"), t, sizeof t) || !t[0]) {
        return;
    }
    j_str(j_get(org, "rate_limit_tier"), tier, sizeof tier);
    char pl[11];  // (with " 20X": 14 characters at most)
    plan_name(t, pl, sizeof pl);
    snprintf(a->plan, sizeof a->plan, "%s%s", pl, strstr(tier, "_20x") ? " 20X" : strstr(tier, "_5x") ? " 5X" : "");
    a->plan_at = w_epoch();
    queue_save();
}
