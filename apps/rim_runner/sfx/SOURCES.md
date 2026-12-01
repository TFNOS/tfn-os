# The sound effects of RIM RUNNER

All of them have the CC0 licence (public domain). `apps/rim_runner/tools/mk_sfx.py` cuts each one from its
pack (the silence at the start, a maximum length with a fade, a peak of 0.7 of the full scale or less) and
writes mono MP3 files (24000 Hz, 48 kbps). `rr_sfx.c` has them as C data, so a board with no SD card plays
them too (`libs/tfsfx/mk_sfx_c.py apps/rim_runner/sfx apps/rim_runner/rr_sfx RR <names>`).

| File | What | Pack (file) | Page |
|---|---|---|---|
| hop.mp3 | a hop along the rim | Kenney Digital Audio (phaseJump1.ogg) | https://kenney.nl/assets/digital-audio |
| launch.mp3 | the jump across | Kenney Digital Audio (phaserUp6.ogg) | https://kenney.nl/assets/digital-audio |
| land.mp3 | the hero lands | Kenney Impact Sounds (impactGeneric_light_001.ogg) | https://kenney.nl/assets/impact-sounds |
| gem.mp3 | the hero takes a gem | Kenney Interface Sounds (glass_002.ogg) | https://kenney.nl/assets/interface-sounds |
| open.mp3 | the gate opens | Kenney Digital Audio (powerUp7.ogg) | https://kenney.nl/assets/digital-audio |
| hit.mp3 | a spike or a bar hits the hero | Kenney Sci-fi Sounds (impactMetal_002.ogg) | https://kenney.nl/assets/sci-fi-sounds |
| fall.mp3 | the hero falls through a gap | Kenney Digital Audio (phaserDown3.ogg) | https://kenney.nl/assets/digital-audio |
| flip.mp3 | the gravity turns | Kenney Digital Audio (zapThreeToneUp.ogg) | https://kenney.nl/assets/digital-audio |
| win.mp3 | the hero goes through the window into the other wheel | Kenney Sci-fi Sounds (forceField_002.ogg) | https://kenney.nl/assets/sci-fi-sounds |
| charge.mp3 | the hold aims a jump | Kenney Digital Audio (phaserUp2.ogg) | https://kenney.nl/assets/digital-audio |
| click.mp3 | a key of the title | Kenney Interface Sounds (select_002.ogg) | https://kenney.nl/assets/interface-sounds |
| star.mp3 | a star on the clear card | Kenney Digital Audio (pepSound3.ogg) | https://kenney.nl/assets/digital-audio |
