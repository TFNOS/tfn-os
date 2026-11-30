# The tools of RIM RUNNER

Each tool makes one data file of the app again. Run them from any folder; they write into `apps/rim_runner/`.

1. `python -I mk_sfx.py <the folder of the effect library>`: the CC0 effects (`sfx/*.mp3`, `sfx/SOURCES.md`,
   `rr_sfx.c`, `rr_sfx.h`; ffmpeg, numpy).
2. `python rr_music.py`: the music (`rr_music.c`, `rr_music.h`, and `out/*.mid` for a listen, not in git; mido).
   The master level of each track is the table `LEVELS` (check the sound in the simulator after a change).

Then format nothing: these files are in `.clang-format-ignore` (made files). The levels are a table in C
(`rr_levels.inc`): no tool.
