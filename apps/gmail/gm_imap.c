// GMAIL: the IMAP client (gm_imap.h): the session, the list of the Primary mails, the text of a mail; the decoders of
// the mail format (MIME, base64, quoted-printable, RFC 2047 words, the Hebrew and Latin character sets, HTML to text).
#include "gm_imap.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "esp_heap_caps.h"
#include "tfn/watch.h"
#ifdef ESP_PLATFORM
#include "esp_log.h"
#define GM_LOG(...) ESP_LOGI("gmail", __VA_ARGS__)
#else
#define GM_LOG(...)                                                                                                    \
    do {                                                                                                               \
    } while (0)
#endif
#include "tfnet/tfnet.h"
#include "gm_roots.inc"  // (only the Google roots: imap.gmail.com; the TLS link of tfnet takes them)

#define BUF_MAX    (80 * 1024)  // one answer of the server (a mail of 48 KB and its frame)
#define BODY_PART  48000        // the first bytes of a mail that the reader fetches
#define SEARCH_MAX 400          // the UIDs of a search that the client keeps (the newest)

struct gm_s {
    tn_conn_t *c;
    int tag;
    char *buf;  // the answer now (PSRAM)
    int len;
    char *rb;  // the bytes that came and are not used yet
    int rlen, rpos;
    volatile bool *cancel;  // (the app leaves: a read stops within 0.5 s)
};

// a case-insensitive search (strcasestr is not in the C library of every build)
static const char *ci_str(const char *h, const char *n)
{
    size_t l = strlen(n);
    for (; *h; h++) {
        if (!strncasecmp(h, n, l)) {
            return h;
        }
    }
    return NULL;
}

// a number (strtoul is not in the ABI of the app files)
static unsigned long u32(const char *s, char **end)
{
    unsigned long v = 0;
    while (*s == ' ') {
        s++;
    }
    const char *b = s;
    while (*s >= '0' && *s <= '9') {
        v = v * 10 + (unsigned long)(*s++ - '0');
    }
    if (end) {
        *end = (char *)(s == b ? b : s);
    }
    return v;
}

// ---------------------------------------------------------------- the character sets
enum {
    CS_UTF8,
    CS_LATIN,
    CS_HEBREW
};
static int cs_kind(const char *cs)
{
    if (!cs || !*cs) {
        return CS_UTF8;
    }
    if (ci_str(cs, "8859-8") || ci_str(cs, "1255") || ci_str(cs, "hebrew")) {
        return CS_HEBREW;
    }
    if (ci_str(cs, "8859-1") || ci_str(cs, "1252") || ci_str(cs, "latin") || ci_str(cs, "8859-15")) {
        return CS_LATIN;
    }
    return CS_UTF8;  // (utf-8, us-ascii and the rest: as they are)
}

static int put_cp(char *o, int k, int omax, uint32_t cp)
{
    if (cp < 0x80) {
        if (k < omax - 1) {
            o[k++] = (char)cp;
        }
    } else if (cp < 0x800) {
        if (k < omax - 2) {
            o[k++] = (char)(0xC0 | cp >> 6);
            o[k++] = (char)(0x80 | (cp & 63));
        }
    } else if (cp < 0x10000) {
        if (k < omax - 3) {
            o[k++] = (char)(0xE0 | cp >> 12);
            o[k++] = (char)(0x80 | ((cp >> 6) & 63));
            o[k++] = (char)(0x80 | (cp & 63));
        }
    } else if (k < omax - 4) {
        o[k++] = (char)(0xF0 | cp >> 18);
        o[k++] = (char)(0x80 | ((cp >> 12) & 63));
        o[k++] = (char)(0x80 | ((cp >> 6) & 63));
        o[k++] = (char)(0x80 | (cp & 63));
    }
    return k;
}

// bytes of a character set to UTF-8 (appended at k); returns the new k
static int to_utf8(const uint8_t *in, int n, int kind, char *o, int k, int omax)
{
    for (int i = 0; i < n; i++) {
        uint8_t b = in[i];
        if (b < 0x80 || kind == CS_UTF8) {
            if (k < omax - 1) {
                o[k++] = (char)b;
            }
        } else if (kind == CS_HEBREW) {
            if (b >= 0xE0 && b <= 0xFA) {
                k = put_cp(o, k, omax, 0x05D0 + (b - 0xE0));  // the letters
            } else if (b >= 0xC0 && b <= 0xD2) {
                k = put_cp(o, k, omax, 0x05B0 + (b - 0xC0));  // the vowel marks (1255)
            } else if (b == 0xA0) {
                k = put_cp(o, k, omax, ' ');
            } else {
                k = put_cp(o, k, omax, b >= 0xA1 && b <= 0xBF ? b : '?');
            }
        } else {
            k = put_cp(o, k, omax, b >= 0x80 && b < 0xA0 ? '\'' : b);  // (Latin-1; 1252 marks)
        }
    }
    o[k] = 0;
    return k;
}

// ---------------------------------------------------------------- base64 and quoted-printable
static int b64v(int c)
{
    if (c >= 'A' && c <= 'Z') {
        return c - 'A';
    }
    if (c >= 'a' && c <= 'z') {
        return c - 'a' + 26;
    }
    if (c >= '0' && c <= '9') {
        return c - '0' + 52;
    }
    if (c == '+' || c == '-') {
        return 62;
    }
    if (c == '/' || c == '_') {
        return 63;
    }
    return -1;
}
static int b64_dec(const char *in, int n, uint8_t *out, int omax)
{
    uint32_t acc = 0;
    int bits = 0, k = 0;
    for (int i = 0; i < n && k < omax; i++) {
        int v = b64v((uint8_t)in[i]);
        if (v < 0) {
            continue;
        }
        acc = acc << 6 | (uint32_t)v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            out[k++] = (uint8_t)(acc >> bits);
        }
    }
    return k;
}
static int hexv(int c)
{
    return c >= '0' && c <= '9' ? c - '0' : (c | 32) >= 'a' && (c | 32) <= 'f' ? (c | 32) - 'a' + 10 : -1;
}
static int qp_dec(const char *in, int n, uint8_t *out, int omax, bool header)
{
    int k = 0;
    for (int i = 0; i < n && k < omax; i++) {
        char c = in[i];
        if (c == '=' && i + 2 < n && hexv(in[i + 1]) >= 0 && hexv(in[i + 2]) >= 0) {
            out[k++] = (uint8_t)(hexv(in[i + 1]) * 16 + hexv(in[i + 2]));
            i += 2;
        } else if (c == '=' && i + 1 < n && (in[i + 1] == '\r' || in[i + 1] == '\n')) {  // a soft line break
            i += in[i + 1] == '\r' && i + 2 < n && in[i + 2] == '\n' ? 2 : 1;
        } else {
            out[k++] = (uint8_t)(header && c == '_' ? ' ' : c);
        }
    }
    return k;
}

// ---------------------------------------------------------------- a header: RFC 2047 words (=?charset?B|Q?text?=)
void gm_decode_header(const char *in, char *out, int omax)
{
    int k = 0;
    bool last_word = false;
    uint8_t tmp[300];
    out[0] = 0;
    for (const char *p = in; *p && k < omax - 1;) {
        if (p[0] == '=' && p[1] == '?') {
            const char *q1 = strchr(p + 2, '?');
            const char *q2 = q1 ? strchr(q1 + 1, '?') : NULL;
            const char *end = q2 ? strstr(q2 + 1, "?=") : NULL;
            if (q1 && q2 && end && q2 == q1 + 2) {
                char cs[24];
                snprintf(cs, sizeof cs, "%.*s", (int)(q1 - p - 2), p + 2);
                int n = (q1[1] | 32) == 'b' ? b64_dec(q2 + 1, (int)(end - q2 - 1), tmp, sizeof tmp)
                                            : qp_dec(q2 + 1, (int)(end - q2 - 1), tmp, sizeof tmp, true);
                k = to_utf8(tmp, n, cs_kind(cs), out, k, omax);
                p = end + 2;
                last_word = true;
                continue;
            }
        }
        if (last_word && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) {  // (the space between two words goes)
            const char *q = p;
            while (*q == ' ' || *q == '\t' || *q == '\r' || *q == '\n') {
                q++;
            }
            if (q[0] == '=' && q[1] == '?') {
                p = q;
                continue;
            }
        }
        last_word = false;
        uint8_t b = (uint8_t)*p++;
        if (b == ' ' || b == '\t' || b == '\r' || b == '\n') {  // (a fold or a run of spaces: one space)
            if (k > 0 && out[k - 1] != ' ') {
                out[k++] = ' ';
            }
            continue;
        }
        if (b < 0x80) {
            out[k++] = (char)b;
        } else {
            k = to_utf8(&b, 1, CS_UTF8, out, k, omax);
        }
    }
    while (k > 0 && out[k - 1] == ' ') {
        k--;
    }
    out[k] = 0;
}

// ---------------------------------------------------------------- HTML to text
static int entity(const char *s, int n, uint32_t *cp)
{
    static const struct {
        const char *n;
        uint32_t c;
    } E[] = {{"amp;", '&'},      {"lt;", '<'},       {"gt;", '>'},       {"quot;", '"'},      {"apos;", '\''},
             {"nbsp;", ' '},     {"#39;", '\''},     {"rsquo;", 0x2019}, {"lsquo;", 0x2018},  {"rdquo;", 0x201D},
             {"ldquo;", 0x201C}, {"ndash;", 0x2013}, {"mdash;", 0x2014}, {"hellip;", 0x2026}, {"copy;", 0xA9},
             {"zwnj;", 0},       {"shy;", 0}};
    if (n > 1 && s[1] == '#') {
        int i = 2, base = 10;
        if (i < n && (s[i] | 32) == 'x') {
            base = 16;
            i++;
        }
        uint32_t v = 0;
        int d = 0;
        while (i < n && i < 12 && (base == 10 ? isdigit((uint8_t)s[i]) : isxdigit((uint8_t)s[i]))) {
            v = v * (uint32_t)base + (uint32_t)(isdigit((uint8_t)s[i]) ? s[i] - '0' : (s[i] | 32) - 'a' + 10);
            i++;
            d++;
        }
        if (d && i < n && s[i] == ';') {
            *cp = v;
            return i + 1;
        }
        return 0;
    }
    for (size_t e = 0; e < sizeof E / sizeof E[0]; e++) {
        int l = (int)strlen(E[e].n);
        if (n > l && !strncasecmp(s + 1, E[e].n, l)) {
            *cp = E[e].c;
            return l + 1;
        }
    }
    return 0;
}

static bool tag_is(const char *t, const char *const *list)
{
    for (; *list; list++) {
        if (!strcmp(t, *list)) {
            return true;
        }
    }
    return false;
}

static int html_text(const char *in, int n, char *o, int k, int omax)
{
    static const char *const BLOCK[] = {"br", "p",  "div",   "tr",         "li", "h1", "h2",
                                        "h3", "h4", "table", "blockquote", "hr", NULL};
    static const char *const SKIP[] = {"style", "script", "head", "title", NULL};
    bool space = false;
    int nl = 2;
    for (int i = 0; i < n && k < omax - 8;) {
        char c = in[i];
        if (c == '<') {
            int j = i + 1;
            bool close = j < n && in[j] == '/';
            if (close) {
                j++;
            }
            char t[12];
            int tl = 0;
            while (j < n && tl < 11 && isalnum((uint8_t)in[j])) {
                t[tl++] = (char)tolower((uint8_t)in[j++]);
            }
            t[tl] = 0;
            if (!close && tag_is(t, SKIP)) {  // (all of it to its end tag)
                char end[16];
                snprintf(end, sizeof end, "</%s", t);
                const char *e = NULL;
                for (int m = j; m + (int)strlen(end) <= n; m++) {
                    if (!strncasecmp(in + m, end, strlen(end))) {
                        e = in + m;
                        break;
                    }
                }
                j = e ? (int)(e - in) : n;
            }
            while (j < n && in[j] != '>') {
                j++;
            }
            i = j + 1;
            if (tag_is(t, BLOCK) && nl < 2) {
                o[k++] = '\n';
                nl++;
                space = false;
            }
            continue;
        }
        if (c == '&') {
            uint32_t cp = 0;
            int l = entity(in + i, n - i, &cp);
            if (l) {
                i += l;
                if (cp == ' ' || cp == 0) {
                    space = cp == ' ' || space;
                    continue;
                }
                if (space && nl == 0) {
                    o[k++] = ' ';
                }
                space = false;
                k = put_cp(o, k, omax, cp);
                nl = 0;
                continue;
            }
        }
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            space = true;
            i++;
            continue;
        }
        if (space && nl == 0) {
            o[k++] = ' ';
        }
        space = false;
        o[k++] = c;
        nl = 0;
        i++;
    }
    o[k] = 0;
    return k;
}

// ---------------------------------------------------------------- MIME: the text of a mail
typedef struct {
    const char *body;
    int blen;
    int enc;  // 0 plain, 1 base64, 2 quoted-printable
    int cs;
    bool html;
} pick_t;

// the value of a header in the headers h (n bytes), the folded lines joined; "" = none
static void hval(const char *h, int n, const char *name, char *out, int omax)
{
    out[0] = 0;
    int nl = (int)strlen(name);
    for (int i = 0; i < n; i++) {
        if ((i == 0 || h[i - 1] == '\n') && i + nl < n && !strncasecmp(h + i, name, nl) && h[i + nl] == ':') {
            int k = 0;
            for (int j = i + nl + 1; j < n && k < omax - 1; j++) {
                if (h[j] == '\r') {
                    continue;
                }
                if (h[j] == '\n') {
                    if (j + 1 < n && (h[j + 1] == ' ' || h[j + 1] == '\t')) {
                        continue;
                    }
                    break;
                }
                if (k == 0 && (h[j] == ' ' || h[j] == '\t')) {
                    continue;
                }
                out[k++] = h[j] == '\t' ? ' ' : h[j];
            }
            out[k] = 0;
            return;
        }
    }
}

// a parameter of a header value: boundary=, charset= (with or without quotes)
static void hparam(const char *v, const char *name, char *out, int omax)
{
    out[0] = 0;
    const char *p = ci_str(v, name);
    while (p && p > v && p[-1] != ';' && p[-1] != ' ' && p[-1] != '\t') {
        p = ci_str(p + 1, name);
    }
    if (!p) {
        return;
    }
    p += strlen(name);
    while (*p == ' ') {
        p++;
    }
    if (*p != '=') {
        return;
    }
    p++;
    while (*p == ' ') {
        p++;
    }
    bool q = *p == '"';
    if (q) {
        p++;
    }
    int k = 0;
    while (*p && k < omax - 1 && (q ? *p != '"' : (*p != ';' && *p != ' '))) {
        out[k++] = *p++;
    }
    out[k] = 0;
}

static const char *find_bytes(const char *h, int n, const char *s)
{
    int l = (int)strlen(s);
    for (int i = 0; i + l <= n; i++) {
        if (!memcmp(h + i, s, l)) {
            return h + i;
        }
    }
    return NULL;
}

static void find_part(const char *p, int n, int depth, pick_t *best)
{
    const char *he = find_bytes(p, n, "\r\n\r\n");
    int skip = 4;
    if (!he) {
        he = find_bytes(p, n, "\n\n");
        skip = 2;
    }
    int hn = he ? (int)(he - p) : n;
    const char *b = he ? he + skip : p + n;
    int bn = (int)(p + n - b);
    char ct[200], te[40], cd[80], v[120];
    hval(p, hn, "Content-Type", ct, sizeof ct);
    hval(p, hn, "Content-Transfer-Encoding", te, sizeof te);
    hval(p, hn, "Content-Disposition", cd, sizeof cd);
    if (!strncasecmp(ct, "multipart/", 10) && depth < 5) {
        hparam(ct, "boundary", v, sizeof v);
        if (!v[0]) {
            return;
        }
        char d[130];
        snprintf(d, sizeof d, "--%s", v);
        const char *s = find_bytes(b, bn, d);
        while (s && !(best->body && !best->html)) {
            const char *ps = s + strlen(d);
            if (ps + 2 <= b + bn && ps[0] == '-' && ps[1] == '-') {
                break;  // (the last boundary)
            }
            while (ps < b + bn && *ps != '\n') {
                ps++;
            }
            ps++;
            const char *ne = ps < b + bn ? find_bytes(ps, (int)(b + bn - ps), d) : NULL;
            int pn = (int)((ne ? ne : b + bn) - ps);
            if (pn > 0) {
                find_part(ps, pn, depth + 1, best);
            }
            s = ne;
        }
        return;
    }
    if (ci_str(cd, "attachment")) {
        return;
    }
    bool plain = !ct[0] || !strncasecmp(ct, "text/plain", 10), html = !strncasecmp(ct, "text/html", 9);
    if (!plain && !html) {
        return;
    }
    if (best->body && (best->html ? html : true)) {
        return;  // (the first plain wins; html only when no plain)
    }
    if (plain || !best->body) {
        hparam(ct, "charset", v, sizeof v);
        best->body = b;
        best->blen = bn;
        best->enc = ci_str(te, "base64") ? 1 : ci_str(te, "quoted") ? 2 : 0;
        best->cs = cs_kind(v);
        best->html = html;
    }
}

void gm_mail_text(const char *raw, int rlen, char *text, int tmax)
{
    pick_t best = {0};
    find_part(raw, rlen, 0, &best);
    text[0] = 0;
    if (!best.body) {
        snprintf(text, tmax, "(No text in this mail.)");
        return;
    }
    int bn = best.blen;
    uint8_t *dec = heap_caps_malloc((size_t)bn + 1, MALLOC_CAP_SPIRAM);
    char *u = heap_caps_malloc((size_t)bn * 3 + 8, MALLOC_CAP_SPIRAM);
    if (!dec || !u) {
        heap_caps_free(dec);
        heap_caps_free(u);
        snprintf(text, tmax, "(No memory for this mail.)");
        return;
    }
    int n = best.enc == 1   ? b64_dec(best.body, bn, dec, bn)
            : best.enc == 2 ? qp_dec(best.body, bn, dec, bn, false)
                            : (memcpy(dec, best.body, bn), bn);
    int un = to_utf8(dec, n, best.cs, u, 0, bn * 3 + 8);
    heap_caps_free(dec);
    int k = 0;
    if (best.html) {
        k = html_text(u, un, text, 0, tmax);
    } else {
        int nl = 0;  // (CR out; at most one empty line; no space at the start of a line)
        for (int i = 0; i < un && k < tmax - 2; i++) {
            char c = u[i];
            if (c == '\r') {
                continue;
            }
            if (c == '\n') {
                if (nl < 2) {
                    text[k++] = '\n';
                }
                nl++;
                continue;
            }
            if (c == '\t') {
                c = ' ';
            }
            if (nl && c == ' ') {
                continue;
            }
            nl = 0;
            text[k++] = c;
        }
        text[k] = 0;
    }
    heap_caps_free(u);
    while (k > 0 && (text[k - 1] == '\n' || text[k - 1] == ' ')) {
        text[--k] = 0;
    }
    // a cut in the middle of a UTF-8 letter at the end: that letter goes (a whole letter stays)
    if (k > 0) {
        int j = k - 1;
        while (j > 0 && ((uint8_t)text[j] & 0xC0) == 0x80) {
            j--;
        }
        const uint8_t c = (uint8_t)text[j];
        const int len = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
        if (j + len > k) {
            text[k = j] = 0;
        }
    }
    if (rlen >= BODY_PART && k < tmax - 40) {
        snprintf(text + k, tmax - k, "\n\n(The rest of this mail is on Gmail.)");
    }
}

// ---------------------------------------------------------------- the session
static int fill(gm_t *g)
{
    if (g->rpos < g->rlen) {
        return 1;
    }
    int r = TN_ETIME;
    for (int waited = 0; r == TN_ETIME && waited < 20000; waited += 500) {  // (20 s in steps of 0.5 s)
        if (g->cancel && *g->cancel) {
            return -1;
        }
        r = tn_read(g->c, g->rb, 4096, 500);
    }
    if (r <= 0) {
        return -1;
    }
    g->rlen = r;
    g->rpos = 0;
    return 1;
}
static bool read_line(gm_t *g)
{
    for (;;) {
        if (fill(g) < 0) {
            return false;
        }
        while (g->rpos < g->rlen) {
            char ch = g->rb[g->rpos++];
            if (g->len >= BUF_MAX - 2) {
                return false;
            }
            g->buf[g->len++] = ch;
            if (ch == '\n') {
                g->buf[g->len] = 0;
                return true;
            }
        }
    }
}
static bool read_n(gm_t *g, int n)
{
    while (n > 0) {
        if (fill(g) < 0) {
            return false;
        }
        int k = g->rlen - g->rpos;
        if (k > n) {
            k = n;
        }
        if (g->len + k >= BUF_MAX - 2) {
            return false;
        }
        memcpy(g->buf + g->len, g->rb + g->rpos, (size_t)k);
        g->len += k;
        g->rpos += k;
        n -= k;
    }
    g->buf[g->len] = 0;
    return true;
}

// a command and its answer (the literals {N} inside g->buf): 1 = OK, 0 = NO or BAD (its text in err), -1 = the link
static int cmd(gm_t *g, const char *c, char *err, int elen)
{
    char t[12], line[640];
    snprintf(t, sizeof t, "a%d", ++g->tag);
    int n = snprintf(line, sizeof line, "%s %s\r\n", t, c);
    if (n >= (int)sizeof line || tn_write(g->c, line, n) != n) {
        snprintf(err, elen, "NO NETWORK");
        return -1;
    }
    memset(line, 0, sizeof line);  // (a LOGIN line had the password)
    g->len = 0;
    const int tl = (int)strlen(t);
    for (;;) {
        int ls = g->len;
        if (!read_line(g)) {
            snprintf(err, elen, "THE MAIL SERVER DOES NOT ANSWER");
            return -1;
        }
        char *l = g->buf + ls;
        int ll = g->len - ls;
        int e = ll - 1;
        while (e >= 0 && (l[e] == '\n' || l[e] == '\r')) {
            e--;
        }
        if (e > 1 && l[e] == '}') {  // a literal: its bytes, then the rest of the line
            int s = e - 1;
            while (s > 0 && isdigit((uint8_t)l[s])) {
                s--;
            }
            if (l[s] == '{') {
                long lit = strtol(l + s + 1, NULL, 10);
                if (lit < 0 || !read_n(g, (int)lit)) {
                    snprintf(err, elen, "THE ANSWER OF THE MAIL SERVER IS TOO BIG");
                    return -1;
                }
                continue;
            }
        }
        if (!strncmp(l, t, tl) && l[tl] == ' ') {
            if (!strncmp(l + tl + 1, "OK", 2)) {
                return 1;
            }
            snprintf(err, elen, "%.*s", e - tl, l + tl + 1);
            return 0;
        }
    }
}

static void quote(const char *s, char *o, int omax)
{
    int k = 0;
    o[k++] = '"';
    for (; *s && k < omax - 3; s++) {
        if (*s == '"' || *s == '\\') {
            o[k++] = '\\';
        }
        o[k++] = *s;
    }
    o[k++] = '"';
    o[k] = 0;
}

void gm_close(gm_t *g)
{
    if (!g) {
        return;
    }
    if (g->c) {
        static const char bye[] = "z LOGOUT\r\n";
        tn_write(g->c, bye, sizeof bye - 1);
        tn_close(g->c);
    }
    heap_caps_free(g->buf);
    heap_caps_free(g->rb);
    heap_caps_free(g);
}

bool gm_acct_load(gm_acct_t *a)
{
    memset(a, 0, sizeof *a);
    char p[96];
    if (tfn_secret_get("email", a->user, sizeof a->user) <= 0 || tfn_secret_get("pass", p, sizeof p) <= 0) {
        return false;
    }
    int k = 0;
    for (const char *s = p; *s && k < (int)sizeof a->pass - 1; s++) {
        if (*s != ' ') {
            a->pass[k++] = *s;  // (abcd efgh ...)
        }
    }
    a->pass[k] = 0;
    memset(p, 0, sizeof p);
    char *u = a->user;
    while (*u == ' ') {
        memmove(u, u + 1, strlen(u));
    }
    for (int i = (int)strlen(u) - 1; i >= 0 && u[i] == ' '; i--) {
        u[i] = 0;
    }
    return a->user[0] && a->pass[0];
}

gm_t *gm_open(const gm_acct_t *a, volatile bool *cancel, char *err, int elen)
{
    gm_t *g = heap_caps_calloc(1, sizeof *g, MALLOC_CAP_SPIRAM);
    if (g) {
        g->buf = heap_caps_malloc(BUF_MAX, MALLOC_CAP_SPIRAM);
        g->rb = heap_caps_malloc(4096, MALLOC_CAP_SPIRAM);
        g->cancel = cancel;
    }
    if (!g || !g->buf || !g->rb) {
        snprintf(err, elen, "NO MEMORY");
        gm_close(g);
        return NULL;
    }
    tn_url_t u;
    memset(&u, 0, sizeof u);
    u.tls = true;
    u.port = 993;
    u.roots = TN_ROOTS;
    snprintf(u.host, sizeof u.host, "imap.gmail.com");
    int e = 0;
    g->c = tn_open(&u, 15000, cancel, &e);
    if (!g->c) {
        snprintf(err, elen,
                 e == TN_EDNS   ? "NO NETWORK (THE NAME OF THE SERVER)"
                 : e == TN_ETLS ? "THE SECURE LINK FAILED"
                                : "NO NETWORK");
        gm_close(g);
        return NULL;
    }
    g->len = 0;
    if (!read_line(g) || strncmp(g->buf, "* OK", 4)) {
        snprintf(err, elen, "THE MAIL SERVER DOES NOT ANSWER");
        gm_close(g);
        return NULL;
    }
    char qu[200], qp[140], c[360];
    quote(a->user, qu, sizeof qu);
    quote(a->pass, qp, sizeof qp);
    snprintf(c, sizeof c, "LOGIN %s %s", qu, qp);
    memset(qp, 0, sizeof qp);
    int r = cmd(g, c, err, elen);
    memset(c, 0, sizeof c);
    if (r == 0) {
        bool app = ci_str(err, "application-specific") != NULL, web = ci_str(err, "web") != NULL;
        snprintf(err, elen,
                 app   ? "USE AN APP PASSWORD, NOT YOUR GOOGLE PASSWORD"
                 : web ? "GOOGLE ASKS FOR A LOGIN ON THE WEB FIRST"
                       : "THE LOGIN FAILED: CHECK THE ADDRESS AND THE APP PASSWORD");
    }
    if (r == 1) {
        r = cmd(g, "EXAMINE INBOX", err, elen);
    }
    if (r != 1) {
        gm_close(g);
        return NULL;
    }
    return g;
}

// ---------------------------------------------------------------- the list
static const char *MON[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
static int sscanf_like(const char *s, int *d, char mon[4], int *y, int *h, int *mi, int *se, char *sg, int *tz);

// "20-Oct-2026 18:42:13 +0300" -> UTC seconds
static uint32_t idate(const char *s)
{
    int d = 0, y = 0, h = 0, mi = 0, se = 0, m = -1;
    char mon[4] = "";
    char sg = '+';
    int tz = 0;
    if (sscanf_like(s, &d, mon, &y, &h, &mi, &se, &sg, &tz) < 8) {
        return 0;
    }
    for (int i = 0; i < 12; i++) {
        if (!strncasecmp(mon, MON[i], 3)) {
            m = i;
        }
    }
    if (m < 0 || y < 1990) {
        return 0;
    }
    // the days from 1970-01-01 (the civil calendar)
    int yy = y - (m < 2), era = yy / 400, yoe = yy - era * 400, mp = (m + 10) % 12;  // (m: 0 = January; mp: 0 = March)
    int doy = (153 * mp + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    long days = (long)era * 146097 + doe - 719468;
    long t = days * 86400L + h * 3600L + mi * 60L + se;
    long off = (tz / 100) * 3600L + (tz % 100) * 60L;
    return (uint32_t)(sg == '-' ? t + off : t - off);
}

// the parts of an INTERNALDATE by hand (no sscanf in the ABI of the app files)
static int sscanf_like(const char *s, int *d, char mon[4], int *y, int *h, int *mi, int *se, char *sg, int *tz)
{
    char *e;
    while (*s == ' ') {
        s++;
    }
    *d = (int)strtol(s, &e, 10);
    if (e == s || *e != '-') {
        return 0;
    }
    s = e + 1;
    memcpy(mon, s, 3);
    mon[3] = 0;
    if (s[3] != '-') {
        return 1;
    }
    s += 4;
    *y = (int)strtol(s, &e, 10);
    if (*e != ' ') {
        return 2;
    }
    *h = (int)strtol(e + 1, &e, 10);
    if (*e != ':') {
        return 3;
    }
    *mi = (int)strtol(e + 1, &e, 10);
    if (*e != ':') {
        return 4;
    }
    *se = (int)strtol(e + 1, &e, 10);
    while (*e == ' ') {
        e++;
    }
    if (*e != '+' && *e != '-') {
        return 6;
    }
    *sg = *e;
    *tz = (int)strtol(e + 1, NULL, 10);
    return 8;
}

static void from_name(const char *v, char *out, int omax)
{
    char dec[200];
    gm_decode_header(v, dec, sizeof dec);
    char *lt = strchr(dec, '<');
    char name[200];
    if (lt) {
        snprintf(name, sizeof name, "%.*s", (int)(lt - dec), dec);
        char *s = name;
        while (*s == ' ' || *s == '"') {
            s++;
        }
        int l = (int)strlen(s);
        while (l > 0 && (s[l - 1] == ' ' || s[l - 1] == '"')) {
            s[--l] = 0;
        }
        if (*s) {
            snprintf(out, omax, "%s", s);
            return;
        }
        char *gt = strchr(lt + 1, '>');
        snprintf(out, omax, "%.*s", gt ? (int)(gt - lt - 1) : (int)strlen(lt + 1), lt + 1);
        return;
    }
    snprintf(out, omax, "%s", dec);
}

// the three searches of the list: Primary; the inbox with no other tab (Primary in other words); the whole inbox
static const char *const SCOPE_Q[3] = {
        "category:primary", "in:inbox -category:social -category:promotions -category:updates -category:forums",
        "in:inbox"};
static int s_scope, s_counts[3] = {-1, -1, -1}, s_mode;
static volatile int s_mode_want;
static bool s_known;
// SHOW: 0 = the whole inbox (only the search 2), 1 = PRIMARY (the searches 0, 1, 2: the first one with mail).
// The app task notes the wanted mode; gm_list takes it at its start.
void gm_set_mode(int primary)
{
    s_mode_want = primary ? 1 : 0;
}
int gm_scope(void)
{
    return s_scope;
}
void gm_counts(int c[3])
{
    for (int i = 0; i < 3; i++) {
        c[i] = s_counts[i];
    }
}

// one search: the UIDs above after (the newest SEARCH_MAX of them); the count, -1 = a fault
static uint32_t s_uids[SEARCH_MAX];
static int search(gm_t *g, int scope, uint32_t after, bool unread_only, char *err, int elen)
{
    char c[240];
    if (after) {
        snprintf(c, sizeof c, "UID SEARCH UID %lu:* X-GM-RAW \"%s%s\"", (unsigned long)after + 1, SCOPE_Q[scope],
                 unread_only ? " is:unread" : "");
    } else {
        snprintf(c, sizeof c, "UID SEARCH X-GM-RAW \"%s newer_than:30d%s\"", SCOPE_Q[scope],
                 unread_only ? " is:unread" : "");
    }
    if (cmd(g, c, err, elen) != 1) {
        return -1;
    }
    // * SEARCH 12 15 19 (the oldest first)
    int nu = 0;
    const char *s = strstr(g->buf, "* SEARCH");
    for (s = s ? s + 8 : NULL; s && *s && *s != '\r' && *s != '\n';) {
        char *e;
        unsigned long v = u32(s, &e);
        if (e == s) {
            s++;
            continue;
        }
        s = e;
        if (v > after) {
            if (nu == SEARCH_MAX) {
                memmove(s_uids, s_uids + 1, (SEARCH_MAX - 1) * sizeof s_uids[0]);
                nu--;
            }
            s_uids[nu++] = (uint32_t)v;
        }
    }
    GM_LOG("search %d (after %lu%s): %d mails", scope, (unsigned long)after, unread_only ? ", unread" : "", nu);
    return nu;
}

int gm_list(gm_t *g, uint32_t after, bool unread_only, gm_head_t *out, int max, char *err, int elen)
{
    // the scope: the first search with mail of the last 30 days (the watcher finds it once, with no "after": no new
    // mail in Primary must not make it look at the other tabs)
    int nu = 0;
    if (s_mode_want != s_mode) {
        s_mode = s_mode_want;
        s_known = false;
    }
    const int sc0 = s_mode ? 0 : 2;
    if (after && !s_known) {
        for (int sc = 0; sc < 3; sc++) {
            s_counts[sc] = -1;
        }
        for (int sc = sc0; sc < 3; sc++) {
            int k = search(g, sc, 0, false, err, elen);
            if (k < 0) {
                return -1;
            }
            s_counts[sc] = k;
            s_scope = sc;
            if (k) {
                break;
            }
        }
        s_known = true;
    }
    if (after) {
        nu = search(g, s_scope, after, unread_only, err, elen);
        if (nu < 0) {
            return -1;
        }
    } else {
        for (int sc = 0; sc < 3; sc++) {
            s_counts[sc] = -1;
        }
        for (int sc = sc0; sc < 3; sc++) {
            nu = search(g, sc, 0, unread_only, err, elen);
            if (nu < 0) {
                return -1;
            }
            s_counts[sc] = nu;
            s_scope = sc;
            if (nu) {
                break;
            }
        }
        s_known = true;
    }
    if (!nu) {
        return 0;
    }
    const uint32_t *uids = s_uids;
    int first = nu > max ? nu - max : 0;
    char *fc = heap_caps_malloc(16 * (size_t)max + 120, MALLOC_CAP_SPIRAM);
    if (!fc) {
        snprintf(err, elen, "NO MEMORY");
        return -1;
    }
    int k = snprintf(fc, 16, "UID FETCH ");
    for (int i = first; i < nu; i++) {
        k += snprintf(fc + k, 16, "%s%lu", i > first ? "," : "", (unsigned long)uids[i]);
    }
    snprintf(fc + k, 100, " (UID FLAGS INTERNALDATE BODY.PEEK[HEADER.FIELDS (FROM SUBJECT)])");
    int r = cmd(g, fc, err, elen);
    heap_caps_free(fc);
    if (r != 1) {
        return -1;
    }
    int n = 0;
    for (const char *p = strstr(g->buf, " FETCH ("); p && n < max; p = strstr(p + 1, " FETCH (")) {
        gm_head_t *h = &out[n];
        memset(h, 0, sizeof *h);
        const char *u = strstr(p, "UID ");
        const char *nx = strstr(p + 1, " FETCH (");
        if (!u || (nx && u > nx)) {
            continue;
        }
        h->uid = (uint32_t)u32(u + 4, NULL);
        const char *fl = strstr(p, "FLAGS (");
        const char *fe = fl ? strchr(fl, ')') : NULL;
        h->unread = !(fl && fe && (!nx || fl < nx) && find_bytes(fl, (int)(fe - fl), "\\Seen"));
        const char *id = strstr(p, "INTERNALDATE \"");
        if (id && (!nx || id < nx)) {
            h->t = idate(id + 14);
        }
        const char *bh = strstr(p, "BODY[HEADER.FIELDS");
        const char *lb = bh ? strchr(bh, '{') : NULL;
        if (lb && (!nx || lb < nx)) {
            long ln = strtol(lb + 1, NULL, 10);
            const char *hs = strchr(lb, '\n');
            if (hs && ln > 0 && hs + 1 + ln <= g->buf + g->len) {
                char v[300];
                hval(hs + 1, (int)ln, "From", v, sizeof v);
                from_name(v, h->from, sizeof h->from);
                hval(hs + 1, (int)ln, "Subject", v, sizeof v);
                gm_decode_header(v, h->subj, sizeof h->subj);
            }
        }
        if (!h->subj[0]) {
            snprintf(h->subj, sizeof h->subj, "(no subject)");
        }
        if (h->uid) {
            n++;
        }
    }
    uint32_t newest = 0;
    for (int i = 0; i < n; i++) {
        if (out[i].t > newest) {
            newest = out[i].t;
        }
    }
    GM_LOG("heads: %d of %d (the newest: %lu)", n, nu - first, (unsigned long)newest);
    // the newest first
    for (int i = 1; i < n; i++) {
        for (int j = i; j > 0 && out[j].uid > out[j - 1].uid; j--) {
            gm_head_t t = out[j];
            out[j] = out[j - 1];
            out[j - 1] = t;
        }
    }
    return n;
}

bool gm_body(gm_t *g, uint32_t uid, char *text, int tmax, char *err, int elen)
{
    char c[80];
    snprintf(c, sizeof c, "UID FETCH %lu BODY.PEEK[]<0.%d>", (unsigned long)uid, BODY_PART);
    if (cmd(g, c, err, elen) != 1) {
        return false;
    }
    const char *b = strstr(g->buf, "BODY[]<0> {");
    if (!b) {
        snprintf(text, tmax, "(This mail is empty.)");
        return true;
    }
    long n = strtol(b + 11, NULL, 10);
    const char *s = strchr(b, '\n');
    if (!s || n <= 0 || s + 1 + n > g->buf + g->len) {
        snprintf(err, elen, "THE MAIL CAME INCOMPLETE");
        return false;
    }
    gm_mail_text(s + 1, (int)n, text, tmax);
    return true;
}
