// qeng, the quest engine of the 2D quests (one copy of the code that they share): the line wrap of a text into a width.
// Memory: no data.
// The users: STAND-IN, ROOM, FRAME, SIDE B, LAST SHOW, KEEPER. Each app includes this file at one place of its source
// file. The names that the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app
// compiles its own copy with its own values.
typedef struct {
    const char *s;
    int n;
} span_t;
static int wrap(const kfont_t *f, const char *s, int maxw, span_t *out, int maxl)
{
    int nl = 0;
    const char *ls = s, *p = s, *last_ok = NULL;
    while (nl < maxl) {
        const char *sp = strchr(p, ' ');
        const char *we = sp ? sp : s + strlen(s);
        if (text_w(f, ls, (int)(we - ls)) > maxw && last_ok) {
            out[nl].s = ls;
            out[nl].n = (int)(last_ok - ls);
            nl++;
            ls = last_ok + 1;
            p = ls;
            last_ok = NULL;
            continue;
        }
        if (!sp) {
            out[nl].s = ls;
            out[nl].n = (int)(we - ls);
            nl++;
            break;
        }
        last_ok = sp;
        p = sp + 1;
    }
    return nl;
}
