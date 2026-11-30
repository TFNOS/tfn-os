// qeng, the quest engine of the 2D quests (one copy of the code that they share): the walk to a point (a run to a far
// target).
// Memory: no data.
// The users: STAND-IN, ROOM, FRAME. Each app includes this file at one place of its source file. The names that the
// code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app compiles its own copy with its
// own values.
#define RUN_FAR  350
#define ACT_NEAR 40
static void walk_to(float x)
{
    s_n.tx = clampf(x, walk_x0(), walk_x1());
    if (fabsf(s_n.tx - s_n.x) > 2) {
        s_n.walking = true;
        s_n.face = s_n.tx > s_n.x ? 1 : -1;
    }
    if (fabsf(s_n.tx - s_n.x) > RUN_FAR) {
        s_n.run = true;
    }
}
