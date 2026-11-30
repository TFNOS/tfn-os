// RIM RUNNER: the 25 levels. Five wheels, and each wheel has one new thing:
//   DAWN    the rim: gems, spikes (a tap hops), the jump across (a hold), gaps
//   ORBIT   a turning inner ring with gems: only a jump across takes them; bars on the ring hit the hero
//   FLIP    a hub in the middle: a jump from the rim lands on the hub and the gravity turns (the hero runs on the
//           outside of the hub); a jump from the hub goes back to the rim; flip pads drop the hero to the hub
//   TWIN    two wheels that touch: a jump across into the window goes on into the other wheel
//   SHRINK  the wheel gets smaller while the hero runs
// The angles are in degrees (0 = the bottom at the start; the hero runs to bigger angles). The PC test of the app
// proves that the bot clears each level through the touch.
#define G(a)      {T_GEM, S_RIM, 0, a, 0}
#define GH(a)     {T_GEM, S_RIM, 0, a, 1}
#define SP(a, w)  {T_SPIKE, S_RIM, 0, a, w}
#define GP(a, w)  {T_GAP, S_RIM, 0, a, w}
#define GT(a)     {T_GATE, S_RIM, 0, a, 0}
#define MG(a, r)  {T_GEM, S_MID, 0, a, r}
#define RG(a)     {T_GEM, S_RING, 0, a, 0}
#define BR(a, w)  {T_BAR, S_RING, 0, a, w}
#define HG(a)     {T_GEM, S_HUB, 0, a, 0}
#define HGH(a)    {T_GEM, S_HUB, 0, a, 1}
#define HS(a, w)  {T_SPIKE, S_HUB, 0, a, w}
#define HT(a)     {T_GATE, S_HUB, 0, a, 0}
#define FL(a)     {T_FLIP, S_RIM, 0, a, 0}
#define WN(a)     {T_WIN, S_RIM, 0, a, 0}
#define G1(a)     {T_GEM, S_RIM, 1, a, 0}
#define GH1(a)    {T_GEM, S_RIM, 1, a, 1}
#define SP1(a, w) {T_SPIKE, S_RIM, 1, a, w}
#define GP1(a, w) {T_GAP, S_RIM, 1, a, w}
#define GT1(a)    {T_GATE, S_RIM, 1, a, 0}
#define MG1(a, r) {T_GEM, S_MID, 1, a, r}
#define RG1(a)    {T_GEM, S_RING, 1, a, 0}
#define BR1(a, w) {T_BAR, S_RING, 1, a, w}
#define NF(x)     x, (uint8_t)(sizeof(x) / sizeof((x)[0]))

// ---------------------------------------------------------------- DAWN
static const fdef_t L01[] = {G(30), G(45), G(60), G(120), G(135), G(210), G(225), G(240), GT(300)};
static const fdef_t L02[] = {G(35),   SP(75, 6), GH(75),     G(110),  G(130), SP(160, 6),
                             GH(160), G(200),    SP(240, 6), GH(240), G(270), GT(320)};
static const fdef_t L03[] = {G(30), G(50), MG(120, 22), MG(240, 22), MG(0, 22), MG(60, 40), MG(300, 40), GT(200)};
static const fdef_t L04[] = {G(20), G(40), SP(120, 6), GH(120), SP(180, 56), GT(250), G(270), G(290)};
static const fdef_t L05[] = {G(40),       GP(80, 10), GH(80),     G(120),      SP(160, 6), G(200),
                             GP(240, 12), GH(240),    MG(90, 25), MG(270, 25), SP(300, 6), GT(330)};
// ---------------------------------------------------------------- ORBIT
static const fdef_t L06[] = {G(40), G(60), RG(0), RG(60), RG(120), RG(180), RG(240), RG(300), GT(200)};
static const fdef_t L07[] = {G(30),   SP(80, 6), GH(80),     RG(0),      RG(72),  RG(144),
                             RG(216), RG(288),   SP(160, 6), SP(250, 6), GH(250), GT(320)};
static const fdef_t L08[] = {G(30),   G(50),   RG(30),    RG(90),      RG(150),    RG(210),
                             RG(270), RG(330), BR(0, 16), BR(180, 16), SP(140, 6), GT(230)};
static const fdef_t L09[] = {G(40),   GP(90, 10), GH(90),      RG(20),     RG(110),     RG(200),
                             RG(290), BR(65, 16), BR(245, 16), SP(180, 6), GP(250, 12), GT(320)};
static const fdef_t L10[] = {G(20),       RG(0),       RG(45),     RG(135), RG(225),     RG(315), BR(90, 18),
                             BR(180, 18), BR(270, 18), SP(100, 6), GH(100), SP(190, 56), GT(260), G(280)};
// ---------------------------------------------------------------- FLIP
static const fdef_t L11[] = {G(30), G(50), HG(0), HG(60), HG(120), HG(180), HG(240), HG(300), GT(200)};
static const fdef_t L12[] = {G(30),    HG(30),  HS(90, 10), HGH(90), HG(150), HS(210, 10),
                             HGH(210), HG(270), SP(120, 6), GH(120), GT(240)};
static const fdef_t L13[] = {G(30),  G(60), FL(100), G(150),  SP(200, 6),  GH(200),
                             G(260), HG(0), HG(90),  HG(180), HS(250, 10), HT(300)};
static const fdef_t L14[] = {G(40),    GP(90, 10),  GH(90),  G(140),      GP(200, 12), GH(200), HG(20),
                             HGH(110), HS(110, 10), HG(200), HS(290, 10), HG(330),     FL(260), GT(300)};
static const fdef_t L15[] = {G(20), SP(70, 6),  GH(70),  FL(130), GP(170, 10), GH(170),  SP(220, 6), G(260),
                             HG(0), HS(60, 10), HGH(60), HG(140), HS(200, 10), HGH(200), HG(270),    GT(320)};
// ---------------------------------------------------------------- TWIN (the window of wheel 0 at 180: wheel 1 is
// over wheel 0; its window is at its bottom)
static const fdef_t L16[] = {WN(180), G(30), G(60), G(100), G1(120), G1(150), G1(180), G1(210), G1(240), GT1(300)};
static const fdef_t L17[] = {WN(180),     G(30),    SP(70, 6), GH(70),      G(110),  G1(100),
                             SP1(150, 6), GH1(150), G1(200),   SP1(250, 6), G1(280), GT1(320)};
static const fdef_t L18[] = {WN(180), G(30),    G(60),    RG(0),       RG(120),  RG(240), G1(120),
                             RG1(60), RG1(180), RG1(300), SP1(200, 6), GH1(200), GT1(280)};
static const fdef_t L19[] = {WN(180),      G(40),    GP(90, 10), GH(90),      GT(130),  G1(120),
                             GP1(170, 10), GH1(170), G1(220),    SP1(260, 6), GH1(260), G1(300)};
static const fdef_t L20[] = {WN(180), G(30),    SP(70, 6), GP(120, 10), GH(120),      G1(110), SP1(160, 6),  GH1(160),
                             RG1(0),  RG1(120), RG1(240),  BR1(60, 16), BR1(180, 16), G1(230), GP1(280, 10), GT(250)};
// ---------------------------------------------------------------- SHRINK
static const fdef_t L21[] = {G(30), G(60), G(90), G(150), G(180), G(210), G(270), G(300), GT(340)};
static const fdef_t L22[] = {G(30),  SP(70, 6),  GH(70),  G(110), SP(150, 6), GH(150),
                             G(190), SP(230, 6), GH(230), G(270), GT(320)};
static const fdef_t L23[] = {G(40),      RG(0),   RG(72), RG(144),    RG(216), RG(288),
                             SP(120, 6), GH(120), G(200), SP(260, 6), GT(320)};
static const fdef_t L24[] = {G(40),   HG(0),       HG(90),  HG(180),     HG(270), SP(100, 6),
                             GH(100), GP(200, 10), GH(200), HS(140, 10), FL(250), GT(320)};
static const fdef_t L25[] = {G(20),       SP(60, 6),   GH(60),  RG(0),      RG(90), RG(180),     RG(270), BR(45, 14),
                             BR(225, 14), GP(130, 10), GH(130), SP(170, 6), G(210), SP(240, 50), GT(300)};

//   name, world, need, speed, ring_w, ring_r, hub_r, shrink, shrink_s, start, things
static const ldef_t LEVELS[NLEV] = {
        {{"FIRST LAP", "הקפה ראשונה"}, 0, 6, 120, 0, 0, 0, 0, 0, 0, NF(L01)},
        {{"HOP", "קפיצה"}, 0, 5, 120, 0, 0, 0, 0, 0, 0, NF(L02)},
        {{"ACROSS", "מעבר"}, 0, 5, 120, 0, 0, 0, 0, 0, 0, NF(L03)},
        {{"SHORTCUT", "קיצור דרך"}, 0, 3, 125, 0, 0, 0, 0, 0, 0, NF(L04)},
        {{"GAPS", "פערים"}, 0, 6, 125, 0, 0, 0, 0, 0, 0, NF(L05)},
        {{"THE RING", "הטבעת"}, 1, 5, 120, 20, 50, 0, 0, 0, 0, NF(L06)},
        {{"RING AND SPIKES", "טבעת וקוצים"}, 1, 5, 125, 24, 50, 0, 0, 0, 0, NF(L07)},
        {{"BARS", "מוטות"}, 1, 5, 125, 22, 50, 0, 0, 0, 0, NF(L08)},
        {{"BACKWARDS", "אחורה"}, 1, 5, 125, -28, 52, 0, 0, 0, 0, NF(L09)},
        {{"ORBIT", "מסלול"}, 1, 5, 130, 32, 48, 0, 0, 0, 0, NF(L10)},
        {{"THE HUB", "הציר"}, 2, 6, 120, 0, 0, 34, 0, 0, 0, NF(L11)},
        {{"UPSIDE DOWN", "הפוך"}, 2, 5, 120, 0, 0, 34, 0, 0, 0, NF(L12)},
        {{"FLIP PADS", "משטחי היפוך"}, 2, 6, 125, 0, 0, 34, 0, 0, 0, NF(L13)},
        {{"TWO FLOORS", "שתי קומות"}, 2, 6, 125, 0, 0, 34, 0, 0, 0, NF(L14)},
        {{"FLIP FLOP", "הלוך ושוב"}, 2, 7, 130, 0, 0, 34, 0, 0, 0, NF(L15)},
        {{"TWIN", "תאומים"}, 3, 5, 120, 0, 0, 0, 0, 0, 0, NF(L16)},
        {{"TWIN SPIKES", "קוצים כפולים"}, 3, 5, 125, 0, 0, 0, 0, 0, 0, NF(L17)},
        {{"TWIN RINGS", "טבעות כפולות"}, 3, 5, 125, 22, 50, 0, 0, 0, 0, NF(L18)},
        {{"COME BACK", "חזרה"}, 3, 5, 125, 0, 0, 0, 0, 0, 0, NF(L19)},
        {{"FIGURE EIGHT", "שמונה"}, 3, 6, 130, 26, 50, 0, 0, 0, 0, NF(L20)},
        {{"SHRINK", "מתכווץ"}, 4, 7, 120, 0, 0, 0, 62, 50, 0, NF(L21)},
        {{"TIGHT SPIKES", "קוצים צפופים"}, 4, 6, 120, 0, 0, 0, 62, 50, 0, NF(L22)},
        {{"SMALL ORBIT", "מסלול קטן"}, 4, 5, 120, 24, 50, 0, 65, 50, 0, NF(L23)},
        {{"SMALL HUB", "ציר קטן"}, 4, 5, 120, 0, 0, 34, 65, 50, 0, NF(L24)},
        {{"THE LAST WHEEL", "הגלגל האחרון"}, 4, 6, 125, 26, 50, 0, 62, 60, 0, NF(L25)},
};
static const char *const WORLD_NAME[NWORLD][2] = {
        {"DAWN", "שחר"}, {"ORBIT", "מסלול"}, {"FLIP", "היפוך"}, {"TWIN", "תאומים"}, {"SHRINK", "התכווצות"},
};
