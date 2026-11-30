// qeng, the quest engine of the 2D quests (one copy of the code that they share): the pixel type (native RGB565), the
// byte swap, the color macro and the small math (clamp, lerp, hash, noise).
// Memory: no data.
// The users: STAND-IN, ROOM, FRAME, SIDE B, LAST SHOW, KEEPER. Each app includes this file at one place of its source
// file. The names that the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app
// compiles its own copy with its own values.
#define SWP(c) ((uint16_t)((((uint16_t)(c)) >> 8) | (((uint16_t)(c)) << 8)))
typedef uint16_t kc_t;  // native RGB565
#define KC(h) ((kc_t)(((((h) >> 16) & 0xF8) << 8) | ((((h) >> 8) & 0xFC) << 3) | (((h) & 0xFF) >> 3)))
#define PI_F  3.14159265f

static inline float clampf(float v, float a, float b)
{
    return v < a ? a : v > b ? b : v;
}
static inline float lerpf(float a, float b, float u)
{
    return a + (b - a) * u;
}
static inline float hashf(float n)
{
    float s = sinf(n * 127.1f + 311.7f) * 43758.5453f;
    return s - floorf(s);
}
static inline float noisef(float x)
{
    float i = floorf(x), f = x - i, u = f * f * (3 - 2 * f);
    return lerpf(hashf(i), hashf(i + 1), u);
}
