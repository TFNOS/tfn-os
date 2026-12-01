// HOME FRONT ALERTS: the parts that the background service (apps/home_front/hf_svc.c) and the app HOME FRONT share. Plain C
// with static functions only (each one includes its own copy; the PC tests too): the settings file, the reader of
// the answer of Pikud HaOref (alerts.json) and the match with the chosen places.
//
// THE SETTINGS FILE (/data/oref.cfg, text, one item a line; the app writes it, then it adds 1 to the store key
// "oref_ver"; the service reads it again):
//   on 1          the watch is on (0 or no file: off, and the service does nothing)
//   sound 1       the siren and the chimes (0: only the screen)
//   vol 80        the volume of the siren (10 .. 100; also on a muted board)
//   updates 1     also the updates (the early warning, "the event ended"): an amber or a green screen and a chime
//   url ...       tests only: another address for the answer (http:// or https://), or file:<path> (the service
//                 reads that file: a fake source)
//   place <name>  a chosen place, its Hebrew name as Pikud HaOref writes it (OREF_PLACES at most)
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// (each user includes all of it and uses a part: no warning for an unused function)
#define OREF_FN static __attribute__((unused))

#ifndef OREF_CFG  // (the PC tests use their own files)
#define OREF_CFG  "/data/oref.cfg"
#define OREF_LAST "/data/oref_last.txt"
#endif
#define OREF_URL    "https://www.oref.org.il/WarningMessages/alert/alerts.json"
#define OREF_PLACES 64
#define OREF_LABEL  64

typedef struct {
    bool on, sound, updates;
    uint8_t vol;
    char url[112];
    int n;
    char place[OREF_PLACES][OREF_LABEL];
} oref_cfg_t;

// a copy of a text into o (max bytes with the 0), cut between letters
OREF_FN void oref_cpy(char *o, int max, const char *s)
{
    int k = 0;
    while (s[k] && k < max - 1) {
        k++;
    }
    if (s[k]) {  // (cut: not in the middle of a letter)
        while (k > 0 && ((uint8_t)s[k] & 0xC0) == 0x80) {
            k--;
        }
    }
    memcpy(o, s, (size_t)k);
    o[k] = 0;
}
OREF_FN void oref_cfg_default(oref_cfg_t *c)
{
    memset(c, 0, sizeof *c);
    c->sound = true;
    c->updates = true;
    c->vol = 80;
}
OREF_FN void oref_trim(char *s)
{
    int n = (int)strlen(s);
    while (n > 0 && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ')) {
        s[--n] = 0;
    }
}
// false: no file (the defaults: off)
// the whole file into b (a 0 at its end): the length, -1 = no file (the app ABI has fread, not fgets)
OREF_FN int oref_read_all(const char *path, char *b, int max)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        return -1;
    }
    const int n = (int)fread(b, 1, (size_t)(max - 1), f);
    fclose(f);
    b[n < 0 ? 0 : n] = 0;
    return n < 0 ? 0 : n;
}
// the next line of the text at *p (cut in place; no line end), NULL at the end
OREF_FN char *oref_line(char **p)
{
    char *s = *p;
    if (!s || !*s) {
        return NULL;
    }
    char *e = strchr(s, '\n');
    if (e) {
        *e = 0;
        *p = e + 1;
    } else {
        *p = s + strlen(s);
    }
    oref_trim(s);
    return s;
}
// a whole number (also over 32 bits: the time), with a sign
OREF_FN int64_t oref_num(const char *s)
{
    while (*s == ' ') {
        s++;
    }
    const bool neg = *s == '-';
    if (neg || *s == '+') {
        s++;
    }
    int64_t v = 0;
    while (*s >= '0' && *s <= '9') {
        v = v * 10 + (*s++ - '0');
    }
    return neg ? -v : v;
}
// false: no file (the defaults: off)
OREF_FN bool oref_cfg_read(const char *path, oref_cfg_t *c)
{
    static char b[OREF_PLACES * (OREF_LABEL + 8) + 512];
    oref_cfg_default(c);
    if (oref_read_all(path, b, sizeof b) < 0) {
        return false;
    }
    char *p = b;
    for (char *ln; (ln = oref_line(&p));) {
        if (!strncmp(ln, "on ", 3)) {
            c->on = oref_num(ln + 3) != 0;
        } else if (!strncmp(ln, "sound ", 6)) {
            c->sound = oref_num(ln + 6) != 0;
        } else if (!strncmp(ln, "updates ", 8)) {
            c->updates = oref_num(ln + 8) != 0;
        } else if (!strncmp(ln, "vol ", 4)) {
            const int v = (int)oref_num(ln + 4);
            c->vol = (uint8_t)(v < 10 ? 10 : v > 100 ? 100 : v);
        } else if (!strncmp(ln, "url ", 4)) {
            oref_cpy(c->url, sizeof c->url, ln + 4);
        } else if (!strncmp(ln, "place ", 6) && ln[6] && c->n < OREF_PLACES) {
            bool dup = false;
            for (int i = 0; i < c->n; i++) {
                dup |= !strcmp(c->place[i], ln + 6);
            }
            if (!dup) {
                oref_cpy(c->place[c->n++], OREF_LABEL, ln + 6);
            }
        }
    }
    return true;
}
OREF_FN bool oref_cfg_write(const char *path, const oref_cfg_t *c)
{
    static char b[OREF_PLACES * (OREF_LABEL + 8) + 512];
    int k = snprintf(b, sizeof b, "on %d\nsound %d\nupdates %d\nvol %d\n", c->on, c->sound, c->updates, c->vol);
    if (c->url[0]) {
        k += snprintf(b + k, sizeof b - (size_t)k, "url %s\n", c->url);
    }
    for (int i = 0; i < c->n && k < (int)sizeof b - OREF_LABEL - 8; i++) {
        k += snprintf(b + k, sizeof b - (size_t)k, "place %s\n", c->place[i]);
    }
    FILE *f = fopen(path, "wb");
    if (!f) {
        return false;
    }
    const bool ok = fwrite(b, 1, (size_t)k, f) == (size_t)k;
    return fclose(f) == 0 && ok;
}
OREF_FN int oref_cfg_find(const oref_cfg_t *c, const char *place)
{
    for (int i = 0; i < c->n; i++) {
        if (!strcmp(c->place[i], place)) {
            return i;
        }
    }
    return -1;
}

// ---------------------------------------------------------------- the answer of Pikud HaOref
// {"id":"134...","cat":"1","title":"ירי רקטות וטילים","data":["place","place"],"desc":"היכנסו למרחב המוגן ..."}
// No alert: an empty answer (a BOM and a line end). The kinds: an ALERT (a siren), an UPDATE (cat 10: "in the next
// minutes alerts are expected in your area", "you can leave the shelter") and the END ("the event ended").
enum {
    OREF_NONE,
    OREF_ALERT,
    OREF_UPDATE,
    OREF_END
};
#define OREF_MAXP 400
typedef struct {
    char id[32];
    int cat;
    char title[160];
    char desc[224];
    int n;                    // the places
    uint16_t off[OREF_MAXP];  // the start of each place in txt
    char txt[12288];          // the places (UTF-8, each one ends with 0)
} oref_alert_t;

OREF_FN const char *oref_ws(const char *p, const char *e)
{
    while (p < e && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')) {
        p++;
    }
    return p;
}
OREF_FN void oref_put(char *o, int *k, int max, uint32_t cp)
{
    char b[4];
    int n;
    if (cp < 0x80) {
        b[0] = (char)cp;
        n = 1;
    } else if (cp < 0x800) {
        b[0] = (char)(0xC0 | cp >> 6);
        b[1] = (char)(0x80 | (cp & 63));
        n = 2;
    } else if (cp < 0x10000) {
        b[0] = (char)(0xE0 | cp >> 12);
        b[1] = (char)(0x80 | ((cp >> 6) & 63));
        b[2] = (char)(0x80 | (cp & 63));
        n = 3;
    } else {
        b[0] = (char)(0xF0 | cp >> 18);
        b[1] = (char)(0x80 | ((cp >> 12) & 63));
        b[2] = (char)(0x80 | ((cp >> 6) & 63));
        b[3] = (char)(0x80 | (cp & 63));
        n = 4;
    }
    if (*k + n < max) {
        memcpy(o + *k, b, (size_t)n);
        *k += n;
    }
}
OREF_FN int oref_hex4(const char *p, const char *e)
{
    if (e - p < 4) {
        return -1;
    }
    int v = 0;
    for (int i = 0; i < 4; i++) {
        const char c = p[i];
        v = v * 16 + (c >= '0' && c <= '9'   ? c - '0'
                      : c >= 'a' && c <= 'f' ? c - 'a' + 10
                      : c >= 'A' && c <= 'F' ? c - 'A' + 10
                                             : -1000);
    }
    return v < 0 ? -1 : v;
}
// a JSON string at p (p at the quote): its text into o (max bytes with the 0); the position after it, NULL = a fault
OREF_FN const char *oref_str(const char *p, const char *e, char *o, int max)
{
    if (p >= e || *p != '"') {
        return NULL;
    }
    p++;
    int k = 0;
    while (p < e && *p != '"') {
        if (*p == '\\' && p + 1 < e) {
            p++;
            const char c = *p++;
            if (c == 'u') {
                int cp = oref_hex4(p, e);
                if (cp < 0) {
                    return NULL;
                }
                p += 4;
                if (cp >= 0xD800 && cp < 0xDC00 && e - p >= 6 && p[0] == '\\' && p[1] == 'u') {
                    const int lo = oref_hex4(p + 2, e);
                    if (lo >= 0xDC00 && lo < 0xE000) {
                        cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        p += 6;
                    }
                }
                oref_put(o, &k, max, (uint32_t)cp);
            } else {
                oref_put(o, &k, max,
                         c == 'n'               ? '\n'
                         : c == 't'             ? '\t'
                         : c == 'r'             ? '\r'
                         : c == 'b' || c == 'f' ? ' '
                                                : (uint8_t)c);
            }
        } else {
            // a whole letter, or none (a long text is cut between letters)
            const uint8_t c0 = (uint8_t)*p;
            const int l = c0 < 0x80 ? 1 : c0 >= 0xF0 ? 4 : c0 >= 0xE0 ? 3 : c0 >= 0xC0 ? 2 : 1;
            if (e - p < l) {
                return NULL;
            }
            if (k + l <= max - 1) {
                memcpy(o + k, p, (size_t)l);
                k += l;
            }
            p += l;
        }
    }
    if (p >= e) {
        return NULL;
    }
    o[k] = 0;
    return p + 1;
}
// skip one JSON value (a string, a number, true / false / null, an array, an object)
OREF_FN const char *oref_skip(const char *p, const char *e)
{
    p = oref_ws(p, e);
    if (p >= e) {
        return NULL;
    }
    if (*p == '"') {
        for (p++; p < e && *p != '"'; p++) {
            if (*p == '\\') {
                p++;
            }
        }
        return p < e ? p + 1 : NULL;
    }
    if (*p == '[' || *p == '{') {
        int depth = 0;
        for (; p < e; p++) {
            if (*p == '"') {
                for (p++; p < e && *p != '"'; p++) {
                    if (*p == '\\') {
                        p++;
                    }
                }
                if (p >= e) {
                    return NULL;
                }
            } else if (*p == '[' || *p == '{') {
                depth++;
            } else if (*p == ']' || *p == '}') {
                if (--depth == 0) {
                    return p + 1;
                }
            }
        }
        return NULL;
    }
    while (p < e && *p != ',' && *p != '}' && *p != ']') {
        p++;
    }
    return p;
}
// the answer: true = an alert (a.n places); false = no alert, or not the expected JSON
OREF_FN bool oref_parse(const char *s, int len, oref_alert_t *a)
{
    memset(a->id, 0, sizeof a->id);
    a->cat = 0;
    a->title[0] = a->desc[0] = 0;
    a->n = 0;
    const char *p = s, *e = s + len;
    if (e - p >= 3 && (uint8_t)p[0] == 0xEF && (uint8_t)p[1] == 0xBB && (uint8_t)p[2] == 0xBF) {
        p += 3;  // (the BOM)
    }
    p = oref_ws(p, e);
    if (p >= e || *p != '{') {
        return false;
    }
    p++;
    int used = 0;
    for (;;) {
        p = oref_ws(p, e);
        if (p < e && *p == '}') {
            break;
        }
        char key[16];
        p = oref_str(p, e, key, sizeof key);
        if (!p) {
            return false;
        }
        p = oref_ws(p, e);
        if (p >= e || *p != ':') {
            return false;
        }
        p = oref_ws(p + 1, e);
        if (!strcmp(key, "data") && p < e && *p == '[') {
            p = oref_ws(p + 1, e);
            while (p < e && *p != ']') {
                if (*p == '"') {
                    char one[OREF_LABEL * 2];
                    p = oref_str(p, e, one, sizeof one);
                    if (!p) {
                        return false;
                    }
                    const int l = (int)strlen(one);
                    if (l && a->n < OREF_MAXP && used + l + 1 <= (int)sizeof a->txt) {
                        a->off[a->n++] = (uint16_t)used;
                        memcpy(a->txt + used, one, (size_t)l + 1);
                        used += l + 1;
                    }
                } else {
                    const char *q = oref_skip(p, e);
                    if (!q || (q == p && *p != ',')) {
                        return false;  // (no progress: not JSON, no endless loop)
                    }
                    p = q;
                }
                p = oref_ws(p, e);
                if (p < e && *p == ',') {
                    p = oref_ws(p + 1, e);
                }
            }
            if (p >= e) {
                return false;
            }
            p++;
        } else if (p < e && *p == '"' &&
                   (!strcmp(key, "id") || !strcmp(key, "cat") || !strcmp(key, "title") || !strcmp(key, "desc"))) {
            char v[sizeof a->desc];
            p = oref_str(p, e, v, sizeof v);
            if (!p) {
                return false;
            }
            if (!strcmp(key, "id")) {
                oref_cpy(a->id, sizeof a->id, v);
            } else if (!strcmp(key, "cat")) {
                a->cat = (int)strtol(v, NULL, 10);
            } else if (!strcmp(key, "title")) {
                oref_cpy(a->title, sizeof a->title, v);
            } else {
                oref_cpy(a->desc, sizeof a->desc, v);
            }
        } else if (p < e && *p != '"' && !strcmp(key, "cat")) {
            a->cat = (int)strtol(p, NULL, 10);
            if (!(p = oref_skip(p, e))) {
                return false;
            }
        } else if (!(p = oref_skip(p, e))) {
            return false;
        }
        p = oref_ws(p, e);
        if (p < e && *p == ',') {
            p++;
            continue;
        }
        if (p < e && *p == '}') {
            break;
        }
        return false;
    }
    return a->n > 0 || a->title[0];
}
OREF_FN const char *oref_place(const oref_alert_t *a, int i)
{
    return a->txt + a->off[i];
}
OREF_FN int oref_kind(const oref_alert_t *a)
{
    if (strstr(a->title, "האירוע הסתיים")) {
        return OREF_END;
    }
    if (a->cat == 10) {
        return OREF_UPDATE;
    }
    return OREF_ALERT;
}
// the chosen places in the alert: their numbers in the alert (out), the count
OREF_FN int oref_match(const oref_alert_t *a, const oref_cfg_t *c, int *out, int max)
{
    int n = 0;
    for (int i = 0; i < a->n && n < max; i++) {
        if (oref_cfg_find(c, oref_place(a, i)) >= 0) {
            out[n++] = i;
        }
    }
    return n;
}
