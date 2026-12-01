// SUNSET VIEW: a copy of the music of THE MODEL, a game that is not in this tree (do not edit).
#pragma once
#include "midi_bg/midi_bg.h"
// THE MODEL: the music (tm_music.c, made by apps/the_model/tools/music/tm_music.py; do not edit).
// All the notes come from a hand-made piano file "Several_Things_(Need Handling).mid" (no new notes;
// tools/music/MUSIC.md tells which parts of the file each track has, and each change). One piano part:
// General MIDI program 0 on channel 1 = the E-PIANO of libs/instr. 90 BPM, played free (not on a grid).
// Start: midi_bg_init(TM_TRACKS, TM_TRACK_COUNT, TM_MUSIC_VOICES), then midi_bg_start(). Call
// midi_bg_service() in each frame and midi_bg_end() before the app goes.
// How the game uses each track:
// - TMM_TITLE: the title screen. midi_bg_play_track(TMM_TITLE, 0, true) plays it in a seamless loop from
//   bar 1 (the main theme, C major).
// - TMM_ISLE: the play on the island. midi_bg_play_track(TMM_ISLE, 0, true) plays it in a seamless loop
//   from bar 1 (slow and open, G Dorian, a chord each 2 bars).
// - TMM_ROOM: the workshop room with the model on its table. midi_bg_play_track(TMM_ROOM, 0, true) plays it
//   in a seamless loop from bar 1 (quiet, A minor, a ticking figure).
// - The jingles play once: midi_bg_play_track(TMM_J_*, 0, false). The last notes of a jingle end before
//   TM_J_*_MS (ms after its start). Then the game starts the loop of the place again. The player keeps
//   silence for 400 ms more, then it plays the jingle again: so start the next track at TM_J_*_MS (a few
//   frames late is no problem).
//   - TMM_J_MEMORY: the camera flies from the model to a place on the island (a question: it stops on D).
//   - TMM_J_GATE: the gate of the dam opens and the lake drains (four chords fall to a low D).
//   - TMM_J_FIND: a thing is found (the sketch of the maker): thirds go up to an open chord.
//   - TMM_J_VIEW: from the tower the white shards line up into three signs: one C major chord rises.
//   - TMM_J_OPEN: the chest opens, the end: the cadence of the main theme (F, G, C) to a held C chord.
// - The loop again after a jingle (optional): before the jingle, keep st.beat of midi_bg_state(&st); after
//   it, midi_bg_play_track(TMM_ISLE, tm_music_resume(TMM_ISLE, st.beat), true). The loop then goes on from
//   the start of the phrase where it stopped (a chord change), not from bar 1. (0 in place of the resume
//   beat starts the loop from bar 1: that is correct too.)
// Each 4-bar phrase of each track has a mean voice load of 10.4 or less (the plan of midi_bg.c with 16
// voices). The music drops no note: before almost each note, 14 voices or fewer sound.
// The limiter gives one layer in place of two to 1 of 333 in TMM_TITLE.
// The game keeps the other 16 synth voices for its sound effects.
enum {
    TMM_TITLE,      // THE MODEL (part 19 of the file), 90 BPM, 64 s, a loop
    TMM_ISLE,       // THE ISLAND (parts 3-8 of the file), 90 BPM, 95 s, a loop
    TMM_ROOM,       // THE WORKSHOP (parts 9-11 of the file), 90 BPM, 56 s, a loop
    TMM_J_MEMORY,   // MEMORY (part 0), 90 BPM, 4.0 s, play once
    TMM_J_GATE,     // THE GATE (part 2), 90 BPM, 6.5 s, play once
    TMM_J_FIND,     // A FIND (part 1), 90 BPM, 3.5 s, play once
    TMM_J_VIEW,     // THE VIEW (part 14), 90 BPM, 4.2 s, play once
    TMM_J_OPEN,     // THE CHEST (part 16), 90 BPM, 7.7 s, play once
    TMM_COUNT
};
#define TM_MUSIC_VOICES     16       // the music voices for midi_bg_init
#define TM_PHASE_TITLE      0        // the phases (playlists) of midi_bg_set_phase: TMM_TITLE
#define TM_PHASE_ISLE       1        // TMM_ISLE
#define TM_PHASE_ROOM       2        // TMM_ROOM
#define TM_J_MEMORY_MS      4000     // the time (ms) from the start of each jingle to the next track
#define TM_J_GATE_MS        6500
#define TM_J_FIND_MS        3500
#define TM_J_VIEW_MS        4200
#define TM_J_OPEN_MS        7700
extern const bg_track_t TM_TRACKS[];
extern const int TM_TRACK_COUNT;
// The beat (from the start of the track) where a loop goes on after a jingle: the start of the phrase at
// or before `beat`. A jingle gives 0.
float tm_music_resume(int track, float beat);
