// NOTEPAD (UTIL; the Tab5 only, with the Tab5 keyboard): notes as text files.
// The task: the app task of TFN OS calls the hooks of app_notepad.
// The memory: the file statics; the list of the notes, the text and the line table are in PSRAM: they come at
// the first enter and stay for the next one.
//
//  - THE LIST: the notes of the folder (/sdcard/notes, or /data/notes with no card), the newest first, each with its
//    first line. NEW makes a note. A tap (or the arrows and ENTER) opens a note.
//  - THE EDITOR: the text with word wrap and a cursor. The keyboard: letters, ENTER (a new line), BACKSPACE, DELETE,
//    the arrows, HOME / END (the line), PGUP / PGDN, CTRL+HOME / CTRL+END (the text), TAB (4 spaces), CTRL+S (save),
//    ESC (save, back to the list). A tap puts the cursor; a drag scrolls. TYPE opens the keyboard of the screen (no
//    keyboard on the board): its text goes in at the cursor. The note saves itself 3 s after the last change and at
//    each leave. DELETE asks for a second tap.
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "tfn/app.h"
#include "tfn/audio.h"
#include "tfn/board.h"
#include "esp_heap_caps.h"
#include "tfn/gfx.h"
#include "tfn/input.h"
#include "tfn/kbd.h"
#include "tfn/kfont.h"
#include "tfn/mfont.h"
#include "tfn/uikit.h"

#define TXT_MAX    (128 * 1024)  // the size of a note at most
#define NL_MAX     8192          // the wrapped lines at most
#define NOTES_MAX  200
#define BAR_H      44
#define MARGIN     14
#define SAVE_MS    3000
#define DEL_ARM_MS 3000
// the text: KF_TEXT (Rubik: small letters too; the mfont fonts of the system have only capitals and digits)
#define TF (&KF_TEXT)

enum {
    MD_LIST,
    MD_EDIT
};
static int s_mode;
static char s_dir[24];
// the list
typedef struct {
    char name[24];
    char title[48];
} note_t;
static note_t *s_notes;
static int s_nnotes, s_sel, s_list_top;
// the editor
static char *s_txt;
static int s_len, s_cur, s_top;  // the length, the cursor (a byte), the first line on the screen
static int *s_ls;                // the start of each wrapped line
static int s_nl;
static bool s_wrap_ok;
static int s_goal_x = -1;  // the x that UP / DOWN keep
static char s_file[48];    // the name of the note in the folder
static bool s_dirty;
static int64_t s_now, s_edit_at, s_saved_at = -100000, s_del_arm = -100000;
static int s_drag_y, s_drag_top;
static bool s_drag;
static char s_kbuf[256];  // the text of the keyboard of the screen (TYPE)
static bool s_kb;

// ---------------------------------------------------------------- the folder and the files
static void dir_pick(void)
{
    snprintf(s_dir, sizeof s_dir, "%s", board_sd_mounted() ? "/sdcard/notes" : "/data/notes");
#ifdef _WIN32
    mkdir(s_dir);  // (the host tools on Windows)
#else
    mkdir(s_dir, 0775);
#endif
}
static int note_cmp(const void *a, const void *b)
{
    return -strcmp(((const note_t *)a)->name, ((const note_t *)b)->name);
}
static void list_load(void)
{
    s_nnotes = 0;
    if (!s_notes) {
        s_notes = heap_caps_malloc(sizeof(note_t) * NOTES_MAX, MALLOC_CAP_SPIRAM);
    }
    if (!s_notes) {
        return;
    }
    DIR *d = opendir(s_dir);
    if (!d) {
        return;
    }
    struct dirent *de;
    while ((de = readdir(d)) && s_nnotes < NOTES_MAX) {
        size_t n = strlen(de->d_name);
        if (n < 5 || n >= sizeof s_notes[0].name || strcmp(de->d_name + n - 4, ".txt")) {
            continue;
        }
        note_t *t = &s_notes[s_nnotes++];
        snprintf(t->name, sizeof t->name, "%s", de->d_name);
        t->title[0] = 0;
        char p[64];
        snprintf(p, sizeof p, "%s/%s", s_dir, t->name);
        FILE *f = fopen(p, "rb");
        if (f) {
            size_t k = fread(t->title, 1, sizeof t->title - 1, f);
            fclose(f);
            t->title[k] = 0;
            for (size_t i = 0; i < k; i++) {
                if (t->title[i] == '\n' || t->title[i] == '\r') {
                    t->title[i] = 0;
                    break;
                }
            }
        }
        if (!t->title[0]) {
            snprintf(t->title, sizeof t->title, "(EMPTY)");
        }
    }
    closedir(d);
    qsort(s_notes, (size_t)s_nnotes, sizeof(note_t), note_cmp);
    if (s_sel >= s_nnotes) {
        s_sel = s_nnotes - 1;
    }
    if (s_sel < 0) {
        s_sel = 0;
    }
}
static void note_save(void)
{
    if (!s_txt || !s_file[0]) {
        return;
    }
    char p[80];
    snprintf(p, sizeof p, "%s/%s", s_dir, s_file);
    FILE *f = fopen(p, "wb");
    if (!f) {
        return;
    }
    fwrite(s_txt, 1, (size_t)s_len, f);
    fclose(f);
    s_dirty = false;
    s_saved_at = s_now;
}
static bool note_load(const char *name)
{
    char p[80];
    snprintf(p, sizeof p, "%s/%s", s_dir, name);
    FILE *f = fopen(p, "rb");
    s_len = 0;
    if (f) {
        s_len = (int)fread(s_txt, 1, TXT_MAX - 1, f);
        fclose(f);
    }
    s_txt[s_len] = 0;
    // (the line ends of a PC: \r\n -> \n)
    int w = 0;
    for (int r = 0; r < s_len; r++) {
        if (s_txt[r] != '\r') {
            s_txt[w++] = s_txt[r];
        }
    }
    s_len = w;
    s_txt[s_len] = 0;
    snprintf(s_file, sizeof s_file, "%s", name);
    s_cur = s_len;
    s_top = 0;
    s_dirty = false;
    s_wrap_ok = false;
    s_goal_x = -1;
    return f != NULL;
}
static void note_new(void)
{
    // the next free name NOTE-0001.txt ...
    int hi = 0;
    for (int i = 0; i < s_nnotes; i++) {
        if (strncmp(s_notes[i].name, "NOTE-", 5)) {
            continue;
        }
        int v = atoi(s_notes[i].name + 5);  // (the app files have no sscanf)
        if (v > hi) {
            hi = v;
        }
    }
    snprintf(s_file, sizeof s_file, "NOTE-%04d.txt", hi + 1);
    s_len = s_cur = s_top = 0;
    s_txt[0] = 0;
    s_dirty = true;  // (it saves itself: the note shows in the list)
    s_edit_at = s_now;
    s_wrap_ok = false;
    s_goal_x = -1;
    s_mode = MD_EDIT;
}

// ---------------------------------------------------------------- the text
static int u8len(unsigned char c)
{
    return c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
}
static int cp_at(int i, int *n)
{
    unsigned char c = (unsigned char)s_txt[i];
    *n = u8len(c);
    if (i + *n > s_len) {
        *n = 1;
    }
    if (*n == 1) {
        return c;
    }
    int cp = c & (0x3F >> (*n - 1));
    for (int k = 1; k < *n; k++) {
        cp = cp << 6 | (s_txt[i + k] & 0x3F);
    }
    return cp;
}
// the advance of a letter in 1/4 px (the glyph of KF_TEXT; the ASCII ones kept in a table)
static int16_t s_adv[128];
static int adv4(int cp)
{
    if (cp == '\t') {
        cp = ' ';
    }
    if (cp < 128 && s_adv[cp]) {
        return s_adv[cp];
    }
    int a = TF->asc * 2;  // (no glyph: half the height)
    for (int i = 0; i < TF->n; i++) {
        if (TF->g[i].cp == cp) {
            a = TF->g[i].adv4;
            break;
        }
    }
    if (cp == ' ' && a == TF->asc * 2) {
        a = TF->asc * 4 / 3;
    }
    if (cp < 128) {
        s_adv[cp] = (int16_t)a;
    }
    return a;
}
static int cp_w(int cp)
{
    return (adv4(cp) + 2) / 4;
}
static int text_w(void)
{
    return gfx_w - 2 * MARGIN - 8;
}
static int view_lines(void)
{
    return (gfx_h - BAR_H - 8) / TF->line;
}
// the wrapped lines: a break at the last space that fits, else in the word
static void wrap(void)
{
    if (s_wrap_ok) {
        return;
    }
    s_nl = 0;
    const int W = text_w();
    int i = 0;
    while (s_nl < NL_MAX) {
        s_ls[s_nl++] = i;
        int x = 0, sp = -1;
        while (i < s_len && s_txt[i] != '\n') {
            int n, cp = cp_at(i, &n), w = cp_w(cp);
            if (x + w > W && x > 0) {
                break;
            }
            if (cp == ' ') {
                sp = i + 1;
            }
            x += w;
            i += n;
        }
        if (i >= s_len) {
            break;
        }
        if (s_txt[i] == '\n') {
            i++;
            continue;
        }
        if (sp > s_ls[s_nl - 1]) {
            i = sp;  // (the word goes to the next line)
        }
    }
    s_wrap_ok = true;
}
static int line_end(int l)
{
    return l + 1 < s_nl ? s_ls[l + 1] : s_len;
}
static int line_of(int pos)
{
    int lo = 0, hi = s_nl - 1;
    while (lo < hi) {
        int m = (lo + hi + 1) / 2;
        if (s_ls[m] <= pos) {
            lo = m;
        } else {
            hi = m - 1;
        }
    }
    return lo;
}
// the x of a position in its line, and the position of an x in a line
static int pos_x(int pos)
{
    int l = line_of(pos), x4 = 0;
    for (int i = s_ls[l]; i < pos;) {
        int n, cp = cp_at(i, &n);
        x4 += adv4(cp);
        i += n;
    }
    return (x4 + 2) / 4;
}
static int x_pos(int l, int x)
{
    int i = s_ls[l], e = line_end(l), cx = 0;
    if (e > i && (s_txt[e - 1] == '\n' || (e < s_len && s_txt[e - 1] == ' '))) {
        e--;  // (not past the end of the line)
    }
    while (i < e) {
        int n, cp = cp_at(i, &n), w = cp_w(cp);
        if (cx + w / 2 > x) {
            break;
        }
        cx += w;
        i += n;
    }
    return i;
}
static void changed(void)
{
    s_dirty = true;
    s_edit_at = s_now;
    s_wrap_ok = false;
}
static void ins(const char *s, int n)
{
    if (s_len + n >= TXT_MAX) {
        return;
    }
    memmove(s_txt + s_cur + n, s_txt + s_cur, (size_t)(s_len - s_cur + 1));
    memcpy(s_txt + s_cur, s, (size_t)n);
    s_len += n;
    s_cur += n;
    changed();
}
static void del(int a, int b)
{
    if (a < 0 || b > s_len || a >= b) {
        return;
    }
    memmove(s_txt + a, s_txt + b, (size_t)(s_len - b + 1));
    s_len -= b - a;
    s_cur = a;
    changed();
}
static int prev_pos(int p)
{
    if (p <= 0) {
        return 0;
    }
    p--;
    while (p > 0 && ((unsigned char)s_txt[p] & 0xC0) == 0x80) {
        p--;
    }
    return p;
}
static int next_pos(int p)
{
    return p >= s_len ? s_len : p + u8len((unsigned char)s_txt[p]) > s_len ? s_len : p + u8len((unsigned char)s_txt[p]);
}
static void cur_show(void)
{
    wrap();
    int l = line_of(s_cur), v = view_lines();
    if (l < s_top) {
        s_top = l;
    } else if (l >= s_top + v) {
        s_top = l - v + 1;
    }
    if (s_top < 0) {
        s_top = 0;
    }
}

// ---------------------------------------------------------------- the keys
static void edit_key(int key, int mods)
{
    wrap();
    bool vert = false;
    if (key == INK_ESC) {
        if (s_dirty) {
            note_save();
        }
        s_mode = MD_LIST;
        list_load();
        sfx_ui(SFX_BACK);
        return;
    }
    if ((mods & INM_CTRL) && (key == 's' || key == 'S')) {
        note_save();
        sfx_ui(SFX_TICK);
        return;
    }
    switch (key) {
    case INK_ENTER:
        ins("\n", 1);
        break;
    case INK_TAB:
        ins("    ", 4);
        break;
    case INK_BKSP:
        if (s_cur > 0) {
            del(prev_pos(s_cur), s_cur);
        }
        break;
    case INK_DEL:
        if (s_cur < s_len) {
            del(s_cur, next_pos(s_cur));
        }
        break;
    case INK_LEFT:
        s_cur = prev_pos(s_cur);
        break;
    case INK_RIGHT:
        s_cur = next_pos(s_cur);
        break;
    case INK_HOME:
        s_cur = (mods & INM_CTRL) ? 0 : s_ls[line_of(s_cur)];
        break;
    case INK_END: {
        if (mods & INM_CTRL) {
            s_cur = s_len;
            break;
        }
        int l = line_of(s_cur), e = line_end(l);
        if (e > s_ls[l] && e < s_len && (s_txt[e - 1] == '\n' || s_txt[e - 1] == ' ')) {
            e--;
        } else if (e > s_ls[l] && e == s_len && s_txt[e - 1] == '\n') {
            e--;
        }
        s_cur = e;
        break;
    }
    case INK_UP:
    case INK_DOWN:
    case INK_PGUP:
    case INK_PGDN: {
        int l = line_of(s_cur), d = key == INK_UP     ? -1
                                    : key == INK_DOWN ? 1
                                    : key == INK_PGUP ? -view_lines()
                                                      : view_lines();
        if (s_goal_x < 0) {
            s_goal_x = pos_x(s_cur);
        }
        int t = l + d;
        if (t < 0) {
            t = 0;
        }
        if (t >= s_nl) {
            t = s_nl - 1;
        }
        s_cur = t == l && d < 0 ? 0 : t == l && d > 0 ? s_len : x_pos(t, s_goal_x);
        vert = true;
        break;
    }
    default:
        if (key >= 32 && key < 127 && !(mods & (INM_CTRL | INM_ALT))) {
            char c = (char)key;
            ins(&c, 1);
        }
        break;
    }
    if (!vert) {
        s_goal_x = -1;
    }
    cur_show();
}
static void list_key(int key)
{
    if (key == INK_UP && s_sel > 0) {
        s_sel--;
    } else if (key == INK_DOWN && s_sel < s_nnotes - 1) {
        s_sel++;
    } else if (key == INK_ENTER && s_sel < s_nnotes) {
        if (note_load(s_notes[s_sel].name)) {
            s_mode = MD_EDIT;
            cur_show();
            sfx_ui(SFX_CLICK);
        }
        return;
    } else if (key == 'n' || key == 'N') {
        note_new();
        sfx_ui(SFX_CLICK);
        return;
    } else {
        return;
    }
    int v = (gfx_h - BAR_H - 8) / 46;
    if (s_sel < s_list_top) {
        s_list_top = s_sel;
    }
    if (s_sel >= s_list_top + v) {
        s_list_top = s_sel - v + 1;
    }
    sfx_ui(SFX_TICK);
}

// ---------------------------------------------------------------- the bar
typedef struct {
    int x, w;
    const char *t;
} btn_t;
// the buttons of the bar (right to left); n: the count
static int bar_btns(btn_t *b)
{
    int n = 0, x = gfx_w - 8;
    const char *L[4];
    int k = 0;
    if (s_mode == MD_LIST) {
        L[k++] = "NEW";
    } else {
        L[k++] = "TYPE";
        L[k++] = s_now - s_del_arm < DEL_ARM_MS ? "TAP AGAIN" : "DELETE";
        L[k++] = "NOTES";
    }
    for (int i = 0; i < k; i++) {
        int w = mf_width(&MF_N16, L[i], 0) + 26;
        x -= w;
        b[n++] = (btn_t){x, w, L[i]};
        x -= 8;
    }
    return n;
}
static int bar_hit(int x, int y)
{
    if (y >= BAR_H) {
        return -1;
    }
    btn_t b[4];
    int n = bar_btns(b);
    for (int i = 0; i < n; i++) {
        if (x >= b[i].x - 4 && x < b[i].x + b[i].w + 4) {
            return i;
        }
    }
    return -1;
}
static void bar_act(int i)
{
    btn_t b[4];
    bar_btns(b);
    const char *t = b[i].t;
    if (!strcmp(t, "NEW")) {
        note_new();
        sfx_ui(SFX_CLICK);
    } else if (!strcmp(t, "NOTES")) {
        if (s_dirty) {
            note_save();
        }
        s_mode = MD_LIST;
        list_load();
        sfx_ui(SFX_BACK);
    } else if (!strcmp(t, "TYPE")) {
        s_kbuf[0] = 0;
        kbd_open("TYPE (IT GOES IN AT THE CURSOR)", s_kbuf, sizeof s_kbuf, false);
        kbd_set_ok_question("");
        s_kb = true;
    } else if (!strcmp(t, "DELETE")) {
        s_del_arm = s_now;
        sfx_ui(SFX_TICK);
    } else if (!strcmp(t, "TAP AGAIN")) {
        char p[80];
        snprintf(p, sizeof p, "%s/%s", s_dir, s_file);
        unlink(p);
        s_dirty = false;
        s_file[0] = 0;
        s_del_arm = -100000;
        s_mode = MD_LIST;
        list_load();
        sfx_ui(SFX_BACK);
    }
}

// ---------------------------------------------------------------- the app
static void enter(int64_t now)
{
    s_now = now;
    dir_pick();
    if (!s_txt) {
        s_txt = heap_caps_malloc(TXT_MAX, MALLOC_CAP_SPIRAM);
    }
    if (!s_ls) {
        s_ls = heap_caps_malloc(sizeof(int) * NL_MAX, MALLOC_CAP_SPIRAM);
    }
    s_mode = MD_LIST;
    s_kb = false;
    list_load();
}
static void leave(void)
{
    if (s_mode == MD_EDIT && s_dirty) {
        note_save();
    }
}
static void input(const input_event_t *ev)
{
    if (!s_txt || !s_ls) {
        return;
    }
    if (s_kb) {
        int r = kbd_input(ev);
        if (r != KBD_NONE) {
            s_kb = false;
            if (r == KBD_OK && s_kbuf[0]) {
                wrap();
                ins(s_kbuf, (int)strlen(s_kbuf));
                cur_show();
            }
        }
        return;
    }
    if (ev->kind == IN_KEY) {
        if (s_mode == MD_EDIT) {
            edit_key(ev->x, ev->y);
        } else {
            list_key(ev->x);
        }
        return;
    }
    if (ev->kind == IN_TAP) {
        int b = bar_hit(ev->x, ev->y);
        if (b >= 0) {
            bar_act(b);
            return;
        }
        if (ev->y < BAR_H) {
            return;
        }
        if (s_mode == MD_LIST) {
            int i = s_list_top + (ev->y - BAR_H - 4) / 46;
            if (i >= 0 && i < s_nnotes && note_load(s_notes[i].name)) {
                s_sel = i;
                s_mode = MD_EDIT;
                cur_show();
                sfx_ui(SFX_CLICK);
            }
        } else {
            wrap();
            int l = s_top + (ev->y - BAR_H - 4) / TF->line;
            if (l >= s_nl) {
                s_cur = s_len;
            } else if (l >= 0) {
                s_cur = x_pos(l, ev->x - MARGIN);
            }
            s_goal_x = -1;
        }
        return;
    }
    if (ev->kind == IN_DOWN) {
        s_drag = false;
        s_drag_y = ev->y;
        s_drag_top = s_mode == MD_EDIT ? s_top : s_list_top;
    } else if (ev->kind == IN_MOVE && ev->y >= BAR_H) {
        int dy = ev->y - s_drag_y;
        if (!s_drag && (dy > 12 || dy < -12)) {
            s_drag = true;
            input_tap_cancel();
        }
        if (s_drag) {
            if (s_mode == MD_EDIT) {
                wrap();
                int t = s_drag_top - dy / TF->line, mx = s_nl - view_lines();
                s_top = t<0 ? 0 : t>(mx > 0 ? mx : 0) ? (mx > 0 ? mx : 0) : t;
            } else {
                int t = s_drag_top - dy / 46, mx = s_nnotes - (gfx_h - BAR_H - 8) / 46;
                s_list_top = t<0 ? 0 : t>(mx > 0 ? mx : 0) ? (mx > 0 ? mx : 0) : t;
            }
        }
    }
}
static void update(int64_t now)
{
    s_now = now;
    if (s_mode == MD_EDIT && s_dirty && now - s_edit_at > SAVE_MS) {
        note_save();
    }
}
static void render(int64_t now)
{
    if (s_kb) {
        kbd_render(now);
        return;
    }
    const uint16_t paper = rgb(250, 246, 226), ink = rgb(30, 32, 40), rule = rgb(222, 214, 180);
    gfx_fill(s_mode == MD_EDIT ? paper : rgb(36, 38, 48));
    // the bar
    gfx_fill_rect(0, 0, gfx_w, BAR_H, rgb(242, 196, 64));
    char title[64];
    if (s_mode == MD_LIST) {
        snprintf(title, sizeof title, "NOTEPAD  (%d)", s_nnotes);
    } else {
        snprintf(title, sizeof title, "%s%s", s_file, s_dirty ? " *" : s_now - s_saved_at < 1500 ? "  SAVED" : "");
    }
    mf_text(&MF_N20, 12, 29, title, rgb(40, 30, 10), 255, 0);
    btn_t b[4];
    int n = bar_btns(b);
    for (int i = 0; i < n; i++) {
        bool warn = !strcmp(b[i].t, "TAP AGAIN");
        ui_rrect(b[i].x, 6, b[i].w, BAR_H - 12, 8, warn ? rgb(200, 40, 40) : rgb(60, 50, 30));
        mf_text_c(&MF_N16, b[i].x + b[i].w / 2, 28, b[i].t, rgb(255, 250, 230), 255, 0);
    }
    if (!s_txt || !s_ls) {
        mf_text(&MF_N20, 20, 100, "NO MEMORY", rgb(255, 200, 200), 255, 0);
        return;
    }
    if (s_mode == MD_LIST) {
        if (!s_nnotes) {
            mf_text(&MF_N20, 24, BAR_H + 60, "NO NOTES YET. NEW (OR THE KEY N) MAKES ONE.", rgb(220, 220, 230), 255, 0);
        }
        const int rows = (gfx_h - BAR_H - 8) / 46;
        for (int r = 0; r < rows && s_list_top + r < s_nnotes; r++) {
            int i = s_list_top + r, y = BAR_H + 4 + r * 46;
            ui_rrect(8, y, gfx_w - 16, 42, 8, i == s_sel ? rgb(80, 84, 110) : rgb(52, 54, 66));
            char t[52];
            snprintf(t, sizeof t, "%s", s_notes[i].title);
            while (ui_text_w(TF, t) > gfx_w - 180 && strlen(t) > 3) {
                t[strlen(t) - 1] = 0;
            }
            ui_text_c(TF, 22 + ui_text_w(TF, t) / 2, y + 28, t, rgb(245, 245, 250));
            mf_text(&MF_N16, gfx_w - 150, y + 27, s_notes[i].name, rgb(170, 175, 190), 255, 0);
        }
        return;
    }
    // the editor
    wrap();
    const int v = view_lines(), y0 = BAR_H + 4;
    char line[512];
    for (int r = 0; r < v; r++) {
        int l = s_top + r, base = y0 + (r + 1) * TF->line - 6;
        gfx_fill_rect(MARGIN, base + 5, gfx_w - 2 * MARGIN, 1, rule);
        if (l >= s_nl) {
            continue;
        }
        int a = s_ls[l], e = line_end(l), k = 0;
        for (int i = a; i < e && k < (int)sizeof line - 1; i++) {
            if (s_txt[i] != '\n') {
                line[k++] = s_txt[i] == '\t' ? ' ' : s_txt[i];
            }
        }
        line[k] = 0;
        int w = ui_text_w(TF, line);
        ui_text_c(TF, MARGIN + w / 2, base, line, ink);  // (the app files have ui_text_c, not ui_text)
    }
    // the cursor (it blinks)
    int cl = line_of(s_cur);
    if (cl >= s_top && cl < s_top + v && (now / 500) % 2 == 0) {
        int x = MARGIN + pos_x(s_cur), y = y0 + (cl - s_top) * TF->line + 4;
        gfx_fill_rect(x, y, 2, TF->line - 4, rgb(220, 40, 40));
    }
    // the scroll bar
    if (s_nl > v) {
        int h = gfx_h - y0 - 8, bh = h * v / s_nl, by = y0 + (h - bh) * s_top / (s_nl - v);
        gfx_fill_rect(gfx_w - 8, by, 4, bh < 16 ? 16 : bh, rgb(190, 180, 140));
    }
}
// the icon: a yellow pad with lines and a pencil
static void icon(int x, int y, int s)
{
    int m = s / 8;
    ui_rrect(x + m, y + m, s - 2 * m, s - 2 * m, s / 10, rgb(250, 228, 120));
    gfx_fill_rect(x + m, y + m, s - 2 * m, s / 7, rgb(220, 80, 60));
    for (int k = 0; k < 4; k++) {
        gfx_fill_rect(x + 2 * m, y + m + s / 7 + (k + 1) * s / 8, s - 4 * m, s / 40 + 1, rgb(150, 130, 90));
    }
    for (int k = 0; k < s / 3; k++) {
        gfx_fill_rect(x + s - 2 * m - k, y + s / 3 + k, s / 14 + 1, s / 14 + 1, rgb(60, 60, 70));
    }
}

const app_t app_notepad = {
        .name = "NOTEPAD",
        .landscape = true,
        .enter = enter,
        .leave = leave,
        .input = input,
        .update = update,
        .render = render,
        .draw_icon = icon,
};
