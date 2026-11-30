// qeng, the quest engine of the 2D quests (one copy of the code that they share): an action into the queue, the line of
// a person, the busy test and the flags.
// Memory: no data.
// The users: STAND-IN, ROOM, FRAME, SIDE B, LAST SHOW, KEEPER. Each app includes this file at one place of its source
// file. The names that the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app
// compiles its own copy with its own values.
static void op(int o, int a, int b)
{
    if (s_qn < QE_QMAX) {
        s_q[s_qn++] = (op_t){(uint8_t)o, (int16_t)a, (int16_t)b};
    }
}
static void say(int who, int line)
{
    op(OP_SAY, who, line);
}
static bool busy(void)
{
    return s_qi < s_qn;
}
static bool flag(uint64_t f)
{
    return (s_flags & f) != 0;
}
#ifndef QE_NO_PLACE  // an app with its own places and saves (no qe_place.inc) sets this mark
static void set_flag(uint64_t f);
#endif
