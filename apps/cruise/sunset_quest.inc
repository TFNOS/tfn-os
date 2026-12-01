// ONE MORE SUNSET: a time-loop quest on the Tel Aviv promenade of CRUISE (this file is included in
// app_cruise.c: it uses the renderer, the art, the people and the music of CRUISE).
//
// The story: ADAM wants to ask NOA to marry him at the green flash, at the lifeguard tower. Every
// evening something goes wrong. At the first star the evening starts again (a rewind). Only you and
// your dog PITA remember. One loop is 3 minutes: the golden hour to the flash (110 s), then dusk to
// the first star. MAYA, the kid, made a wish at the first star: "one more sunset" (the twist).
//
// What goes wrong, and a way to change it:
// - 6:16 the wind takes the hat of the TOURIST into the sea; he goes back to the hotel. PITA can
//   fetch the hat; for it he gives you his power bank, and he takes the photo if you tell him the
//   place and the time of the flash.
// - 6:23 a gull takes the ring of ADAM at the bench. PITA can bark the gulls away before.
// - 6:25 the JUGGLER drops a ball. PITA can fetch it; for it he gives you a ribbon.
// - 6:31 the phone of ADAM dies; NOA never hears from him and goes to the port. The power bank.
// - 6:52 MAYA sends her balloon to the sun, and it covers the flash. The ribbon ties it to her hand.
// The perfect loop: the ring, NOA, no balloon in the sky and the photo, all at the flash.
//
// Controls: tap a place (walk; a double tap runs), tap a person (talk, or give what you hold), tap
// a thing (PITA fetches it, or barks at the gulls), the map at the top (run to a place), hold the
// screen (the notebook: the events that you know, "wait until", a new loop). English and Hebrew.
#include "bidi/bidi.h"  // (bidi_mirror: the brackets of the Hebrew lines)
#include "jingle/jingle.h"
// the opening of SUNSET (the time loop at the promenade): a warm F major 7 chord, a slow bell, the sea of the bass
// (the volumes are low: the notes must not sum above the soft limit of the mixer)
static const tune_note_t SUNSET_OPEN[] = {
        JN(0, 1500, J_F3, JHOLD(W_TRI), 20),  JN(0, 1500, J_A3, JHOLD(W_SINE), 13),
        JN(0, 1500, J_C4, JHOLD(W_SINE), 12), JN(0, 1500, J_E4, JHOLD(W_SINE), 11),
        JN(200, 500, J_C6, W_SINE, 18),       JN(560, 500, J_A5, W_SINE, 16),
        JN(920, 700, J_E5, W_SINE, 16),       JN(0, 1500, J_F2, JHOLD(W_TRI), 24),
};

// ---------------------------------------------------------------- the fonts (Rubik, as WHITE CITY)
typedef struct {
    uint16_t cp;
    uint8_t adv4;
    int8_t ox, oy;
    uint8_t w, h;
    uint32_t off;
} sglyph_t;
typedef struct {
    uint8_t asc, line;
    uint16_t n;
    const sglyph_t *g;
    const uint8_t *a4;
} sfont_t;
#if BOARD_ROUND
// the round panels (SUNSET at the full size of the panel): the Rubik fonts of the quests (kfont.h: the same
// atlas format), a size bigger than on the 320 x 240 frame (the pixels of the panel are smaller)
#include "tfn/kfont.h"
#define SF_TEXT  (*(const sfont_t *)&KF_BIG)
#define SF_NAME  (*(const sfont_t *)&KF_BIG)
#define SF_SMALL (*(const sfont_t *)&KF_TEXT)
#define SF_TITLE (*(const sfont_t *)&KF_TITLE)
#else
#include "sunset_font.inc"
#endif

// ---------------------------------------------------------------- the words (English, Hebrew)
typedef struct {
    const char *en, *he;
} qline_t;
enum {
    L_TITLE,
    L_CONT,
    L_NEW,
    L_LOOP,
    L_I1,
    L_I2,
    L_I3,
    L_I4,
    L_PORT,
    L_TOWER,
    L_BENCH,
    L_KIOSK,
    L_ADAM,
    L_NOA,
    L_TOUR,
    L_MAYA,
    L_JUG,
    L_FISH,
    L_YOU,
    L_HAT,
    L_BANK,
    L_BALL,
    L_RIBBON,
    L_ADAM_PLAN,
    L_ADAM_LOST,
    L_ADAM_PHONE,
    L_ADAM_BANK,
    L_ADAM_READY,
    L_ADAM_WAIT,
    L_NOA_WAIT,
    L_NOA_PORT,
    L_NOA_GO,
    L_TOUR_HELLO,
    L_TOUR_HAT,
    L_TOUR_LEAVE,
    L_TOUR_THANKS,
    L_TOUR_WHERE,
    L_TOUR_TOLD,
    L_MAYA_PLAN,
    L_MAYA_TIED,
    L_MAYA_WISH,
    L_MAYA_TOMORROW,
    L_JUG_HELLO,
    L_JUG_LOST,
    L_JUG_THANKS,
    L_FISH_1,
    L_FISH_RING,
    L_PITA_GO,
    L_PITA_BARK,
    L_NOTHX,
    L_GONE,
    L_R_NORING,
    L_R_NONOA,
    L_R_BALLOON,
    L_R_NOPHOTO,
    L_R_FLASH,
    L_YES,
    L_END1,
    L_END2,
    L_THEEND,
    L_PHOTO,
    L_NB,
    L_NB_STAR,
    L_NB_CLOSE,
    L_NB_WAIT,
    L_NB_EMPTY,
    L_K_HAT,
    L_K_RING,
    L_K_BALL,
    L_K_PHONE,
    L_K_FLASH,
    L_K_BALLOON,
    L_K_STAR,
    L_HOLD,
    // the camera shots of the events (their captions)
    L_EV_HAT,
    L_EV_RING,
    L_EV_BALL,
    L_EV_PHONE,
    L_EV_TOURGONE,
    L_EV_MAYA,
    L_EV_NOAGO,
    // the labels in the world
    L_LB_HAT,
    L_LB_BALL,
    L_LB_GULLS,
    // the goal note and the clues (each problem: up to three clues, a clearer one after each failed loop)
    L_G_START,
    L_G_FLASH,
    L_G_SOON,
    L_H_RING1,
    L_H_RING2,
    L_H_RING3,
    L_H_NOA1,
    L_H_NOA2,
    L_H_NOA3,
    L_H_BAL1,
    L_H_BAL2,
    L_H_BAL3,
    L_H_PHO1,
    L_H_PHO2,
    L_H_PHO3,
    L_NB_CLUES,
    L_R_CLUES,
    L_ADAM_NORING,
    L_NB_EVENTS,
    L_NB_NOCLUE,
    L_MAP,
    L_G_WATCH,
    L_NB_MORE,
    L_AGAIN,
    L_AGAIN2,
    L_GOQ,
    L_GO,
    L_BACK,
    L_N
};
static const qline_t QL[L_N] = {
        [L_TITLE] = {"ONE MORE SUNSET", "עוד שקיעה אחת"},
        [L_CONT] = {"CONTINUE", "המשך"},
        [L_NEW] = {"NEW GAME", "משחק חדש"},
        [L_LOOP] = {"LOOP", "לולאה"},
        [L_I1] = {"Tel Aviv. One evening by the sea.", "תל אביב. ערב אחד ליד הים."},
        [L_I2] = {"Adam wants to ask Noa to marry him.", "אדם רוצה להציע לנועה נישואים."},
        [L_I3] = {"Every evening something goes wrong.", "בכל ערב משהו משתבש."},
        [L_I4] = {"And the evening starts again. Only you and Pita remember.", "והערב מתחיל שוב. רק אתה ופיתה זוכרים."},
        [L_PORT] = {"PORT", "נמל"},
        [L_TOWER] = {"TOWER", "מגדל"},
        [L_BENCH] = {"BENCH", "ספסל"},
        [L_KIOSK] = {"KIOSK", "קיוסק"},
        [L_ADAM] = {"ADAM", "אדם"},
        [L_NOA] = {"NOA", "נועה"},
        [L_TOUR] = {"TOURIST", "תייר"},
        [L_MAYA] = {"MAYA", "מאיה"},
        [L_JUG] = {"JUGGLER", "להטוטן"},
        [L_FISH] = {"FISHERMAN", "דייג"},
        [L_YOU] = {"YOU", "אתה"},
        [L_HAT] = {"THE HAT", "הכובע"},
        [L_BANK] = {"A POWER BANK", "סוללה ניידת"},
        [L_BALL] = {"A BALL", "כדור"},
        [L_RIBBON] = {"A RIBBON", "סרט"},
        [L_ADAM_PLAN] = {"I will ask Noa to marry me. At the green flash, at the lifeguard tower.",
                         "אני אציע לנועה נישואים. בקרן הירוקה, ליד מגדל המציל."},
        [L_ADAM_LOST] = {"A gull took the ring! It flew to the port!", "שחף לקח את הטבעת! הוא עף לנמל!"},
        [L_ADAM_PHONE] = {"My phone is dead. Noa does not know where to come.",
                          "הטלפון שלי מת. נועה לא יודעת לאן לבוא."},
        [L_ADAM_BANK] = {"Power! Thank you. I wrote to Noa: the tower, at the flash.",
                         "חשמל! תודה. כתבתי לנועה: המגדל, בקרן הירוקה."},
        [L_ADAM_READY] = {"The ring is in my pocket. Now I only need Noa.", "הטבעת בכיס. עכשיו אני צריך רק את נועה."},
        [L_ADAM_WAIT] = {"Soon. The sun is low.", "עוד מעט. השמש נמוכה."},
        [L_NOA_WAIT] = {"Adam said that he will write to me. I wait.", "אדם אמר שהוא יכתוב לי. אני מחכה."},
        [L_NOA_PORT] = {"He never wrote. His phone is always dead.", "הוא לא כתב. הטלפון שלו תמיד מת."},
        [L_NOA_GO] = {"Adam wrote! The tower, at the green flash.", "אדם כתב! המגדל, בקרן הירוקה."},
        [L_TOUR_HELLO] = {"I came from far away to see the green flash.", "באתי מרחוק לראות את הקרן הירוקה."},
        [L_TOUR_HAT] = {"My hat! The wind took it into the sea!", "הכובע שלי! הרוח לקחה אותו לים!"},
        [L_TOUR_LEAVE] = {"No hat, no sun for me. I go back to the hotel.", "בלי כובע? אני חוזר למלון."},
        [L_TOUR_THANKS] = {"My hat! Thank you. Take my power bank.", "הכובע שלי! תודה. קח את הסוללה הניידת שלי."},
        [L_TOUR_WHERE] = {"Where is the best place for the green flash?", "איפה הכי טוב לראות את הקרן הירוקה?"},
        [L_TOUR_TOLD] = {"The tower at 6:52? I will be there with my camera!", "המגדל ב-6:52? אני אהיה שם עם המצלמה!"},
        [L_MAYA_PLAN] = {"At the green flash I send my balloon to the sun!",
                         "בקרן הירוקה אני שולחת את הבלון שלי לשמש!"},
        [L_MAYA_TIED] = {"A ribbon! Now the balloon stays on my hand.", "סרט! עכשיו הבלון נשאר על היד שלי."},
        [L_MAYA_WISH] = {"Maya: I wish... one more sunset.", "מאיה: אני מבקשת... עוד שקיעה אחת."},
        [L_MAYA_TOMORROW] = {"Maya: Now I wish for tomorrow.", "מאיה: עכשיו אני מבקשת מחר."},
        [L_JUG_HELLO] = {"Three balls, one evening!", "שלושה כדורים, ערב אחד!"},
        [L_JUG_LOST] = {"I dropped a ball and it rolled away. I need three.",
                        "הפלתי כדור והוא התגלגל. אני צריך שלושה."},
        [L_JUG_THANKS] = {"My ball! Thank you. Take this ribbon.", "הכדור שלי! תודה. קח את הסרט הזה."},
        [L_FISH_1] = {"Every evening the same fish. And every evening that girl makes a wish.",
                      "בכל ערב אותם דגים. ובכל ערב הילדה ההיא מבקשת משאלה."},
        [L_FISH_RING] = {"A gull dropped a red box into the sea. It is gone.", "שחף הפיל קופסה אדומה לים. היא אבדה."},
        [L_PITA_GO] = {"Pita, get it!", "פיתה, תביאי!"},
        [L_PITA_BARK] = {"Pita, bark!", "פיתה, תנבחי!"},
        [L_NOTHX] = {"No, thank you.", "לא, תודה."},
        [L_GONE] = {"It is gone.", "זה כבר לא כאן."},
        [L_R_NORING] = {"No ring.", "אין טבעת."},
        [L_R_NONOA] = {"Noa is not here.", "נועה לא כאן."},
        [L_R_BALLOON] = {"The balloon covers the sun.", "הבלון מסתיר את השמש."},
        [L_R_NOPHOTO] = {"Nobody takes a photo.", "אף אחד לא מצלם."},
        [L_R_FLASH] = {"THE GREEN FLASH", "הקרן הירוקה"},
        [L_YES] = {"Noa: Yes!", "נועה: כן!"},
        [L_END1] = {"The first star. And this time, the night goes on.", "הכוכב הראשון. והפעם, הלילה ממשיך."},
        [L_END2] = {"6:10, the next morning.", "6:10, הבוקר הבא."},
        [L_THEEND] = {"THE END", "סוף"},
        [L_PHOTO] = {"Noa said yes.", "נועה אמרה כן."},
        [L_NB] = {"NOTEBOOK", "מחברת"},
        [L_NB_STAR] = {"New loop", "מחדש"},
        [L_NB_CLOSE] = {"CLOSE", "סגור"},
        [L_NB_WAIT] = {"Tap an event to wait until it.", "גע באירוע כדי לחכות עד אליו."},
        [L_NB_EMPTY] = {"Nothing yet. Watch the people.", "עוד כלום. תסתכל על האנשים."},
        [L_K_HAT] = {"The hat flies into the sea", "הכובע עף לים"},
        [L_K_RING] = {"A gull takes the ring", "שחף לוקח את הטבעת"},
        [L_K_BALL] = {"The juggler's ball rolls away", "הכדור של הלהטוטן מתגלגל"},
        [L_K_PHONE] = {"Adam's phone dies", "הטלפון של אדם מת"},
        [L_K_FLASH] = {"The green flash, at the tower", "הקרן הירוקה, ליד המגדל"},
        [L_K_BALLOON] = {"Maya lets her balloon go", "מאיה משחררת את הבלון"},
        [L_K_STAR] = {"The first star: it starts again", "הכוכב הראשון: הכל מתחיל שוב"},
        [L_HOLD] = {"The book at the top: your notebook", "הספר למעלה: המחברת שלך"},
        [L_EV_HAT] = {"The wind takes the tourist's hat into the sea!", "הרוח מעיפה את הכובע של התייר לים!"},
        [L_EV_RING] = {"A gull steals Adam's ring!", "שחף גונב את הטבעת של אדם!"},
        [L_EV_BALL] = {"The juggler drops a ball. It rolls down to the sand.", "הלהטוטן מפיל כדור. הוא מתגלגל לחול."},
        [L_EV_PHONE] = {"Adam's phone dies. Noa never hears from him.", "הטלפון של אדם מת. נועה לא שומעת ממנו."},
        [L_EV_TOURGONE] = {"The tourist gives up and goes back to his hotel.", "התייר מוותר וחוזר למלון."},
        [L_EV_MAYA] = {"Maya walks to the tower with her balloon.", "מאיה הולכת למגדל עם הבלון."},
        [L_EV_NOAGO] = {"Noa gives up and walks to the port.", "נועה מוותרת והולכת לנמל."},
        [L_LB_HAT] = {"HAT", "כובע"},
        [L_LB_BALL] = {"BALL", "כדור"},
        [L_LB_GULLS] = {"GULLS", "שחפים"},
        [L_G_START] = {"Adam is on the bench. Go and talk to him.", "אדם יושב על הספסל. לך ודבר איתו."},
        [L_G_FLASH] = {"Be at the tower at 6:52, for the green flash.", "היה ליד המגדל ב-6:52, לקרן הירוקה."},
        [L_G_SOON] = {"All is ready. Wait at the tower for the flash.", "הכל מוכן. חכה ליד המגדל לקרן."},
        [L_H_RING1] = {"6:23: a gull steals the ring. The gulls wait at the fries stand.",
                       "6:23: שחף גונב את הטבעת. השחפים מחכים ליד דוכן הצ'יפס."},
        [L_H_RING2] = {"Pita does not like gulls.", "פיתה לא אוהבת שחפים."},
        [L_H_RING3] = {"Tap the gulls before 6:23. Pita barks them away.", "גע בשחפים לפני 6:23. פיתה תבריח אותם."},
        [L_H_NOA1] = {"6:31: Adam's phone dies. Noa never hears from him.",
                      "6:31: הטלפון של אדם מת. נועה לא שומעת ממנו."},
        [L_H_NOA2] = {"The tourist has a power bank. And he loves his hat.",
                      "לתייר יש סוללה ניידת. והוא אוהב את הכובע שלו."},
        [L_H_NOA3] = {"Pita gets the hat from the sea. Hat to the tourist, power to Adam.",
                      "פיתה מביאה את הכובע מהים. הכובע לתייר, הסוללה לאדם."},
        [L_H_BAL1] = {"Maya's balloon covers the sun at the flash.", "הבלון של מאיה מסתיר את השמש בקרן."},
        [L_H_BAL2] = {"A ribbon can tie the balloon. The juggler has ribbons.",
                      "סרט יכול לקשור את הבלון. ללהטוטן יש סרטים."},
        [L_H_BAL3] = {"6:25: the juggler's ball falls to the sand. Pita can get it.",
                      "6:25: הכדור של הלהטוטן נופל לחול. פיתה יכולה להביא אותו."},
        [L_H_PHO1] = {"Nobody takes a photo of the moment.", "אף אחד לא מצלם את הרגע."},
        [L_H_PHO2] = {"The tourist has a camera, but where should he be?", "לתייר יש מצלמה, אבל איפה הוא צריך להיות?"},
        [L_H_PHO3] = {"Hear Adam's plan. Then tell the tourist (give him his hat first).",
                      "שמע את התוכנית של אדם, ואז ספר לתייר (קודם תן לו את הכובע)."},
        [L_NB_CLUES] = {"CLUES", "רמזים"},
        [L_R_CLUES] = {"New clues in the notebook.", "רמזים חדשים במחברת."},
        [L_ADAM_NORING] = {"Power? What for? I have no ring.", "חשמל? בשביל מה? אין לי טבעת."},
        [L_NB_EVENTS] = {"EVENTS", "אירועים"},
        [L_MAP] = {"MAP", "מפה"},
        [L_G_WATCH] = {"Something goes wrong tonight. Watch the people and remember.",
                       "משהו ישתבש הערב. צפה באנשים וזכור."},
        [L_NB_MORE] = {"MORE", "עוד"},
        [L_AGAIN] = {"TAP AGAIN", "הקש שוב"},
        [L_AGAIN2] = {"Tap NEW GAME again: the save goes.", "הקש שוב על משחק חדש: השמירה תימחק."},
        [L_GOQ] = {"Wait until this event?", "לחכות עד האירוע הזה?"},
        [L_GO] = {"GO", "קדימה"},
        [L_BACK] = {"BACK", "חזרה"},
        [L_NB_NOCLUE] = {"No clues yet. See what goes wrong at the green flash.",
                         "עוד אין רמזים. ראה מה משתבש בקרן הירוקה."},
};

// ---------------------------------------------------------------- the times of one loop (s)
#define Q_LOOP      180.0f
#define Q_FLASH     110.0f
#define Q_HAT       15.0f
#define Q_HAT_LEAVE 42.0f  // (the hat floats long enough to see it and to get it)
#define Q_RING      35.0f
#define Q_BALL      40.0f
#define Q_PHONE     55.0f
#define Q_GO        92.0f
#define Q_STAR      177.0f
// the notebook: the events (their bits in q_know, their times, their words)
enum {
    K_FLASH,
    K_HAT,
    K_RING,
    K_BALL,
    K_PHONE,
    K_BALLOON,
    K_STAR,
    KN_N
};
static const float KT[KN_N] = {Q_FLASH, Q_HAT, Q_RING, Q_BALL, Q_PHONE, Q_FLASH - 1, Q_STAR};
static const uint8_t KL[KN_N] = {L_K_FLASH, L_K_HAT, L_K_RING, L_K_BALL, L_K_PHONE, L_K_BALLOON, L_K_STAR};
// this loop
enum {
    QF_GULLS = 1 << 0,  // PITA barked: the gulls are gone
    QF_RINGLOST = 1 << 1,
    QF_HATFLY = 1 << 2,   // the hat is in the sea
    QF_HATHAND = 1 << 3,  // (not used: the hat is an item)
    QF_HATBACK = 1 << 4,
    QF_TOURGONE = 1 << 5,
    QF_TOLD = 1 << 6,  // the tourist knows the place and the time
    QF_BANKGIVEN = 1 << 7,
    QF_TEXTED = 1 << 8,   // NOA got the message
    QF_BALLOUT = 1 << 9,  // the ball rolls / lies on the sand
    QF_BALLBACK = 1 << 10,
    QF_TIED = 1 << 11,
    QF_NOAPORT = 1 << 12,
    QF_FLASHED = 1 << 13,
    QF_RELEASED = 1 << 14,  // the balloon flies
    QF_PHONEDEAD = 1 << 15,
    QF_MAYAGO = 1 << 16,   // MAYA goes to the tower
    QF_HATWENT = 1 << 17,  // the wind took the hat (once in a loop: not again while PITA brings it)
};
enum {
    IT_NONE,
    IT_HAT,
    IT_BANK,
    IT_BALL,
    IT_RIBBON
};
enum {
    A_ADAM,
    A_NOA,
    A_TOUR,
    A_MAYA,
    A_JUG,
    A_N
};
enum {
    QM_TITLE,
    QM_INTRO,
    QM_PLAY,
    QM_NOTE,
    QM_REWIND,
    QM_END,
    QM_MAP
};

static int q_mode, q_lang, q_loop, q_item;
static float q_t, q_ff, q_mt;  // the loop time, the fast time still to go, the time in a mode
static uint32_t q_know, q_flags;
static bool q_done, q_saved;
static float q_px, q_tx, q_ty;  // the player: world x; the target
static bool q_walk, q_run;
static int64_t q_tap_at;
static int q_tap_x, q_tap_y;
// the action at the end of the walk
enum {
    QA_NONE,
    QA_TALK,
    QA_FETCH_HAT,
    QA_FETCH_BALL,
    QA_BARK
};
static int q_act, q_act_a;
// the dog when it runs free: 0 on the leash, 1 to the thing, 2 back
static int q_dog;
static int q_dog_item;
// the hat, the ball, the gulls, the balloon, the ring
static float q_hatx, q_haty, q_hatt, q_ballx, q_bally, q_balx, q_baly;
static float q_gx[3], q_gy[3];
static float q_gull_t;  // > 0: the thief gull flies with the ring
static float q_ringx, q_ringy;
// the talk box
static int q_say_l, q_say_who;
static float q_say_t;
// the result of the flash
static uint8_t q_res[4];
static int q_nres;
static float q_res_t;
static int q_intro;
static float q_end_t;
static uint16_t *q_photo;
static bool q_photo_due;
static int q_photo_w, q_photo_h;
// the bar at the top of the screen (the clock, the map, the notebook, the item)
// (for the thumb: the 3.49 keeps 26 px (the hat in the sea and the plates of the people are just under it), and
// a tap counts 10 px under it (36 px, 4.8 mm); the CoreS3 frame 36 px, a tap 6 px under it (42 px). Under the bar line a
// target that the pick finds wins)
#if BOARD_BAR_SCREEN
#define QBAR_H   26
#define QBAR_HIT 10
#elif BOARD_ROUND
// (the round panels: the bar is a band near the top of the circle, from QBAR_Y0; QBAR_B: its bottom)
#define QBAR_H   ((int)(SCR_H * 0.11f))
#define QBAR_HIT 10
#define QBAR_Y0  ((int)(SCR_H * 0.135f))
#else
#define QBAR_H   36
#define QBAR_HIT 6
#endif
#ifndef QBAR_Y0
#define QBAR_Y0 0
#endif
#define QBAR_B (QBAR_Y0 + QBAR_H)
// the icons of the bar and of the plates: 2 times as big on the round panels
#define Q_IS (BOARD_ROUND ? 2 : 1)
// the zoom of the title (the round panels: 1 at the half size of the picture)
#define Q_TITLE_Z (BOARD_ROUND ? 2.0f : 1.0f)
// the zoom of the play and of a talk
// (one zoom for all of the play: the people are big, the camera does not zoom in and out)
#if BOARD_ROUND
#define Q_PLAY_Z                                                                                                       \
    4.0f  // (the round panels: 2 at the half size of the picture: whole art pixels of 0.38 mm, as on the CoreS3)
#else
#define Q_PLAY_Z 3.0f
#endif
// the talk close-up: one calm shot for the whole talk (the HD people at 3 px); the head above the feet (art px)
#if BOARD_BAR_SCREEN
#define Q_TALK_Z 6.0f
#elif BOARD_ROUND
#define Q_TALK_Z 8.0f  // (4 at the half size: the HD people at 2 px)
#else
#define Q_TALK_Z 5.4f
#endif
#define Q_HEAD 15.0f
// the camera: a shot (follow the player, a talk, an event, the end) and its place in the world
enum {
    QS_FOLLOW,
    QS_TALK,
    QS_EVENT,
    QS_FLASH,
    QS_END
};
static int q_shot;
static float q_shot_t;                    // the time left in an event or flash shot
static float q_shot_x, q_shot_y;          // the event: its world x, its feet row
static float q_cwx, q_cy = 80, q_cz = 2;  // the camera: the world x of the middle, the art row, the zoom
// the tilt look (as WHITE CITY and KEEPER): the filtered side tilt (g), and the look offset (world px)
static float q_tilt, q_look;
static int q_talk_side;  // the 3.49: the talk box at the left (0) or the right (1)
// the caption of an event (at the bottom), the tap feedback, the lit target
static int q_cap_l;
static float q_cap_t, q_cap_at;  // (q_cap_at: the loop time of the event)
static int q_ring_x, q_ring_y;
static float q_ring_t;
static int q_hi_kind = -1, q_hi_a;
static float q_hi_t;
// the clues: for each problem, the loops that ended with it (0..3: the clue level)
enum {
    P_RING,
    P_NOA,
    P_BALLOON,
    P_PHOTO,
    P_N
};
static uint8_t q_fail[P_N];
static int q_goal_l = -1;
static float q_goal_t;   // the goal note shows for a while after a change
static bool q_clue_new;  // a failed flash gave clues that the notebook did not show yet

// the lifeguard tower: sand x 300 (parallax 0.5): its world x when the camera is on it
static float qx_tower(void)
{
    return 600.0f - (float)CRU_VIEW_W * 0.5f;
}
#define QX_PORT   60.0f
#define QX_BENCH  860.0f
#define QX_STAND  (QX_BENCH + 30.0f)
#define QX_KIOSK  1240.0f
#define QX_MIN    24.0f
#define QX_MAX    1330.0f
#define Q_WALK    34.0f
#define Q_RUN     95.0f
#define Q_AUTORUN 140.0f  // a longer walk than this runs

static const char *qt_(int l)
{
    return q_lang ? QL[l].he : QL[l].en;
}

// ---------------------------------------------------------------- text (UTF-8; Hebrew right to left)
// (c: a colour from rgb(), in the byte order of the screen, as g_fb)
static void q_plot(int x, int y, uint16_t c, int a)
{
    if ((unsigned)x >= (unsigned)SCR_W || (unsigned)y >= (unsigned)SCR_H || a <= 0) {
        return;
    }
    uint16_t *p = g_fb + (size_t)y * SCR_W + x;
    if (a >= 250) {
        *p = c;
        return;
    }
    c = swap16(c);
    uint16_t d = swap16(*p);
    int r = (((c >> 11) & 31) * a + ((d >> 11) & 31) * (255 - a)) / 255;
    int g = (((c >> 5) & 63) * a + ((d >> 5) & 63) * (255 - a)) / 255;
    int b = ((c & 31) * a + (d & 31) * (255 - a)) / 255;
    *p = swap16((uint16_t)((r << 11) | (g << 5) | b));
}
static uint32_t q_u8(const char **ps, const char *end)
{
    const uint8_t *s = (const uint8_t *)*ps;
    uint32_t c = *s++;
    if (c >= 0xE0) {
        if ((const char *)s + 2 <= end) {
            c = ((c & 15) << 12) | ((s[0] & 63) << 6) | (s[1] & 63);
            s += 2;
        } else {
            c = '?';
            s = (const uint8_t *)end;
        }
    } else if (c >= 0xC0) {
        if ((const char *)s + 1 <= end) {
            c = ((c & 31) << 6) | (s[0] & 63);
            s += 1;
        } else {
            c = '?';
            s = (const uint8_t *)end;
        }
    }
    *ps = (const char *)s;
    return c;
}
static const sglyph_t *q_glyph(const sfont_t *f, uint32_t cp)
{
    int lo = 0, hi = f->n - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2;
        if (f->g[m].cp == cp) {
            return &f->g[m];
        }
        if (f->g[m].cp < cp) {
            lo = m + 1;
        } else {
            hi = m - 1;
        }
    }
    return NULL;
}
static int q_textw(const sfont_t *f, const char *s, int n)
{
    const char *e = s + n;
    int w4 = 0;
    while (s < e) {
        const sglyph_t *g = q_glyph(f, q_u8(&s, e));
        if (g) {
            w4 += g->adv4;
        }
    }
    return (w4 + 2) / 4;
}
static bool q_heb(uint32_t c)
{
    return c >= 0x590 && c <= 0x5FF;
}
static bool q_ltr(uint32_t c)
{
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}
// one line; x the left end, base the baseline; rtl: the Hebrew order (the numbers stay left to right)
static void q_line(const sfont_t *f, const char *s, int n, float x, int base, uint16_t col, int a, bool rtl)
{
    uint32_t cp[160];
    int m = 0;
    const char *e = s + n;
    while (s < e && m < 160) {
        cp[m++] = q_u8(&s, e);
    }
    if (rtl) {
        uint8_t L[160];
        for (int i = 0; i < m; i++) {
            L[i] = q_ltr(cp[i]) ? 1 : 0;
        }
        for (int i = 0; i < m; i++) {
            if (!q_ltr(cp[i]) && !q_heb(cp[i])) {
                int p = i - 1, q = i + 1;
                while (p >= 0 && !q_ltr(cp[p]) && !q_heb(cp[p])) {
                    p--;
                }
                while (q < m && !q_ltr(cp[q]) && !q_heb(cp[q])) {
                    q++;
                }
                if (p >= 0 && q < m && q_ltr(cp[p]) && q_ltr(cp[q])) {
                    L[i] = 1;
                }
            }
        }
        for (int i = 0, j = m - 1; i < j; i++, j--) {
            uint32_t t = cp[i];
            cp[i] = cp[j];
            cp[j] = t;
            uint8_t u = L[i];
            L[i] = L[j];
            L[j] = u;
        }
        for (int i = 0; i < m;) {
            if (!L[i]) {
                i++;
                continue;
            }
            int j = i;
            while (j < m && L[j]) {
                j++;
            }
            for (int p = i, q = j - 1; p < q; p++, q--) {
                uint32_t t = cp[p];
                cp[p] = cp[q];
                cp[q] = t;
            }
            i = j;
        }
        for (int i = 0; i < m; i++) {
            if (!L[i] && cp[i] < 0x10000) {  // (rule L4: a bracket of a right-to-left run shows its mirror)
                cp[i] = bidi_mirror((uint16_t)cp[i]);
            }
        }
    }
    for (int i = 0; i < m; i++) {
        const sglyph_t *g = q_glyph(f, cp[i]);
        if (!g) {
            continue;
        }
        int gx = (int)lroundf(x) + g->ox, gy = base + g->oy;
        const uint8_t *src = f->a4 + g->off;
        for (int j = 0; j < g->h; j++) {
            for (int k = 0; k < g->w; k++) {
                int idx = j * g->w + k, v = (idx & 1) ? src[idx >> 1] >> 4 : src[idx >> 1] & 15;
                if (v) {
                    q_plot(gx + k, gy + j, col, v * 17 * a / 255);
                }
            }
        }
        x += g->adv4 / 4.0f;
    }
}
// a text at the left (or at the right in Hebrew) of a box from x0 to x1
static void q_text_in(const sfont_t *f, const char *s, int x0, int x1, int base, uint16_t col)
{
    int n = (int)strlen(s), w = q_textw(f, s, n);
    q_line(f, s, n, q_lang ? (float)(x1 - w) : (float)x0, base, col, 255, q_lang == 1);
}
static void q_text_c(const sfont_t *f, const char *s, int cx, int base, uint16_t col)
{
    int n = (int)strlen(s), w = q_textw(f, s, n);
    q_line(f, s, n, cx - w / 2.0f, base, col, 255, q_lang == 1);
}
// a light text with a dark edge (it reads on any picture)
static void q_text_o(const sfont_t *f, const char *s, int cx, int base, uint16_t col)
{
    int n = (int)strlen(s), w = q_textw(f, s, n);
    float x = cx - w / 2.0f;
    if (x < 2) {
        x = 2;
    }
    if (x + w > SCR_W - 2) {
        x = (float)(SCR_W - 2 - w);
    }
    static const int8_t O[8][2] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}};
    for (int k = 0; k < 8; k++) {
        q_line(f, s, n, x + O[k][0], base + O[k][1], rgb(10, 8, 6), 200, q_lang == 1);
    }
    q_line(f, s, n, x, base, col, 255, q_lang == 1);
}
typedef struct {
    const char *s;
    int n;
} qspan_t;
static int q_wrap(const sfont_t *f, const char *s, int maxw, qspan_t *out, int maxl)
{
    int nl = 0;
    const char *ls = s, *p = s, *last = NULL;
    while (nl < maxl) {
        const char *sp = strchr(p, ' ');
        const char *we = sp ? sp : s + strlen(s);
        if (q_textw(f, ls, (int)(we - ls)) > maxw && last) {
            out[nl].s = ls;
            out[nl].n = (int)(last - ls);
            nl++;
            ls = last + 1;
            p = ls;
            last = NULL;
            continue;
        }
        if (!sp) {
            out[nl].s = ls;
            out[nl].n = (int)(we - ls);
            nl++;
            break;
        }
        last = sp;
        p = sp + 1;
    }
    return nl;
}

// ---------------------------------------------------------------- the clock, the light
static float q_light_t(float t)
{
    // the golden hour to the flash (the sun in the sea at t 1.05) in 110 s, then to the night
    return t <= Q_FLASH ? 1.05f * t / Q_FLASH : 1.05f + (3.15f - 1.05f) * (t - Q_FLASH) / (Q_LOOP - Q_FLASH);
}
static void q_clock(float t, char *b, int n)
{
    unsigned m = 18u * 60u + 10u + (unsigned)(clampf(t, 0, Q_LOOP) * 70.0f / Q_LOOP);
    snprintf(b, (size_t)n, "%u:%02u", (m / 60u - 12u) % 13u, m % 60u);
}

// ---------------------------------------------------------------- the actors (people of CRUISE)
static person_t *qa(int a)
{
    return &s_p[a];
}
static void q_actor(int a, int kind, float x, float y, int dir, float frame)
{
    person_t *p = qa(a);
    memset(p, 0, sizeof *p);
    p->on = true;
    p->kind = (uint8_t)kind;
    p->x = x;
    p->y = p->ty = p->y0 = y;
    p->dir = (int8_t)dir;
    p->anim = frame;
}
// walk to (x, y); true when there. The walking frames are 0..5 of each set.
static bool q_go(int a, float x, float y, float v, float dt)
{
    person_t *p = qa(a);
    if (q_shot == QS_TALK && a == q_act_a && q_say_t > 0) {
        p->dir = q_px > p->x ? 1 : -1;
        p->anim = p->anim < 6 ? 0 : p->anim;
        return false;
    }
    float dx = x - p->x, dy = y - p->y, d = sqrtf(dx * dx + dy * dy);
    if (d < 0.6f) {
        return true;
    }
    float s = fminf(d, v * dt);
    p->x += dx / d * s;
    p->y += dy / d * s;
    if (fabsf(dx) > 0.3f) {
        p->dir = dx > 0 ? 1 : -1;
    }
    p->anim = fmodf((p->anim < 6 ? p->anim : 0) + s / 1.6f, 6.0f);
    return false;
}

static void q_know_add(int k)
{
    if (q_know >> k & 1) {
        return;
    }
    q_know |= 1u << k;
    voice(1760, 1760, 120, W_SINE, 10, 0, 0, 0, 2);  // a new line in the notebook
    voice(2350, 2350, 160, W_SINE, 9, 0, 0, 90, 2);
}
static uint32_t q_seen;  // the events that the camera showed (in any loop): no shot again
static void q_shot_event(float x, float y);
static bool q_in_view(float wx, float y, int margin);
// an event: in the notebook, its caption; the first time, the camera goes to it if it is out of the view
static void q_event(int k, int l, float x, float y)
{
    if (k >= 0) {
        q_know_add(k);
    }
    q_cap_l = l;
    q_cap_t = q_ff > 0 ? 0 : 4.2f;  // (not while the time goes fast: the notebook has it)
    q_cap_at = q_t;
    uint32_t bit = 1u << (l - L_EV_HAT);
    if (q_mode == QM_PLAY && q_ff <= 0 && !(q_seen & bit) && !q_in_view(x, y - 10, 30)) {
        q_shot_event(x, y);
    }
    q_seen |= bit;
}
static void q_say(int who, int l)
{
    q_say_who = who;
    q_say_l = l;
    q_say_t = 3.2f + (float)strlen(QL[l].en) * 0.045f;
    voice(330 + 40 * (float)(who % 5), 300, 40, W_SQUARE, 5, 80, 0, 0, 2);
}

// ---------------------------------------------------------------- a new loop
static void q_loop_start(void)
{
    q_t = 0;
    q_ff = 0;
    q_flags = 0;
    q_item = IT_NONE;
    q_dog = 0;
    q_act = QA_NONE;
    q_walk = q_run = false;
    q_say_t = 0;
    q_nres = 0;
    q_res_t = 0;
    q_gull_t = 0;
    memset(s_p, 0, sizeof s_p);
    memset(s_part, 0, sizeof s_part);
    float tw = qx_tower();
    q_actor(A_ADAM, K_QADAM, QX_BENCH, (float)CRU_FEET_FAR + 1, 1, 6);
    q_actor(A_NOA, K_QNOA, QX_KIOSK - 40, (float)CRU_FEET_NEAR - 2, -1, 6);
    q_actor(A_TOUR, K_TOURIST, tw + 110, (float)CRU_FEET_FAR + 2, -1, 1);
    q_actor(A_MAYA, K_KID, QX_KIOSK + 26, (float)CRU_FEET_NEAR - 1, -1, 0);
    q_actor(A_JUG, K_JUGGLER, QX_KIOSK + 64, (float)CRU_FEET_FAR + 2, -1, 0);
    for (int i = 0; i < 3; i++) {
        q_gx[i] = QX_STAND + 6 + i * 7.0f;
        q_gy[i] = (float)CRU_FEET_FAR + 2 + (i % 2) * 3;
    }
    s_jug_a = s_jug_b = -1;
    q_px = tw + 176;
    s_ry = (float)CRU_FEET_BIKE;
    s_face = -1;
    s_dogfree = false;
    s_pt = PT_DOG;
    s_dog_dy = s_dog_ty = 2;
    // the camera on the player at once; no shot, no caption
    q_shot = QS_FOLLOW;
    q_cwx = q_px;
    q_cy = s_ry - 24;
    q_cz = Q_PLAY_Z;
    q_cap_t = q_ring_t = q_hi_t = 0;
    q_goal_l = -1;
    q_goal_t = 0;
    music_reset();
    if (!s_noplayer) {  // (SUNSET VIEW: no opening chord)
        JPLAY(SUNSET_OPEN);
        s_mus_wait = 2.0f;
    }
    cruise_music_phase(0);
    s_phase_shown = 0;
    // the position of the board now is the zero of the tilt look (the Watcher: the wheel position now)
    imu_set_level();
    q_tilt = q_look = 0;
}

// ---------------------------------------------------------------- the story: one step
static void q_flash(void)
{
    // the moment: who is at the tower, and what goes wrong
    float tw = qx_tower();
    bool adam = !(q_flags & QF_RINGLOST) && fabsf(qa(A_ADAM)->x - tw) < 40;
    bool noa = (q_flags & QF_TEXTED) && fabsf(qa(A_NOA)->x - tw) < 40;
    bool balloon = !(q_flags & QF_TIED);
    bool photo = (q_flags & QF_TOLD) && !(q_flags & QF_TOURGONE);
    q_flags |= QF_FLASHED;
    q_know_add(K_FLASH);
    q_know_add(K_BALLOON);
    snd_chime(5);
    if (adam && noa && !balloon && photo) {
        // the perfect loop
        q_mode = QM_END;
        q_end_t = 0;
        qa(A_ADAM)->anim = 7;
        qa(A_ADAM)->dir = -1;
        qa(A_NOA)->anim = 7;
        q_done = true;
        return;
    }
    q_nres = 0;
    if (!adam) {
        q_res[q_nres++] = L_R_NORING;
    }
    if (!noa) {
        q_res[q_nres++] = L_R_NONOA;
    }
    if (balloon) {
        q_res[q_nres++] = L_R_BALLOON;
    }
    if (!photo) {
        q_res[q_nres++] = L_R_NOPHOTO;
    }
    // the clues: one level more for each problem of this loop
    bool bad[P_N] = {!adam, !noa, balloon, !photo};
    for (int i = 0; i < P_N; i++) {
        if (bad[i] && q_fail[i] < 3) {
            q_fail[i]++;
            q_clue_new = true;
        }
    }
    q_res_t = 9;
    // the camera: the tower at the moment of the flash
    if (!q_in_view(tw, (float)CRU_FEET_FAR, 0)) {
        q_shot = QS_FLASH;
        q_shot_t = 5;
    }
    if (balloon) {
        q_flags |= QF_RELEASED;
        qa(A_MAYA)->kind = K_QMAYA;
        qa(A_MAYA)->anim = 6;
        q_balx = qa(A_MAYA)->x + 4;
        q_baly = qa(A_MAYA)->y - 24;
    }
}

static void q_update_story(float dt)
{
    float tw = qx_tower();
    person_t *adam = qa(A_ADAM), *noa = qa(A_NOA), *tour = qa(A_TOUR), *maya = qa(A_MAYA), *jug = qa(A_JUG);
    // the TOURIST: to the tower; the wind takes his hat; he goes to the hotel if it does not come back
    if (!(q_flags & QF_TOURGONE)) {
        if (q_t < Q_HAT) {
            q_go(A_TOUR, tw + 18, (float)CRU_FEET_FAR + 2, 9, dt);
        } else if (!(q_flags & (QF_HATFLY | QF_HATBACK | QF_HATWENT)) && q_item != IT_HAT) {
            q_flags |= QF_HATFLY | QF_HATWENT;
            tour->kind = K_QTOUR;
            tour->anim = 2;
            q_hatx = tour->x;
            q_haty = tour->y - 19;
            q_hatt = 0;
            voice(800, 200, 600, W_NOISE, 10, 30, 0, 0, 100);  // the wind
            q_event(K_HAT, L_EV_HAT, tw - 8, (float)CRU_FEET_FAR);
        }
        if ((q_flags & QF_HATFLY) && q_t > Q_HAT_LEAVE && q_item != IT_HAT && q_dog == 0) {
            q_flags |= QF_TOURGONE;
            q_flags &= ~QF_HATFLY;
            q_event(-1, L_EV_TOURGONE, tour->x, tour->y);
            if (fabsf(tour->x - q_px) < 200) {
                q_say(L_TOUR, L_TOUR_LEAVE);
            }
        }
        if ((q_flags & QF_TOLD) && q_t > Q_GO) {
            if (q_go(A_TOUR, tw + 30, (float)CRU_FEET_FAR + 3, 14, dt)) {
                tour->dir = -1;
                tour->anim = tour->kind == K_TOURIST ? 0 : 6;
            }
        }
    } else if (tour->on) {
        if (q_go(A_TOUR, QX_MAX + 60, (float)CRU_FEET_FAR + 2, 12, dt)) {
            tour->on = false;
        }
    }
    // the hat: up in the wind, then on the water, until it sinks
    if (q_flags & QF_HATFLY) {
        q_hatt += dt;
        float u = fminf(1, q_hatt / 2.5f);
        float x0 = tour->x, y0 = tour->y - 19, x1 = tw - 34, y1 = (float)CRU_SHORE - 5;
        if (u < 1) {
            q_hatx = lerpf(x0, x1, u);
            q_haty = lerpf(y0, y1, u) - 18 * sinf(u * PI_F);
        } else {
            q_hatx = x1 + 1.5f * sinf(q_hatt * 1.3f);
            q_haty = y1 + 0.6f * sinf(q_hatt * 2.1f);
        }
    }
    // ADAM: on the bench; the ring at 6:23; the phone at 6:31; to the tower
    if (!(q_flags & QF_RINGLOST)) {
        if (q_t >= Q_RING && q_t < Q_RING + dt * 1.5f && !(q_flags & QF_GULLS)) {
            // a gull takes the ring box
            q_flags |= QF_RINGLOST;
            q_gull_t = 0.01f;
            q_ringx = adam->x + 6;
            q_ringy = adam->y - 9;
            snd_gull();
            q_event(K_RING, L_EV_RING, adam->x, adam->y);
            if (fabsf(adam->x - q_px) < 240) {
                q_say(L_ADAM, L_ADAM_LOST);
            }
        }
    }
    if (q_flags & QF_RINGLOST) {
        // he runs after the gull, to the port, and he stays there
        if (q_go(A_ADAM, QX_PORT + 40, (float)CRU_FEET_FAR + 1, 34, dt)) {
            adam->anim = 0;
            adam->dir = -1;
        }
    } else if (q_t >= Q_FLASH - 30) {
        // to the tower (about 23 s)
        if (q_go(A_ADAM, tw + 14, (float)CRU_FEET_FAR + 1, 16, dt)) {
            adam->dir = -1;
            adam->anim = 0;
        }
    } else if (q_t >= Q_PHONE && !(q_flags & QF_TEXTED)) {
        adam->anim = 8;  // the phone at the face
        if (!(q_flags & QF_PHONEDEAD)) {
            q_flags |= QF_PHONEDEAD;
            q_event(K_PHONE, L_EV_PHONE, adam->x, adam->y);
            if (fabsf(adam->x - q_px) < 200) {
                q_say(L_ADAM, L_ADAM_PHONE);
            }
        }
    } else {
        adam->anim = 6;
    }
    // the thief gull: from the stand to ADAM, then over the sea to the port
    if (q_gull_t > 0) {
        q_gull_t += dt;
        if (q_gull_t < 1.2f) {
            float u = q_gull_t / 1.2f;
            q_ringx = lerpf(QX_STAND, adam->x + 6, u);
            q_ringy = lerpf((float)CRU_FEET_FAR, adam->y - 9, u);
        } else {
            q_ringx -= 50 * dt;
            q_ringy = fmaxf((float)CRU_SHORE - 22, q_ringy - 12 * dt);
            if (q_ringx < QX_PORT - 80) {
                q_gull_t = 0;
            }
        }
    }
    // the gulls on the ground (they peck), or in the air when PITA barked
    if (q_flags & QF_GULLS) {
        for (int i = 0; i < 3; i++) {
            q_gx[i] -= (30 + i * 6) * dt;
            q_gy[i] -= 16 * dt;
        }
    }
    // NOA: near the kiosk; she waits for the message; then the port, or the tower
    if (q_flags & QF_TEXTED) {
        // the message: she goes to the tower at once (from the kiosk about 40 s)
        if (q_go(A_NOA, tw - 14, (float)CRU_FEET_FAR + 1, 18, dt)) {
            noa->dir = 1;
            noa->anim = 6;
        }
    } else if (q_t >= Q_PHONE + 4) {
        if (!(q_flags & QF_NOAPORT)) {
            q_event(-1, L_EV_NOAGO, noa->x, noa->y);
        }
        q_flags |= QF_NOAPORT;
        if (q_go(A_NOA, QX_PORT + 70, (float)CRU_FEET_FAR + 1, 11, dt)) {
            noa->dir = -1;
            noa->anim = 6;
        }
    } else if (q_t > 6) {
        float x = QX_KIOSK - 40 + 26 * sinf(q_t * 0.12f);
        if (q_go(A_NOA, x, (float)CRU_FEET_NEAR - 2, 5, dt)) {
            noa->anim = 6;
        }
    }
    // MAYA: near the kiosk; to the tower for the flash
    if (q_t >= Q_FLASH - 55 && !(q_flags & (QF_RELEASED | QF_MAYAGO))) {
        q_flags |= QF_MAYAGO;
        q_event(-1, L_EV_MAYA, maya->x, maya->y);
    }
    if (q_t >= Q_FLASH - 55 && !(q_flags & QF_RELEASED)) {
        // to the tower, to send the balloon to the sun (about 50 s)
        if (q_go(A_MAYA, tw - 30, (float)CRU_FEET_NEAR - 1, 16, dt)) {
            maya->dir = 1;
            maya->anim = 0;
        }
    } else if (!(q_flags & QF_RELEASED)) {
        float x = QX_KIOSK + 26 + 10 * sinf(q_t * 0.4f);
        if (q_go(A_MAYA, x, (float)CRU_FEET_NEAR - 1 - 2 * sinf(q_t * 0.7f), 7, dt)) {
            maya->anim = 0;
        }
    }
    if (q_flags & QF_RELEASED) {
        q_baly -= 9 * dt;
        q_balx += 2 * dt;
    }
    // the JUGGLER: he juggles; at 6:25 a ball rolls away and falls to the sand
    jug->anim = s_anim_t * 6;
    if (q_t >= Q_BALL && !(q_flags & (QF_BALLOUT | QF_BALLBACK)) && q_item != IT_BALL && q_dog == 0) {
        q_flags |= QF_BALLOUT;
        q_ballx = jug->x - 4;
        q_bally = jug->y - 1;
        q_event(K_BALL, L_EV_BALL, jug->x - 30, jug->y);
    }
    if (q_flags & QF_BALLOUT) {
        if (q_ballx > QX_KIOSK - 90) {
            q_ballx -= 24 * dt;
        } else {
            q_bally = fmaxf((float)CRU_SHORE + 6, q_bally - 40 * dt);  // over the wall, to the sand
        }
        if (q_t > 75) {
            q_flags &= ~QF_BALLOUT;  // a wave takes it
        }
    }
    // the flash
    if (q_t >= Q_FLASH && !(q_flags & QF_FLASHED)) {
        q_flash();
    }
}

// ---------------------------------------------------------------- the player and PITA
static void q_dog_update(float dt)
{
    if (q_dog == 0) {
        return;
    }
    float tx, ty;
    if (q_dog == 1) {
        tx = q_dog_item == IT_HAT ? q_hatx : q_ballx;
        ty = q_dog_item == IT_HAT ? q_haty : q_bally;
    } else {
        tx = q_px + 12 * (float)s_face;
        ty = s_ry + s_dog_dy;
    }
    float dx = tx - s_dogx, dy = ty - s_dogy, d = sqrtf(dx * dx + dy * dy), v = 46;
    s_dogface = dx >= 0 ? 1 : -1;
    s_pl_anim += v * dt / 1.6f;
    if (d < 1.5f) {
        if (q_dog == 1) {
            // the dog has it: the thing goes with the dog
            if (q_dog_item == IT_HAT) {
                q_flags &= ~QF_HATFLY;
            } else {
                q_flags &= ~QF_BALLOUT;
            }
            q_dog = 2;
            voice(700, 500, 90, W_SQUARE, 10, 100, 0, 0, 3);
        } else {
            q_dog = 0;
            s_dogfree = false;
            q_item = q_dog_item;
            voice(1046, 1318, 160, W_SINE, 12, 0, 0, 0, 3);
        }
        return;
    }
    s_dogx += dx / d * fminf(d, v * dt);
    s_dogy += dy / d * fminf(d, v * dt);
}
static void q_give(int a)
{
    // what each person wants
    if (a == A_TOUR && q_item == IT_HAT) {
        q_flags |= QF_HATBACK;
        q_flags &= ~QF_HATFLY;
        qa(A_TOUR)->kind = K_TOURIST;
        q_item = IT_BANK;
        q_say(L_TOUR, L_TOUR_THANKS);
        return;
    }
    if (a == A_ADAM && q_item == IT_BANK && !(q_flags & QF_RINGLOST)) {
        q_flags |= QF_BANKGIVEN | QF_TEXTED;
        q_item = IT_NONE;
        q_say(L_ADAM, L_ADAM_BANK);
        return;
    }
    if (a == A_ADAM && q_item == IT_BANK) {
        q_say(L_ADAM, L_ADAM_NORING);  // (the ring is gone)
        return;
    }
    if (a == A_JUG && q_item == IT_BALL) {
        q_flags |= QF_BALLBACK;
        q_item = IT_RIBBON;
        q_say(L_JUG, L_JUG_THANKS);
        return;
    }
    if (a == A_MAYA && q_item == IT_RIBBON) {
        q_flags |= QF_TIED;
        q_item = IT_NONE;
        q_say(L_MAYA, L_MAYA_TIED);
        return;
    }
    q_say(a == A_ADAM ? L_ADAM : a == A_NOA ? L_NOA : a == A_TOUR ? L_TOUR : a == A_MAYA ? L_MAYA : L_JUG, L_NOTHX);
}
static void q_talk(int a)
{
    if (q_item != IT_NONE) {
        bool wants = (a == A_TOUR && q_item == IT_HAT) || (a == A_ADAM && q_item == IT_BANK) ||
                     (a == A_JUG && q_item == IT_BALL) || (a == A_MAYA && q_item == IT_RIBBON);
        if (wants) {
            q_give(a);
            return;
        }
    }
    switch (a) {
    case A_ADAM:
        if (q_flags & QF_RINGLOST) {
            q_say(L_ADAM, L_ADAM_LOST);
            q_know_add(K_RING);
        } else if (q_t >= Q_GO) {
            q_say(L_ADAM, L_ADAM_WAIT);
        } else if (q_flags & QF_TEXTED) {
            q_say(L_ADAM, L_ADAM_READY);
        } else if (q_flags & QF_PHONEDEAD) {
            q_say(L_ADAM, L_ADAM_PHONE);
            q_know_add(K_PHONE);
        } else {
            q_say(L_ADAM, L_ADAM_PLAN);
            q_know_add(K_FLASH);
        }
        break;
    case A_NOA:
        if (q_flags & QF_TEXTED) {
            q_say(L_NOA, L_NOA_GO);
        } else if (q_flags & QF_NOAPORT) {
            q_say(L_NOA, L_NOA_PORT);
            q_know_add(K_PHONE);
        } else {
            q_say(L_NOA, L_NOA_WAIT);
        }
        break;
    case A_TOUR:
        if (q_flags & QF_HATBACK) {
            if (q_know >> K_FLASH & 1) {
                q_flags |= QF_TOLD;
                q_say(L_TOUR, L_TOUR_TOLD);
            } else {
                q_say(L_TOUR, L_TOUR_WHERE);
            }
        } else if (q_flags & QF_HATFLY) {
            q_say(L_TOUR, L_TOUR_HAT);
            q_know_add(K_HAT);
        } else {
            q_say(L_TOUR, L_TOUR_HELLO);
        }
        break;
    case A_MAYA:
        if (q_flags & QF_TIED) {
            q_say(L_MAYA, L_MAYA_TIED);
        } else {
            q_say(L_MAYA, L_MAYA_PLAN);
            q_know_add(K_BALLOON);
        }
        break;
    case A_JUG:
        if ((q_flags & QF_BALLOUT) || (q_t >= Q_BALL && !(q_flags & QF_BALLBACK))) {
            q_say(L_JUG, L_JUG_LOST);
            q_know_add(K_BALL);
        } else {
            q_say(L_JUG, L_JUG_HELLO);
        }
        break;
    }
}
// the action at the end of a walk (talk, fetch, bark)
static void q_do_act(void)
{
    int act = q_act;
    q_act = QA_NONE;
    if (act == QA_TALK) {
        person_t *p = qa(q_act_a);
        s_face = p->x >= q_px ? 1 : -1;
        q_talk(q_act_a);
        if (q_say_t > 0) {
            q_shot = QS_TALK;                    // (the person stops and faces the player)
            q_talk_side = p->x >= q_px ? 0 : 1;  // the box away from the person, for all of the talk
        }
    } else if (act == QA_FETCH_HAT || act == QA_FETCH_BALL) {
        bool hat = act == QA_FETCH_HAT;
        if (!(q_flags & (hat ? QF_HATFLY : QF_BALLOUT))) {
            q_say(L_YOU, L_GONE);
            return;
        }
        q_say(L_YOU, L_PITA_GO);
        q_dog = 1;
        q_dog_item = hat ? IT_HAT : IT_BALL;
        s_dogfree = true;
        s_dogx = q_px + 12 * (float)s_face;
        s_dogy = s_ry + s_dog_dy;
        voice(700, 500, 90, W_SQUARE, 12, 100, 0, 0, 3);
    } else if (act == QA_BARK) {
        q_say(L_YOU, L_PITA_BARK);
        voice(700, 500, 90, W_SQUARE, 16, 100, 0, 0, 3);
        voice(760, 520, 90, W_SQUARE, 16, 100, 0, 160, 3);
        if (!(q_flags & QF_GULLS)) {
            q_flags |= QF_GULLS;
            snd_gull();
        }
    }
}
static void q_player(float dt)
{
    // to a person who moves (MAYA, NOA): the walk follows; near enough is there
    if (q_walk && q_act == QA_TALK) {
        const person_t *p = qa(q_act_a);
        if (p->on) {
            q_tx = clampf(p->x + 16 * (q_px > p->x ? 1 : -1), QX_MIN, QX_MAX);
            q_ty = clampf(p->y + (p->y < CRU_FEET_BIKE ? 5 : -5), Y_MIN, Y_MAX);
            if (fabsf(p->x - q_px) < 20 && fabsf(p->y - s_ry) < 12) {
                q_tx = q_px;
                q_ty = s_ry;
            }
        }
    }
    if (q_walk) {
        float v = q_run ? Q_RUN : Q_WALK, dx = q_tx - q_px, dy = q_ty - s_ry, d = sqrtf(dx * dx + dy * dy);
        if (fabsf(dx) > 0.5f) {
            s_face = dx > 0 ? 1 : -1;
        }
        if (d < 0.8f) {
            q_walk = q_run = false;
            if (q_act) {
                q_do_act();
            }
        } else {
            float s = fminf(d, v * dt);
            q_px += dx / d * s;
            s_ry += dy / d * s;
            s_pl_anim += s / 1.6f;
        }
    }
    q_px = clampf(q_px, QX_MIN, QX_MAX);
    s_ry = clampf(s_ry, Y_MIN, Y_MAX);
    // the dog on the leash: a little to the left and the right of the row
    if (frand(0, 1) < dt * 0.6f) {
        s_dog_ty = frand(-3, 3);
    }
    s_dog_dy += clampf(clampf(s_dog_ty, Y_MIN - s_ry, Y_MAX - s_ry) - s_dog_dy, -5 * dt, 5 * dt);
    s_v = q_walk ? (q_run ? Q_RUN : Q_WALK) : 0;
}
static void q_walk_to(float x, float y, bool run)
{
    q_tx = clampf(x, QX_MIN, QX_MAX);
    q_ty = clampf(y, Y_MIN, Y_MAX);
    q_walk = true;
    q_run = run || fabsf(q_tx - q_px) > Q_AUTORUN;
}

// ---------------------------------------------------------------- the camera
// The camera is free in the world (s_scroll follows it). Shots:
// - FOLLOW: the zoom of the art (2: the HD people at 1:1), the player a little behind the middle;
// - TALK: close (4 on the 3.49: the HD art at 2 px; 3.4 on the CoreS3) on the player and the person,
//   in the part of the screen that the talk box does not cover;
// - EVENT: a pan to an event (and its caption); FLASH: the tower and the sun; END: the tower.
// THE TILT LOOK (as the WHITE CITY quests): in the FOLLOW shot of the play, a small side tilt looks along
// the promenade: no move up to 0.026 g (1.5 degrees), the full look at 0.105 g (6 degrees), a smooth curve; the full
// look is 0.75 of half the view. It is an offset after the follow (the dead zone of the follow does not fight it),
// with the calm spring of the follow; the zero is the position of the board at the start of the loop.
static void q_shot_event(float x, float y)
{
    q_shot = QS_EVENT;
    q_shot_t = 3.2f;
    q_shot_x = x;
    q_shot_y = y;
}
static void q_camera(float dt, bool snap)
{
    float z = Q_PLAY_Z, hw = SCR_W / (2 * z);
    if (q_shot == QS_EVENT || q_shot == QS_FLASH) {
        q_shot_t -= dt;
        if (q_shot_t <= 0) {
            q_shot = QS_FOLLOW;
        }
    }
    if (q_shot == QS_TALK && q_say_t <= 0) {
        q_shot = QS_FOLLOW;
    }
    if (q_mode == QM_END) {
        q_shot = QS_END;
    }
    // the follow: the camera stays while the player is in the middle part of the view (and PITA, when
    // she runs free); it moves only to keep them in it
    float lo = q_px, hi = q_px;
    if (s_dogfree) {
        lo = fminf(lo, s_dogx);
        hi = fmaxf(hi, s_dogx);
    }
    // (a walk: the middle part moves ahead a little, so the way ahead is in the view)
    float ahead = q_walk ? (q_tx > q_px ? 1.0f : -1.0f) * hw * 0.2f : 0;
    lo += ahead;
    hi += ahead;
    float dz = hw * 0.3f, wx = q_cwx;
    if (hi - lo > 2 * dz) {
        wx = (lo + hi) * 0.5f;
    } else if (hi > q_cwx + dz) {
        wx = hi - dz;
    } else if (lo < q_cwx - dz) {
        wx = lo + dz;
    }
    float cy = (float)CRU_FEET_BIKE - 14;
    switch (q_shot) {
    case QS_EVENT:
        wx = q_shot_x;
        break;
    case QS_FLASH:
        wx = qx_tower();
        cy = (float)CRU_HORIZON + 18;  // (the horizon under the bar: the green line in the view)
        break;
    case QS_END:
        wx = qx_tower();
        break;
    case QS_TALK: {
        // the close-up: the two people beside the talk box (the 3.49) or under it (the CoreS3)
        const person_t *p = qa(q_act_a);
        float mid = p->on ? (q_px + p->x) * 0.5f : q_px, feet = p->on ? (s_ry + p->y) * 0.5f : s_ry;
        z = Q_TALK_Z;
#if BOARD_BAR_SCREEN
        wx = mid + (q_talk_side == 0 ? -1.0f : 1.0f) * SCR_W * 0.25f / z;
        cy = feet - Q_HEAD - (0.5f * SCR_H - SCR_H * 0.5f) / z;
#else
        wx = mid;
        cy = feet - Q_HEAD - ((BOARD_ROUND ? 0.62f : 0.66f) * SCR_H - SCR_H * 0.5f) / z;
#endif
        break;
    }
    default:
        break;
    }
    wx = clampf(wx, QX_MIN - 40, QX_MAX + 40);
    // a soft spring (an event pan is slow enough to follow with the eye)
    float k = snap ? 1 : 1 - expf(-dt * (q_shot == QS_EVENT || q_shot == QS_FLASH ? 2.0f : 2.6f));
    q_cwx += (wx - q_cwx) * k;
    q_cy += (cy - q_cy) * k;
    q_cz += (z - q_cz) * (snap ? 1 : 1 - expf(-dt * 2.0f));
    // the tilt look (the tilt filtered 0.12 s; the Watcher: its wheel)
    float tx, ty;
    imu_tilt_logical(&tx, &ty);
    (void)ty;
    q_tilt += (tx - q_tilt) * (snap ? 1 : 1 - expf(-dt / 0.12f));
    float tu = clampf((fabsf(q_tilt) - 0.026f) / (0.105f - 0.026f), 0, 1);
    float look = q_shot == QS_FOLLOW && q_mode == QM_PLAY
                         ? (q_tilt > 0 ? 1.0f : -1.0f) * tu * tu * (3 - 2 * tu) * hw * 0.75f
                         : 0;
    q_look += (look - q_look) * (snap ? 1 : 1 - expf(-dt * 2.6f));
    // (the look never takes the player out of the view: the player stays within 0.85 of half the view; the look
    // never moves the camera back over the follow)
    float c = q_cwx + q_look, lim = hw * 0.85f;
    if (q_look > 0 && c > q_px + lim) {
        c = fmaxf(q_cwx, q_px + lim);
    }
    if (q_look < 0 && c < q_px - lim) {
        c = fminf(q_cwx, q_px - lim);
    }
    s_scroll = clampf(c, QX_MIN - 40, QX_MAX + 40) - (float)CRU_VIEW_W * 0.5f;
    s_cam.z = q_cz;
    s_cam.cx = (float)CRU_VIEW_W * 0.5f;
    s_cam.cy = q_cy;
    float x0, x1, y0, y1;
    cam_limits(s_cam.z, &x0, &x1, &y0, &y1);
    s_cam.cx = clampf(s_cam.cx, x0, x1);
    s_cam.cy = clampf(s_cam.cy, y0, y1);
    s_quest_px = q_px;
}
// is a world point in the view now (with a margin, in screen px)?
static bool q_in_view(float wx, float y, int margin)
{
    float sx = ((wx - s_scroll) - s_cam.cx) * s_cam.z + SCR_W * 0.5f, sy = (y - s_cam.cy) * s_cam.z + SCR_H * 0.5f;
    return sx >= margin && sx < SCR_W - margin && sy >= margin && sy < SCR_H;
}
// world <-> screen
static float q_sx(float wx)
{
    return scr_x(wx - s_scroll);
}
static float q_sy(float y)
{
    return scr_y(y);
}
static float q_wx(int sx)
{
    return ((float)sx - SCR_W * 0.5f) / s_cam.z + s_cam.cx + s_scroll;
}
static float q_wy(int sy)
{
    return ((float)sy - SCR_H * 0.5f) / s_cam.z + s_cam.cy;
}

// ---------------------------------------------------------------- the props in the picture (collect_draws)
static void quest_draws(void)
{
    int f = (int)(s_anim_t * 4);
    float tw = qx_tower();
    add_draw(CRU_SET_STAND, 0, QX_STAND - s_scroll, CRU_FEET_FAR - 1, false, true, false);
    add_draw(CRU_SET_FISHER, f / 3, QX_PORT - s_scroll, CRU_FEET_FAR - 1, true, true, false);
    for (int i = 0; i < 3; i++) {
        if (q_flags & QF_GULLS) {
            add_draw(CRU_SET_GULL, f + i, q_gx[i] - s_scroll, (int)q_gy[i], false, false, true);
        } else if (q_gull_t <= 0 || i != 0) {
            add_draw(CRU_SET_Q_GULL, (f + i * 3) / 4 % 2, q_gx[i] - s_scroll, (int)q_gy[i], i == 1, true, false);
        }
    }
    if (q_gull_t > 0) {
        add_draw(CRU_SET_GULL, f, q_ringx - s_scroll, (int)q_ringy - 2, true, false, true);
        add_draw(CRU_SET_Q_RING, 1, q_ringx - s_scroll, (int)q_ringy + 1, false, false, true);
    }
    if (q_flags & QF_HATFLY) {
        add_draw(CRU_SET_Q_HAT, f / 2, q_hatx - s_scroll, (int)q_haty, false, false, q_haty < Y_MIN - 6);
    }
    if (q_dog == 2 && q_dog_item == IT_HAT) {
        add_draw(CRU_SET_Q_HAT, 0, s_dogx - s_scroll + 3 * (float)s_dogface, (int)s_dogy - 4, false, false,
                 s_dogy < Y_MIN - 6);
    }
    if (!(q_flags & QF_RINGLOST) && q_t >= Q_RING - 4 && q_t < Q_RING + 6 && qa(A_ADAM)->anim == 6) {
        add_draw(CRU_SET_Q_RING, (int)(s_anim_t * 2) & 1, QX_BENCH + 7 - s_scroll, (int)(qa(A_ADAM)->y - 8), false,
                 false, false);
    }
    (void)tw;
}

// ---------------------------------------------------------------- the screen layer
// (round 2: no small font in the play, and each text on the picture has a dark plate: the user could not
// read light text on the bright sky; each thing that a tap can use has a plate with an action icon)
#if BOARD_ROUND
// (the round panels: the bar as wide as the circle at its top row; the clock over it, in the middle)
#define QBOOK_W ((int)(SCR_W * 0.12f))
static int q_bar_hw(void)
{
    float r = SCR_W * 0.5f, dy = r - (float)QBAR_Y0;
    return (int)sqrtf(r * r - dy * dy);
}
static int q_item_x(void)
{
    return SCR_W / 2 + q_bar_hw() - 10 - (QBAR_H - 4);
}
static int q_book_x(void)
{
    return q_item_x() - QBOOK_W - 10;
}
static int q_map_x0(void)
{
    return SCR_W / 2 - q_bar_hw() + 12;
}
#else
#define QBOOK_W 40
#define QBAR_R                                                                                                         \
    (BOARD_BAR_SCREEN ? 0 : 24)  // (the CoreS3 frame: the right end 24 px in: the circle of the Watcher zoom)
static int q_item_x(void)
{
    return SCR_W - QBAR_R - (QBAR_H - 4) - 6;
}
static int q_book_x(void)
{
    return q_item_x() - QBOOK_W - 10;
}
static int q_map_x0(void)
{
    return BOARD_BAR_SCREEN ? 172 : 70;
}
#endif
static int q_map_x1(void)
{
    return q_book_x() - 14;
}
static float q_place(int i)
{
    return i == 0 ? QX_PORT + 40 : i == 1 ? qx_tower() + 40 : i == 2 ? QX_BENCH - 20 : QX_KIOSK;
}
static int q_map_px(float wx)
{
    return q_map_x0() + 26 * Q_IS +
           (int)((wx - QX_MIN) / (QX_MAX - QX_MIN) * (float)(q_map_x1() - q_map_x0() - 26 * Q_IS));
}
// a dark plate under a text (it reads on any picture)
static void q_plate(int x0, int y0, int x1, int y1, uint16_t edge)
{
    gfx_darken_rect(x0, y0, x1 - x0, y1 - y0, 2);
    gfx_frame_rect(x0, y0, x1 - x0, y1 - y0, 1, edge);
}

// ---- the things that a tap can pick: their boxes on the screen now, and their plates
enum {
    TG_PERSON,
    TG_HAT,
    TG_BALL,
    TG_GULLS
};
typedef struct {
    int kind, a, x0, y0, x1, y1;
    bool pill;
    int px0, py0, px1, py1;
} qtg_t;
static qtg_t q_tg[A_N + 4];
static int q_ntg;
#define QPILL_H (BOARD_ROUND ? 38 : 24)
#define QPK     (BOARD_ROUND ? 1.35f : 1.0f)  // (the round panels: the finger zones in px of the panel)
static void q_tg_add(int kind, int a, float wx, float feet, float hw, float h)
{
    if (q_ntg >= (int)(sizeof q_tg / sizeof q_tg[0])) {
        return;
    }
    float sx = q_sx(wx), sy = q_sy(feet), z = s_cam.z;
    qtg_t *t = &q_tg[q_ntg];
    memset(t, 0, sizeof *t);
    t->kind = kind;
    t->a = a;
    t->x0 = (int)(sx - hw * z);
    t->x1 = (int)(sx + hw * z);
    t->y0 = (int)(sy - h * z);
    t->y1 = (int)(sy + z);
    if (t->x1 < 0 || t->x0 >= SCR_W || t->y1 < QBAR_B || t->y0 >= SCR_H) {
        return;
    }
    q_ntg++;
}
static const char *q_tg_name(const qtg_t *t)
{
    static const uint8_t PN[A_N] = {L_ADAM, L_NOA, L_TOUR, L_MAYA, L_JUG};
    switch (t->kind) {
    case TG_PERSON:
        return qt_(PN[t->a]);
    case TG_HAT:
        return qt_(L_LB_HAT);
    case TG_BALL:
        return qt_(L_LB_BALL);
    default:
        return qt_(L_LB_GULLS);
    }
}
static int q_pill_w(const qtg_t *t)
{
    const char *nm = q_tg_name(t);
    return (8 + 18 + 5 + 8) * Q_IS + q_textw(&SF_NAME, nm, (int)strlen(nm));
}
static void q_targets(void)
{
    q_ntg = 0;
    // the things first (they are small and they matter), then the people
    if ((q_flags & QF_HATFLY) && q_dog == 0) {
        q_tg_add(TG_HAT, 0, q_hatx, q_haty + 1, 4, 4);
    }
    if ((q_flags & QF_BALLOUT) && q_dog == 0) {
        q_tg_add(TG_BALL, 0, q_ballx, q_bally + 1, 3, 4);
    }
    if (!(q_flags & QF_GULLS)) {
        q_tg_add(TG_GULLS, 0, QX_STAND + 13, (float)CRU_FEET_FAR + 3, 10, 7);
    }
    for (int a = 0; a < A_N; a++) {
        const person_t *p = qa(a);
        if (!p->on) {
            continue;
        }
        q_tg_add(TG_PERSON, a, p->x, p->y, a == A_MAYA ? 5.5f : 6.5f, a == A_MAYA ? 21 : 19);
    }
    // the plates: over each thing, no plate on a plate, none under the bar (no plates in a talk)
    if (q_shot == QS_TALK) {
        return;
    }
    for (int i = 0; i < q_ntg; i++) {
        qtg_t *t = &q_tg[i];
        int w = q_pill_w(t), cx = (t->x0 + t->x1) / 2;
        if (cx < w / 2 + 2) {
            cx = w / 2 + 2;
        }
        if (cx > SCR_W - w / 2 - 2) {
            cx = SCR_W - w / 2 - 2;
        }
        for (int step = 0; step < 3; step++) {
            int y1 = t->y0 - 3 - step * (QPILL_H + 2), y0 = y1 - QPILL_H;
            if (y0 < QBAR_B + 2) {
                break;
            }
#if BOARD_ROUND
            {  // (the round panels: the plate in the circle)
                float r = SCR_W * 0.5f, dy = fmaxf(fabsf(y0 - r), fabsf(y1 - r)),
                      hw = dy < r ? sqrtf(r * r - dy * dy) : 0;
                if (hw < w / 2 + 6) {
                    continue;
                }
                if (cx < r - hw + w / 2 + 6) {
                    cx = (int)(r - hw + w / 2 + 6);
                }
                if (cx > r + hw - w / 2 - 6) {
                    cx = (int)(r + hw - w / 2 - 6);
                }
            }
#endif
            bool hit = false;
            for (int k = 0; k < q_ntg && !hit; k++) {
                const qtg_t *o = &q_tg[k];
                if (k == i) {
                    continue;
                }
                // no plate on a plate, and none on another person or thing (a tap there is for it)
                // (the other one: its box grown to 52 x 52 px, as the tap sees it)
                int gx = (o->x1 - o->x0) < 52 ? (52 - (o->x1 - o->x0)) / 2 : 0,
                    gy = (o->y1 - o->y0) < 52 ? (52 - (o->y1 - o->y0)) / 2 : 0;
                hit = (k < i && o->pill && cx - w / 2 < o->px1 && o->px0 < cx + w / 2 && y0 < o->py1 && o->py0 < y1) ||
                      (cx - w / 2 < o->x1 + gx && o->x0 - gx < cx + w / 2 && y0 < o->y1 + gy && o->y0 - gy < y1);
            }
            if (hit) {
                continue;
            }
            t->pill = true;
            t->px0 = cx - w / 2;
            t->px1 = cx + w / 2;
            t->py0 = y0;
            t->py1 = y1;
            break;
        }
    }
}
// the target of a tap: on its plate; or inside its box grown to 44 x 44 px and a finger (22 px) around
// it (of two, the one whose middle is nearer); -1: none
static int q_pick(int x, int y)
{
    for (int i = 0; i < q_ntg; i++) {
        const qtg_t *t = &q_tg[i];
        if (t->pill && x >= t->px0 - 6 && x < t->px1 + 6 && y >= t->py0 - 6 && y < t->py1 + 6) {
            return i;
        }
    }
    int best = -1;
    float bs = 1e9f;
    for (int i = 0; i < q_ntg; i++) {
        const qtg_t *t = &q_tg[i];
        float cx = (t->x0 + t->x1) * 0.5f, cy = (t->y0 + t->y1) * 0.5f;
        float hw = fmaxf((t->x1 - t->x0) * 0.5f, 26 * QPK),
              hh = fmaxf((t->y1 - t->y0) * 0.5f, 26 * QPK);  // (52 px at least)
        float dx = fmaxf(0, fabsf(x - cx) - hw), dy = fmaxf(0, fabsf(y - cy) - hh), d = sqrtf(dx * dx + dy * dy);
        if (d > 22 * QPK) {
            continue;
        }
        // (a person: the ground under the feet is for walking: the zone ends 6 px under them)
        if (t->kind == TG_PERSON && y > t->y1 + 6 * QPK) {
            continue;
        }
        float score = d * 3 + fabsf(x - cx) + fabsf(y - cy) * 0.5f;
        if (score < bs) {
            bs = score;
            best = i;
        }
    }
    return best;
}

// ---- the icons: the item in the hand, the notebook, the map, the actions (talk, PITA)
static void q_icon(int it, int x, int y, int s)
{
    gfx_fill_rect(x, y, s, s, rgb(24, 18, 40));
    gfx_frame_rect(x, y, s, s, 1, rgb(255, 179, 92));
    int c = s / 2;
    switch (it) {
    case IT_HAT:
        gfx_fill_rect(x + 3, y + c + 2, s - 6, 3, rgb(236, 200, 130));
        gfx_fill_rect(x + c - s / 4, y + c - s / 5, s / 2, s / 4 + 1, rgb(236, 200, 130));
        gfx_fill_rect(x + c - s / 4, y + c, s / 2, 2, rgb(200, 60, 50));
        break;
    case IT_BANK:
        gfx_fill_rect(x + c - s / 5, y + s / 5, 2 * s / 5, s - 2 * s / 5, rgb(60, 70, 90));
        gfx_fill_rect(x + c - s / 8, y + s / 4 + 2, s / 4, s / 6, rgb(120, 230, 140));
        break;
    case IT_BALL:
        gfx_fill_circle(x + c, y + c, s / 4, rgb(90, 200, 255));
        break;
    case IT_RIBBON:
        for (int i = 0; i < s - 6; i++) {
            gfx_fill_rect(x + 3 + i, y + c + (int)(s / 8.0f * sinf(i * 0.6f)), 1, 3, rgb(255, 90, 150));
        }
        break;
    default:
        break;
    }
}
static void q_book(int x, int y, int w, int h, bool lit)
{
    gfx_fill_rect(x, y, w, h, lit ? rgb(120, 70, 40) : rgb(24, 18, 40));
    gfx_frame_rect(x, y, w, h, 1, rgb(255, 179, 92));
    const int k = Q_IS;  // (the round panels: 2 times as big)
    int cx = x + w / 2, by = y + h / 2 - 5 * k;
    gfx_fill_rect(cx - 11 * k, by, 10 * k, 11 * k, rgb(250, 238, 214));
    gfx_fill_rect(cx + 1 * k, by, 10 * k, 11 * k, rgb(250, 238, 214));
    for (int i = 0; i < 3; i++) {
        gfx_fill_rect(cx - 9 * k, by + (3 + i * 3) * k, 6 * k, 1 * k, rgb(150, 120, 100));
        gfx_fill_rect(cx + 3 * k, by + (3 + i * 3) * k, 6 * k, 1 * k, rgb(150, 120, 100));
    }
    gfx_fill_rect(cx - 1 * k, by - 1 * k, 2 * k, 13 * k, rgb(200, 90, 60));
}
// a folded map (20 x 14)
static void q_map_icon(int x, int y)
{
    const int k = Q_IS;
    for (int i = 0; i < 3; i++) {
        int dy = i == 1 ? 2 : 0;
        gfx_fill_rect(x + i * 7 * k, y + dy * k, 6 * k, 12 * k, i == 1 ? rgb(214, 196, 150) : rgb(240, 226, 186));
    }
    gfx_fill_rect(x + 3 * k, y + 5 * k, 12 * k, 1 * k, rgb(200, 70, 60));
    gfx_fill_rect(x + 14 * k, y + 3 * k, 2 * k, 3 * k, rgb(200, 70, 60));
}
// talk: a speech bubble (18 x 14)
static void q_ic_talk(int x, int y)
{
    const int k = Q_IS;
    gfx_fill_rect(x + 1 * k, y, 16 * k, 11 * k, rgb(255, 250, 240));
    gfx_fill_rect(x, y + 1 * k, 18 * k, 9 * k, rgb(255, 250, 240));
    gfx_fill_rect(x + 3 * k, y + 11 * k, 3 * k, 2 * k, rgb(255, 250, 240));
    gfx_fill_rect(x + 2 * k, y + 13 * k, 2 * k, 1 * k, rgb(255, 250, 240));
    for (int i = 0; i < 3; i++) {
        gfx_fill_rect(x + (4 + i * 4) * k, y + 5 * k, 2 * k, 2 * k, rgb(60, 50, 70));
    }
}
// PITA's job: a paw (18 x 14)
static void q_ic_paw(int x, int y)
{
    uint16_t c = rgb(255, 214, 90);
    const int k = Q_IS;
    gfx_fill_circle(x + 9 * k, y + 10 * k, 4 * k, c);
    gfx_fill_circle(x + 3 * k, y + 5 * k, 2 * k, c);
    gfx_fill_circle(x + 7 * k, y + 2 * k, 2 * k, c);
    gfx_fill_circle(x + 12 * k, y + 2 * k, 2 * k, c);
    gfx_fill_circle(x + 15 * k, y + 5 * k, 2 * k, c);
}
static void q_talk_box_rect(int *x0, int *y0, int *x1, int *maxl);
static int q_talk_h(int nl);
static void q_pills(void)
{
    int bx0 = -1, by0 = 0, bx1 = 0, bml = 0;
    if (q_say_t > 0) {
        q_talk_box_rect(&bx0, &by0, &bx1, &bml);
    }
    for (int i = 0; i < q_ntg; i++) {
        const qtg_t *t = &q_tg[i];
        if (!t->pill) {
            continue;
        }
        if (bx0 >= 0 && t->px0 < bx1 && bx0 < t->px1 && t->py0 < by0 + q_talk_h(bml)) {
            continue;  // (under the talk box)
        }
        bool lit = q_hi_t > 0 && q_hi_kind == t->kind && q_hi_a == t->a;
        bool thing = t->kind != TG_PERSON;
        uint16_t edge = lit ? rgb(255, 255, 255) : thing ? rgb(255, 214, 90) : rgb(255, 228, 196);
        q_plate(t->px0, t->py0, t->px1, t->py1, edge);
        if (lit) {
            gfx_frame_rect(t->px0 + 1, t->py0 + 1, t->px1 - t->px0 - 2, t->py1 - t->py0 - 2, 1, edge);
        }
        // the icon: a paw for PITA's jobs; for a person, a bubble (talk) or the item in the hand (give)
        int ix = t->px0 + 8 * Q_IS, iy = t->py0 + (QPILL_H - 14 * Q_IS) / 2;
        if (thing) {
            q_ic_paw(ix, iy);
        } else if (q_item) {
            q_icon(q_item, ix, t->py0 + 3, QPILL_H - 6);
        } else {
            q_ic_talk(ix, iy);
        }
        const char *nm = q_tg_name(t);
        q_line(&SF_NAME, nm, (int)strlen(nm), (float)(ix + (18 + 5) * Q_IS), t->py0 + (BOARD_ROUND ? 27 : 17),
               thing ? rgb(255, 222, 120) : rgb(255, 255, 255), 255, q_lang == 1);
        // a thing for PITA also glows (a soft ring), so the eye finds it
        if (thing) {
            float r = 8 + (t->x1 - t->x0) * 0.5f + 2 * sinf(s_anim_t * 5);
            int a = 120 + (int)(80 * sinf(s_anim_t * 5));
            int cx2 = (t->x0 + t->x1) / 2, cy2 = (t->y0 + t->y1) / 2;
            for (int k = 0; k < 48; k++) {
                float u = k * 6.2831853f / 48;
                q_plot(cx2 + (int)(r * cosf(u)), cy2 + (int)(r * 0.7f * sinf(u)), rgb(255, 230, 140), a);
            }
        }
    }
}

static bool q_clue_new_seen(void)
{
    return q_clue_new;
}
static void q_bar(void)
{
    char b[24];
    q_clock(q_t, b, sizeof b);
#if BOARD_ROUND
    {
        // the round panels: the clock on a plate over the bar, in the middle; the bar as wide as the circle at its top
        int cw = q_textw(&SF_NAME, b, (int)strlen(b)) + 20, hw = q_bar_hw();
        gfx_darken_rect(SCR_W / 2 - cw / 2, QBAR_Y0 - 32, cw, 32, 2);
        q_line(&SF_NAME, b, (int)strlen(b), SCR_W / 2.0f - (cw - 20) / 2.0f, QBAR_Y0 - 6, rgb(255, 217, 160), 255,
               false);
        gfx_darken_rect(SCR_W / 2 - hw, QBAR_Y0, 2 * hw, QBAR_H, 2);
        gfx_fill_rect(SCR_W / 2 - hw, QBAR_B - 1, 2 * hw, 1, rgb(255, 179, 92));
    }
#else
    gfx_darken_rect(0, 0, SCR_W, QBAR_H, 2);
    q_line(&SF_NAME, b, (int)strlen(b), BOARD_BAR_SCREEN ? 10 : 8, QBAR_H / 2 + 5, rgb(255, 217, 160), 255, false);
#endif
#if BOARD_BAR_SCREEN
    char lb[32];
    snprintf(lb, sizeof lb, "%s %d", qt_(L_LOOP), q_loop);
    q_line(&SF_TEXT, lb, (int)strlen(lb), 72, QBAR_H / 2 + 5, rgb(255, 255, 255), 255, q_lang == 1);
#endif
    // the map: an icon and the promenade with the places and you (a tap opens the MAP)
    int x0 = q_map_x0(), x1 = q_map_x1(), my = QBAR_Y0 + QBAR_H / 2;
    q_map_icon(x0, my - 6 * Q_IS);
#if BOARD_ROUND
    gfx_fill_rect(x0 + 26 * Q_IS, my - 1, x1 - x0 - 26 * Q_IS, 3, rgb(183, 174, 201));
    for (int i = 0; i < 4; i++) {
        int px = q_map_px(q_place(i));
        gfx_fill_rect(px - 3, my - 5, 7, 12, rgb(255, 179, 92));
    }
    int me = q_map_px(q_px);
    gfx_fill_rect(me - 5, my - 10, 11, 22, rgb(255, 59, 48));
    gfx_frame_rect(me - 5, my - 10, 11, 22, 1, rgb(255, 255, 255));
#else
    gfx_fill_rect(x0 + 26, my, x1 - x0 - 26, 2, rgb(183, 174, 201));
    for (int i = 0; i < 4; i++) {
        int px = q_map_px(q_place(i));
        gfx_fill_rect(px - 2, my - 3, 5, 8, rgb(255, 179, 92));
    }
    int me = q_map_px(q_px);
    gfx_fill_rect(me - 3, my - 6, 7, 14, rgb(255, 59, 48));
    gfx_frame_rect(me - 3, my - 6, 7, 14, 1, rgb(255, 255, 255));
#endif
    bool glow = q_clue_new_seen() && ((int)(s_anim_t * 3) & 1);
    q_book(q_book_x(), QBAR_Y0 + 2, QBOOK_W, QBAR_H - 4, glow);
    q_icon(q_item, q_item_x(), QBAR_Y0 + 2, QBAR_H - 4);
}

// ---- the MAP panel: the four places as big buttons (the time stops while it is open)
#if BOARD_ROUND
// the round panels: a panel is the whole circle (an edge, a dark fill)
static void q_round_panel(void)
{
    int c = SCR_W / 2;
    gfx_darken_rect(0, 0, SCR_W, SCR_H, 2);
    gfx_fill_circle(c, SCR_H / 2, c - 3, rgb(255, 179, 92));
    gfx_fill_circle(c, SCR_H / 2, c - 5, rgb(30, 24, 52));
}
#endif
static void q_map_buttons(int i, int *x, int *y, int *w, int *h)
{
#if BOARD_ROUND
    // (the round panels: 2 x 2 in the middle of the circle)
    *w = (int)(SCR_W * 0.36f);
    *h = (int)(SCR_H * 0.15f);
    *x = SCR_W / 2 + (i % 2 ? 4 : -4 - *w);
    *y = (int)(SCR_H * 0.30f) + (i / 2) * (*h + 12);
#elif BOARD_BAR_SCREEN
    *w = (SCR_W - 40 - 3 * 8) / 4;
    *h = 44;
    *x = 20 + i * (*w + 8);
    *y = 64;
#else
    *w = (SCR_W - 40 - 10) / 2;
    *h = 50;
    *x = 20 + (i % 2) * (*w + 10);
    *y = 76 + (i / 2) * (*h + 10);
#endif
}
static void q_map_close(int *x, int *y, int *w, int *h)
{
    *w = 140;
    *h = 44;  // (44 px for the thumb)
    *x = (SCR_W - *w) / 2;
    *y = SCR_H - *h - 6;
#if BOARD_ROUND
    *w = (int)(SCR_W * 0.40f);  // (the round panels: in the circle, over its bottom)
    *h = (int)(SCR_H * 0.13f);
    *x = (SCR_W - *w) / 2;
    *y = (int)(SCR_H * 0.71f);
#endif
}
static void q_map_draw(void)
{
#if BOARD_ROUND
    q_round_panel();
    q_text_c(&SF_NAME, qt_(L_MAP), SCR_W / 2, (int)(SCR_H * 0.13f), rgb(255, 179, 92));
    int sx0 = (int)(SCR_W * 0.16f), sx1 = SCR_W - sx0, sy = (int)(SCR_H * 0.21f);
#else
    gfx_darken_rect(0, 0, SCR_W, SCR_H, 2);
    gfx_fill_rect(6, 4, SCR_W - 12, SCR_H - 8, rgb(30, 24, 52));
    gfx_frame_rect(6, 4, SCR_W - 12, SCR_H - 8, 1, rgb(255, 179, 92));
    q_text_in(&SF_NAME, qt_(L_MAP), 16, SCR_W - 16, 22, rgb(255, 179, 92));
    // the promenade: the places and you
    int sx0 = 20, sx1 = SCR_W - 20, sy = BOARD_BAR_SCREEN ? 40 : 44;
#endif
    gfx_fill_rect(sx0, sy, sx1 - sx0, 3, rgb(183, 174, 201));
    for (int i = 0; i <= 4; i++) {
        float wx = i < 4 ? q_place(i) : q_px;
        int px = sx0 + (int)((wx - QX_MIN) / (QX_MAX - QX_MIN) * (float)(sx1 - sx0));
        if (i < 4) {
            gfx_fill_rect(px - 3, sy - 4, 7, 11, rgb(255, 179, 92));
        } else {
            gfx_fill_rect(px - 4, sy - 8, 9, 19, rgb(255, 59, 48));
            gfx_frame_rect(px - 4, sy - 8, 9, 19, 1, rgb(255, 255, 255));
        }
    }
    for (int i = 0; i < 4; i++) {
        int x, y, w, h;
        q_map_buttons(i, &x, &y, &w, &h);
        bool here = fabsf(q_px - q_place(i)) < 60;
        gfx_fill_rect(x, y, w, h, here ? rgb(110, 70, 40) : rgb(60, 46, 100));
        gfx_frame_rect(x, y, w, h, 1, rgb(255, 179, 92));
        q_text_c(&SF_NAME, qt_(L_PORT + i), x + w / 2, y + h / 2 + (BOARD_ROUND ? 8 : 6), rgb(255, 255, 255));
    }
    int x, y, w, h;
    q_map_close(&x, &y, &w, &h);
    gfx_fill_rect(x, y, w, h, rgb(90, 50, 40));
    q_text_c(&SF_TEXT, qt_(L_NB_CLOSE), x + w / 2, y + h / 2 + (BOARD_ROUND ? 8 : 6), rgb(255, 255, 255));
}
static void q_map_tap(int tx, int ty)
{
    for (int i = 0; i < 4; i++) {
        int x, y, w, h;
        q_map_buttons(i, &x, &y, &w, &h);
        if (tx >= x - 4 && tx < x + w + 4 && ty >= y - 4 && ty < y + h + 4) {
            q_mode = QM_PLAY;
            q_act = QA_NONE;
            q_walk_to(q_place(i), (float)CRU_FEET_BIKE, true);
            return;
        }
    }
    int x, y, w, h;
    q_map_close(&x, &y, &w, &h);
    if (ty >= y - 6) {
        q_mode = QM_PLAY;
    }
}

// ---- the talk box: the 3.49 at the side away from the person; the CoreS3 at the top
static void q_talk_box_rect(int *x0, int *y0, int *x1, int *maxl)
{
#if BOARD_BAR_SCREEN
    int left = q_shot == QS_TALK ? q_talk_side == 0 : q_sx(q_px) > SCR_W / 2;
    *x0 = left ? 6 : SCR_W / 2 + 4;
    *x1 = left ? SCR_W / 2 - 4 : SCR_W - 6;
    *y0 = QBAR_H + 4;
    *maxl = 5;
#elif BOARD_ROUND
    // (the round panels: under the bar, as wide as the circle lets it be)
    *x0 = (int)(SCR_W * 0.09f);
    *x1 = SCR_W - *x0;
    *y0 = QBAR_B + 4;
    *maxl = 4;
#else
    *x0 = 6;
    *x1 = SCR_W - 6;
    *y0 = QBAR_H + 4;
    *maxl = 3;
#endif
}
static int q_talk_h(int nl)
{
    return (BOARD_ROUND ? 34 : 24) + nl * SF_TEXT.line;
}
static void q_talkbox(void)
{
    if (q_say_t <= 0) {
        return;
    }
    const sfont_t *f = &SF_TEXT;
    int x0, y0, x1, maxl;
    q_talk_box_rect(&x0, &y0, &x1, &maxl);
    qspan_t ln[6];
    int nl = q_wrap(f, qt_(q_say_l), x1 - x0 - (BOARD_ROUND ? 28 : 18), ln, maxl);
    int h = q_talk_h(nl);
    gfx_fill_rect(x0, y0, x1 - x0, h, rgb(255, 248, 236));
    gfx_fill_rect(x0, y0, x1 - x0, 2, rgb(255, 179, 92));
    gfx_frame_rect(x0, y0, x1 - x0, h, 1, rgb(200, 140, 80));
    const int pad = BOARD_ROUND ? 14 : 9, nb = BOARD_ROUND ? 27 : 17, lb = BOARD_ROUND ? 25 : 17;
    q_text_in(&SF_NAME, qt_(q_say_who), x0 + pad, x1 - pad, y0 + nb, rgb(190, 70, 40));
    for (int i = 0; i < nl; i++) {
        int w = q_textw(f, ln[i].s, ln[i].n);
        q_line(f, ln[i].s, ln[i].n, q_lang ? (float)(x1 - pad - w) : (float)(x0 + pad), y0 + lb + (i + 1) * f->line,
               rgb(42, 34, 56), 255, q_lang == 1);
    }
}

// ---- the goal now: the first problem that this loop did not solve yet (with its clue)
static int q_goal(void)
{
    static const uint8_t H[P_N][3] = {{L_H_RING1, L_H_RING2, L_H_RING3},
                                      {L_H_NOA1, L_H_NOA2, L_H_NOA3},
                                      {L_H_BAL1, L_H_BAL2, L_H_BAL3},
                                      {L_H_PHO1, L_H_PHO2, L_H_PHO3}};
    bool done[P_N] = {(q_flags & QF_GULLS) != 0, (q_flags & QF_TEXTED) != 0, (q_flags & QF_TIED) != 0,
                      (q_flags & QF_TOLD) != 0};
    if (q_flags & QF_RINGLOST) {
        done[P_RING] = false;
    }
    for (int i = 0; i < P_N; i++) {
        if (q_fail[i] && !done[i]) {
            return H[i][q_fail[i] - 1];
        }
    }
    if (!(q_know >> K_FLASH & 1)) {
        return L_G_START;
    }
    bool any = false, all = true;
    for (int i = 0; i < P_N; i++) {
        any |= q_fail[i] != 0;
        all &= done[i];
    }
    if (!any) {
        return q_t < 80 ? L_G_WATCH : L_G_FLASH;
    }
    return all ? L_G_SOON : L_G_FLASH;
}

// the leash (with the HD art): a thin line with a sag, from the hand to the collar (view art points)
static void q_leash(void)
{
    if (!s_hd_on) {
        return;
    }
    uint16_t c = rgb(150, 34, 40), c2 = rgb(200, 60, 60);
    float w = s_cam.z * 0.45f;
    for (int i = 0; i < s_nleash; i++) {
        const leash_t *l = &s_leash[i];
        float x0 = scr_x(l->x0), y0 = scr_y(l->y0), x1 = scr_x(l->x1), y1 = scr_y(l->y1);
        int ns = (int)(fabsf(x1 - x0) + fabsf(y1 - y0)) + 2;
        for (int k = 0; k <= ns; k++) {
            float t = (float)k / (float)ns;
            float x = lerpf(x0, x1, t), y = lerpf(y0, y1, t) + 2.5f * s_cam.z * sinf(PI_F * t);
            for (int d = 0; d < (int)(w + 0.5f) || d == 0; d++) {
                q_plot((int)x, (int)y + d, d ? c : c2, 255);
            }
        }
    }
}
// a text in up to two lines on a dark plate, centred; returns the bottom
// (the round panels: narrower, the plate is near the bottom of the circle; QCAP_Y: the bottom of the plate)
#if BOARD_ROUND
#define QCAP_W ((int)(SCR_W * 0.78f))
#else
#define QCAP_W (SCR_W - 32)
#endif
// the top of a caption plate of nl lines: at the bottom of the frame (the round panels: under the bar, in the sky: the
// bottom of the circle is narrow, and the people walk there)
static int q_cap_y0(int nl)
{
    return BOARD_ROUND ? QBAR_B + 10 : SCR_H - (8 + nl * SF_TEXT.line) - 4;
}
static int q_plate_text(const char *s, int y0, uint16_t col, uint16_t edge)
{
    qspan_t ln[2];
    int nl = q_wrap(&SF_TEXT, s, QCAP_W, ln, 2), wmax = 0;
    for (int i = 0; i < nl; i++) {
        int w = q_textw(&SF_TEXT, ln[i].s, ln[i].n);
        if (w > wmax) {
            wmax = w;
        }
    }
    int h = 8 + nl * SF_TEXT.line, x0 = (SCR_W - wmax) / 2 - 10;
    q_plate(x0, y0, x0 + wmax + 20, y0 + h, edge);
    for (int i = 0; i < nl; i++) {
        int w = q_textw(&SF_TEXT, ln[i].s, ln[i].n);
        q_line(&SF_TEXT, ln[i].s, ln[i].n, (SCR_W - w) / 2.0f, y0 + 4 + (i + 1) * SF_TEXT.line - 5, col, 255,
               q_lang == 1);
    }
    return y0 + h;
}
static void q_overlay(void)
{
    // the balloon of MAYA in the sky; the juggler's ball (on the promenade or on the sand)
    if (q_flags & QF_RELEASED) {
        int x = (int)q_sx(q_balx), y = (int)q_sy(q_baly);
        gfx_fill_circle(x, y, (int)(2 * s_cam.z), rgb(244, 56, 72));
        gfx_fill_rect(x, y + (int)(2 * s_cam.z), 1, (int)(4 * s_cam.z), rgb(200, 200, 210));
    }
    if (q_flags & QF_BALLOUT) {
        int x = (int)q_sx(q_ballx), y = (int)q_sy(q_bally - 1);
        int r = (int)(2.2f * s_cam.z);
        gfx_fill_circle(x, y, r, rgb(90, 200, 255));
        gfx_fill_rect(x - r / 2, y - r / 2, 2, 2, rgb(220, 250, 255));
    }
    // the green flash on the horizon
    if ((q_flags & QF_FLASHED) && q_t < Q_FLASH + 4) {
        float a = 1 - (q_t - Q_FLASH) / 4;
        int x = (int)scr_x((float)(CRU_SUN_X - CRU_WIDE_OFF)), y = (int)scr_y((float)CRU_HORIZON - 1);
        for (int i = -12; i <= 12; i++) {
            for (int j = -1; j <= 1; j++) {
                q_plot(x + i, y + j, rgb(124, 242, 160), (int)(220 * a * (1 - fabsf((float)i) / 13)));
            }
        }
    }
    q_leash();
    q_targets();
    q_pills();
    // the tap: a ring that grows and fades
    if (q_ring_t > 0) {
        float u = 1 - q_ring_t / 0.35f;
        float r = 6 + 12 * u;
        int a = (int)(220 * (1 - u));
        for (int k = 0; k < 36; k++) {
            float v = k * 6.2831853f / 36;
            q_plot(q_ring_x + (int)(r * cosf(v)), q_ring_y + (int)(r * sinf(v)), rgb(255, 255, 255), a);
        }
    }
    q_bar();
    q_talkbox();
    // the caption of an event (at the bottom); the goal note (under the bar)
    bool cap = q_say_t <= 0 && q_cap_t > 0 && q_res_t <= 0;
    if (cap) {
        char c[16], line[200];
        q_clock(q_cap_at, c, sizeof c);
        if (q_cap_l >= L_EV_HAT && q_cap_l <= L_EV_NOAGO) {
            snprintf(line, sizeof line, "%s  %s", c, qt_(q_cap_l));
        } else {
            snprintf(line, sizeof line, "%s", qt_(q_cap_l));
        }
        qspan_t ln[2];
        int nl = q_wrap(&SF_TEXT, line, QCAP_W, ln, 2);
        q_plate_text(line, q_cap_y0(nl), rgb(255, 236, 200), rgb(255, 179, 92));
    }
    if (!cap && q_say_t <= 0 && q_goal_t > 0 && q_goal_l >= 0 && q_res_t <= 0 && q_shot != QS_EVENT) {
        qspan_t ln[2];
        int nl = q_wrap(&SF_TEXT, qt_(q_goal_l), QCAP_W, ln, 2);
        q_plate_text(qt_(q_goal_l), q_cap_y0(nl), rgb(255, 255, 255), rgb(124, 242, 160));
    }
    // the result of the flash (what was missing), on a panel
    if (q_res_t > 0 && q_say_t <= 0) {
#if BOARD_ROUND
        int lh = 30, h = 46 + q_nres * lh + 36, w = (int)(SCR_W * 0.8f), t0 = 28, l0 = 58, c0 = 11;
#else
        int lh = 19, h = 30 + q_nres * lh + 24, w = BOARD_BAR_SCREEN ? 330 : 290, t0 = 19, l0 = 37, c0 = 7;
#endif
        int x0 = (SCR_W - w) / 2, y0 = BOARD_BAR_SCREEN ? QBAR_H + 2 : (SCR_H - h) / 2;
        if (y0 + h > SCR_H - 2) {
            y0 = SCR_H - 2 - h;
        }
        gfx_darken_rect(x0, y0, w, h, 2);
        gfx_frame_rect(x0, y0, w, h, 1, rgb(124, 242, 160));
        q_text_c(&SF_NAME, qt_(L_R_FLASH), SCR_W / 2, y0 + t0, rgb(124, 242, 160));
        for (int i = 0; i < q_nres; i++) {
            q_text_c(&SF_TEXT, qt_(q_res[i]), SCR_W / 2, y0 + l0 + i * lh, rgb(255, 255, 255));
        }
        q_text_c(&SF_TEXT, qt_(L_R_CLUES), SCR_W / 2, y0 + h - c0, rgb(255, 214, 90));
    }
    if (q_ff > 0) {
        if (BOARD_ROUND) {
            q_text_o(&SF_NAME, ">>", SCR_W / 2, (int)(SCR_H * 0.95f), rgb(255, 217, 160));
        } else {
            q_text_o(&SF_NAME, ">>", SCR_W - 30, SCR_H - 10, rgb(255, 217, 160));
        }
    }
}

// ---------------------------------------------------------------- the notebook
// The event rows are 44 px (the 3.49: two columns of 2) and 48 px (the CoreS3 frame: 3 rows), on
// pages. A tap on an event row only asks (WAIT UNTIL THIS EVENT? with BACK and GO): the jump of the time needs GO, at the
// place of CLOSE, 0.3 s or more after the question. The buttons are 40 px high; REWIND (a new loop now) is at the far
// left, 16 px from the next button, and asks for a second tap (TAP AGAIN, 0.25-2.5 s).
#if BOARD_BAR_SCREEN
#define NB_ROW  44
#define NB_PER  2  // rows in a column
#define NB_COLS 2
#define NB_Y0   30
#elif BOARD_ROUND
// (the round panels: 3 rows of 70 px (6.6 mm) in the middle of the circle, 0.76 of its width)
#define NB_ROW  ((int)(SCR_H * 0.15f))
#define NB_PER  3
#define NB_COLS 1
#define NB_Y0   ((int)(SCR_H * 0.21f))
#define NB_X0   ((int)(SCR_W * 0.12f))
#define NB_CW   (SCR_W - 2 * NB_X0)
#else
#define NB_ROW  48
#define NB_PER  3
#define NB_COLS 1
#define NB_Y0   40
#endif
#ifndef NB_X0
#define NB_X0 0
#define NB_CW (SCR_W / NB_COLS)
#endif
#define NB_PAGE (NB_PER * NB_COLS)
#define Q_ARM_S 2.5f  // the time for a second tap (TAP AGAIN)
static int nb_rows(int *ks)
{
    int n = 0;
    // in the order of the evening
    for (int pass = 0; pass < KN_N; pass++) {
        int best = -1;
        for (int k = 0; k < KN_N; k++) {
            if (!(q_know >> k & 1)) {
                continue;
            }
            bool used = false;
            for (int i = 0; i < n; i++) {
                used |= ks[i] == k;
            }
            if (used) {
                continue;
            }
            if (best < 0 || KT[k] < KT[best]) {
                best = k;
            }
        }
        if (best < 0) {
            break;
        }
        ks[n++] = best;
    }
    return n;
}
// the page of the notebook: the event pages first (as many as they need), then the clues pages
static int q_nb_page;
static int q_nb_sel = -1;                  // the event (k) of the question WAIT UNTIL THIS EVENT?, or -1
static float q_nb_sel_t, q_rew_arm = -99;  // s_anim_t of the question; of the first tap on REWIND
static int q_nb_sel_x;                     // the middle of the column of the tapped row: GO goes to the other side
static int q_nb_go(void)
{
    return q_nb_sel_x > SCR_W / 2 ? 0 : 2;
}  // the slot of GO (BACK: the other end slot)
static int nb_event_pages(void)
{
    int ks[KN_N], n = nb_rows(ks);
    return n > NB_PAGE ? (n + NB_PAGE - 1) / NB_PAGE : 1;
}
static bool q_rew_armed(void)
{
    float d = s_anim_t - q_rew_arm;
    return d >= 0 && d < Q_ARM_S;
}
// the three buttons at the bottom: a new loop, the next page, close
static void q_nb_buttons(int *by, int *bh, int *bw)
{
    *bh = 40;
    *by = SCR_H - *bh - (BOARD_BAR_SCREEN ? 4 : 6);
    *bw = (SCR_W - 32 - 16 - 8) / 3;
#if BOARD_ROUND
    *bh = (int)(SCR_H * 0.13f);  // (the round panels: the row in the circle, over its bottom)
    *by = (int)(SCR_H * 0.68f);
    *bw = ((int)(SCR_W * 0.75f) - 24) / 3;
#endif
}
static int q_nb_btn_x(int i, int bw)
{
    return (BOARD_ROUND ? SCR_W / 2 - (3 * bw + 24) / 2 : 16) + i * (bw + 8) + (i > 0 ? 8 : 0);
}
// the clues of the failed loops: for each problem, the clue of its level
static int q_clues(uint8_t *out)
{
    static const uint8_t H[P_N][3] = {{L_H_RING1, L_H_RING2, L_H_RING3},
                                      {L_H_NOA1, L_H_NOA2, L_H_NOA3},
                                      {L_H_BAL1, L_H_BAL2, L_H_BAL3},
                                      {L_H_PHO1, L_H_PHO2, L_H_PHO3}};
    int n = 0;
    for (int i = 0; i < P_N; i++) {
        if (q_fail[i]) {
            out[n++] = H[i][q_fail[i] - 1];
        }
    }
    return n;
}
#define NB_CLUE_Y (BOARD_BAR_SCREEN ? 30 : BOARD_ROUND ? (int)(SCR_H * 0.20f) : 36)
static int q_clue_w(void)
{
    return BOARD_ROUND ? (int)(SCR_W * 0.72f) : SCR_W - 48;
}
static int q_clue_rows(void)
{
    int by, bh, bw;
    q_nb_buttons(&by, &bh, &bw);
    return (by - 4 - NB_CLUE_Y) / SF_TEXT.line;
}
// the first clue of each clues page (pages[0] = 0); returns the count of pages
static int q_clue_pages(int *pages)
{
    uint8_t cl[P_N];
    int n = q_clues(cl), np = 1, rows = 0;
    pages[0] = 0;
    for (int i = 0; i < n; i++) {
        qspan_t ln[4];
        int nl = q_wrap(&SF_TEXT, qt_(cl[i]), q_clue_w(), ln, 4);
        if (rows + nl > q_clue_rows() && rows > 0) {
            pages[np++] = i;
            rows = 0;
        }
        rows += nl;
    }
    pages[np] = n;
    return np;
}
static void q_note_draw(void)
{
#if BOARD_ROUND
    q_round_panel();
#else
    gfx_darken_rect(0, 0, SCR_W, SCR_H, 2);
    gfx_fill_rect(6, 4, SCR_W - 12, SCR_H - 8, rgb(30, 24, 52));
    gfx_frame_rect(6, 4, SCR_W - 12, SCR_H - 8, 1, rgb(255, 179, 92));
#endif
    int pages[P_N + 2], np = q_clue_pages(pages), ne = nb_event_pages();
    if (q_nb_page >= ne + np) {
        q_nb_page = 0;
    }
    const bool ev = q_nb_page < ne;
    const int cp = q_nb_page - ne + 1;  // the clues page (1..np)
    char t[64];
    if (ev && ne > 1 && !BOARD_BAR_SCREEN) {
        snprintf(t, sizeof t, "%s - %s %d  %d/%d", qt_(L_NB), qt_(L_LOOP), q_loop, q_nb_page + 1, ne);
    } else if (ev || np < 2) {
        snprintf(t, sizeof t, "%s - %s %d", qt_(ev ? L_NB : L_NB_CLUES), qt_(L_LOOP), q_loop);
    } else {
        snprintf(t, sizeof t, "%s %d/%d", qt_(L_NB_CLUES), cp, np);
    }
    if (BOARD_ROUND) {
        q_text_c(&SF_NAME, t, SCR_W / 2, (int)(SCR_H * 0.12f), rgb(255, 179, 92));
    } else {
        q_text_in(&SF_NAME, t, 16, SCR_W - 16, 21, rgb(255, 179, 92));
    }
    int by, bh, bw;
    q_nb_buttons(&by, &bh, &bw);
    // (the round panels: the texts lower in their rows, the margins in the circle)
    const int rk = BOARD_ROUND ? 1 : 0, mx0 = BOARD_ROUND ? NB_X0 + 6 : 16, mx1 = SCR_W - mx0;
    if (ev && q_nb_sel >= 0) {
        // the question: wait until this event? (the time, the event; BACK and GO below)
        char c[12];
        q_clock(KT[q_nb_sel], c, sizeof c);
        q_text_c(&SF_NAME, qt_(L_GOQ), SCR_W / 2, NB_Y0 + (rk ? 28 : 18), rgb(255, 179, 92));
        q_line(&SF_NAME, c, (int)strlen(c), SCR_W / 2.0f - q_textw(&SF_NAME, c, (int)strlen(c)) / 2.0f,
               NB_Y0 + (rk ? 68 : 44), rgb(255, 250, 240), 255, false);
        q_text_c(&SF_TEXT, qt_(KL[q_nb_sel]), SCR_W / 2, NB_Y0 + (rk ? 106 : 68), rgb(255, 250, 240));
    } else if (ev) {
        // the sunset strip, the events, now
        int sx0 = BOARD_BAR_SCREEN ? 220
                  : rk             ? (int)(SCR_W * 0.17f)
                                   : 16,
            sx1 = SCR_W - (rk ? sx0 : 16),
            sy = BOARD_BAR_SCREEN ? 12
                 : rk             ? (int)(SCR_H * 0.165f)
                                  : 28;
        for (int x = sx0; x < sx1; x++) {
            float u = (float)(x - sx0) / (float)(sx1 - sx0), t3 = q_light_t(u * Q_LOOP) / 3.15f;
            uint8_t r = (uint8_t)(246 - 230 * t3), g = (uint8_t)(196 - 184 * t3),
                    b = (uint8_t)(106 - 72 * t3 + 30 * sinf(t3 * 3));
            gfx_fill_rect(x, sy, 1, 6, rgb(r, g, b));
        }
        for (int k = 0; k < KN_N; k++) {
            if (q_know >> k & 1) {
                gfx_fill_rect(sx0 + (int)(KT[k] / Q_LOOP * (float)(sx1 - sx0)), sy - 3, 2, 12,
                              k == K_FLASH ? rgb(124, 242, 160) : rgb(255, 255, 255));
            }
        }
        gfx_fill_rect(sx0 + (int)(q_t / Q_LOOP * (float)(sx1 - sx0)) - 2, sy - 4, 4, 14, rgb(255, 59, 48));
        int ks[KN_N], n = nb_rows(ks);
        if (!n) {
            q_text_in(&SF_TEXT, qt_(L_NB_EMPTY), mx0, mx1, NB_Y0 + (rk ? 24 : 16), rgb(220, 210, 240));
        }
        for (int j = 0; j < NB_PAGE; j++) {
            int i = q_nb_page * NB_PAGE + j;
            if (i >= n) {
                break;
            }
            int k = ks[i];
            char c[12];
            q_clock(KT[k], c, sizeof c);
            bool future = KT[k] > q_t + 2;
            uint16_t col = future ? rgb(255, 250, 240) : rgb(170, 160, 190);
            int cw = NB_CW, col0 = NB_X0 + (j / NB_PER) * cw;
            if (q_lang) {
                col0 = SCR_W - cw - col0;  // (Hebrew: the first column at the right)
            }
            int ry0 = NB_Y0 + (j % NB_PER) * NB_ROW;
            if (future) {  // a row that a tap can use: a box
                gfx_fill_rect(col0 + 10, ry0 + 2, cw - 20, NB_ROW - 6, rgb(48, 38, 84));
                gfx_frame_rect(col0 + 10, ry0 + 2, cw - 20, NB_ROW - 6, 1, rgb(110, 90, 150));
            }
            int ry = ry0 + NB_ROW / 2 + (rk ? 7 : 4), a = col0 + 16, b = col0 + cw - 16, tw = rk ? 74 : 48;
            // (the round panels: a long event in the smaller font)
            const sfont_t *ef =
                    rk && q_textw(&SF_TEXT, qt_(KL[k]), (int)strlen(qt_(KL[k]))) > b - a - tw ? &SF_SMALL : &SF_TEXT;
            if (q_lang) {
                q_line(&SF_TEXT, c, (int)strlen(c), (float)(b - q_textw(&SF_TEXT, c, (int)strlen(c))), ry,
                       rgb(255, 179, 92), 255, false);
                q_text_in(ef, qt_(KL[k]), a, b - tw - 2, ry, col);
            } else {
                q_line(&SF_TEXT, c, (int)strlen(c), (float)a, ry, rgb(255, 179, 92), 255, false);
                q_text_in(ef, qt_(KL[k]), a + tw, b, ry, col);
            }
        }
    } else {
        uint8_t cl[P_N];
        q_clues(cl);
        int y = NB_CLUE_Y;
        if (pages[np] == 0) {
            q_text_in(&SF_TEXT, qt_(L_NB_NOCLUE), mx0, mx1, y + (rk ? 24 : 16), rgb(220, 210, 240));
        }
        for (int i = pages[cp - 1]; i < pages[cp]; i++) {
            qspan_t ln[4];
            int nl = q_wrap(&SF_TEXT, qt_(cl[i]), q_clue_w(), ln, 4);
            const int bx = rk ? (SCR_W - q_clue_w()) / 2 - 14 : 20, tx = rk ? (SCR_W - q_clue_w()) / 2 : 32;
            gfx_fill_rect(q_lang ? SCR_W - bx - 6 : bx, y + (rk ? 12 : 8), 5 + rk * 2, 5 + rk * 2, rgb(255, 179, 92));
            for (int j = 0; j < nl; j++) {
                int w = q_textw(&SF_TEXT, ln[j].s, ln[j].n);
                q_line(&SF_TEXT, ln[j].s, ln[j].n, q_lang ? (float)(SCR_W - tx - w) : (float)tx,
                       y + (rk ? 24 : 15) + j * SF_TEXT.line, rgb(255, 250, 240), 255, q_lang == 1);
            }
            y += nl * SF_TEXT.line;
        }
        q_clue_new = false;
    }
    // the buttons: a new loop (the first star), the next page, close; the question: BACK and GO
    const bool rew = q_rew_armed();
    for (int i = 0; i < 3; i++) {
        if (q_nb_sel >= 0 && i == 1) {
            continue;
        }
        int x = q_nb_btn_x(i, bw);
        static const uint16_t BC[3][3] = {{60, 46, 100}, {46, 80, 70}, {90, 50, 40}};
        uint16_t bg = rgb((uint8_t)BC[i][0], (uint8_t)BC[i][1], (uint8_t)BC[i][2]);
        int l;
        if (q_nb_sel >= 0) {
            l = i == q_nb_go() ? L_GO : L_BACK;
            if (i == q_nb_go()) {
                bg = rgb(46, 120, 76);
            }
        } else {
            bool more = ev ? q_nb_page < ne - 1 : cp < np;
            l = i == 0   ? (rew ? L_AGAIN : L_NB_STAR)
                : i == 2 ? L_NB_CLOSE
                : more   ? L_NB_MORE
                : ev     ? L_NB_CLUES
                         : L_NB_EVENTS;
            if (i == 0 && rew) {
                bg = rgb(170, 52, 36);
            }
        }
        gfx_fill_rect(x, by, bw, bh, bg);
        if (i == 0 && rew && q_nb_sel < 0) {  // the time that is left for the second tap
            int tw = (int)((float)(bw - 12) * (1 - (s_anim_t - q_rew_arm) / Q_ARM_S));
            if (tw > 1) {
                gfx_fill_rect(x + 6, by + bh - 5, tw, 2, rgb(255, 236, 200));
            }
        }
        const char *lt = qt_(l), *sp = strchr(lt, ' ');
        if (q_textw(&SF_TEXT, lt, (int)strlen(lt)) > bw - 8 && sp) {  // (too wide: two lines, as TAP / AGAIN)
            int n1 = (int)(sp - lt), w1 = q_textw(&SF_TEXT, lt, n1),
                w2 = q_textw(&SF_TEXT, sp + 1, (int)strlen(sp + 1));
            q_line(&SF_TEXT, lt, n1, x + (bw - w1) / 2.0f, by + bh / 2 - (rk ? 4 : 3), rgb(255, 255, 255), 255,
                   q_lang == 1);
            q_line(&SF_TEXT, sp + 1, (int)strlen(sp + 1), x + (bw - w2) / 2.0f, by + bh / 2 + (rk ? 23 : 14),
                   rgb(255, 255, 255), 255, q_lang == 1);
        } else {
            q_text_c(&SF_TEXT, lt, x + bw / 2, by + bh / 2 + (rk ? 8 : 6), rgb(255, 255, 255));
        }
        if (i == 1 && q_clue_new && ((int)(s_anim_t * 3) & 1)) {
            gfx_frame_rect(x, by, bw, bh, 2, rgb(255, 214, 90));
        }
    }
}
static void q_note_tap(int x, int y)
{
    int by, bh, bw;
    q_nb_buttons(&by, &bh, &bw);
    int ne = nb_event_pages();
    if (y >= by - 4) {
        int i = x < q_nb_btn_x(1, bw) - 8 ? 0 : x < q_nb_btn_x(2, bw) - 4 ? 1 : 2;
        if (q_nb_sel >= 0) {
            // the question: BACK, or GO (at the side away from the tapped row, and 0.3 s or more after the question: a
            // second tap on the row does not go)
            if (i == 2 - q_nb_go()) {
                q_nb_sel = -1;
            } else if (i == q_nb_go() && s_anim_t - q_nb_sel_t >= 0.3f) {
                q_ff = KT[q_nb_sel] - 3 - q_t;  // wait until a few seconds before it (the time goes fast)
                if (q_ff < 0) {
                    q_ff = 0;
                }
                q_nb_sel = -1;
                q_mode = QM_PLAY;
            }
            return;
        }
        if (i == 0) {
            // a new loop now (the rewind): the first tap asks, a second tap 0.25-2.5 s later rewinds
            if (!q_rew_armed()) {
                q_rew_arm = s_anim_t;
                return;
            }
            if (s_anim_t - q_rew_arm < 0.25f) {
                return;
            }
            q_rew_arm = -99;
            q_mode = QM_REWIND;
            q_mt = 0;
            return;
        }
        q_rew_arm = -99;
        if (i == 1) {
            int pages[P_N + 2], np = q_clue_pages(pages);
            q_nb_page = q_nb_page + 1 < ne + np ? q_nb_page + 1 : 0;
        } else {
            q_mode = QM_PLAY;
        }
        return;
    }
    if (q_nb_sel >= 0 || q_nb_page >= ne) {
        return;
    }
    if (y < NB_Y0 || y >= NB_Y0 + NB_PER * NB_ROW) {
        return;
    }
    int ks[KN_N], n = nb_rows(ks);
    int cw = SCR_W / NB_COLS, c = x / cw;
    if (c >= NB_COLS) {
        c = NB_COLS - 1;
    }
    if (q_lang) {
        c = NB_COLS - 1 - c;
    }
    int i = q_nb_page * NB_PAGE + c * NB_PER + (y - NB_Y0) / NB_ROW;
    if (i >= 0 && i < n && KT[ks[i]] > q_t + 2) {
        // only the question (WAIT UNTIL THIS EVENT?): GO does the jump
        q_nb_sel = ks[i];
        q_nb_sel_t = s_anim_t;
        q_nb_sel_x = q_lang ? SCR_W - (c * cw + cw / 2) : c * cw + cw / 2;
        q_rew_arm = -99;
    }
}
static void q_note_open(void)
{
    q_mode = QM_NOTE;
    q_walk = false;
    q_nb_sel = -1;
    q_rew_arm = -99;
    q_nb_page = q_clue_new ? nb_event_pages() : 0;
}

// ---------------------------------------------------------------- the title, the intro, the end
static void q_save(void)
{
    store_set("sun_loop", (uint32_t)q_loop);
    store_set("sun_know", q_know);
    store_set("sun_lang", (uint32_t)q_lang);
    store_set("sun_done", q_done ? 1 : 0);
    store_set("sun_fail",
              (uint32_t)q_fail[0] | (uint32_t)q_fail[1] << 8 | (uint32_t)q_fail[2] << 16 | (uint32_t)q_fail[3] << 24);
    store_set("sun_seen", q_seen);
}
// the title: CONTINUE first and big; NEW GAME 16 px or more from it and away from its middle (the
// 3.49: at its right; the CoreS3 frame: in the row below, at the right). With a save NEW GAME asks for a second tap
// (TAP AGAIN, 0.25-2.5 s). The language: two buttons of 44 px (hit 52), the word of the other language light.
// i: 0 CONTINUE, 1 NEW GAME, 2 English, 3 Hebrew
static float q_new_arm = -99;  // s_anim_t of the first tap on NEW GAME (a save exists)
static bool q_new_armed(void)
{
    float d = s_anim_t - q_new_arm;
    return q_saved && d >= 0 && d < Q_ARM_S;
}
static void q_title_rect(int i, int *x, int *y, int *w, int *h)
{
    const int slot = i >= 2 ? i : (i == 0 || !q_saved) ? 0 : 1;  // slot 0 = the big button
#if BOARD_BAR_SCREEN
    static const short X[4] = {40, 248, 438, 518}, W[4] = {184, 150, 80, 80};
    *y = slot == 0 ? 108 : 110;
#elif BOARD_UI_TABLET
    // the Tab5 (640 x 360): the big button in the middle; NEW GAME in the row below at the right, the languages at the
    // left (the same rules as the CoreS3 frame)
    static const short X[4] = {170, 410, 96, 196}, W[4] = {300, 170, 92, 92};
    *y = slot == 0 ? 132 : 222;
    *x = X[slot];
    *w = W[slot];
    *h = slot == 0 ? 62 : 54;
    return;
#elif BOARD_ROUND
    // (the round panels: the big button in the middle of the circle; the row under it: the languages at the left,
    // NEW GAME at the right, 25 px from them)
    const int c = SCR_W / 2;
    if (slot == 0) {
        *w = (int)(SCR_W * 0.50f);
        *x = c - *w / 2;
    } else if (slot == 1) {
        *w = (int)(SCR_W * 0.24f);
        *x = c + (int)(SCR_W * 0.365f) - *w;
    } else {
        *w = (int)(SCR_W * 0.22f);
        *x = c - (int)(SCR_W * 0.365f) + (slot - 2) * (*w + 8);
    }
    *y = (int)(SCR_H * (slot == 0 ? 0.42f : 0.62f));
    *h = (int)(SCR_H * (slot == 0 ? 0.15f : 0.13f));
    return;
#else
    static const short X[4] = {68, 192, 36, 106}, W[4] = {184, 96, 70, 70};
    *y = slot == 0 ? 96 : 166;
#endif
#if !BOARD_ROUND
    *x = X[slot];
    *w = W[slot];
    *h = slot == 0 ? 48 : 44;
#endif
}
// the button at a point: a box that holds it, else the nearest box within 4 px
static int q_title_hit(int x, int y)
{
    int best = -1;
    float bd = 1e9f;
    for (int i = 0; i < 4; i++) {
        if (i == 0 && !q_saved) {
            continue;
        }
        int bx, by, bw, bh;
        q_title_rect(i, &bx, &by, &bw, &bh);
        float ox = fabsf(x - (bx + bw / 2.0f)) - bw / 2.0f, oy = fabsf(y - (by + bh / 2.0f)) - bh / 2.0f;
        if (ox < 4 && oy < 4) {
            float d = fmaxf(ox, 0) + fmaxf(oy, 0);
            if (d < bd) {
                bd = d;
                best = i;
            }
        }
    }
    return best;
}
static bool q_title_dark;  // the round panels: the half-size picture is dark already (1/4 of the work)
static void q_title_draw(void)
{
    if (!q_title_dark) {
        gfx_darken_rect(0, 0, SCR_W, SCR_H, 1);
    }
    q_title_dark = false;
#if BOARD_UI_TABLET
    const int ty = 72, ay = 108;  // (the Tab5: the title and the question over the big button)
#elif BOARD_ROUND
    const int ty = (int)(SCR_H * 0.30f), ay = (int)(SCR_H * 0.375f);
#else
    const int ty = BOARD_BAR_SCREEN ? 52 : 58, ay = BOARD_BAR_SCREEN ? 88 : 84;
#endif
    q_text_o(&SF_TITLE, qt_(L_TITLE), SCR_W / 2, ty, rgb(255, 179, 92));
    const bool ask = q_new_armed();
    if (ask) {
        q_text_o(&SF_TEXT, qt_(L_AGAIN2), SCR_W / 2, ay, rgb(255, 162, 132));
    }
    for (int i = 0; i < 4; i++) {
        if (i == 0 && !q_saved) {
            continue;
        }
        int x, y, w, h;
        q_title_rect(i, &x, &y, &w, &h);
        bool lang = i >= 2, big = i == (q_saved ? 0 : 1), warn = i == 1 && ask, sel = lang && q_lang == i - 2;
        uint16_t bg = warn    ? rgb(170, 52, 36)
                      : big   ? rgb(240, 130, 80)
                      : !lang ? rgb(80, 70, 130)
                      : sel   ? rgb(255, 179, 92)
                              : rgb(50, 44, 70);
        gfx_fill_rect(x, y, w, h, bg);
        if (lang) {
            gfx_frame_rect(x, y, w, h, 1, rgb(255, 179, 92));
        }
        if (warn) {  // the time that is left for the second tap
            int tw = (int)((float)(w - 12) * (1 - (s_anim_t - q_new_arm) / Q_ARM_S));
            if (tw > 1) {
                gfx_fill_rect(x + 6, y + h - 5, tw, 2, rgb(255, 236, 200));
            }
        }
        const char *t = lang ? (i == 2 ? "English" : "עברית") : warn ? qt_(L_AGAIN) : qt_(i == 0 ? L_CONT : L_NEW);
        int n = (int)strlen(t), tw = q_textw(&SF_NAME, t, n);
        const sfont_t *tf = &SF_NAME;
        if (BOARD_ROUND && tw > w - 10) {
            tf = &SF_SMALL;
            tw = q_textw(tf, t, n);
        }  // (the round panels: a word that is too wide)
        uint16_t tc = sel ? rgb(20, 14, 30) : lang ? rgb(226, 216, 240) : rgb(255, 255, 255);
        q_line(tf, t, n, x + (w - tw) / 2.0f, y + h / 2 + (BOARD_ROUND ? 8 : 6), tc, 255,
               i == 3 || (!lang && q_lang == 1));
    }
}
static void q_new_game(void)
{
    q_loop = 1;
    q_know = 0;
    q_seen = 0;
    memset(q_fail, 0, sizeof q_fail);
    q_done = false;
    q_mode = QM_INTRO;
    q_intro = 0;
    q_mt = 0;
    q_loop_start();
    q_save();
}
static void q_title_tap(int x, int y)
{
    int b = q_title_hit(x, y);
    if (b < 0) {
        return;
    }
    if (b >= 2) {
        q_lang = b - 2;
        store_set("sun_lang", (uint32_t)q_lang);
        q_new_arm = -99;
        return;
    }
    if (b == 1 && q_saved) {
        // NEW GAME with a save: the first tap asks (TAP AGAIN), a second tap 0.25-2.5 s later starts over
        if (!q_new_armed()) {
            q_new_arm = s_anim_t;
            sfx_play(SFX_CLICK);
            return;
        }
        if (s_anim_t - q_new_arm < 0.25f) {
            return;
        }
    }
    q_new_arm = -99;
    if (b == 0) {
        q_mode = QM_PLAY;
        q_loop_start();
    } else {
        q_new_game();
    }
    JPLAY(SUNSET_OPEN);
}
static void q_intro_draw(void)
{
    gfx_darken_rect(0, 0, SCR_W, SCR_H, 2);
    static const uint8_t IL[4] = {L_I1, L_I2, L_I3, L_I4};
    int y = BOARD_BAR_SCREEN ? 40 : BOARD_ROUND ? (int)(SCR_H * 0.24f) : 70;
    for (int i = 0; i <= q_intro && i < 4; i++) {
        qspan_t ln[3];
        int nl = q_wrap(&SF_TEXT, qt_(IL[i]), BOARD_ROUND ? (int)(SCR_W * 0.72f) : SCR_W - 40, ln, 2);
        for (int j = 0; j < nl; j++) {
            int w = q_textw(&SF_TEXT, ln[j].s, ln[j].n);
            q_line(&SF_TEXT, ln[j].s, ln[j].n, (SCR_W - w) / 2.0f, y,
                   i == q_intro ? rgb(255, 240, 225) : rgb(150, 140, 170), 255, q_lang == 1);
            y += SF_TEXT.line + 2;
        }
        y += 4;
    }
}
// a light text with a dark edge, in up to two lines
static void q_text_ow(const sfont_t *f, const char *s, int cx, int base, uint16_t col)
{
    qspan_t ln[2];
    int nl = q_wrap(f, s, BOARD_ROUND ? (int)(SCR_W * 0.8f) : SCR_W - 16, ln, 2);
    for (int i = 0; i < nl; i++) {
        char b[160];
        int n = ln[i].n < (int)sizeof b - 1 ? ln[i].n : (int)sizeof b - 1;
        memcpy(b, ln[i].s, (size_t)n);
        b[n] = 0;
        q_text_o(f, b, cx, base + i * f->line, col);
    }
}
static void q_end_draw(void)
{
    float t = q_end_t;
    // (the round panels: the rows as parts of the height of the circle)
    const int rnd = BOARD_ROUND;
    if (t > 2.0f && t < 4.0f) {
        q_text_o(&SF_TITLE, qt_(L_YES), SCR_W / 2,
                 BOARD_BAR_SCREEN ? 60
                 : rnd            ? (int)(SCR_H * 0.30f)
                                  : 70,
                 rgb(255, 245, 230));
    }
    if (t >= 4.0f && t < 4.25f) {
        gfx_fill_rect(0, 0, SCR_W, SCR_H, rgb(255, 255, 255));  // the camera flash
    }
    if (t >= 4.4f && t < 10.0f && q_photo) {
        // the photo of the tourist, as a print
        int pw = q_photo_w, ph = q_photo_h, px = (SCR_W - pw) / 2,
            py = BOARD_BAR_SCREEN ? 8
                 : rnd            ? (int)(SCR_H * 0.18f)
                                  : 30;
        gfx_darken_rect(0, 0, SCR_W, SCR_H, 1);
        gfx_fill_rect(px - 5 * (1 + rnd), py - 5 * (1 + rnd), pw + 10 * (1 + rnd), ph + (rnd ? 46 : 28),
                      rgb(250, 246, 236));
        for (int r = 0; r < ph; r++) {
            memcpy(g_fb + (size_t)(py + r) * SCR_W + px, q_photo + (size_t)r * pw, (size_t)pw * 2);
        }
        q_text_c(&SF_TEXT, qt_(L_PHOTO), SCR_W / 2, py + ph + (rnd ? 29 : 17), rgb(60, 50, 70));
    }
    if (t >= 10.0f && t < 15.0f) {
        q_text_ow(&SF_TEXT, qt_(L_MAYA_TOMORROW), SCR_W / 2,
                  BOARD_BAR_SCREEN ? 50
                  : rnd            ? (int)(SCR_H * 0.30f)
                                   : 60,
                  rgb(255, 245, 230));
    }
    if (t >= 15.0f && t < 20.0f) {
        q_text_ow(&SF_TEXT, qt_(L_END1), SCR_W / 2,
                  BOARD_BAR_SCREEN ? 50
                  : rnd            ? (int)(SCR_H * 0.30f)
                                   : 60,
                  rgb(255, 245, 230));
    }
    if (t >= 20.0f) {
        gfx_fill_rect(0, 0, SCR_W, SCR_H, rgb(250, 214, 150));
        q_text_c(&SF_TEXT, qt_(L_END2), SCR_W / 2,
                 BOARD_BAR_SCREEN ? 50
                 : rnd            ? (int)(SCR_H * 0.32f)
                                  : 80,
                 rgb(80, 50, 40));
        q_text_c(&SF_TITLE, qt_(L_THEEND), SCR_W / 2,
                 BOARD_BAR_SCREEN ? 100
                 : rnd            ? (int)(SCR_H * 0.52f)
                                  : 140,
                 rgb(120, 60, 40));
        char b[40];
        snprintf(b, sizeof b, "%s %d", qt_(L_LOOP), q_loop);
        q_text_c(&SF_SMALL, b, SCR_W / 2, BOARD_BAR_SCREEN ? 130 : rnd ? (int)(SCR_H * 0.64f) : 180, rgb(120, 80, 60));
    }
}
static void q_photo_take(void)
{
    // a copy of the middle of the screen (the couple at the tower)
    if (!q_photo) {
        q_photo_w = BOARD_BAR_SCREEN ? 240 : BOARD_ROUND ? (SCR_W * 56 / 100) & ~1 : 200;
        q_photo_h = BOARD_BAR_SCREEN ? 120 : BOARD_ROUND ? SCR_H * 40 / 100 : 140;
        q_photo = heap_caps_malloc((size_t)q_photo_w * q_photo_h * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }
    if (!q_photo) {
        return;
    }
    int x0 = (SCR_W - q_photo_w) / 2, y0 = (SCR_H - q_photo_h) / 2 - (BOARD_BAR_SCREEN ? 10 : 0);
    if (y0 < 0) {
        y0 = 0;
    }
    for (int r = 0; r < q_photo_h; r++) {
        memcpy(q_photo + (size_t)r * q_photo_w, g_fb + (size_t)(y0 + r) * SCR_W + x0, (size_t)q_photo_w * 2);
    }
}

// ---------------------------------------------------------------- the HD art (2x: the close camera)
static void q_hd_free(void)
{
    heap_caps_free(s_hd_px);
    s_hd_px = NULL;
    for (int i = 0; i < 2; i++) {
        heap_caps_free(s_hdr[i]);
        s_hdr[i] = NULL;
    }
    s_hd_on = false;
}
static void q_hd_load(void)
{
    if (!s_hd_px) {
        s_hd_px = heap_caps_malloc(SHD_LEN, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        tinfl_decompressor *d = heap_caps_malloc(sizeof(tinfl_decompressor), MALLOC_CAP_8BIT);
        bool ok = false;
        if (s_hd_px && d) {
            tinfl_init(d);
            size_t in = SHD_ZLEN, out = SHD_LEN;
            tinfl_status st = tinfl_decompress(d, SHD_Z, &in, s_hd_px, s_hd_px, &out,
                                               TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
            ok = st == TINFL_STATUS_DONE && out == SHD_LEN;
        }
        heap_caps_free(d);
        if (!ok) {
            ESP_LOGW(TAG, "sunset: no HD art");
            q_hd_free();
            return;
        }
    }
    for (int i = 0; i < 2; i++) {
        if (s_hdr[i]) {
            continue;
        }
        s_hdr[i] = heap_caps_malloc(sizeof(hdrow_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (s_hdr[i]) {
            memset(s_hdr[i], 0, sizeof(hdrow_t));
        }
    }
}

// ---------------------------------------------------------------- the app
#if BOARD_ROUND
// ---- the round panels: the picture at half the size of the panel (whole art pixels at the zoom of the play), doubled
// into the circle; the text and the buttons at the full size (q_low_begin / q_low_end around the picture)
static uint16_t *q_lo, *q_lo_real;  // the picture (PSRAM, (gfx_w / 2)^2 px, the byte order of the screen); the frame
static int q_lo_d;                  // the size of the frame of the panel
static float q_lo_z;
static bool q_low_begin(void)
{
    int d = gfx_w, h = d / 2;
    if (!q_lo) {
        q_lo = heap_caps_malloc((size_t)h * h * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    }
    if (!q_lo) {
        return false;  // (no memory: the picture at the full size, slower)
    }
    q_lo_d = d;
    q_lo_real = g_fb;
    g_fb = q_lo;
    gfx_w = gfx_h = h;
    s_scr_w = s_scr_h = h;
    gfx_clip_reset();
    q_lo_z = s_cam.z;
    s_cam.z *= 0.5f;
    return true;
}
static void q_low_end(void)
{
    int d = q_lo_d, h = d / 2;
    g_fb = q_lo_real;
    gfx_w = gfx_h = d;
    s_scr_w = s_scr_h = d;
    gfx_clip_reset();
    s_cam.z = q_lo_z;
    // each pixel 2 x 2, only in the circle (+1 px: each pixel that shows is painted)
    float r = d * 0.5f + 1;
    for (int y = 0; y < d; y++) {
        float dy = y + 0.5f - d * 0.5f, hh = r * r - dy * dy;
        int hw = hh > 0 ? (int)ceilf(sqrtf(hh)) : 0, x0 = (d / 2 - hw) & ~1, x1 = d / 2 + hw;
        if (x0 < 0) {
            x0 = 0;
        }
        if (x1 > d) {
            x1 = d;
        }
        const uint16_t *src = q_lo + (size_t)(y >> 1) * h + (x0 >> 1);
        uint16_t *dst = g_fb + (size_t)y * d + x0;
        for (int x = x0; x + 1 < x1; x += 2, dst += 2) {
            uint16_t v = *src++;
            dst[0] = v;
            dst[1] = v;
        }
        if ((x1 - x0) & 1) {
            *dst = *src;
        }
    }
}
#endif
static void sunset_enter(int64_t now)
{
#if BOARD_ROUND
    s_scr_w = gfx_w;  // (the round panels: the frame of the panel)
    s_scr_h = gfx_h;
#endif
    store_set("cru_beach", (uint32_t)CRU_B_TLV);
    s_side_only = true;  // (the side view only: no 3D copies of the people, no dissolve picture)
    cruise_enter(now);
    midi_bg_init(SUNSET_TRACKS, SUNSET_TRACK_COUNT, MUSIC_VOICES);  // (its own pieces, not the CRUISE ones)
    s_quest = true;
    set_beach(CRU_B_TLV);
    load_art();
    q_hd_load();
    s_state = ST_RIDE;
    s_view = V_SIDE;
    s_next_tok = s_next_scooter = s_next_biker = 1e9f;
    q_lang = (int)store_get("sun_lang", 1) & 1;  // (Hebrew by default)
    q_loop = (int)store_get("sun_loop", 0);
    q_know = store_get("sun_know", 0);
    q_done = store_get("sun_done", 0) != 0;
    q_seen = store_get("sun_seen", 0);
    uint32_t fl = store_get("sun_fail", 0);
    for (int i = 0; i < P_N; i++) {
        q_fail[i] = (uint8_t)((fl >> (8 * i)) & 3);
    }
    q_saved = q_loop > 0;
    if (q_loop < 1) {
        q_loop = 1;
    }
    q_mode = QM_TITLE;
    q_new_arm = -99;
    q_loop_start();
    q_t = 30;
    q_camera(0, true);
    cam_set(Q_TITLE_Z, (float)CRU_VIEW_W * 0.5f, (float)CRU_VIEW_TOP + (float)CRU_VIEW_H * 0.5f);
}
static void sunset_leave(void)
{
    if (q_mode != QM_TITLE && q_mode != QM_INTRO) {
        q_save();
    }
    heap_caps_free(q_photo);
    q_photo = NULL;
    q_hd_free();
    cruise_leave();
#if BOARD_ROUND
    heap_caps_free(q_lo);
    q_lo = NULL;
    s_scr_w = 320;  // (CRUISE: its 320 x 240 frame)
    s_scr_h = 240;
#endif
    s_quest = false;
    s_side_only = false;
    s_face = 1;
    s_dogfree = false;
}
static void sunset_update(int64_t now)
{
    float dt = (float)(now - s_last) / 1000.0f;
    s_last = now;
    if (dt > 0.1f) {
        dt = 0.1f;
    }
    if (dt < 0) {
        dt = 0;
    }
    if (!s_blob_ok) {
        return;
    }
    s_anim_t += dt;
    q_mt += dt;
    music_update(dt);
    if (q_say_t > 0) {
        q_say_t -= dt;
    }
    if (q_res_t > 0) {
        q_res_t -= dt;
    }
    if (q_cap_t > 0) {
        q_cap_t -= dt;
    }
    if (q_ring_t > 0) {
        q_ring_t -= dt;
    }
    if (q_hi_t > 0) {
        q_hi_t -= dt;
    }
    if (q_goal_t > 0) {
        q_goal_t -= dt;
    }
    if (q_mode == QM_PLAY) {
        // the goal note: again for a while when it changes
        int g = q_goal();
        if (g != q_goal_l) {
            q_goal_l = g;
            q_goal_t = 7;
        }
        if (q_loop == 1 && q_t > 3 && q_t - dt <= 3) {
            q_cap_l = L_HOLD;
            q_cap_t = 6;
        }
    }
    switch (q_mode) {
    case QM_TITLE:
    case QM_INTRO:
        q_px += 6 * dt;
        s_scroll = q_px - RIDER_X;
        s_quest_px = q_px;
        break;
    case QM_PLAY: {
        // the time (fast while waiting for an event)
        float qdt = dt;
        if (q_ff > 0) {
            float a = fminf(q_ff, dt * 12);
            q_ff -= a;
            qdt += a;
        }
        float step = qdt;
        while (step > 0) {
            float h = fminf(step, 0.05f);
            step -= h;
            q_t += h;
            q_update_story(h);
            q_dog_update(h);
            if (q_mode != QM_PLAY) {
                break;
            }
        }
        q_player(dt);
        if (q_t >= Q_STAR && q_mode == QM_PLAY) {
            q_know_add(K_STAR);
            q_mode = QM_REWIND;
            q_mt = 0;
        }
        break;
    }
    case QM_NOTE:
    case QM_MAP:
        break;
    case QM_REWIND:
        // the tape goes back: the light from the night to the golden hour, the tape lines
        if (q_mt < dt * 1.5f) {
            voice(2400, 200, 1800, W_NOISE, 14, 40, 0, 0, 40);
            music_reset();
        }
        q_t = fmaxf(0, q_t - dt * q_t / fmaxf(0.1f, 2.4f - q_mt));
        if (q_mt > 2.6f) {
            q_loop++;
            q_save();
            q_loop_start();
            q_mode = QM_PLAY;
        }
        break;
    case QM_END:
        q_end_t += dt;
        if (q_end_t > 3.9f && q_end_t - dt <= 3.9f) {
            snd_shutter();
            q_photo_due = true;  // (the next picture, before its text)
        }
        if (q_end_t > 10 && q_t < Q_STAR) {
            q_t = fminf(Q_STAR, q_t + dt * 14);  // the night comes
            if ((q_flags & QF_TIED) && !(q_flags & QF_RELEASED) && q_t > Q_STAR - 20) {
                // MAYA lets the balloon go, to the first star
                q_flags |= QF_RELEASED;
                qa(A_MAYA)->kind = K_QMAYA;
                qa(A_MAYA)->anim = 6;
                q_balx = qa(A_MAYA)->x + 4;
                q_baly = qa(A_MAYA)->y - 24;
            }
        }
        if (q_flags & QF_RELEASED) {
            q_baly -= 9 * dt;
            q_balx += 2 * dt;
        }
        if (q_end_t > 20 && q_end_t - dt <= 20) {
            q_save();
        }
        break;
    }
    s_t = q_light_t(q_t);
    {
        // the music of the story (sunset_music.c)
        int ph = q_mode == QM_TITLE || q_mode == QM_INTRO ? 0
                 : q_mode == QM_END                       ? 4
                 : q_t < Q_PHONE                          ? 1
                 : q_t < Q_FLASH                          ? 2
                                                          : 3;
        if (ph != s_phase_shown) {
            s_phase_shown = ph;
            cruise_music_phase((float)ph);
        }
    }
    if (q_mode == QM_TITLE || q_mode == QM_INTRO) {
        s_t = 0.35f;
        cam_set(Q_TITLE_Z, (float)CRU_VIEW_W * 0.5f, (float)CRU_VIEW_TOP + (float)CRU_VIEW_H * 0.5f);
    } else {
        q_camera(dt, false);
    }
    make_palettes(s_t, (int)floorf(s_anim_t * 10));
}
static int64_t q_us[3];  // the speed log: the picture, the double step, the text and buttons (us)
static void sunset_render(int64_t now)
{
    (void)now;
#ifdef ESP_PLATFORM
    // the log: the frames each 2 s
    static int64_t t0;
    static int nf;
    nf++;
    if (now - t0 > 2000) {
        ESP_LOGI(TAG, "sunset: %.1f fps, mode %d, loop %d, t %.0f s (ms: picture %.1f, double %.1f, ui %.1f)",
                 nf * 1000.0f / (float)(now - t0), q_mode, q_loop, q_t, (double)(q_us[0] / 1000.0f / nf),
                 (double)(q_us[1] / 1000.0f / nf), (double)(q_us[2] / 1000.0f / nf));
        q_us[0] = q_us[1] = q_us[2] = 0;
        t0 = now;
        nf = 0;
    }
#endif
    if (!s_blob_ok) {
        gfx_fill(rgb(30, 20, 40));
        text_center_sh(SCR_H / 2 - 4, "NOT ENOUGH MEMORY FOR THE ART", 1, rgb(255, 220, 200));
        return;
    }
    gfx_clip_reset();
#if BOARD_ROUND
    s_scr_w = gfx_w;
    s_scr_h = gfx_h;
    bool low = q_low_begin();
#endif
    int64_t ta = esp_timer_get_time();
    render_side();
    fx_overlay();
    int64_t tb = esp_timer_get_time();
#if BOARD_ROUND
    if (low && q_mode == QM_TITLE) {
        gfx_darken_rect(0, 0, gfx_w, gfx_h, 1);
        q_title_dark = true;
    }
    if (low) {
        q_low_end();
    }
#endif
    int64_t tc = esp_timer_get_time();
    if (q_photo_due) {
        q_photo_due = false;
        q_photo_take();
    }
    switch (q_mode) {
    case QM_TITLE:
        q_title_draw();
        break;
    case QM_INTRO:
        q_intro_draw();
        break;
    case QM_PLAY:
        q_overlay();
        break;
    case QM_NOTE:
        q_overlay();
        q_note_draw();
        break;
    case QM_MAP:
        q_overlay();
        q_map_draw();
        break;
    case QM_REWIND: {
        // tape lines, the caption of MAYA (the twist)
        int off = (int)(q_mt * 60);
        for (int i = 0; i < 7; i++) {
            int y = (off * 7 + i * 37) % SCR_H;
            gfx_fill_rect(0, y, SCR_W, 2, rgb(230, 230, 240));
        }
        q_text_o(&SF_NAME, "<< <<", SCR_W / 2, SCR_H / 2 - 10, rgb(255, 255, 255));
        if (q_loop > 1 || (q_know >> K_BALLOON & 1)) {
            q_text_o(&SF_TEXT, qt_(L_MAYA_WISH), SCR_W / 2, SCR_H / 2 + 20, rgb(255, 230, 200));
        }
        break;
    }
    case QM_END:
        q_end_draw();
        break;
    }
    q_us[0] += tb - ta;
    q_us[1] += tc - tb;
    q_us[2] += esp_timer_get_time() - tc;
}
static void sunset_input(const input_event_t *ev)
{
    if (!s_blob_ok) {
        return;
    }
    int x = ev->x, y = ev->y;
    // a long press is a tap (a slow finger must not open something else)
    bool tap = ev->kind == IN_TAP || ev->kind == IN_LONG;
    switch (q_mode) {
    case QM_TITLE:
        if (tap) {
            q_title_tap(x, y);
        }
        return;
    case QM_INTRO:
        if (!tap) {
            return;
        }
        if (++q_intro >= 4) {
            q_mode = QM_PLAY;
            q_loop_start();
        }
        return;
    case QM_NOTE:
        if (tap) {
            q_note_tap(x, y);
        }
        return;
    case QM_MAP:
        if (tap) {
            q_map_tap(x, y);
        }
        return;
    case QM_REWIND:
        return;
    case QM_END:
        if (tap && q_end_t > 21) {
            q_mode = QM_TITLE;
            q_new_arm = -99;
            q_saved = true;
        }
        return;
    default:
        break;
    }
    // the game
    if (!tap) {
        return;
    }
    q_ring_x = x;
    q_ring_y = y;
    q_ring_t = 0.35f;
    // an event shot: a tap brings the camera back (and does nothing else)
    if (q_shot == QS_EVENT || q_shot == QS_FLASH) {
        q_shot = QS_FOLLOW;
        return;
    }
    // a talk: a tap on its box closes it; a tap on the picture closes it and acts
    if (q_say_t > 0) {
        int x0, y0, x1, maxl;
        q_talk_box_rect(&x0, &y0, &x1, &maxl);
        q_say_t = 0;
        if (q_shot == QS_TALK) {
            q_shot = QS_FOLLOW;
        }
        if (x >= x0 && x < x1 && (y0 < 0 ? y > SCR_H - q_talk_h(maxl) : y < y0 + q_talk_h(maxl))) {
            return;
        }
    }
    bool dbl = ev->t_ms - q_tap_at < 380 && abs(x - q_tap_x) < 40 && abs(y - q_tap_y) < 40;
    q_tap_at = dbl ? 0 : ev->t_ms;
    q_tap_x = x;
    q_tap_y = y;
    // the bar: the map (run to a place), the notebook, the item (its name); under the bar line a target wins
    bool on_tg = false;
    if (y >= QBAR_B && y < QBAR_B + QBAR_HIT) {
        q_targets();
        on_tg = q_pick(x, y) >= 0;
    }
    // (the round panels: the bar is a band from QBAR_Y0; the plate of the clock over it is a part of it)
    if (y < QBAR_B + QBAR_HIT && y >= QBAR_Y0 - (BOARD_ROUND ? 34 : 0) && !on_tg) {
        if (x >= q_item_x() - 6) {  // (the zones: the item 42-46 px, the notebook 50 px, the map the rest)
            if (q_item) {
                static const uint8_t IL[5] = {0, L_HAT, L_BANK, L_BALL, L_RIBBON};
                q_say(L_YOU, IL[q_item]);
            }
            return;
        }
        if (x >= q_book_x() - 5) {
            q_note_open();
            return;
        }
        if (x >= q_map_x0() - 20) {
            q_mode = QM_MAP;  // the MAP panel: big buttons for the places
            q_walk = false;
            return;
        }
        if (y < QBAR_B) {
            return;
        }
    }
    // a thing for PITA (the hat in the sea, the ball, the gulls), a person: the nearest; else a place
    q_targets();
    int i = q_pick(x, y);
    // the outer parts of the screen walk on past the side (a person there is tapped on the plate)
    if (i >= 0 && (x < SCR_W * 0.12f || x > SCR_W * 0.88f)) {
        const qtg_t *t = &q_tg[i];
        if (!(t->pill && x >= t->px0 - 6 && x < t->px1 + 6 && y >= t->py0 - 6 && y < t->py1 + 6)) {
            i = -1;
        }
    }
    if (i >= 0) {
        const qtg_t *t = &q_tg[i];
        q_hi_kind = t->kind;
        q_hi_a = t->a;
        q_hi_t = 0.8f;
        switch (t->kind) {
        case TG_HAT:
            q_act = QA_FETCH_HAT;
            q_walk_to(q_hatx + 30 * (q_px > q_hatx ? 1 : -1), (float)Y_MIN, dbl);
            return;
        case TG_BALL:
            q_act = QA_FETCH_BALL;
            q_walk_to(q_ballx + 30 * (q_px > q_ballx ? 1 : -1), (float)Y_MIN, dbl);
            return;
        case TG_GULLS:
            q_act = QA_BARK;
            q_walk_to(QX_STAND - 30, (float)CRU_FEET_BIKE, dbl);
            return;
        default: {
            const person_t *p = qa(t->a);
            q_act = QA_TALK;
            q_act_a = t->a;
            q_walk_to(p->x + 16 * (q_px > p->x ? 1 : -1), p->y + (p->y < CRU_FEET_BIKE ? 5 : -5), dbl);
            return;
        }
        }
    }
    q_act = QA_NONE;
    // a tap at a side of the screen walks on past the side (a long way with one tap)
    float wx = q_wx(x);
    bool edge = x < SCR_W * 0.15f || x > SCR_W * 0.85f;
    if (edge) {
        wx += x < SCR_W / 2 ? -120 : 120;
    }
    q_walk_to(wx, q_wy(y), dbl || edge);
}
// THE ICON of SUNSET (the time loop): the sun goes down into the sea by the lifeguard tower; at the last moment the
// green flash; then the evening rewinds: the sun runs back up (two arrows of a rewind), and it sets again. 4 s.
static void sunset_icon(int x, int y, int s)
{
    float t = icon_time(), u = s / 100.0f, p = fmodf(t, 4.0f);
    float h;  // (the height of the sun: 0 = up, 1 = under the sea)
    if (p < 2.4f) {
        h = p / 2.4f;
    } else if (p < 2.8f) {
        h = 1;
    } else if (p < 3.6f) {
        float f = (p - 2.8f) / 0.8f;
        h = 1 - f * f * (3 - 2 * f);
    } else {
        h = 0;
    }
    bool rew = p >= 2.8f && p < 3.7f;
    tfd_screen();
    tfd_clip(x, y, x + s, y + s);
    // the sky gets deeper as the sun goes down
    int k = (int)(h * 256);
    tfd_vgrad(x, y, s, (int)(62 * u), tfd_mix(rgb(96, 120, 200), rgb(46, 40, 104), k),
              tfd_mix(rgb(255, 196, 120), rgb(236, 104, 96), k));
    float sy = y + (40 + 34 * h) * u, sx = x + 56 * u, hz = y + 62 * u;
    if (rew) {
        for (int g = 1; g <= 3; g++) {
            tfd_disc(sx, sy + g * 5 * u, 11 * u, rgb(255, 230, 170), 70 - g * 18);
        }
    }
    tfd_disc(sx, sy, 11 * u, rgb(255, 236, 170), 256);
    tfd_disc(sx, sy, 8.5f * u, rgb(255, 248, 210), 256);
    // the sea (over the sun) and its road of light
    tfd_vgrad(x, (int)hz, s, (int)(16 * u), tfd_mix(rgb(70, 80, 150), rgb(40, 40, 90), k), rgb(30, 34, 80));
    if (sy - 11 * u < hz) {
        for (int j = 0; j < 4; j++) {
            float w = (16 - j * 3.5f) * u * (1 - h * 0.6f) + fsin(t * 6.2832f + j) * 1.5f * u;
            tfd_rect((int)(sx - w / 2), (int)(hz + (2 + j * 3.5f) * u), (int)w, (int)(1.2f * u + 0.5f),
                     rgb(255, 214, 150), 210);
        }
    }
    // the green flash
    if (p >= 2.3f && p < 2.8f) {
        float f = (p - 2.3f) / 0.5f, a = fsin(f * 3.14159f);
        tfd_glow(sx, hz, 16 * u, rgb(80, 255, 140), (int)(240 * a));
        tfd_rect((int)(sx - 9 * u * a), (int)(hz - 1.2f * u), (int)(18 * u * a) + 1, (int)(2.4f * u),
                 rgb(160, 255, 180), (int)(255 * a));
    }
    // the sand, the lifeguard tower and a palm (dark against the sky)
    uint16_t dk = tfd_mix(rgb(70, 40, 60), rgb(30, 20, 40), k);
    tfd_rect(x, (int)(y + 78 * u), s, s - (int)(78 * u), tfd_mix(rgb(220, 170, 130), rgb(120, 84, 90), k), 256);
    for (int j = 0; j < 4; j++) {
        cic_bar(x + (8 + j * 5) * u, y + 82 * u, x + (10 + (j & 1) * 6 + (j >> 1) * 4) * u, y + 60 * u, 1.4f * u, dk,
                256);
    }
    tfd_rrect((int)(x + 4 * u), (int)(y + 50 * u), (int)(26 * u), (int)(11 * u), (int)(1.5f * u), dk, 256);
    float roof[8] = {x + 2 * u, y + 51 * u, x + 8 * u, y + 44 * u, x + 26 * u, y + 44 * u, x + 32 * u, y + 51 * u};
    cic_cvx(roof, 4, dk, 256);
    tfd_rect((int)(x + 8 * u), (int)(y + 53 * u), (int)(18 * u), (int)(3 * u),
             tfd_mix(rgb(250, 200, 120), rgb(200, 120, 90), k), 256);
    cruise_icon_palm(x + 86 * u, y + 82 * u, 44 * u, u, t, dk, dk);
    // the rewind: two arrows at the top
    if (rew) {
        float a = fsin((p - 2.8f) / 0.9f * 3.14159f);
        for (int j = 0; j < 2; j++) {
            float ax = x + (36 + j * 12) * u;
            float tri[6] = {ax, y + 16 * u, ax + 12 * u, y + 8 * u, ax + 12 * u, y + 24 * u};
            cic_cvx(tri, 3, rgb(255, 255, 255), (int)(240 * a));
        }
    }
    tfd_noclip();
}

const app_t app_sunset = {
        .name = "SUNSET",
        .landscape = true,
        .needs = 0,
        .enter = sunset_enter,
        .leave = sunset_leave,
        .input = sunset_input,
        .update = sunset_update,
        .render = sunset_render,
        .draw_icon = sunset_icon,
        .round = APP_ROUND_HI,  // (a round panel: the picture in the whole circle, the text along it)
};
