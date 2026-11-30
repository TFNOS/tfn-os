// AI LIMITS: the plain C helpers (no ESP-IDF; the host test checks them): base64, SHA-256 for the PKCE
// challenge, a small JSON reader, the times of the servers, the URL texts. (The ABI has no sscanf, strtod and
// cJSON.)

// ---------------------------------------------------------------- base64 (RFC 4648; url: the URL alphabet,
// no '=')

static int b64_enc(const uint8_t *in, int n, char *out, int cap, bool url)
{
    const char *A = url ? "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_"
                        : "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    int o = 0;
    for (int i = 0; i < n; i += 3) {
        const uint32_t v =
                (uint32_t)in[i] << 16 | (i + 1 < n ? (uint32_t)in[i + 1] << 8 : 0) | (i + 2 < n ? in[i + 2] : 0);
        const int k = n - i >= 3 ? 4 : n - i + 1;
        for (int j = 0; j < 4; j++) {
            if (o >= cap - 1) {
                return -1;
            }
            if (j < k) {
                out[o++] = A[(v >> (18 - 6 * j)) & 63];
            } else if (!url) {
                out[o++] = '=';
            }
        }
    }
    out[o] = 0;
    return o;
}

// Both alphabets, with or without '=' (a JWT part has none). The length of the bytes, -1 on a fault.
static int b64_dec(const char *in, int n, uint8_t *out, int cap)
{
    uint32_t v = 0;
    int bits = 0, o = 0;
    for (int i = 0; i < n && in[i] != '='; i++) {
        const char c = in[i];
        int d = c >= 'A' && c <= 'Z'   ? c - 'A'
                : c >= 'a' && c <= 'z' ? c - 'a' + 26
                : c >= '0' && c <= '9' ? c - '0' + 52
                : c == '+' || c == '-' ? 62
                : c == '/' || c == '_' ? 63
                                       : -1;
        if (d < 0) {
            return -1;
        }
        v = v << 6 | (uint32_t)d;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            if (o >= cap) {
                return -1;
            }
            out[o++] = (uint8_t)(v >> bits);
        }
    }
    return o;
}

// ---------------------------------------------------------------- SHA-256 (FIPS 180-4)

static const uint32_t SHA_K[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

#define SHA_ROR(x, n) ((x) >> (n) | (x) << (32 - (n)))

static void sha_block(uint32_t h[8], const uint8_t *p)
{
    uint32_t w[64];
    for (int i = 0; i < 16; i++) {
        w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
    }
    for (int i = 16; i < 64; i++) {
        const uint32_t s0 = SHA_ROR(w[i - 15], 7) ^ SHA_ROR(w[i - 15], 18) ^ (w[i - 15] >> 3);
        const uint32_t s1 = SHA_ROR(w[i - 2], 17) ^ SHA_ROR(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], k = h[7];
    for (int i = 0; i < 64; i++) {
        const uint32_t t1 =
                k + (SHA_ROR(e, 6) ^ SHA_ROR(e, 11) ^ SHA_ROR(e, 25)) + ((e & f) ^ (~e & g)) + SHA_K[i] + w[i];
        const uint32_t t2 = (SHA_ROR(a, 2) ^ SHA_ROR(a, 13) ^ SHA_ROR(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
        k = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }
    h[0] += a;
    h[1] += b;
    h[2] += c;
    h[3] += d;
    h[4] += e;
    h[5] += f;
    h[6] += g;
    h[7] += k;
}

static void sha256(const void *data, size_t len, uint8_t out[32])
{
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    const uint8_t *p = data;
    size_t i = 0;
    for (; i + 64 <= len; i += 64) {
        sha_block(h, p + i);
    }
    uint8_t b[128] = {0};
    const size_t r = len - i;
    memcpy(b, p + i, r);
    b[r] = 0x80;
    const size_t nb = r + 9 > 64 ? 128 : 64;
    const uint64_t bits = (uint64_t)len * 8;
    for (int j = 0; j < 8; j++) {
        b[nb - 1 - j] = (uint8_t)(bits >> (8 * j));
    }
    sha_block(h, b);
    if (nb == 128) {
        sha_block(h, b + 64);
    }
    for (int j = 0; j < 8; j++) {
        out[4 * j] = (uint8_t)(h[j] >> 24);
        out[4 * j + 1] = (uint8_t)(h[j] >> 16);
        out[4 * j + 2] = (uint8_t)(h[j] >> 8);
        out[4 * j + 3] = (uint8_t)h[j];
    }
}

// ---------------------------------------------------------------- a small JSON reader
// The functions take a pointer into a whole JSON text (with its NUL at the end) and give a pointer to a
// value, or NULL. They only read: the answers of the servers stay in their buffer.

static const char *j_ws(const char *p)
{
    while (p && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) {
        p++;
    }
    return p;
}

// the end of the value at p (NULL: not a whole value)
static const char *j_skip(const char *p)
{
    p = j_ws(p);
    if (!p || !*p) {
        return NULL;
    }
    if (*p == '"') {
        for (p++; *p && *p != '"'; p++) {
            if (*p == '\\' && p[1]) {
                p++;
            }
        }
        return *p == '"' ? p + 1 : NULL;
    }
    if (*p == '{' || *p == '[') {
        int depth = 0;
        for (; *p; p++) {
            if (*p == '"') {
                for (p++; *p && *p != '"'; p++) {
                    if (*p == '\\' && p[1]) {
                        p++;
                    }
                }
                if (!*p) {
                    return NULL;
                }
            } else if (*p == '{' || *p == '[') {
                depth++;
            } else if (*p == '}' || *p == ']') {
                if (--depth == 0) {
                    return p + 1;
                }
            }
        }
        return NULL;
    }
    while (*p && *p != ',' && *p != '}' && *p != ']' && *p != ' ' && *p != '\n' && *p != '\r' && *p != '\t') {
        p++;
    }
    return p;
}

// the value of a key of the object at obj (NULL: no such key, or not an object)
static const char *j_get(const char *obj, const char *key)
{
    const char *p = j_ws(obj);
    if (!p || *p != '{') {
        return NULL;
    }
    const size_t kn = strlen(key);
    p = j_ws(p + 1);
    while (p && *p == '"') {
        const char *k = p + 1;
        const char *e = j_skip(p);
        if (!e) {
            return NULL;
        }
        const bool hit = (size_t)(e - 1 - k) == kn && !memcmp(k, key, kn);
        p = j_ws(e);
        if (*p != ':') {
            return NULL;
        }
        const char *v = j_ws(p + 1);
        if (hit) {
            return v;
        }
        p = j_ws(j_skip(v));
        if (!p || *p != ',') {
            return NULL;
        }
        p = j_ws(p + 1);
    }
    return NULL;
}

// a path of keys: "rate_limit.primary_window.used_percent"
static const char *j_path(const char *obj, const char *path)
{
    char k[48];
    const char *v = obj;
    while (v && *path) {
        int n = 0;
        while (*path && *path != '.' && n < (int)sizeof k - 1) {
            k[n++] = *path++;
        }
        k[n] = 0;
        if (*path == '.') {
            path++;
        }
        v = j_get(v, k);
    }
    return v;
}

// the element i of the array at arr (NULL: no such element)
static const char *j_at(const char *arr, int i)
{
    const char *p = j_ws(arr);
    if (!p || *p != '[') {
        return NULL;
    }
    p = j_ws(p + 1);
    if (*p == ']') {
        return NULL;
    }
    for (int k = 0; p && *p; k++) {
        if (k == i) {
            return p;
        }
        p = j_ws(j_skip(p));
        if (!p || *p != ',') {
            return NULL;
        }
        p = j_ws(p + 1);
    }
    return NULL;
}

static bool j_null(const char *v)
{
    return !v || !strncmp(v, "null", 4);
}
static bool j_true(const char *v)
{
    return v && !strncmp(v, "true", 4);
}

// a number (also a number in a string, "12.50"); false: not a number
static bool j_num(const char *v, double *out)
{
    if (!v) {
        return false;
    }
    if (*v == '"') {
        v++;
    }
    bool neg = false;
    if (*v == '-') {
        neg = true;
        v++;
    }
    if (*v < '0' || *v > '9') {
        return false;
    }
    double x = 0;
    while (*v >= '0' && *v <= '9') {
        x = x * 10 + (*v++ - '0');
    }
    if (*v == '.') {
        double f = 0.1;
        for (v++; *v >= '0' && *v <= '9'; v++, f /= 10) {
            x += (*v - '0') * f;
        }
    }
    if (*v == 'e' || *v == 'E') {
        v++;
        bool en = *v == '-';
        if (*v == '-' || *v == '+') {
            v++;
        }
        int e = 0;
        while (*v >= '0' && *v <= '9') {
            e = e * 10 + (*v++ - '0');
        }
        for (int i = 0; i < e && i < 30; i++) {
            x = en ? x / 10 : x * 10;
        }
    }
    *out = neg ? -x : x;
    return true;
}

static int64_t j_i64(const char *v, int64_t def)
{
    double d;
    if (!j_num(v, &d)) {
        return def;
    }
    if (d > 9.0e18) {
        return (int64_t)9.0e18;  // (a cast of a value out of range is undefined: "1e99")
    }
    if (d < -9.0e18) {
        return (int64_t)-9.0e18;
    }
    return (int64_t)d;
}

// a string value into out (the escapes \" \\ \/ \n \t; \uXXXX: an ASCII character or '?'); false: not a
// string
static bool j_str(const char *v, char *out, int cap)
{
    if (!v || *v != '"' || cap < 1) {
        return false;
    }
    int o = 0;
    for (v++; *v && *v != '"'; v++) {
        char c = *v;
        if (c == '\\' && v[1]) {
            c = *++v;
            if (c == 'n') {
                c = '\n';
            } else if (c == 't') {
                c = '\t';
            } else if (c == 'u') {
                int u = 0, k = 0;
                for (; k < 4 && v[1]; k++) {
                    const char h = *++v;
                    u = u * 16 + (h >= '0' && h <= '9'   ? h - '0'
                                  : h >= 'a' && h <= 'f' ? h - 'a' + 10
                                  : h >= 'A' && h <= 'F' ? h - 'A' + 10
                                                         : 0);
                }
                c = u >= 32 && u < 127 ? (char)u : '?';
            }
        }
        if (o < cap - 1) {
            out[o++] = c;
        }
    }
    out[o] = 0;
    return *v == '"';
}

// a text into a JSON string (without the quotes): " \ and the control characters get escapes
static int j_esc(const char *in, char *out, int cap)
{
    int o = 0;
    for (; *in && o < cap - 7; in++) {
        const unsigned char c = (unsigned char)*in;
        if (c == '"' || c == '\\') {
            out[o++] = '\\';
            out[o++] = (char)c;
        } else if (c < 32) {
            o += snprintf(out + o, (size_t)(cap - o), "\\u%04x", c);
        } else {
            out[o++] = (char)c;
        }
    }
    out[o] = 0;
    return o;
}

// ---------------------------------------------------------------- the times

static int64_t days_from_civil(int y, int m, int d)
{
    y -= m <= 2;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (unsigned)((153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1);
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (int64_t)era * 146097 + (int64_t)doe - 719468;
}

static int read_int(const char **p, int n)
{
    int v = 0;
    for (int i = 0; i < n && **p >= '0' && **p <= '9'; i++) {
        v = v * 10 + (*(*p)++ - '0');
    }
    return v;
}

// An ISO time such as "YYYY-MM-DDTHH:MM:SS.ffffff+00:00" (also Z, another offset, no fraction) as Unix s; 0 when it does not read
static int64_t iso_epoch(const char *s)
{
    if (!s) {
        return 0;
    }
    if (*s == '"') {
        s++;
    }
    const char *p = s;
    const int y = read_int(&p, 4);
    if (p - s != 4 || *p++ != '-') {
        return 0;
    }
    const int mo = read_int(&p, 2);
    if (*p++ != '-') {
        return 0;
    }
    const int d = read_int(&p, 2);
    if (*p != 'T' && *p != ' ') {
        return 0;
    }
    p++;
    const int h = read_int(&p, 2);
    if (*p++ != ':') {
        return 0;
    }
    const int mi = read_int(&p, 2);
    int sec = 0;
    if (*p == ':') {
        p++;
        sec = read_int(&p, 2);
    }
    if (*p == '.') {
        for (p++; *p >= '0' && *p <= '9'; p++) {
        }
    }
    int off = 0;
    if (*p == '+' || *p == '-') {
        const int sg = *p++ == '-' ? -1 : 1;
        const int oh = read_int(&p, 2);
        if (*p == ':') {
            p++;
        }
        off = sg * (oh * 3600 + read_int(&p, 2) * 60);
    }
    if (mo < 1 || mo > 12 || d < 1 || d > 31) {
        return 0;
    }
    return days_from_civil(y, mo, d) * 86400 + h * 3600 + mi * 60 + sec - off;
}

// the HTTP date "Tue, 20 Oct 2026 10:02:28 GMT" as Unix s; 0 when it does not read
static int64_t http_date(const char *s)
{
    static const char M[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    const char *p = s ? strchr(s, ',') : NULL;
    if (!p) {
        return 0;
    }
    p++;
    while (*p == ' ') {
        p++;
    }
    const int d = read_int(&p, 2);
    while (*p == ' ') {
        p++;
    }
    int mo = 0;
    for (int i = 0; i < 12; i++) {
        if (!strncmp(p, M + 3 * i, 3)) {
            mo = i + 1;
        }
    }
    if (!mo) {
        return 0;
    }
    p += 3;
    while (*p == ' ') {
        p++;
    }
    const int y = read_int(&p, 4);
    while (*p == ' ') {
        p++;
    }
    const int h = read_int(&p, 2);
    if (*p++ != ':') {
        return 0;
    }
    const int mi = read_int(&p, 2);
    if (*p++ != ':') {
        return 0;
    }
    const int sec = read_int(&p, 2);
    if (y < 2000 || d < 1) {
        return 0;
    }
    return days_from_civil(y, mo, d) * 86400 + h * 3600 + mi * 60 + sec;
}

// ---------------------------------------------------------------- the URL texts

static int url_enc(const char *in, char *out, int cap)
{
    static const char H[] = "0123456789ABCDEF";
    int o = 0;
    for (; *in && o < cap - 4; in++) {
        const unsigned char c = (unsigned char)*in;
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' ||
            c == '.' || c == '~') {
            out[o++] = (char)c;
        } else {
            out[o++] = '%';
            out[o++] = H[c >> 4];
            out[o++] = H[c & 15];
        }
    }
    out[o] = 0;
    return o;
}

static void url_dec(char *s)
{
    char *o = s;
    for (; *s; s++) {
        if (*s == '%' && s[1] && s[2]) {
            int v = 0;
            for (int i = 1; i <= 2; i++) {
                const char h = s[i];
                v = v * 16 + (h >= '0' && h <= '9'   ? h - '0'
                              : h >= 'a' && h <= 'f' ? h - 'a' + 10
                              : h >= 'A' && h <= 'F' ? h - 'A' + 10
                                                     : 0);
            }
            *o++ = (char)v;
            s += 2;
        } else {
            *o++ = *s == '+' ? ' ' : *s;
        }
    }
    *o = 0;
}

// the value of key in a query ("http://x/cb?code=A&state=B", or only "code=A&state=B"), decoded; false: no
// such key
static bool query_get(const char *url, const char *key, char *out, int cap)
{
    const char *q = strchr(url, '?');
    q = q ? q + 1 : url;
    const size_t kn = strlen(key);
    while (q && *q) {
        if (!strncmp(q, key, kn) && q[kn] == '=') {
            q += kn + 1;
            int n = 0;
            while (q[n] && q[n] != '&' && q[n] != '#' && q[n] != ' ' && q[n] != '\r' && q[n] != '\n') {
                n++;
            }
            if (n >= cap) {
                n = cap - 1;
            }
            memcpy(out, q, (size_t)n);
            out[n] = 0;
            url_dec(out);
            return true;
        }
        q = strchr(q, '&');
        if (q) {
            q++;
        }
    }
    return false;
}

// a pasted text without the spaces and line ends at its two ends
static void trim(char *s)
{
    int n = (int)strlen(s), i = 0;
    while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == '\t')) {
        s[--n] = 0;
    }
    while (s[i] == ' ' || s[i] == '\n' || s[i] == '\r' || s[i] == '\t') {
        i++;
    }
    if (i) {
        memmove(s, s + i, (size_t)(n - i + 1));
    }
}
