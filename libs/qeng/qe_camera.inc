// qeng, the quest engine of the 2D quests (one copy of the code that they share): the camera, the parallax of a layer,
// and a screen point into the world.
// Memory: two cam_t and a few floats.
// The users: STAND-IN, ROOM, FRAME, SIDE B, LAST SHOW, KEEPER. Each app includes this file at one place of its source
// file. The names that the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app
// compiles its own copy with its own values.
typedef struct {
    float x, y, s, roll;
} cam_t;
static cam_t C, CT;                 // now and the target
static float C_s0 = 1, C_ax, C_ay;  // the parallax anchor (the play framing of the place)
static float s_shake, s_shx, s_shy;
static void layer(float f)
{
    float s = C_s0 * powf(C.s / C_s0, f);
    float cx = C_ax + (C.x - C_ax) * f, cy = C_ay + (C.y - C_ay) * f;
    float cs = cosf(C.roll), sn = sinf(C.roll);
    M.a = s * cs;
    M.b = s * sn;
    M.c = -s * sn;
    M.d = s * cs;
    M.e = SW / 2.0f + s_shx * f - (M.a * cx + M.c * cy);
    M.f = VIEW_CY + s_shy * f - (M.b * cx + M.d * cy);
}
static void screen_mat(void)
{
    M = (mat_t){1, 0, 0, 1, 0, 0};
}
static void to_world(float sx, float sy, float *wx, float *wy)
{
    layer(1);
    float det = M.a * M.d - M.b * M.c, x = sx - M.e, y = sy - M.f;
    *wx = (M.d * x - M.c * y) / det;
    *wy = (-M.b * x + M.a * y) / det;
}
