// qeng, the quest engine of the 2D quests (one copy of the code that they share): the tint of the time of the day, and
// the names of the palette colors.
// Memory: no data of its own (s_pal and the tint are in the app).
// The users: STAND-IN, ROOM, FRAME, SIDE B, LAST SHOW. Each app includes this file at one place of its source file. The
// names that the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app compiles its
// own copy with its own values.
static kc_t tint(kc_t c)
{
    return s_tint_a > 0 ? mix(c, s_tint_c, (uint32_t)s_tint_a) : c;
}
#define T(h)     tint(KC(h))
#define C_SKY    s_pal[PK_SKY]
#define C_SKY2   s_pal[PK_SKY2]
#define C_WALL   s_pal[PK_WALL]
#define C_LIGHT  s_pal[PK_LIGHT]
#define C_SHADE  s_pal[PK_SHADE]
#define C_DEEP   s_pal[PK_DEEP]
#define C_BLUE   s_pal[PK_BLUE]
#define C_TEAL   s_pal[PK_TEAL]
#define C_TEALD  s_pal[PK_TEALD]
#define C_CORAL  s_pal[PK_CORAL]
#define C_YELLOW s_pal[PK_YELLOW]
#define C_GROUND s_pal[PK_GROUND]
#define C_PAPER  s_pal[PK_PAPER]
#define C_INK    s_pal[PK_INK]
#define C_LEAF   s_pal[PK_LEAF]
#define C_WIN    s_pal[PK_WIN]
#define C_SUN    s_pal[PK_SUN]
