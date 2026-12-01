#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "tfn/export.h"

// STUDIO engine: a song of 8 patterns, 6 tracks, up to 32 steps (16th notes).
// It runs in the audio task (tick callback) with sample-exact timing.
//
// All tracks keep their notes the same way: for each step, a bit mask "on"
// (a note starts on this row) and a bit mask "tie" (synth and chords: the note
// of this row continues from the step before; drums: an accent).
// The rows mean:
//   TT_DRUMS   row = drum (DK_* of drumkit.h, 12 rows)
//   TT_SYNTH   row = scale degree from the track octave (0 = the key note, 32 rows)
//   TT_CHORDS  row = chord of the key (I ii iii IV V vi bVII iv, 8 rows)
//   TT_VOICE   row = sample slot A..D, then A..D at the "alt" pitch (8 rows)

#define ST_TRACKS     6
#define ST_PATTERNS   8
#define ST_STEPS      32
#define ST_CHAIN      16
#define ST_SLOTS      4
#define ST_SAMPLE_SEC 3
#define ST_FILES      4  // song files on the flash

enum {
    TT_DRUMS,
    TT_SYNTH,
    TT_CHORDS,
    TT_VOICE
};
enum {
    SC_MAJOR,
    SC_MINOR,
    SC_DORIAN,
    SC_PENTA,
    SC_BLUES,
    SC_HARMONIC,
    SC_CHROMATIC,
    SC_COUNT
};

typedef struct {
    uint32_t on[ST_STEPS];
    uint32_t tie[ST_STEPS];
} st_pattern_t;

typedef struct {
    uint8_t type;   // TT_*
    uint8_t instr;  // synth and chords: instrument; drums: kit
    int8_t octave;  // synth and chords: octave of row 0 (1..6)
    uint8_t vol;    // 0..100
    uint8_t tone;   // 0..100: filter (dark .. bright)
    uint8_t gate;   // 10..100: length of a one-step note, percent of the step
    int8_t tune;    // drums: semitones; voice: pitch of the alt rows
    uint8_t color;  // chords: 0 triad, 1 seventh, 2 sus4, 3 ninth
    bool mute, solo;
} st_track_t;

typedef struct {
    uint32_t magic;
    uint16_t version, size;
    st_track_t track[ST_TRACKS];
    st_pattern_t pat[ST_PATTERNS][ST_TRACKS];
    int8_t chain[ST_CHAIN];  // pattern of each song part, -1 = the end
    uint8_t bpm;             // 50..200
    uint8_t swing;           // 50..75 (percent, 50 = straight)
    uint8_t key;             // 0..11
    uint8_t scale;           // SC_*
    uint8_t len;             // steps in a pattern: 16 or 32
    uint8_t song_mode;       // 0 = loop the edited pattern, 1 = play the chain
    uint8_t master;          // 0..100
    uint8_t flags;           // ST_F_* (this byte was "reserved", 0 in older files)
} st_song_t;

#define ST_F_MIDI 0x01  // the song came from a MIDI file: the tracks are parts of the file

typedef struct {
    int16_t *data;  // PSRAM, ST_SAMPLE_SEC seconds
    uint32_t len;   // samples in use (0 = empty)
    bool dirty;     // changed since the last save
} st_sample_t;

// The app writes: playing, edit (the pattern to loop in pattern mode).
// The engine writes the rest.
typedef struct {
    volatile bool playing;
    volatile int8_t edit;
    volatile int8_t step;                 // step that plays now, -1 = stopped
    volatile int8_t pattern;              // pattern that plays now
    volatile int8_t part;                 // song mode: position in the chain
    volatile uint32_t hits[ST_TRACKS];    // +1 for each note of a track (meters)
    volatile uint8_t row_hit[ST_TRACKS];  // last row that played
} st_transport_t;

extern st_song_t *g_song;
extern st_sample_t g_samples[ST_SLOTS];
extern st_transport_t g_st;

typedef struct {
    const char *name;
    uint8_t cat;  // 0 lead, 1 keys, 2 pad, 3 bass
} st_instr_info_t;
#define ST_INSTRS 16
extern const st_instr_info_t ST_INSTR[ST_INSTRS];
extern const char *const ST_SCALE_NAMES[SC_COUNT];
extern const char *const ST_CHORD_COLORS[4];
extern const char *const ST_TRACK_TYPES[4];

// Allocate the song and the sample memory; load the last song (or the demo).
void studio_init(void);
// Connect to / disconnect from the audio task.
void studio_start(void);
void studio_stop(void);

// Rows of a track (see above), and the name of a row ("C4", "KICK", "IV", "A").
int studio_rows(int track);
void studio_row_name(int track, int row, char *buf, int len);
// Row that is a "home" row (key note, chord I): drawn a little brighter.
bool studio_row_home(int track, int row);

// Play one row of a track now (from the app task), for feedback while editing.
void studio_preview(int track, int row);

// Song files: /data/songs/song_N.bin (and the samples next to it). N = 1..ST_FILES,
// 0 = the auto-save of the last session.
bool studio_save(int n);
bool studio_load(int n);
bool studio_file_used(int n);
void studio_demo(void);
void studio_clear(void);
// Copy a pattern (all tracks) to another pattern.
void studio_copy_pattern(int from, int to);

// Make a song from a MIDI file (the files of TILES, in /data/midi):
// - the drums (channel 10) go to track 1 (DRUMS), the other channels with the most notes
//   (at most 5, from low to high) go to tracks 2..6 as SYNTH tracks;
// - the notes snap to the 16th-note grid; the scale is CHROMA (each row is a semitone), and
//   each track gets the octave that holds most of its notes (the other notes move by octaves);
// - each pattern is 32 steps (2 bars of 4/4); equal 2-bar parts use the same pattern; the
//   chain holds at most 16 parts (32 bars) and 8 different patterns: a longer file is cut;
// - the tempo is the first tempo of the file (50..200 BPM); GM programs choose the instrument.
// The song before is lost (the caller asks first). info gets one line for the screen.
// The whole file also stays in memory as a stream of notes: in SONG mode the stream plays
// (all the bars, with the instruments, the mixer and the octave of each track), not the
// patterns. An edit of the notes or of the chain, a new song or a load ends the stream
// (studio_stream_drop); the patterns then play. A saved song keeps only the patterns.
bool studio_import_midi(const char *path, char *info, int infolen);
bool studio_stream_on(void);
int studio_stream_bars(void);  // bars of the whole file
int studio_stream_bar(void);   // the bar that plays now (1..), 0 = none
void studio_stream_drop(void);

// Voice samples: record from the mic into a slot, then trim the silence at the start.
bool studio_rec_start(int slot);
void studio_rec_stop(void);
bool studio_recording(void);
int studio_rec_slot(void);  // -1 = no recording
float studio_rec_seconds(void);
// Waveform of a slot: peak 0..1 of part i of n parts.
float studio_sample_peak(int slot, int i, int n);

// Export: record the pattern loop (song_mode 0) or the whole chain (song_mode 1),
// from its first step. The app must start the playback.
uint32_t studio_export_samples(void);
void studio_export(int16_t *buf, uint32_t n, midi_t *midi);
void studio_export_cancel(void);
enum {
    SEXP_OFF,
    SEXP_WAIT,
    SEXP_REC,
    SEXP_DONE
};
int studio_export_state(void);
