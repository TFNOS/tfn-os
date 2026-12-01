// qeng, the quest engine of the 2D quests (one copy of the code that they share): a flag that saves, and the start in a
// place.
// Memory: no data.
// The users: STAND-IN, ROOM, FRAME, SIDE B, LAST SHOW. Each app includes this file at one place of its source file. The
// names that the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app compiles its
// own copy with its own values.
static void set_flag(uint64_t f)
{
    s_flags |= f;
    save();
}

// ---------------------------------------------------------------- places and walking
static void enter_place(int p, float x)
{
    s_place = p;
    s_seen |= 1u << p;
    seams_settle();
    s_n.x = clampf(warp(x), walk_x0(), walk_x1());
    s_n.y = 0;
    s_n.tx = s_n.x;
    s_n.walking = false;
    s_pend_hot = -1;
    s_verb = V_NONE;
    s_item = -1;
    s_bag = false;
    s_label_hot = -1;
    s_tape = false;
    cam_snap();
    save();
    s_strip_soon = true;
}
