// qeng, the quest engine of the 2D quests (one copy of the code that they share): the action queue of the scripts, and
// the time of each draw stage.
// Memory: QE_QMAX actions of 6 bytes (48 when the app gives no value), and 8 counters of time.
// The users: STAND-IN, ROOM, FRAME, SIDE B, LAST SHOW, KEEPER. Each app includes this file at one place of its source
// file. The names that the code uses (SW, SH, kc_t, rc_t, the colors, the places ...) come from the app: each app
// compiles its own copy with its own values.
typedef struct {
    uint8_t op;
    int16_t a, b;
} op_t;
#ifndef QE_QMAX
#define QE_QMAX 48  // the length of the action queue (an app can set it before the include)
#endif
static op_t s_q[QE_QMAX];
// the time of each draw stage (us), for the speed log
static int64_t s_prof[8], s_prof_t, s_prof_t0;
static void prof(int i)
{
    int64_t n = esp_timer_get_time();
    s_prof[i] += n - s_prof_t;
    s_prof_t = n;
}
static int s_qn, s_qi;
static bool s_op_on;
static float s_op_t, s_op_len;
static int s_say_who = -1, s_say_line;
