// REDDIT: the private RSS (Atom) feeds of the account (rd_api.h)
#include "rd_api.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_heap_caps.h"
#include "tfnet/tfnet.h"
#include "rd_roots.inc"  // (only the root of the Reddit hosts: DigiCert Global Root G2)

#define BUF_MAX   (768 * 1024)  // one feed
#define ENTRY_MAX (64 * 1024)   // the content of one entry
#define TEXT_ONE  8000          // the most text of one entry
#define UA        "User-Agent: TFN-OS:reddit-board:1.0 (ESP32-S3)\r\n"

static char s_err[96];
static char *s_buf, *s_tmp;
const char *rd_err(void)
{
    return s_err;
}
void rd_free_buf(void)
{
    heap_caps_free(s_buf);
    heap_caps_free(s_tmp);
    s_buf = s_tmp = NULL;
}

// ---------------------------------------------------------------- text
static int put_cp(char *o, int k, int max, unsigned cp)
{
    if (cp < 0x80) {
        if (k < max - 1) {
            o[k++] = (char)cp;
        }
    } else if (cp < 0x800) {
        if (k < max - 2) {
            o[k++] = (char)(0xC0 | cp >> 6);
            o[k++] = (char)(0x80 | (cp & 63));
        }
    } else if (cp < 0x10000) {
        if (cp >= 0xD800 && cp < 0xE000) {
            return k;
        }
        if (k < max - 3) {
            o[k++] = (char)(0xE0 | cp >> 12);
            o[k++] = (char)(0x80 | (cp >> 6 & 63));
            o[k++] = (char)(0x80 | (cp & 63));
        }
    }
    // (4 bytes: an emoji; the fonts have none)
    return k;
}
// an entity at p ("&amp;" ...): its length, the code point in *cp (0: not one)
static int entity(const char *p, unsigned *cp)
{
    static const struct {
        const char *n;
        unsigned c;
    } E[] = {{"&amp;", '&'},      {"&lt;", '<'},       {"&gt;", '>'},       {"&quot;", '"'},      {"&apos;", '\''},
             {"&nbsp;", ' '},     {"&mdash;", 0x2014}, {"&ndash;", 0x2013}, {"&hellip;", 0x2026}, {"&rsquo;", 0x2019},
             {"&lsquo;", 0x2018}, {"&rdquo;", 0x201D}, {"&ldquo;", 0x201C}};
    if (p[1] == '#') {
        unsigned v = 0;
        int i = 2;
        if (p[2] == 'x' || p[2] == 'X') {
            for (i = 3; i < 10; i++) {
                const char c = p[i];
                if (c >= '0' && c <= '9') {
                    v = v * 16 + (unsigned)(c - '0');
                } else if ((c | 32) >= 'a' && (c | 32) <= 'f') {
                    v = v * 16 + (unsigned)((c | 32) - 'a' + 10);
                } else {
                    break;
                }
            }
        } else {
            for (; i < 10 && p[i] >= '0' && p[i] <= '9'; i++) {
                v = v * 10 + (unsigned)(p[i] - '0');
            }
        }
        if (p[i] != ';' || i <= 2) {
            return 0;
        }
        *cp = v;
        return i + 1;
    }
    for (size_t i = 0; i < sizeof E / sizeof E[0]; i++) {
        const size_t L = strlen(E[i].n);
        if (!strncmp(p, E[i].n, L)) {
            *cp = E[i].c;
            return (int)L;
        }
    }
    return 0;
}
// the XML escapes of [p, e) -> out (one level: the HTML of the content stays HTML)
static int unxml(const char *p, const char *e, char *out, int max)
{
    int k = 0;
    while (p < e && k < max - 4) {
        unsigned cp;
        int n;
        if (*p == '&' && (n = entity(p, &cp)) > 0) {
            k = put_cp(out, k, max, cp);
            p += n;
        } else {
            out[k++] = *p++;
        }
    }
    out[k] = 0;
    return k;
}
static bool tag_is(const char *p, const char *name)
{
    const size_t L = strlen(name);
    return !strncmp(p, name, L) && (p[L] == '>' || p[L] == ' ' || p[L] == '/' || p[L] == '\t' || p[L] == '\n');
}
void rd_html_text(const char *html, char *out, int max)
{
    int k = 0, nl = 2;  // (nl: the line breaks at the end of out; 2 at the start: no break first)
    for (const char *p = html; *p && k < max - 8;) {
        if (*p == '<') {
            if (!strncmp(p, "<!--", 4)) {  // (a comment)
                const char *c = strstr(p, "-->");
                p = c ? c + 3 : p + 4;
                continue;
            }
            const char *e = strchr(p, '>');
            if (!e) {
                break;
            }
            const char *t = p + 1;
            const bool close = *t == '/';
            if (close) {
                t++;
            }
            if (tag_is(t, "p") || tag_is(t, "div") || tag_is(t, "h1") || tag_is(t, "h2") || tag_is(t, "h3") ||
                tag_is(t, "h4") || tag_is(t, "blockquote") || tag_is(t, "pre") || tag_is(t, "table") ||
                tag_is(t, "tr") || tag_is(t, "ul") || tag_is(t, "ol")) {
                while (nl < 2 && k < max - 2) {
                    out[k++] = '\n';
                    nl++;
                }  // (a block: an empty line)
            } else if (tag_is(t, "br")) {
                if (nl < 2) {
                    out[k++] = '\n';
                    nl++;
                }
            } else if (tag_is(t, "li") && !close) {
                if (nl < 1) {
                    out[k++] = '\n';
                    nl = 1;
                }
                out[k++] = '-';
                out[k++] = ' ';
                nl = 0;
            } else if (tag_is(t, "td") && !close && k && nl == 0) {
                out[k++] = ' ';
            }
            p = e + 1;
            continue;
        }
        if (*p == '\n' || *p == '\r' || *p == '\t' || *p == ' ') {  // (white space of the HTML: one space)
            if (k && nl == 0 && out[k - 1] != ' ') {
                out[k++] = ' ';
            }
            p++;
            continue;
        }
        unsigned cp;
        int n;
        if (*p == '&' && (n = entity(p, &cp)) > 0) {
            k = put_cp(out, k, max, cp == 0xA0 ? ' ' : cp);
            p += n;
        } else {
            out[k++] = *p++;
        }
        nl = 0;
    }
    // the spaces at the start and at the end of a line go
    int w = 0;
    for (int i = 0; i < k; i++) {
        if (out[i] == ' ' && (w == 0 || out[w - 1] == '\n')) {
            continue;
        }
        if (out[i] == '\n' && w > 0 && out[w - 1] == ' ') {
            w--;
        }
        out[w++] = out[i];
    }
    k = w;
    while (k > 0 && (out[k - 1] == '\n' || out[k - 1] == ' ')) {
        k--;
    }
    if (k > 0) {  // (a letter that the cut broke goes; a whole letter stays)
        int j = k - 1;
        while (j > 0 && ((uint8_t)out[j] & 0xC0) == 0x80) {
            j--;
        }
        const uint8_t c = (uint8_t)out[j];
        const int len = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
        if (j + len > k) {
            k = j;
        }
    }
    out[k] = 0;
}

// "YYYY-MM-DDThh:mm:ss+00:00" -> UTC s
static int32_t iso_time(const char *s)
{
    int v[6] = {0};
    const char *p = s;
    for (int i = 0; i < 6; i++) {
        while (*p && *p != '<' && (*p < '0' || *p > '9')) {
            p++;
        }
        while (*p >= '0' && *p <= '9') {
            v[i] = v[i] * 10 + (*p++ - '0');
        }
    }
    int sign = 0, oh = 0, om = 0;
    while (*p && *p != '+' && *p != '-' && *p != 'Z' && *p != '<') {
        p++;
    }
    if ((*p == '+' || *p == '-') && p[1] && p[2] && p[3] && p[4] && p[5]) {
        sign = *p == '-' ? -1 : 1;
        oh = (p[1] - '0') * 10 + (p[2] - '0');
        om = (p[4] - '0') * 10 + (p[5] - '0');
    }
    const int y = v[0] - (v[1] <= 2), m = v[1];
    const int era = y / 400, yoe = y - era * 400, mp = (m + 9) % 12;  // (m: 1 = January; mp: 0 = March)
    const int doy = (153 * mp + 2) / 5 + v[2] - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    const long days = (long)era * 146097 + doe - 719468;
    return (int32_t)(days * 86400L + v[3] * 3600L + v[4] * 60L + v[5] - sign * (oh * 3600L + om * 60L));
}

// the text between <name ...> and </name> inside [p, e): the start of the value (NULL: none) and its end
static const char *inner(const char *p, const char *e, const char *name, const char **ve)
{
    char open[24], close[24];
    snprintf(open, sizeof open, "<%s", name);
    snprintf(close, sizeof close, "</%s>", name);
    const size_t ol = strlen(open);
    for (const char *q = p; q < e;) {
        q = strstr(q, open);
        if (!q || q >= e) {
            return NULL;
        }
        const char c = q[ol];
        if (c != '>' && c != ' ') {
            q += ol;
            continue;
        }
        const char *gt = strchr(q, '>');
        if (!gt || gt >= e) {
            return NULL;
        }
        if (gt[-1] == '/') {
            *ve = gt + 1;
            return gt + 1;
        }  // (<x/>: empty)
        const char *end = strstr(gt + 1, close);
        if (!end || end > e) {
            return NULL;
        }
        *ve = end;
        return gt + 1;
    }
    return NULL;
}
// the value of an attribute of the first <name ... attr="value"> inside [p, e)
static bool attr(const char *p, const char *e, const char *name, const char *at, char *out, int max)
{
    char open[24], key[24];
    snprintf(open, sizeof open, "<%s ", name);
    snprintf(key, sizeof key, " %s=\"", at);
    const char *q = strstr(p, open);
    if (!q || q >= e) {
        return false;
    }
    const char *gt = strchr(q, '>');
    const char *a = strstr(q, key);
    if (!a || !gt || a > gt) {
        return false;
    }
    a += strlen(key);
    const char *z = strchr(a, '"');
    if (!z || z > gt) {
        return false;
    }
    unxml(a, z, out, max);
    return true;
}

int rd_parse(const char *buf, int n, rd_item_t *out, int max, char *pool, int pool_n)
{
    const char *end = buf + n;
    int k = 0, used = 0;
    if (!s_tmp) {
        s_tmp = heap_caps_malloc(ENTRY_MAX, MALLOC_CAP_SPIRAM);
    }
    if (!s_tmp) {
        return -1;
    }
    for (const char *e = strstr(buf, "<entry>"); e && e < end && k < max; e = strstr(e, "<entry>")) {
        const char *ee = strstr(e, "</entry>");
        if (!ee) {
            break;
        }
        rd_item_t *it = &out[k];
        memset(it, 0, sizeof *it);
        const char *v, *ve;
        if ((v = inner(e, ee, "id", &ve))) {
            unxml(v, ve, it->name, sizeof it->name);
        }
        it->kind = !strncmp(it->name, "t3_", 3) ? RK_POST : !strncmp(it->name, "t1_", 3) ? RK_COMMENT : RK_MSG;
        const char *au = inner(e, ee, "author", &ve), *aue = ve;
        if (au && (v = inner(au, aue, "name", &ve))) {
            char a[48];
            unxml(v, ve, a, sizeof a);
            snprintf(it->author, sizeof it->author, "%s", !strncmp(a, "/u/", 3) ? a + 3 : a);
        }
        attr(e, ee, "category", "term", it->sub, sizeof it->sub);
        if ((v = inner(e, ee, "title", &ve))) {
            unxml(v, ve, it->title, sizeof it->title);
        }
        if (it->kind == RK_COMMENT && !strncmp(it->title, "/u/", 3)) {  // ("/u/x on <post>": the post; the head has x)
            char *on = strstr(it->title, " on ");
            if (on) {
                memmove(it->title, on + 4, strlen(on + 4) + 1);
            }
        }
        if ((v = inner(e, ee, "updated", &ve))) {
            it->created = iso_time(v);
        }
        it->text = (char *)"";
        if ((v = inner(e, ee, "content", &ve))) {
            unxml(v, ve, s_tmp, ENTRY_MAX);
            const bool md = strstr(s_tmp, "class=\"md\"") != NULL;
            // a link post: the host of [link]
            const char *lk = strstr(s_tmp, ">[link]</a>");
            if (lk) {
                const char *h = lk;
                while (h > s_tmp && strncmp(h, "href=\"", 6)) {
                    h--;
                }
                if (!strncmp(h, "href=\"", 6)) {
                    h += 6;
                    if (!strncmp(h, "https://", 8)) {
                        h += 8;
                    } else if (!strncmp(h, "http://", 7)) {
                        h += 7;
                    }
                    int i = 0;
                    while (h[i] && h[i] != '/' && h[i] != '"' && i < (int)sizeof it->domain - 1) {
                        it->domain[i] = h[i];
                        i++;
                    }
                    it->domain[i] = 0;
                }
            }
            if (!md && it->kind == RK_POST) {  // (no text: a picture, a video, a link)
                it->media = strstr(it->domain, "redd.it") || strstr(s_tmp, "<img") ? RM_IMAGE : RM_LINK;
                if (strstr(it->domain, "v.redd.it") || strstr(it->domain, "youtu")) {
                    it->media = RM_VIDEO;
                }
                if (strstr(s_tmp, "/gallery/")) {
                    it->media = RM_GALLERY;
                }
            } else {
                char *sc = strstr(s_tmp, "<!-- SC_ON -->");  // (after it: "submitted by ... [link] [comments]")
                if (sc) {
                    *sc = 0;
                }
                char *sb = strstr(s_tmp, "submitted by");
                if (sb) {
                    *sb = 0;
                }
                if (used < pool_n - 2) {
                    rd_html_text(s_tmp, pool + used, pool_n - used > TEXT_ONE ? TEXT_ONE : pool_n - used);
                    it->text = pool + used;
                    used += (int)strlen(pool + used) + 1;
                }
            }
        }
        k++;
        e = ee;
    }
    return k;
}

int rd_feed(const char *url, rd_item_t *out, int max, char *pool, int pool_n, volatile bool *cancel)
{
    if (!s_buf) {
        s_buf = heap_caps_malloc(BUF_MAX, MALLOC_CAP_SPIRAM);
    }
    if (!s_buf) {
        snprintf(s_err, sizeof s_err, "NO MEMORY");
        return -1;
    }
    // old.reddit.com sends a board to its login page now: the same feed on www.reddit.com
    char u[600];
    const char *o = strstr(url, "old.reddit.com");
    if (o) {
        snprintf(u, sizeof u, "%.*swww.reddit.com%s", (int)(o - url), url, o + 14);
    } else {
        snprintf(u, sizeof u, "%s", url);
    }
    int st = 0;
    int n = tn_fetch_ca(TN_ROOTS, "GET", u, UA, NULL, 0, s_buf, BUF_MAX, 30000, cancel, &st);
    memset(u, 0, sizeof u);
    if (n < 0) {
        snprintf(s_err, sizeof s_err, n == TN_EFULL ? "THE FEED IS TOO BIG" : "NO LINK TO REDDIT (%s)", tn_err_name(n));
        return -1;
    }
    if (st == 403 || st == 401) {
        snprintf(s_err, sizeof s_err, "REDDIT SAYS NO (%d): CHECK THE RSS ADDRESS", st);
        return -1;
    }
    if (st == 429) {
        snprintf(s_err, sizeof s_err, "TOO MANY REQUESTS: REDDIT ASKS TO WAIT");
        return -1;
    }
    if (st != 200 || !strstr(s_buf, "<feed")) {
        snprintf(s_err, sizeof s_err, st == 200 ? "THIS ADDRESS IS NOT AN RSS FEED" : "REDDIT ANSWERS %d", st);
        return -1;
    }
    const int k = rd_parse(s_buf, n, out, max, pool, pool_n);
    if (k < 0) {
        snprintf(s_err, sizeof s_err, "NO MEMORY");
    }
    return k;
}
