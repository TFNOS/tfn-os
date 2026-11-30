#pragma once
#include "midi_bg/midi_bg.h"
// RIM RUNNER: the music (rr_music.c, made by apps/rim_runner/tools/rr_music.py; do not edit).
// Start: midi_bg_init(RR_TRACKS, RR_TRACK_COUNT, RR_MUSIC_VOICES), then midi_bg_start(); midi_bg_service() in
// each frame; midi_bg_end() before the app goes. A loop: midi_bg_play_track(RRM_*, 0, true). A jingle
// (RRM_CLEAR, RRM_FAIL): midi_bg_play_track(RRM_*, 0, false), then midi_bg_stop() after RR_*_MS.
enum { RRM_TITLE, RRM_W0, RRM_W1, RRM_W2, RRM_W3, RRM_W4, RRM_CLEAR, RRM_FAIL, RRM_COUNT };
#define RR_MUSIC_VOICES 14
#define RR_CLEAR_MS 3636
#define RR_FAIL_MS 5000
extern const bg_track_t RR_TRACKS[];
extern const int RR_TRACK_COUNT;
