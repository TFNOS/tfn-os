// KEEPER: all the text, English and Hebrew. X(id, english, hebrew).
// The game uses the lines by id (L_*). Keep each line short: it must fit in two lines of the
// dialog box on the 3.49 (about 70 letters).
#define KLINES(X)                                                                                                      \
    /* the user interface */                                                                                           \
    X(L_TITLE, "THE KEEPER OF SELA", "שומרת המגדלור")                                                                  \
    X(L_SUB, "A quest on the last lighthouse of a mining moon", "הרפתקה במגדלור האחרון של ירח כרייה")                  \
    X(L_NEW, "NEW GAME", "משחק חדש")                                                                                   \
    X(L_CONT, "CONTINUE", "המשך")                                                                                      \
    X(L_LANG, "עברית", "ENGLISH")                                                                                      \
    X(L_MAP, "MAP", "מפה")                                                                                             \
    X(L_BAG, "BAG", "תיק")                                                                                             \
    X(L_LOOK, "LOOK", "הבט")                                                                                           \
    X(L_TAKE, "TAKE", "קח")                                                                                            \
    X(L_USE, "USE", "השתמש")                                                                                           \
    X(L_TALK, "TALK", "דבר")                                                                                           \
    X(L_LOG, "KEEPER'S LOG", "יומן השומרת")                                                                            \
    X(L_GOAL1, "Night 1. Look around the lighthouse before dark.", "לילה 1. להסתכל מסביב למגדלור לפני החושך.")         \
    X(L_CLOSE, "CLOSE", "סגור")                                                                                        \
    X(L_EMPTY, "The bag is empty.", "התיק ריק.")                                                                       \
    /* the speakers */                                                                                                 \
    X(L_W_NOGA, "NOGA", "נוגה")                                                                                        \
    X(L_W_PIP, "PIP", "פיפ")                                                                                           \
    X(L_W_OREN, "OREN", "אורן")                                                                                        \
    X(L_W_AVRAM, "AVRAM (tape)", "אברם (קלטת)")                                                                        \
    /* the places */                                                                                                   \
    X(L_P_RIM, "THE RIM", "שפת המכתש")                                                                                 \
    X(L_P_ROOM, "HOME", "הבית")                                                                                        \
    X(L_P_SHOP, "WORKSHOP", "בית המלאכה")                                                                              \
    X(L_P_LAMP, "LAMP ROOM", "חדר המנורה")                                                                             \
    X(L_P_DOCK, "THE DOCK", "המזח")                                                                                    \
    /* the items */                                                                                                    \
    X(L_I_TAPE, "Log tape", "קלטת יומן")                                                                               \
    X(L_I_WRENCH, "Wrench", "מפתח ברגים")                                                                              \
    /* the things: names */                                                                                            \
    X(L_H_TDOOR, "Tower door", "דלת המגדלור")                                                                          \
    X(L_H_HOUSE, "Home", "הבית")                                                                                       \
    X(L_H_SHED, "Workshop", "בית המלאכה")                                                                              \
    X(L_H_TODOCK, "To the dock", "אל המזח")                                                                            \
    X(L_H_CART, "Rail cart", "קרונית")                                                                                 \
    X(L_H_DISH, "Antenna", "אנטנה")                                                                                    \
    X(L_H_DOOR, "Door", "דלת")                                                                                         \
    X(L_H_PLAYER, "Tape player", "טייפ")                                                                               \
    X(L_H_PHOTO, "Photo", "תמונה")                                                                                     \
    X(L_H_CLOCK, "Clock", "שעון")                                                                                      \
    X(L_H_BED, "Bed", "מיטה")                                                                                          \
    X(L_H_WINDOW, "Window", "חלון")                                                                                    \
    X(L_H_KETTLE, "Kettle", "קומקום")                                                                                  \
    X(L_H_TAPES, "Tapes", "קלטות")                                                                                     \
    X(L_H_BENCH, "Workbench", "שולחן עבודה")                                                                           \
    X(L_H_SHELF, "PIP's shelf", "המדף של פיפ")                                                                         \
    X(L_H_CRANK, "Hand crank", "ידית סיבוב")                                                                           \
    X(L_H_PARTS, "Old parts", "חלקים ישנים")                                                                           \
    X(L_H_WRENCH, "Wrench", "מפתח ברגים")                                                                              \
    X(L_H_STAIRS, "Stairs", "מדרגות")                                                                                  \
    X(L_H_LENS, "Lens", "עדשה")                                                                                        \
    X(L_H_PRISM, "Prism", "מנסרה")                                                                                     \
    X(L_H_LOGBOOK, "Log book", "יומן")                                                                                 \
    X(L_H_MOTOR, "Motor", "מנוע")                                                                                      \
    X(L_H_VIEW, "View", "נוף")                                                                                         \
    X(L_H_TORIM, "To the rim", "אל שפת המכתש")                                                                         \
    X(L_H_OREN, "OREN", "אורן")                                                                                        \
    X(L_H_CRATES, "Crates", "ארגזים")                                                                                  \
    X(L_H_OFFICE, "Office", "משרד")                                                                                    \
    X(L_H_PAD, "Landing pad", "מנחת")                                                                                  \
    X(L_H_BOARD, "Board", "לוח")                                                                                       \
    X(L_H_PIP, "PIP", "פיפ")                                                                                           \
    /* LOOK */                                                                                                         \
    X(L_K_TDOOR, "The stairs go up to the lamp room. 112 steps. Grandpa counted them each night.",                     \
      "המדרגות עולות לחדר המנורה. 112 מדרגות. סבא ספר אותן כל לילה.")                                                  \
    X(L_K_HOUSE, "Home. Grandpa's coat still hangs by the door.", "הבית. המעיל של סבא עוד תלוי ליד הדלת.")             \
    X(L_K_SHED, "Grandpa's workshop. It smells of oil and old batteries.",                                             \
      "בית המלאכה של סבא. ריח של שמן וסוללות ישנות.")                                                                  \
    X(L_K_TODOCK, "The path to the dock. OREN counts crates there.", "השביל אל המזח. אורן סופר שם ארגזים.")            \
    X(L_K_CART, "The rail cart to the old mine. OREN keeps the key.", "הקרונית למכרה הישן. המפתח אצל אורן.")           \
    X(L_K_DISH, "The radio. Now it only plays static.", "הרדיו. עכשיו יש בו רק רעש.")                                  \
    X(L_K_RDOOR, "Back out to the rim.", "חזרה החוצה, אל שפת המכתש.")                                                  \
    X(L_K_PLAYER, "Grandpa's tape player. He recorded a log each night.", "הטייפ של סבא. הוא הקליט יומן כל לילה.")     \
    X(L_K_PHOTO, "Grandpa and MIRA, before the ALBATROSS left. She was a pilot.",                                      \
      "סבא ומירה, לפני שהאלבטרוס יצאה. היא הייתה טייסת.")                                                              \
    X(L_K_CLOCK, "Eleven minutes to dark.", "עוד אחת עשרה דקות לחושך.")                                                \
    X(L_K_BED, "No time to sleep. The lamp comes first.", "אין זמן לישון. קודם המנורה.")                               \
    X(L_K_WINDOW, "The giant rises over the crater. I never get tired of it.",                                         \
      "הענק עולה מעל המכתש. זה אף פעם לא נמאס לי.")                                                                    \
    X(L_K_KETTLE, "Cold tea in Grandpa's mug. The one with the chip.", "תה קר בספל של סבא. זה עם הסדק.")               \
    X(L_K_TAPES, "Forty years of logs. One tape is out of its box.", "ארבעים שנה של יומנים. קלטת אחת מחוץ לקופסה.")    \
    X(L_K_TAPES2, "Forty years of logs, all in their boxes.", "ארבעים שנה של יומנים, כולם בקופסאות.")                  \
    X(L_K_BENCH, "Grandpa built PIP on this bench, from an old signal lamp.",                                          \
      "על השולחן הזה סבא בנה את פיפ, מפנס איתות ישן.")                                                                 \
    X(L_K_SHELF, "PIP's charging shelf. PIP sleeps here in the day.", "מדף הטעינה של פיפ. ביום הוא ישן כאן.")          \
    X(L_K_CRANK, "The hand crank of the lamp. For the night the motor stops.",                                         \
      "ידית הסיבוב של המנורה. ללילה שבו המנוע ייעצר.")                                                                 \
    X(L_K_PARTS, "Springs, lenses, a broken radio. No prism.", "קפיצים, עדשות, רדיו שבור. אין מנסרה.")                 \
    X(L_K_WRENCH, "A good wrench. Grandpa's name is on it.", "מפתח ברגים טוב. השם של סבא חרוט עליו.")                  \
    X(L_K_STAIRS, "Down to the rim. 112 steps.", "למטה, אל שפת המכתש. 112 מדרגות.")                                    \
    X(L_K_LENS, "The big lens. Two hundred glass rings, and each one bends the light.",                                \
      "העדשה הגדולה. מאתיים טבעות זכוכית, וכל אחת מכופפת את האור.")                                                    \
    X(L_K_PRISM, "One prism has a crack. The light still works, but not for long.",                                    \
      "באחת המנסרות יש סדק. האור עוד עובד, אבל לא להרבה זמן.")                                                         \
    X(L_K_LOGBOOK, "Grandpa's last line: \"Keep it lit until she comes home.\"",                                       \
      "השורה האחרונה של סבא: \"לשמור על האור עד שהיא תחזור.\"")                                                        \
    X(L_K_MOTOR, "The motor turns the lens. One turn each sixteen seconds.",                                           \
      "המנוע מסובב את העדשה. סיבוב אחד כל שש עשרה שניות.")                                                             \
    X(L_K_VIEW, "From up here I see the whole crater, and the dock.", "מכאן אני רואה את כל המכתש, ואת המזח.")          \
    X(L_K_TORIM, "The path back up to the lighthouse.", "השביל חזרה למעלה, אל המגדלור.")                               \
    X(L_K_OREN, "OREN. The last company man. He counts everything twice.",                                             \
      "אורן. איש החברה האחרון. הוא סופר הכול פעמיים.")                                                                 \
    X(L_K_CRATES, "Spare parts for the lighthouse. OREN has the list.", "חלקי חילוף למגדלור. הרשימה אצל אורן.")        \
    X(L_K_OFFICE, "OREN's office. A heater, a kettle, and a lot of forms.",                                            \
      "המשרד של אורן. תנור, קומקום, והרבה טפסים.")                                                                     \
    X(L_K_PAD, "The landing pad. The last ship lands here in three nights.",                                           \
      "המנחת. הספינה האחרונה תנחת כאן בעוד שלושה לילות.")                                                              \
    X(L_K_BOARD, "LAST SHIP: DAWN, AFTER NIGHT 3. ALL STAFF MUST LEAVE.",                                              \
      "ספינה אחרונה: עם שחר, אחרי לילה 3. כל הצוות חייב לעזוב.")                                                       \
    X(L_K_PIP, "PIP. Grandpa built him. He talks in notes.", "פיפ. סבא בנה אותו. הוא מדבר בצלילים.")                   \
    X(L_K_TAPE, "Log tape, night 14,610. Grandpa's last one.", "קלטת יומן, לילה 14,610. האחרונה של סבא.")              \
    X(L_K_WRENCHI, "Grandpa's wrench. Heavy and good.", "מפתח הברגים של סבא. כבד וטוב.")                               \
    /* actions and answers */                                                                                          \
    X(L_TOOK_TAPE, "I take the tape.", "אני לוקחת את הקלטת.")                                                          \
    X(L_TOOK_WRENCH, "This can be useful.", "זה יכול להועיל.")                                                         \
    X(L_AV1, "Log, night 14,610. Two flashes, then dark. The lamp is on.",                                             \
      "יומן, לילה 14,610. שני הבזקים, ואז חושך. המנורה דולקת.")                                                        \
    X(L_AV2, "If you hear me, MIRA... I am still here. The light is still here.",                                      \
      "אם את שומעת אותי, מירה... אני עוד כאן. האור עוד כאן.")                                                          \
    X(L_AV3, "Oh, Grandpa.", "אוי, סבא.")                                                                              \
    X(L_OR1, "Keeper. The last ship leaves at dawn, after the third night.",                                           \
      "שומרת. הספינה האחרונה יוצאת עם שחר, אחרי הלילה השלישי.")                                                        \
    X(L_OR2, "And the lamp?", "והמנורה?")                                                                              \
    X(L_OR3, "No more haulers, no more lamp. Company rules.", "אין יותר מובילים, אין יותר מנורה. כללי החברה.")         \
    X(L_OR4, "One ship never came home, OREN.", "ספינה אחת אף פעם לא חזרה, אורן.")                                     \
    X(L_OR5, "Forty years, NOGA. Let it go.", "ארבעים שנה, נוגה. תשחררי.")                                             \
    X(L_OR6, "Two crates, four forms, one ship. Do not make it five forms.",                                           \
      "שני ארגזים, ארבעה טפסים, ספינה אחת. אל תעשי מזה חמישה טפסים.")                                                  \
    X(L_PIP1, "♪ bee-boo? ♪", "♪ בי-בו? ♪")                                                                            \
    X(L_PIP2, "You are right, PIP. First we look around.", "אתה צודק, פיפ. קודם נסתכל מסביב.")                         \
    X(L_PIP3, "♪ bee · boo · beee ♪", "♪ בי · בו · ביייי ♪")                                                           \
    X(L_NO_TAKE, "I cannot take that.", "את זה אני לא יכולה לקחת.")                                                    \
    X(L_NO_USE, "Nothing happens.", "שום דבר לא קורה.")                                                                \
    X(L_NO_TALK, "It does not answer.", "זה לא עונה.")                                                                 \
    X(L_NO_ITEM, "That does not work.", "זה לא עובד.")                                                                 \
    X(L_LOCKED, "Not tonight.", "לא הלילה.")                                                                           \
    X(L_BED_TAKE, "Grandpa made this bed himself. It stays.", "סבא בנה את המיטה הזאת בעצמו. היא נשארת.")               \
    /* batch 2: the story of night 1 */                                                                                \
    X(L_I_CELL, "Clock cell", "סוללת השעון")                                                                           \
    X(L_I_TEA, "Tea", "תה")                                                                                            \
    X(L_I_PRISM, "Spare prism", "מנסרה חלופית")                                                                        \
    X(L_I_CRANK, "Hand crank", "ידית סיבוב")                                                                           \
    X(L_K_CELLI, "A big round cell from the clock. Still full.", "סוללה עגולה וגדולה מהשעון. עדיין מלאה.")             \
    X(L_K_TEAI, "Hot tea in Grandpa's old mug.", "תה חם בספל הישן של סבא.")                                            \
    X(L_K_PRISMI, "A spare prism, wrapped in cloth. It sparkles.", "מנסרה חלופית, עטופה בבד. היא נוצצת.")              \
    X(L_K_CRANKI, "The hand crank. Heavy, cold iron.", "ידית הסיבוב. ברזל כבד וקר.")                                   \
    X(L_OP1, "Meteors... a whole shower of them. Tonight of all nights.",                                              \
      "מטאורים... גשם שלם של מטאורים. דווקא הלילה.")                                                                   \
    X(L_OP2, "No! The lamp!", "לא! המנורה!")                                                                           \
    X(L_OP3, "A hauler is still out in the ring. I must fix the lamp before it comes.",                                \
      "מוביל עוד בחוץ בטבעת. אני חייבת לתקן את המנורה לפני שהוא מגיע.")                                                \
    X(L_G1, "A meteor cracked a prism. Find a way to fix the lamp.", "מטאור סדק מנסרה. למצוא דרך לתקן את המנורה.")     \
    X(L_G2, "Get the spare prism from OREN at the dock.", "להשיג את המנסרה החלופית מאורן במזח.")                       \
    X(L_G3, "Put the new prism into the lens, in the lamp room.", "להכניס את המנסרה החדשה לעדשה, בחדר המנורה.")        \
    X(L_G4, "Set the light code on the motor.", "לכוון את קוד האור במנוע.")                                            \
    X(L_G5, "The storm stopped the motor. Turn the lamp by hand!", "הסערה עצרה את המנוע. לסובב את המנורה ביד!")        \
    X(L_G6, "Night 1 is over. Night 2 comes in the next batch.", "לילה 1 נגמר. לילה 2 יגיע בשלב הבא.")                 \
    X(L_K_CLOCK1, "Eleven minutes to dark. It runs on a big round cell.",                                              \
      "עוד אחת עשרה דקות לחושך. הוא עובד על סוללה עגולה וגדולה.")                                                      \
    X(L_K_CLOCK2, "The clock stopped. Sorry, clock.", "השעון נעצר. סליחה, שעון.")                                      \
    X(L_TOOK_CELL, "I borrow the cell. PIP needs it more.", "אני שואלת את הסוללה. פיפ צריך אותה יותר.")                \
    X(L_TOOK_TEA, "Hot tea in Grandpa's mug. OREN loved this.", "תה חם בספל של סבא. אורן אהב את זה.")                  \
    X(L_K_KETTLE2, "The kettle is empty now.", "הקומקום ריק עכשיו.")                                                   \
    X(L_K_SHELF0, "PIP sleeps. His cell is empty, and the charger is broken.",                                         \
      "פיפ ישן. הסוללה שלו ריקה, והמטען שבור.")                                                                        \
    X(L_PIPWAKE1, "Wake up, PIP. We have work tonight.", "תתעורר, פיפ. יש לנו עבודה הלילה.")                           \
    X(L_PIPWAKE2, "♪ bee-boo-BEE! ♪", "♪ בי-בו-בי! ♪")                                                                 \
    X(L_PIP_SLEEP, "He sleeps. His cell is empty.", "הוא ישן. הסוללה שלו ריקה.")                                       \
    X(L_K_PRISM0, "The meteor cracked this prism. The light cannot focus.",                                            \
      "המטאור סדק את המנסרה הזאת. האור לא מתמקד.")                                                                     \
    X(L_K_PRISM1, "The empty place of the cracked prism. It needs a new one.",                                         \
      "המקום הריק של המנסרה הסדוקה. צריך מנסרה חדשה.")                                                                 \
    X(L_K_PRISM2, "The new prism. Clean and bright.", "המנסרה החדשה. נקייה ובוהקת.")                                   \
    X(L_K_LENS0, "The lens is dark. Two hundred glass rings, and no light.",                                           \
      "העדשה חשוכה. מאתיים טבעות זכוכית, ואין אור.")                                                                   \
    X(L_K_LOGBOOK2, "Grandpa's note: \"Spare prisms: crate seven, at the dock. OREN has the keys.\"",                  \
      "פתק של סבא: \"מנסרות חלופיות: ארגז שבע, במזח. המפתחות אצל אורן.\"")                                             \
    X(L_BOLTED, "The cracked prism is bolted in. I need a tool.", "המנסרה הסדוקה מוברגת. אני צריכה כלי.")              \
    X(L_OLDOUT, "Careful... it is out.", "בזהירות... היא בחוץ.")                                                       \
    X(L_PRISMIN, "It fits! As if it was always there.", "היא מתאימה! כאילו הייתה שם תמיד.")                            \
    X(L_MOTOR_OK, "The motor works. The lens is the problem.", "המנוע עובד. העדשה היא הבעיה.")                         \
    X(L_CODE, "LIGHT CODE", "קוד האור")                                                                                \
    X(L_CODE_BAD, "No. That is not our song.", "לא. זה לא השיר שלנו.")                                                 \
    X(L_CODE_OK, "Two flashes, then dark. That is our song.", "שני הבזקים, ואז חושך. זה השיר שלנו.")                   \
    X(L_STORM1, "The wind... The storm is early tonight!", "הרוח... הסערה מוקדמת הלילה!")                              \
    X(L_STORM2, "The motor stopped! The hand crank... it is in the workshop.",                                         \
      "המנוע נעצר! ידית הסיבוב... היא בבית המלאכה.")                                                                   \
    X(L_CRANK_NO, "The motor works. I do not need it now.", "המנוע עובד. אני לא צריכה אותה עכשיו.")                    \
    X(L_TOOK_CRANK, "Come on, crank. One more night.", "קדימה, ידית. עוד לילה אחד.")                                   \
    X(L_CRANK_GO, "Hold on, hauler. I am turning!", "תחזיק מעמד, מוביל. אני מסובבת!")                                  \
    X(L_HAULER, "It passed! It is safe!", "הוא עבר! הוא בטוח!")                                                        \
    X(L_ANS1, "Wait. Out in the ring. A light.", "רגע. שם בטבעת. אור.")                                                \
    X(L_ANS2, "Two flashes, then dark. That is OUR code.", "שני הבזקים, ואז חושך. זה הקוד שלנו.")                      \
    X(L_ANS3, "♪ ?! ♪", "♪ ?! ♪")                                                                                      \
    X(L_ANS4, "Who is out there?", "מי שם בחוץ?")                                                                      \
    X(L_END1, "END OF NIGHT 1", "סוף הלילה הראשון")                                                                    \
    X(L_END2, "Next: night 2, THE OLD MINE.", "הבא: לילה 2, המכרה הישן.")                                              \
    X(L_OR7, "OREN, I need the spare prism. Crate seven.", "אורן, אני צריכה את המנסרה החלופית. ארגז שבע.")             \
    X(L_OR8, "Company property. I need a form, a stamp and a very good reason.",                                       \
      "רכוש החברה. אני צריך טופס, חותמת וסיבה טובה מאוד.")                                                             \
    X(L_OR9, "Your grandfather brought me hot tea on cold nights. Just saying.",                                       \
      "סבא שלך הביא לי תה חם בלילות קרים. סתם אומר.")                                                                  \
    X(L_OR10, "Tea, NOGA. Hot. In the old mug.", "תה, נוגה. חם. בספל הישן.")                                           \
    X(L_OR11, "AVRAM's mug... He never missed a night.", "הספל של אברם... הוא אף פעם לא פספס לילה.")                   \
    X(L_OR12, "Crate seven. Take the prism. I did not see anything.", "ארגז שבע. קחי את המנסרה. אני לא ראיתי כלום.")   \
    X(L_K_CRATES2, "Crate seven is open now. Thank you, OREN.", "ארגז שבע פתוח עכשיו. תודה, אורן.")                    \
    X(L_HT_LOG, "Grandpa's log book! He wrote where the spare parts are.", "היומן של סבא! הוא כתב איפה חלקי החילוף.")  \
    X(L_HT_TEA, "OREN wants tea. The kettle at home is still warm.", "אורן רוצה תה. הקומקום בבית עוד חם.")             \
    X(L_HT_GIVE, "Give the tea to OREN.", "לתת את התה לאורן.")                                                         \
    X(L_HT_OUT, "The cracked prism must come out first. Grandpa's wrench!",                                            \
      "קודם המנסרה הסדוקה צריכה לצאת. מפתח הברגים של סבא!")                                                            \
    X(L_HT_IN, "Now the new prism goes into the lens.", "עכשיו המנסרה החדשה נכנסת לעדשה.")                             \
    X(L_HT_CODE, "The light code is on the motor. Grandpa's tape says it.",                                            \
      "קוד האור נמצא במנוע. הקלטת של סבא אומרת אותו.")                                                                 \
    X(L_HT_CRANK, "The hand crank is in the workshop.", "ידית הסיבוב בבית המלאכה.")                                    \
    X(L_HT_TURN, "Use the crank on the motor, in the lamp room.", "להשתמש בידית על המנוע, בחדר המנורה.")               \
    X(L_HT_DONE, "We did it, PIP. Now we rest.", "עשינו את זה, פיפ. עכשיו נחים.")                                      \
    X(L_BOLTED2, "It is bolted in. Grandpa's wrench is in the workshop.",                                              \
      "היא מוברגת. מפתח הברגים של סבא בבית המלאכה.")                                                                   \
    X(L_NEEDPRISM, "Now I need the spare prism. OREN has it, at the dock.",                                            \
      "עכשיו אני צריכה את המנסרה החלופית. היא אצל אורן, במזח.")                                                        \
    /* nights 2 and 3 */                                                                                               \
    X(L_W_SHTILA, "SHTILA", "שתילה")                                                                                   \
    X(L_W_FILE, "SEARCH FILE", "תיק חיפוש")                                                                            \
    X(L_W_MIRA, "MIRA", "מירה")                                                                                        \
    X(L_W_RADIO, "NOGA (radio)", "נוגה (קשר)")                                                                         \
    X(L_W_MIRALOG, "MIRA (log)", "מירה (יומן)")                                                                        \
    X(L_W_AUTO, "AUTOPILOT", "טייס אוטומטי")                                                                           \
    X(L_P_CART, "RAIL CART", "קרונית")                                                                                 \
    X(L_P_TOWN, "MINE TOWN", "עיירת המכרה")                                                                            \
    X(L_P_OFFICE, "OFFICE", "המשרד")                                                                                   \
    X(L_P_GREEN, "GREENHOUSE", "החממה")                                                                                \
    X(L_P_CAVES, "ICE CAVES", "מערות הקרח")                                                                            \
    X(L_P_DEEP, "DEEP HALL", "האולם העמוק")                                                                            \
    X(L_P_RING, "THE RING", "הטבעת")                                                                                   \
    X(L_P_SHIP, "ALBATROSS", "האלבטרוס")                                                                               \
    X(L_I_KEY, "Cart key", "מפתח הקרונית")                                                                             \
    X(L_I_FLOWER, "Light flower", "פרח האור")                                                                          \
    X(L_I_BIGCELL, "Ship cell", "סוללת ספינה")                                                                         \
    X(L_K_KEYI, "OREN's key of the rail cart. Its tag says: MINE LINE.",                                               \
      "המפתח של אורן לקרונית. על התווית כתוב: קו המכרה.")                                                              \
    X(L_K_FLOWERI, "A small light flower in a pot. It turns to every light.", "פרח אור קטן בעציץ. הוא פונה לכל אור.")  \
    X(L_K_BIGCELLI, "A ship cell. Heavy, and full of power.", "סוללת ספינה. כבדה, ומלאה בכוח.")                        \
    X(L_H_STATION, "Rail cart", "קרונית")                                                                              \
    X(L_H_NOTICE, "Notice board", "לוח מודעות")                                                                        \
    X(L_H_ODOOR, "Company office", "משרד החברה")                                                                       \
    X(L_H_GDOOR, "Greenhouse", "חממה")                                                                                 \
    X(L_H_HEADFRAME, "Old shaft", "פיר ישן")                                                                           \
    X(L_H_MINE, "Ice caves", "מערות הקרח")                                                                             \
    X(L_H_STAFF, "Photo", "תמונה")                                                                                     \
    X(L_H_TERMINAL, "Terminal", "מסוף")                                                                                \
    X(L_H_CABINET, "Cabinets", "ארונות")                                                                               \
    X(L_H_GENERATOR, "Generator", "גנרטור")                                                                            \
    X(L_H_GLAMPS, "Grow lamps", "מנורות גידול")                                                                        \
    X(L_H_TORTOISE, "AVSHALOM", "אבשלום")                                                                              \
    X(L_H_SHTILA, "SHTILA", "שתילה")                                                                                   \
    X(L_H_FLOWER, "Light flower", "פרח האור")                                                                          \
    X(L_H_TOTOWN, "To the town", "אל העיירה")                                                                          \
    X(L_H_ICE, "Icicles", "נטיפי קרח")                                                                                 \
    X(L_H_DRILL, "Old drill", "מקדחה ישנה")                                                                            \
    X(L_H_FORK, "Three tunnels", "שלוש מנהרות")                                                                        \
    X(L_H_TOCAVES, "To the caves", "אל המערות")                                                                        \
    X(L_H_LAKE, "Frozen lake", "אגם קפוא")                                                                             \
    X(L_H_CHART, "Orbit chart", "מפת המסלול")                                                                          \
    X(L_H_SWINDOW, "Porthole", "צוהר")                                                                                 \
    X(L_H_SHIPLOG, "Log recorder", "מקליט יומן")                                                                       \
    X(L_H_POD, "Sleep pod", "תא שינה")                                                                                 \
    X(L_H_CONSOLE, "Console", "לוח בקרה")                                                                              \
    X(L_H_BEACON, "Beacon", "משואה")                                                                                   \
    X(L_SIGN_TOWN, "MINE TOWN", "עיירת המכרה")                                                                         \
    X(L_SIGN_COMPANY, "COMPANY", "החברה")                                                                              \
    X(L_CHART_MARK, "TOMORROW", "מחר")                                                                                 \
    X(L_TAPON, "Tap to go on", "לגעת כדי להמשיך")                                                                      \
    X(L_END2_1, "END OF NIGHT 2", "סוף הלילה השני")                                                                    \
    X(L_END2_2, "Next: night 3, THE LAST LIGHT.", "הבא: לילה 3, האור האחרון.")                                         \
    X(L_N2, "NIGHT 2", "לילה 2")                                                                                       \
    X(L_N2S, "THE OLD MINE", "המכרה הישן")                                                                             \
    X(L_N3, "NIGHT 3", "לילה 3")                                                                                       \
    X(L_N3S, "THE LAST LIGHT", "האור האחרון")                                                                          \
    X(L_K_CART2, "OREN's key fits the cart. Next stop: the old mine town.",                                            \
      "המפתח של אורן מתאים לקרונית. התחנה הבאה: עיירת המכרה.")                                                         \
    X(L_K_CART3, "The cart. It takes us to the mine town and back.", "הקרונית. היא לוקחת אותנו לעיירת המכרה ובחזרה.")  \
    X(L_K_PHOTO2, "Grandma MIRA. Her ship answered our light.", "סבתא מירה. הספינה שלה ענתה לאור שלנו.")               \
    X(L_K_LOGBOOK3, "My new line: \"Night 2. A ship answered with our code.\"",                                        \
      "השורה החדשה שלי: \"לילה 2. ספינה ענתה בקוד שלנו.\"")                                                            \
    X(L_K_LOGBOOK4, "My line for tonight: \"Night 3. We bring her home.\"",                                            \
      "השורה שלי להלילה: \"לילה 3. אנחנו מביאים אותה הביתה.\"")                                                        \
    X(L_K_VIEW3, "The ring. Tonight the ALBATROSS comes near, somewhere out there.",                                   \
      "הטבעת. הלילה האלבטרוס מתקרבת, איפשהו שם בחוץ.")                                                                 \
    X(L_K_PAD3, "The last ship waits behind the hills. It lands at dawn.",                                             \
      "הספינה האחרונה מחכה מאחורי הגבעות. היא תנחת עם שחר.")                                                           \
    X(L_K_PIP3, "PIP with a ship cell. He glows like a small sun.", "פיפ עם סוללת ספינה. הוא זוהר כמו שמש קטנה.")      \
    X(L_K_STATION, "The cart waits. It can take us back to the lighthouse.",                                           \
      "הקרונית מחכה. היא יכולה להחזיר אותנו למגדלור.")                                                                 \
    X(L_K_NOTICE, "\"LAST SHIFT. THE MINE CLOSES. ALL STAFF TO THE DOCK.\"",                                           \
      "\"משמרת אחרונה. המכרה נסגר. כל הצוות למזח.\"")                                                                  \
    X(L_K_ODOOR, "The company office. The search files must be in there.", "משרד החברה. תיקי החיפוש בטח שם.")          \
    X(L_K_GDOOR, "A greenhouse. It still glows green. Does someone live here?",                                        \
      "חממה. היא עוד זוהרת בירוק. מישהו גר כאן?")                                                                      \
    X(L_K_HEADFRAME, "The old shaft. Its wheel has not turned in years.", "הפיר הישן. הגלגל שלו לא הסתובב כבר שנים.")  \
    X(L_K_MINE, "The ice caves. Cold air comes out of the dark.", "מערות הקרח. אוויר קר יוצא מהחושך.")                 \
    X(L_K_TOTOWN, "Back to the street of the town.", "חזרה לרחוב של העיירה.")                                          \
    X(L_K_TOCAVES, "Back to the three tunnels.", "חזרה לשלוש המנהרות.")                                                \
    X(L_K_OWINDOW, "The empty town, and the giant over it.", "העיירה הריקה, והענק מעליה.")                             \
    X(L_K_STAFF, "The staff of the mine, forty years ago. Grandma is in front, in her pilot jacket!",                  \
      "צוות המכרה, לפני ארבעים שנה. סבתא מקדימה, במעיל הטייסת שלה!")                                                   \
    X(L_K_TERM, "A dead terminal. No power. The whole town is dark.", "מסוף מת. אין חשמל. כל העיירה חשוכה.")           \
    X(L_K_TERM2, "The terminal is on. The search files!", "המסוף דולק. תיקי החיפוש!")                                  \
    X(L_K_TERM3, "The search file of the ALBATROSS. I read it twice.", "תיק החיפוש של האלבטרוס. קראתי אותו פעמיים.")   \
    X(L_K_CABINET, "Forms. Thousands of forms. OREN would love this place.",                                           \
      "טפסים. אלפי טפסים. אורן היה אוהב את המקום הזה.")                                                                \
    X(L_K_GEN, "A hand generator for the town. Its handle is gone. The socket looks like my crank!",                   \
      "גנרטור ידני לעיירה. הידית שלו חסרה. החור נראה כמו הידית שלי!")                                                  \
    X(L_K_GEN2, "The generator hums. The town has power.", "הגנרטור מזמזם. בעיירה יש חשמל.")                           \
    X(L_K_GLAMPS, "Grow lamps on their own cells. Pink light for happy plants.",                                       \
      "מנורות גידול עם סוללות משלהן. אור ורוד לצמחים שמחים.")                                                          \
    X(L_K_TORTOISE, "AVSHALOM, a tortoise of sixty. Real tortoises flew around the Moon in 1968.",                     \
      "אבשלום, צב בן שישים. צבים אמיתיים טסו סביב הירח ב-1968.")                                                       \
    X(L_K_SHTILA, "A gardening robot. It talks to the plants, never to people.",                                       \
      "רובוט גינון. הוא מדבר עם הצמחים, אף פעם לא עם אנשים.")                                                          \
    X(L_K_FLOWER, "This flower turns to my lantern! It follows the smallest light.",                                   \
      "הפרח הזה פונה לפנס שלי! הוא הולך אחרי האור הכי קטן.")                                                           \
    X(L_K_FLOWER2, "The big light flower. SHTILA gave me a small one.", "פרח האור הגדול. שתילה נתן לי אחד קטן.")       \
    X(L_K_ICE, "Icicles as long as my arm. They ring when PIP flies near.",                                            \
      "נטיפי קרח ארוכים כמו היד שלי. הם מצלצלים כשפיפ עף לידם.")                                                       \
    X(L_K_DRILL, "An old drill, frozen in the ice. The miners left in a hurry.",                                       \
      "מקדחה ישנה, קפואה בקרח. הכורים עזבו בחיפזון.")                                                                  \
    X(L_K_FORK, "Three dark tunnels. I can get lost in there.", "שלוש מנהרות חשוכות. אני יכולה ללכת שם לאיבוד.")       \
    X(L_K_FORK2, "Three tunnels. The flower leans to one of them.", "שלוש מנהרות. הפרח נוטה לאחת מהן.")                \
    X(L_K_FORK3, "The right tunnel. The flower knew the way.", "המנהרה הימנית. הפרח ידע את הדרך.")                     \
    X(L_K_LAKE, "A frozen lake. The chart shines in it, upside down.", "אגם קפוא. המפה זוהרת בו, הפוכה.")              \
    X(L_K_CHART2, "The orbit of the ALBATROSS. Near SELA once in forty years: tomorrow night.",                        \
      "המסלול של האלבטרוס. ליד סלע פעם בארבעים שנה: מחר בלילה.")                                                       \
    X(L_K_SWINDOW, "The ring, close. And far away, a small light. Our lamp!",                                          \
      "הטבעת, מקרוב. ורחוק, אור קטן. המנורה שלנו!")                                                                    \
    X(L_K_SHIPLOG, "A log recorder, like Grandpa's. A red light: a message waits.",                                    \
      "מקליט יומן, כמו של סבא. נורה אדומה: הודעה מחכה.")                                                               \
    X(L_K_SHIPLOG2, "MIRA's log. She waited for him too.", "היומן של מירה. גם היא חיכתה לו.")                          \
    X(L_K_POD2, "Grandma sleeps in the cold. Her heart beats once in four seconds.",                                   \
      "סבתא ישנה בקור. הלב שלה פועם פעם בארבע שניות.")                                                                 \
    X(L_K_CONSOLE, "The flight console. Dark, but it still has power.", "לוח הטיסה. חשוך, אבל עוד יש בו חשמל.")        \
    X(L_K_CONSOLE2, "AUTOPILOT READY. A GUIDE LIGHT IS NEEDED.", "טייס אוטומטי מוכן. נדרש אור מנחה.")                  \
    X(L_K_BEACON, "The beacon of the ship. Grandma answered Grandpa with it.",                                         \
      "המשואה של הספינה. איתה סבתא ענתה לסבא.")                                                                        \
    X(L_K_BEACON2, "The beacon flashes our code. Two flashes, then dark.",                                             \
      "המשואה מהבהבת את הקוד שלנו. שני הבזקים, ואז חושך.")                                                             \
    X(L_SHIP_TAKE, "PIP has no hands. Only a big eye and a lot of courage.",                                           \
      "לפיפ אין ידיים. רק עין גדולה והרבה אומץ.")                                                                      \
    X(L_G7, "Ask OREN at the dock about the light that answered.", "לשאול את אורן במזח על האור שענה.")                 \
    X(L_G8, "Take the rail cart to the old mine town.", "לנסוע בקרונית לעיירת המכרה הישנה.")                           \
    X(L_G9, "Find the search files in the company office.", "למצוא את תיקי החיפוש במשרד החברה.")                       \
    X(L_G9B, "The town has power. Read the search files.", "בעיירה יש חשמל. לקרוא את תיקי החיפוש.")                    \
    X(L_G10, "Find the orbit chart in the ice caves.", "למצוא את מפת המסלול במערות הקרח.")                             \
    X(L_G11, "Find something that can see light in the dark.", "למצוא משהו שרואה אור בחושך.")                          \
    X(L_G12, "Read the orbit chart on the ice wall.", "לקרוא את מפת המסלול על קיר הקרח.")                              \
    X(L_G13, "PIP can fly to the ring, but he needs a strong cell. Ask OREN.",                                         \
      "פיפ יכול לעוף לטבעת, אבל הוא צריך סוללה חזקה. לשאול את אורן.")                                                  \
    X(L_G14, "Give the ship cell to PIP.", "לתת לפיפ את סוללת הספינה.")                                                \
    X(L_G15, "Send PIP into the ring, from the lamp room.", "לשלוח את פיפ לטבעת, מחדר המנורה.")                        \
    X(L_G16, "Fly PIP through the ring to the ALBATROSS.", "להטיס את פיפ דרך הטבעת אל האלבטרוס.")                      \
    X(L_G17, "Look around the ship. How can it come home?", "להסתכל מסביב בספינה. איך היא יכולה לחזור הביתה?")         \
    X(L_G18, "Turn on the beacon of the ship.", "להדליק את המשואה של הספינה.")                                         \
    X(L_G19, "Answer with the light code, and guide the ship home.", "לענות בקוד האור, ולהנחות את הספינה הביתה.")      \
    X(L_G20, "Dawn. The ALBATROSS lands at the dock.", "שחר. האלבטרוס נוחתת במזח.")                                    \
    X(L_G21, "The end. Thank you for playing.", "הסוף. תודה ששיחקת.")                                                  \
    X(L_HT2_OREN, "OREN knows the company records. He is at the dock.", "אורן מכיר את רשומות החברה. הוא במזח.")        \
    X(L_HT2_CART, "The rail cart is on the rim. OREN's key opens it.",                                                 \
      "הקרונית על שפת המכתש. המפתח של אורן פותח אותה.")                                                                \
    X(L_HT2_POWER, "The generator in the office has no handle. My crank can turn it!",                                 \
      "לגנרטור במשרד אין ידית. הידית שלי יכולה לסובב אותו!")                                                           \
    X(L_HT2_POWER0, "The town needs power. The generator is in the office.", "העיירה צריכה חשמל. הגנרטור במשרד.")      \
    X(L_HT2_FILES, "The terminal in the office has power now.", "למסוף במשרד יש עכשיו חשמל.")                          \
    X(L_HT2_CAVES, "The ice caves are at the end of the street.", "מערות הקרח בסוף הרחוב.")                            \
    X(L_HT2_FLOWER, "The flower in the greenhouse follows light. Maybe PIP can ask SHTILA.",                           \
      "הפרח בחממה הולך אחרי האור. אולי פיפ יכול לבקש משתילה.")                                                         \
    X(L_HT2_FORK, "Use the light flower at the three tunnels.", "להשתמש בפרח האור ליד שלוש המנהרות.")                  \
    X(L_HT2_CHART, "The chart is on the ice wall of the deep hall.", "המפה על קיר הקרח באולם העמוק.")                  \
    X(L_HT3_OREN, "The ship cells are in OREN's crates, at the dock.", "סוללות הספינה בארגזים של אורן, במזח.")         \
    X(L_HT3_CELL, "Give PIP the ship cell. He will love it.", "לתת לפיפ את סוללת הספינה. הוא יאהב את זה.")             \
    X(L_HT3_SEND, "From the lamp room PIP sees the whole ring. Talk to him there.",                                    \
      "מחדר המנורה פיפ רואה את כל הטבעת. לדבר איתו שם.")                                                               \
    X(L_HT3_POD, "Look around the ship, PIP. Slowly.", "תסתכל מסביב בספינה, פיפ. לאט.")                                \
    X(L_HT3_CONSOLE, "The console. Can the ship fly by itself?", "לוח הבקרה. האם הספינה יכולה לטוס לבד?")              \
    X(L_HT3_BEACON, "The beacon! Show the lighthouse where you are.", "המשואה! תראה למגדלור איפה אתה.")                \
    X(L_HT3_CODE, "Answer the ship with our code, on the motor.", "לענות לספינה בקוד שלנו, במנוע.")                    \
    X(L_HT3_DAWN, "Dawn is coming.", "השחר מגיע.")                                                                     \
    X(L_O2_1, "OREN, last night a light answered us. Two flashes, then dark.",                                         \
      "אורן, אתמול בלילה אור ענה לנו. שני הבזקים, ואז חושך.")                                                          \
    X(L_O2_2, "That is not possible. Only two lights ever used that code.",                                            \
      "זה לא אפשרי. רק שני אורות השתמשו אי פעם בקוד הזה.")                                                             \
    X(L_O2_3, "This lighthouse... and the ALBATROSS.", "המגדלור הזה... והאלבטרוס.")                                    \
    X(L_O2_4, "Grandma's ship? It is still out there?", "הספינה של סבתא? היא עוד שם בחוץ?")                            \
    X(L_O2_5, "If it is, the answer is in the search files. In the old mine town.",                                    \
      "אם כן, התשובה בתיקי החיפוש. בעיירת המכרה הישנה.")                                                               \
    X(L_O2_6, "Here. The key of the rail cart.", "הנה. המפתח של הקרונית.")                                             \
    X(L_O2_7, "And come back before the last ship. I have a list.", "ותחזרי לפני הספינה האחרונה. יש לי רשימה.")        \
    X(L_O2_8, "The cart, NOGA. The files are in the company office.", "הקרונית, נוגה. התיקים במשרד החברה.")            \
    X(L_O3_1, "Keeper. The last ship lands at dawn. Your name is on my list.",                                         \
      "שומרת. הספינה האחרונה נוחתת עם שחר. השם שלך ברשימה שלי.")                                                       \
    X(L_O3_2, "OREN, the ALBATROSS comes near tonight. Grandma may still be inside.",                                  \
      "אורן, האלבטרוס מתקרבת הלילה. סבתא אולי עוד בפנים.")                                                             \
    X(L_O3_3, "Forty years... Your grandfather never stopped.", "ארבעים שנה... סבא שלך אף פעם לא הפסיק.")              \
    X(L_O3_4, "PIP can fly to her. But he needs a ship cell.", "פיפ יכול לעוף אליה. אבל הוא צריך סוללת ספינה.")        \
    X(L_O3_5, "Company property.", "רכוש החברה.")                                                                      \
    X(L_O3_6, "...The company leaves tomorrow. Take one. I did not see anything.",                                     \
      "...החברה עוזבת מחר. קחי אחת. אני לא ראיתי כלום.")                                                               \
    X(L_O3_7, "Go. I count to a hundred. Then I count again.", "לכי. אני סופר עד מאה. ואז סופר שוב.")                  \
    X(L_SH1, "Drink, little ones. Grow, little ones. Bzz.", "תשתו, קטנים. תגדלו, קטנים. בזז.")                         \
    X(L_SH2, "Hello? ...It talks only to the plants.", "שלום? ...הוא מדבר רק עם הצמחים.")                              \
    X(L_SH3, "PIP talks in notes. Maybe robots hear robots.", "פיפ מדבר בצלילים. אולי רובוטים שומעים רובוטים.")        \
    X(L_SH3B, "What a strange, happy place.", "איזה מקום מוזר ושמח.")                                                  \
    X(L_SH_NO, "Bzz! The plants stay. The plants are happy.", "בזז! הצמחים נשארים. הצמחים שמחים.")                     \
    X(L_SH_NO2, "It will not let me take the flower.", "הוא לא נותן לי לקחת את הפרח.")                                 \
    X(L_SH_GOOD, "Bzz. Be good to it, keeper.", "בזז. תהיי טובה אליו, שומרת.")                                         \
    X(L_PS1, "PIP, can you talk to SHTILA? Robot to robot?", "פיפ, אתה יכול לדבר עם שתילה? רובוט לרובוט?")             \
    X(L_PS2, "♪ bee-boo · boo-bee · beee? ♪", "♪ בי-בו · בו-בי · ביייי? ♪")                                            \
    X(L_PS3, "♪ bzz-bee ♪ A light for the dark? For the keeper?", "♪ בזז-בי ♪ אור בשביל החושך? בשביל השומרת?")         \
    X(L_PS4, "Take a small one. It always finds the light.", "קחי אחד קטן. הוא תמיד מוצא את האור.")                    \
    X(L_PS5, "Thank you, SHTILA! Thank you, PIP!", "תודה, שתילה! תודה, פיפ!")                                          \
    X(L_TORT1, "Hello, AVSHALOM. ...He blinks. Very, very slowly.", "שלום, אבשלום. ...הוא ממצמץ. מאוד, מאוד לאט.")     \
    X(L_TORT2, "He is sixty years old. He goes where he wants.", "הוא בן שישים. הוא הולך לאן שהוא רוצה.")              \
    X(L_F1, "SEARCH FILE: ALBATROSS. PILOT: MIRA. LOST IN THE RING, 40 YEARS AGO.",                                    \
      "תיק חיפוש: אלבטרוס. טייסת: מירה. אבדה בטבעת, לפני 40 שנה.")                                                     \
    X(L_F2, "LAST SIGNAL: NEAR THE BIG ROCKS. POWER LOW.", "אות אחרון: ליד הסלעים הגדולים. חשמל נמוך.")                \
    X(L_F3, "THE SEARCH STOPPED AFTER 30 DAYS.", "החיפוש הופסק אחרי 30 יום.")                                          \
    X(L_F4, "Thirty days. And Grandpa kept the light on for forty years.",                                             \
      "שלושים יום. וסבא השאיר את האור דולק ארבעים שנה.")                                                               \
    X(L_F5, "NOTE: ORBIT STUDY OF THE RING. THE CHART IS IN THE ICE CAVES.",                                           \
      "הערה: מחקר מסלולים בטבעת. המפה במערות הקרח.")                                                                   \
    X(L_F6, "An orbit study? Then the ship can come back. When?", "מחקר מסלולים? אז הספינה יכולה לחזור. מתי?")         \
    X(L_C1, "The orbit of the ALBATROSS. A long, long ellipse around the giant.",                                      \
      "המסלול של האלבטרוס. אליפסה ארוכה, ארוכה סביב הענק.")                                                            \
    X(L_C2, "It comes near SELA only once in forty years...", "היא מתקרבת לסלע רק פעם בארבעים שנה...")                 \
    X(L_C3, "And the next time is... tomorrow night!", "והפעם הבאה היא... מחר בלילה!")                                 \
    X(L_C4, "♪ !! ♪", "♪ !! ♪")                                                                                        \
    X(L_C5, "Tomorrow the last ship leaves too. We must bring her home first.",                                        \
      "מחר גם הספינה האחרונה עוזבת. אנחנו חייבים להביא אותה הביתה קודם.")                                              \
    X(L_FORK2, "I need something that sees light in the dark.", "אני צריכה משהו שרואה אור בחושך.")                     \
    X(L_TUNNELS, "WHICH TUNNEL?", "איזו מנהרה?")                                                                       \
    X(L_TUN_OK, "This way. The flower is sure.", "לכאן. הפרח בטוח.")                                                   \
    X(L_TUN_BAD, "A dead end...", "מבוי סתום...")                                                                      \
    X(L_TUN_BAD2, "Back to the fork. The flower leans another way.", "חזרה לפיצול. הפרח נוטה לכיוון אחר.")             \
    X(L_RIDE0, "Hold on, PIP. Next stop: the old mine.", "תחזיק חזק, פיפ. התחנה הבאה: המכרה הישן.")                    \
    X(L_RIDE1, "Here we go!", "יוצאים!")                                                                               \
    X(L_RIDE2, "♪ wheee-boo! ♪", "♪ ויייי-בו! ♪")                                                                      \
    X(L_RIDE3, "The mine town. Nobody has been here in years.", "עיירת המכרה. אף אחד לא היה כאן כבר שנים.")            \
    X(L_GEN_GO, "My crank fits! Now, turn!", "הידית שלי מתאימה! עכשיו, לסובב!")                                        \
    X(L_GEN_OK, "Power! The whole town wakes up.", "חשמל! כל העיירה מתעוררת.")                                         \
    X(L_N2_1, "The second night. The lamp turns, and the ring is quiet.", "הלילה השני. המנורה מסתובבת, והטבעת שקטה.")  \
    X(L_N2_2, "But who answered us last night? That was our own code.",                                                \
      "אבל מי ענה לנו אתמול בלילה? זה היה הקוד שלנו.")                                                                 \
    X(L_N2_3, "OREN knows all the company records. Let's ask him.", "אורן מכיר את כל רשומות החברה. בוא נשאל אותו.")    \
    X(L_N3_1, "The third night. The last ship lands at dawn.", "הלילה השלישי. הספינה האחרונה נוחתת עם שחר.")           \
    X(L_N3_2, "And tonight the ALBATROSS comes near. Somewhere in the ring.", "והלילה האלבטרוס מתקרבת. איפשהו בטבעת.") \
    X(L_N3_3, "Our lamp cannot find a dark ship. But PIP can fly...",                                                  \
      "המנורה שלנו לא יכולה למצוא ספינה חשוכה. אבל פיפ יכול לעוף...")                                                  \
    X(L_N3_4, "PIP needs a much bigger cell for the ring. OREN has ship cells.",                                       \
      "פיפ צריך סוללה גדולה הרבה יותר בשביל הטבעת. לאורן יש סוללות ספינה.")                                            \
    X(L_CELL1, "Here, PIP. A ship cell. All for you.", "הנה, פיפ. סוללת ספינה. כולה שלך.")                             \
    X(L_CELL2, "♪ BEE-BOO-BEE-BOO! ♪", "♪ בי-בו-בי-בו! ♪")                                                             \
    X(L_CELL3, "You shine like a small sun!", "אתה זוהר כמו שמש קטנה!")                                                \
    X(L_SEND1, "Fly, PIP. Find the ALBATROSS. Find Grandma.", "תעוף, פיפ. תמצא את האלבטרוס. תמצא את סבתא.")            \
    X(L_SEND2, "♪ bee-BOO! ♪", "♪ בי-בו! ♪")                                                                           \
    X(L_SEND3, "Keep away from the big rocks!", "תתרחק מהסלעים הגדולים!")                                              \
    X(L_FLY_HELP, "Your finger shows PIP where to fly", "האצבע שלך מראה לפיפ לאן לעוף")                                \
    X(L_FLY_END, "There! A dark ship in the ring!", "שם! ספינה חשוכה בטבעת!")                                          \
    X(L_SHIP1, "You found it, PIP! The ALBATROSS!", "מצאת אותה, פיפ! האלבטרוס!")                                       \
    X(L_SHIP2, "I see through your eye. Look around, slowly.", "אני רואה דרך העין שלך. תסתכל מסביב, לאט.")             \
    X(L_POD1, "PIP... someone is in there.", "פיפ... מישהו נמצא שם.")                                                  \
    X(L_POD2, "A woman, asleep in the cold. The name on the pod: MIRA.", "אישה, ישנה בקור. השם על התא: מירה.")         \
    X(L_POD3, "Grandma! She is alive!", "סבתא! היא בחיים!")                                                            \
    X(L_POD4, "♪ !!! ♪", "♪ !!! ♪")                                                                                    \
    X(L_ML1, "Day thirty. The power is low. I go into cold sleep.", "יום שלושים. החשמל נמוך. אני נכנסת לשינה קרה.")    \
    X(L_ML2, "The autopilot can bring me home, but only to a guide light.",                                            \
      "הטייס האוטומטי יכול להביא אותי הביתה, אבל רק אל אור מנחה.")                                                     \
    X(L_ML3, "AVRAM... if you see my light, keep yours on.", "אברם... אם אתה רואה את האור שלי, תשאיר את שלך דולק.")    \
    X(L_ML4, "He did, Grandma. Every night.", "הוא השאיר, סבתא. כל לילה.")                                             \
    X(L_AU1, "AUTOPILOT: THE PILOT SLEEPS. HOME COURSE IS READY.", "טייס אוטומטי: הטייסת ישנה. מסלול הביתה מוכן.")     \
    X(L_AU2, "A GUIDE LIGHT FROM THE GROUND IS NEEDED.", "נדרש אור מנחה מהקרקע.")                                      \
    X(L_AU3, "Our lamp! But first the lighthouse must know where you are.",                                            \
      "המנורה שלנו! אבל קודם המגדלור צריך לדעת איפה אתם.")                                                             \
    X(L_BC0, "Wait, PIP. First the console. Can the ship fly home?",                                                   \
      "רגע, פיפ. קודם לוח הבקרה. האם הספינה יכולה לטוס הביתה?")                                                        \
    X(L_BC1, "♪ bee · bee · ... ♪", "♪ בי · בי · ... ♪")                                                               \
    X(L_BC2, "Two flashes, then dark... I see you! I see the ship!",                                                   \
      "שני הבזקים, ואז חושך... אני רואה אותך! אני רואה את הספינה!")                                                    \
    X(L_BC3, "Hold on, PIP. Now the lighthouse answers.", "תחזיק מעמד, פיפ. עכשיו המגדלור עונה.")                      \
    X(L_BC4, "The light code. Our song, for Grandma.", "קוד האור. השיר שלנו, בשביל סבתא.")                             \
    X(L_CODE_BAD3, "No. She knows only our song.", "לא. היא מכירה רק את השיר שלנו.")                                   \
    X(L_G3_1, "Two flashes, then dark. Come home, Grandma.", "שני הבזקים, ואז חושך. בואי הביתה, סבתא.")                \
    X(L_G3_2, "The autopilot follows our beam. I must keep it on the ship!",                                           \
      "הטייס האוטומטי הולך אחרי האלומה שלנו. אני חייבת להשאיר אותה על הספינה!")                                        \
    X(L_GUIDE_HELP, "Point the beam at the ship", "לכוון את האלומה אל הספינה")                                         \
    X(L_GD1, "Past the big rocks... good!", "ליד הסלעים הגדולים... טוב!")                                              \
    X(L_GD2, "♪ bee-boo! ♪", "♪ בי-בו! ♪")                                                                             \
    X(L_GD3, "Almost home, Grandma. Almost home.", "כמעט בבית, סבתא. כמעט בבית.")                                      \
    X(L_D1, "She is home.", "היא בבית.")                                                                               \
    X(L_D2, "AVRAM? ...No. But you have his eyes.", "אברם? ...לא. אבל יש לך את העיניים שלו.")                          \
    X(L_D3, "I am NOGA. AVRAM's granddaughter.", "אני נוגה. הנכדה של אברם.")                                           \
    X(L_D4, "His granddaughter... How long did I sleep?", "הנכדה שלו... כמה זמן ישנתי?")                               \
    X(L_D5, "Forty years. Grandpa kept the light on, every night.", "ארבעים שנה. סבא השאיר את האור דולק, כל לילה.")    \
    X(L_D6, "♪ ...click ♪", "♪ ...קליק ♪")                                                                             \
    X(L_D7, "Oh, AVRAM.", "אוי, אברם.")                                                                                \
    X(L_D8, "The last ship lands now. My list has two more names.",                                                    \
      "הספינה האחרונה נוחתת עכשיו. ברשימה שלי יש עוד שני שמות.")                                                       \
    X(L_D9, "Two names, and a robot.", "שני שמות, ורובוט.")                                                            \
    X(L_D10, "Are you coming, keeper?", "את באה, שומרת?")                                                              \
    X(L_CHOICE, "THE LAST SHIP", "הספינה האחרונה")                                                                     \
    X(L_STAY, "STAY", "להישאר")                                                                                        \
    X(L_STAY2, "Keep the light, with MIRA", "לשמור על האור, עם מירה")                                                  \
    X(L_LEAVE, "LEAVE", "לעזוב")                                                                                       \
    X(L_LEAVE2, "Go with MIRA on the last ship", "לנסוע עם מירה בספינה האחרונה")                                       \
    X(L_E1, "No, OREN. Somebody must keep the light.", "לא, אורן. מישהו חייב לשמור על האור.")                          \
    X(L_E2, "Two somebodies.", "שתיים, ליתר דיוק.")                                                                    \
    X(L_E3, "Two keepers, one lamp. I will need a new form for that.",                                                 \
      "שתי שומרות, מנורה אחת. אני אצטרך טופס חדש בשביל זה.")                                                           \
    X(L_E4, "Goodbye, keepers. Keep it lit.", "שלום, שומרות. תשמרו על האור.")                                          \
    X(L_E5, "Two flashes, then dark.", "שני הבזקים, ואז חושך.")                                                        \
    X(L_E6, "Our song, AVRAM.", "השיר שלנו, אברם.")                                                                    \
    X(L_E7, "Yes. Grandpa waited forty years. Now we live.", "כן. סבא חיכה ארבעים שנה. עכשיו אנחנו חיים.")             \
    X(L_E8, "And the lamp?", "והמנורה?")                                                                               \
    X(L_E9, "It turns by itself now. It will light the way for every ship.",                                           \
      "היא מסתובבת לבד עכשיו. היא תאיר את הדרך לכל ספינה.")                                                            \
    X(L_E10, "Board, board! I hate to be late.", "לעלות, לעלות! אני שונא לאחר.")                                       \
    X(L_CR0, "THE END", "הסוף")                                                                                        \
    X(L_CR1, "THE KEEPER OF SELA", "שומרת המגדלור")                                                                    \
    X(L_CR2, "NOGA · PIP · MIRA · OREN · AVRAM", "נוגה · פיפ · מירה · אורן · אברם")                                    \
    X(L_CR3, "SHTILA and AVSHALOM", "שתילה ואבשלום")                                                                   \
    X(L_CR4, "Music: themes by Omer", "מוזיקה: נושאים מאת עומר")                                                       \
    X(L_CR5, "Story, art and code: Claude", "סיפור, אמנות וקוד: קלוד")                                                 \
    X(L_CR6, "For every keeper who waits for a light.", "לכל שומר שמחכה לאור.")
