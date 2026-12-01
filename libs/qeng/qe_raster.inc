// qeng, the quest engine of the 2D quests (one copy of the code that they share): the raster state: one context for
// each CPU core and the names of its fields, the byte order of the pixels, the world matrix M and the clip.
// Memory: s_rc[2] (two rc_t of the app, in its .bss) and a few words.
// The users: STAND-IN, ROOM, FRAME, SIDE B, LAST SHOW, KEEPER. Each app includes this file at one place of its source
// file. The names that the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app
// compiles its own copy with its own values.
static rc_t s_rc[2];
static rc_t *RC = &s_rc[0];
#define s_fb     (RC->fb)
#define s_st     (RC->st)
#define s_row0   (RC->row0)
#define s_cx0    (RC->cx0)
#define s_cy0    (RC->cy0)
#define s_cx1    (RC->cx1)
#define s_cy1    (RC->cy1)
#define s_pm     (RC->pm)
#define s_pa     (RC->pa)
#define s_pc     (RC->pc)
#define s_bx     (RC->bx)
#define s_by     (RC->by)
#define s_bux    (RC->bux)
#define s_buy    (RC->buy)
#define s_bil    (RC->bil)
#define s_ea     (RC->ea)
#define s_eb     (RC->eb)
#define s_ed     (RC->ed)
#define s_head   (RC->head)
#define s_act    (RC->act)
#define s_xs     (RC->xs)
#define PX(x, y) (&s_fb[((y) - s_row0) * s_st + (x)])
static bool s_rec;   // true: the leaf draws go into the display list (drawn band by band later)
static bool s_lcdo;  // true: the pixels are in the LCD byte order (the direct drawing); else native (bands)
#define RDP(p) (s_lcdo ? SWP(*(p)) : *(p))
#define WRV(v) (s_lcdo ? SWP(v) : (uint16_t)(v))
typedef struct {
    float a, b, c, d, e, f;
} mat_t;  // x' = a x + c y + e, y' = b x + d y + f
static mat_t M = {1, 0, 0, 1, 0, 0};
static void clip_all(void)
{
    s_cx0 = 0;
    s_cy0 = 0;
    s_cx1 = SW;
    s_cy1 = SH;
}
__attribute__((unused)) static void clip_rect(int x0, int y0, int x1, int y1)
{
    s_cx0 = x0 < 0 ? 0 : x0;
    s_cy0 = y0 < 0 ? 0 : y0;
    s_cx1 = x1 > SW ? SW : x1;
    s_cy1 = y1 > SH ? SH : y1;
}
