# The sound effects of WINE HELPER

All of them have the CC0 licence (public domain). `apps/wine/tools/mk_sfx.py` cuts each one from its
pack (the silence at the start, a maximum length with a fade, a peak of 0.7 of the full scale or less) and
writes mono MP3 files (24000 Hz, 48 kbps). `wn_sfx.c` has them as C data, so a board with no SD card plays
them too (`libs/tfsfx/mk_sfx_c.py apps/wine/sfx apps/wine/wn_sfx WN <names>`).

| File | What | Pack (file) | Page |
|---|---|---|---|
| tap.mp3 | a tap on a card or a key | Kenney Interface Sounds (click_002.ogg) | https://kenney.nl/assets/interface-sounds |
| next.mp3 | the next question | Kenney Interface Sounds (glass_002.ogg) | https://kenney.nl/assets/interface-sounds |
| result.mp3 | the glasses touch: the result | Kenney Impact Sounds (impactGlass_light_000.ogg) | https://kenney.nl/assets/impact-sounds |
| back.mp3 | back | Kenney Interface Sounds (back_002.ogg) | https://kenney.nl/assets/interface-sounds |
