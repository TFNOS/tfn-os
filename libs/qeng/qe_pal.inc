// qeng, the quest engine of the 2D quests (one copy of the code that they share): the palette of the time of the day
// and the mix of two palette colors.
// Memory: the palette (PK_N colors) and the tint.
// The users: STAND-IN, ROOM, FRAME, SIDE B, LAST SHOW. Each app includes this file at one place of its source file. The
// names that the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app compiles its
// own copy with its own values.
static kc_t s_pal[PK_N];
static float s_tod = -1;  // the time of the day of s_pal: 0 morning, 1 afternoon gold, 2 evening
static kc_t s_tint_c;     // the light of the time (tint)
static int s_tint_a;
static kc_t pal_mix(uint32_t a, uint32_t b, float u)
{
    int r = (int)lerpf((float)((a >> 16) & 255), (float)((b >> 16) & 255), u),
        g = (int)lerpf((float)((a >> 8) & 255), (float)((b >> 8) & 255), u),
        bl = (int)lerpf((float)(a & 255), (float)(b & 255), u);
    return KC(((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)bl);
}
