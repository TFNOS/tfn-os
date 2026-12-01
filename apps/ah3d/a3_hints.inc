// AFTER HOURS 3D: the hand-written hints of BEGINNER mode (not made by a tool). For each action: how = what to
// do at its place (an instruction, not the result); answer = the full answer of a puzzle ({NULL, NULL}: no third hint).
// The engine adds the other lines from the rules: where to go, the mode, the missing objects, the clue and its place.
// A hint tells the player what to do, not the RESULT text of the next action (for example "The cold water flows to the
// servers."). A copy of the hints of AFTER HOURS (a game that is not in this tree) with no left / right words (the camera of a 3D place moves) and
// the hatch on its wall.
typedef struct {
    const char *how[2], *answer[2];
} hint_t;
static const hint_t HINTS[AH_NACT] = {
        [A_CAKE] = {{"Tap the farewell cake on the table. Look at the calendar on the wall too.",
                     "הקישו על עוגת הפרידה שעל השולחן. הסתכלו גם על לוח השנה שעל הקיר."},
                    {NULL, NULL}},
        [A_FDOOR] = {{"Tap the keypad next to MAYA's door. Type the year that HELIX was born, then OK.",
                      "הקישו על לוח המקשים ליד הדלת של מאיה. הקלידו את השנה שבה HELIX נולד, ואז OK."},
                     {"2006: the cake says 20 YEARS, the calendar says 2026. Type 2 0 0 6, then OK.",
                      "2006: העוגה אומרת 20 שנה, לוח השנה אומר 2026. הקלידו 2 0 0 6, ואז OK."}},
        [A_ENVELOPE] = {{"Tap MAYA's envelope on her desk and read her letter.",
                         "הקישו על המעטפה של מאיה על השולחן שלה וקראו את המכתב."},
                        {NULL, NULL}},
        [A_PHOTO] = {{"Tap the framed photo on the wall, above the desk.",
                      "הקישו על התמונה הממוסגרת על הקיר, מעל השולחן."},
                     {NULL, NULL}},
        [A_BOOKS] =
                {{"Tap the shelf. A tap pulls a book out or pushes it back. Pull out the three books of MAYA's letter.",
                  "הקישו על המדף. הקשה שולפת ספר או מחזירה אותו. שלפו את שלושת הספרים מהמכתב של מאיה."},
                 {"The books with a WHALE, a POCKET WATCH and a HIVE on the spine: the 2nd, 4th and 7th from the left.",
                  "הספרים עם לוויתן, שעון כיס וכוורת על הגב: השני, הרביעי והשביעי משמאל."}},
        [A_NAPKIN] = {{"Tap the napkin on the table.", "הקישו על המפית שעל השולחן."}, {NULL, NULL}},
        [A_ROBOT] = {{"Tap the robot arm. In the close-up, tap a bin and the arm goes to it. The napkin shows the bins "
                      "from above.",
                      "הקישו על הזרוע הרובוטית. בתקריב הקישו על תא, והזרוע הולכת אליו. המפית מראה את התאים מלמעלה."},
                     {"The bin with the star: the back row (the top row of the picture), at the left.",
                      "התא עם הכוכב: השורה האחורית, השורה העליונה בתמונה, משמאל."}},
        [A_COIN] = {{"Tap under the stamp machine.", "הקישו מתחת למכונת הבולים."}, {NULL, NULL}},
        [A_SEEBMS] = {{"Tap the BMS console and look at it.", "הקישו על קונסולת הבקרה והסתכלו עליה."}, {NULL, NULL}},
        [A_LOG] = {{"Hold MAYA's USB STICK (tap it in the bag), then tap the big wall of screens.",
                    "החזיקו את הדיסק און קי של מאיה, הקישו עליו בתיק, ואז הקישו על קיר המסכים הגדול."},
                   {NULL, NULL}},
        [A_OLDSERVER] = {{"Tap the racks. In the close-up, tap the plate of the first server of HELIX (its model is in "
                          "the log).",
                          "הקישו על הארונות. בתקריב הקישו על הלוחית של השרת הראשון של HELIX, הדגם שלו ביומן."},
                         {"The server of 2006 is HX-01: tap its plate, the top row at the left.",
                          "השרת של 2006 הוא HX-01: הקישו על הלוחית שלו, השורה העליונה משמאל."}},
        [A_SETDAY] = {{"Tap the BMS console, then tap the socket of the DAY KEY (the first of the three).",
                       "הקישו על קונסולת הבקרה, ואז על השקע של מפתח היום, הראשון מהשלושה."},
                      {NULL, NULL}},
        [A_FOOSBALL] =
                {{"Tap the foosball table. Each tap on a row of beads adds 1 to its score. Set the score of the photo.",
                  "הקישו על שולחן הכדורגל. כל הקשה על שורת חרוזים מוסיפה 1 לתוצאה שלה. קבעו את התוצאה מהתמונה."},
                 {"RED 7 and BLUE 5: tap the red beads 7 times and the blue beads 5 times.",
                  "אדום 7 וכחול 5: הקישו 7 פעמים על החרוזים האדומים ו-5 פעמים על הכחולים."}},
        [A_VEND] = {{"Hold the COIN (tap it in the bag), then tap the vending machine.",
                     "החזיקו את המטבע, הקישו עליו בתיק, ואז הקישו על מכונת המכירה."},
                    {NULL, NULL}},
        [A_ARCADE] = {{"Hold the ARCADE TOKEN (tap it in the bag), then tap the arcade machine.",
                       "החזיקו את האסימון, הקישו עליו בתיק, ואז הקישו על מכונת הארקייד."},
                      {NULL, NULL}},
        [A_EPISODE] = {{"Tap the episode screen of the studio and listen to MAYA.",
                        "הקישו על מסך הפרק באולפן והקשיבו למאיה."},
                       {NULL, NULL}},
        [A_NOTE] = {{"Tap the note on the mirror.", "הקישו על הפתק שעל המראה."}, {NULL, NULL}},
        [A_LOCKER] = {{"Tap the lockers. In the close-up, tap the locker that the note on the mirror describes.",
                       "הקישו על הלוקרים. בתקריב הקישו על הלוקר שהפתק על המראה מתאר."},
                      {"MAYA's locker is the 4th locker of the top row.", "הלוקר של מאיה הוא הרביעי בשורה העליונה."}},
        [A_WHITEBOARD] = {{"Tap the whiteboard of MAYA's last talk and read it.",
                           "הקישו על הלוח הלבן של ההרצאה האחרונה של מאיה וקראו אותו."},
                          {NULL, NULL}},
        [A_POSTER] = {{"Tap the poster of the town hall on the back wall.",
                       "הקישו על הפוסטר של אולם הכינוסים על הקיר האחורי."},
                      {NULL, NULL}},
        [A_INVOICE] = {{"Tap the framed invoice on the back wall.", "הקישו על החשבונית הממוסגרת על הקיר האחורי."},
                       {NULL, NULL}},
        [A_STAGE] = {{"Tap the light desk. The top half of a fader moves it up, the bottom half down. Mix the colour "
                      "of HELIX.",
                      "הקישו על שולחן התאורה. החצי העליון של מחוון מעלה אותו, התחתון מוריד. ערבבו את הצבע של HELIX."},
                     {"Cyan: RED down (tap its bottom half once), GREEN and BLUE up (tap their top halves once).",
                      "טורקיז: אדום למטה, הקשה אחת בחצי התחתון, ירוק וכחול למעלה, הקשה אחת בחצי העליון."}},
        [A_SETDRILL] = {{"Tap the BMS console, then tap the socket of the DRILL KEY (the middle one).",
                         "הקישו על קונסולת הבקרה, ואז על השקע של מפתח התרגיל, האמצעי."},
                        {NULL, NULL}},
        [A_POND] = {{"Tap the pond of the garden. Only a fire drill turns the sprinklers on.",
                     "הקישו על הבריכה שבגינה. רק תרגיל אש מפעיל את הממטרות."},
                    {NULL, NULL}},
        [A_CABLE] = {{"Tap the cabinet of the antenna.", "הקישו על הארון של האנטנה."}, {NULL, NULL}},
        [A_SETSERVICE] = {{"Tap the BMS console, then tap the socket of the SERVICE KEY (the last of the three).",
                           "הקישו על קונסולת הבקרה, ואז על השקע של מפתח השירות, האחרון מהשלושה."},
                          {NULL, NULL}},
        [A_LADDER] = {{"Tap the folding ladder on the wall.", "הקישו על הסולם המתקפל שעל הקיר."}, {NULL, NULL}},
        [A_HATCH] = {{"Hold the LADDER, then tap the service panel high on the wall between THE LIFTS and THE KITCHEN. "
                      "Tilt the board back to see it.",
                      "החזיקו את הסולם, ואז הקישו על לוח השירות גבוה על הקיר בין המעליות למטבחון. הטו את הלוח לאחור "
                      "כדי לראות אותו."},
                     {NULL, NULL}},
        [A_VALVES] =
                {{"Tap the valves. Each tap turns a valve one step: closed, half, open. Set them as MAYA's talk says.",
                  "הקישו על הברזים. כל הקשה מסובבת ברז צעד: סגור, חצי, פתוח. כוונו אותם כמו בהרצאה של מאיה."},
                 {"SERVERS (left) open: 2 taps. OFFICES (middle) closed: no tap. ROOF (right) half: 1 tap.",
                  "שרתים, שמאל פתוח: 2 הקשות. משרדים, אמצע סגור: בלי הקשה. גג, ימין חצי: הקשה אחת."}},
        [A_PATCH] = {{"Tap the patch panel. Tap the four ports in the order of the modes. A wrong port pulls all the "
                      "cables out.",
                      "הקישו על לוח החיבורים. הקישו על ארבעת השקעים בסדר של המצבים. שקע שגוי מנתק את כל הכבלים."},
                     {"NIGHT, SERVICE, DRILL, DAY. The ports are DAY, SERVICE, NIGHT, DRILL: tap the 3rd, 2nd, 4th, "
                      "then 1st.",
                      "לילה, שירות, תרגיל, יום. השקעים הם יום, שירות, לילה, תרגיל: הקישו על השלישי, השני, הרביעי, ואז "
                      "הראשון."}},
        [A_TAPES] =
                {{"Tap the tape shelf. Find the tape of the date on the first invoice; the labels write a date as "
                  "YYYY-MM-DD.",
                  "הקישו על מדף הקלטות. מצאו את הקלטת של התאריך מהחשבונית הראשונה; התוויות כותבות תאריך כ-YYYY-MM-DD."},
                 {"14 March 2006 = the tape 2006-03-14: the bottom row, at the left.",
                  "14 במרץ 2006 = הקלטת 2006-03-14: השורה התחתונה, משמאל."}},
        [A_REBOOT] = {{"Tap the BMS console, then tap the big REBOOT button under the NIGHT key.",
                       "הקישו על קונסולת הבקרה, ואז הקישו על כפתור האתחול הגדול מתחת למקש הלילה."},
                      {NULL, NULL}},
};
// the mode lines (index = the mode enum): how to put the building into that mode
static const char *const HINT_MODE[4][2] = {
        {"Set the building to NIGHT on the BMS console in THE CONTROL ROOM.",
         "העבירו את הבניין למצב לילה בקונסולת הבקרה בחדר הבקרה."},
        {"Set the building to DAY on the BMS console in THE CONTROL ROOM.",
         "העבירו את הבניין למצב יום בקונסולת הבקרה בחדר הבקרה."},
        {"Set the building to DRILL on the BMS console in THE CONTROL ROOM.",
         "העבירו את הבניין למצב תרגיל בקונסולת הבקרה בחדר הבקרה."},
        {"Set the building to SERVICE on the BMS console in THE CONTROL ROOM.",
         "העבירו את הבניין למצב שירות בקונסולת הבקרה בחדר הבקרה."},
};
