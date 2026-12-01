// qeng, the quest engine of the 2D quests (one copy of the code that they share): the end test of an action of the
// queue.
// Memory: no data.
// The users: STAND-IN, ROOM, FRAME, SIDE B, LAST SHOW. Each app includes this file at one place of its source file. The
// names that the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app compiles its
// own copy with its own values.
static bool op_done(const op_t *o)
{
    switch (o->op) {
    case OP_SAY:
    case OP_WAIT:
        return s_op_t >= s_op_len;
    case OP_WALK:
        return !s_n.walking;
    case OP_NPC:
        return !npc_walking(o->a);
    case OP_EVENT:
        return !(o->a == EV_CARD && s_card) && !mode_holds();
    default:
        return true;
    }
}
