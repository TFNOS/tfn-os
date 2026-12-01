// STUDIO engine: song data, instruments, the step sequencer in the audio task,
// voice samples, song files and the export. The screen part is app_studio.c.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "esp_heap_caps.h"
#include "tfn/audio.h"
#include "drumkit/drumkit.h"
#include "instr/instr.h"
#include "tfn/midifile.h"
#include "tfn/export.h"
#include "tfn/storage.h"
#include "studio.h"

#define MAGIC      0x31555453u  // "STU1"
#define VERSION    1
#define SAMPLE_MAX (ST_SAMPLE_SEC * AUDIO_SAMPLE_RATE)
#define EXPORT_MAX (90 * AUDIO_SAMPLE_RATE)
#define G_TRACK    10  // voice group of track t = G_TRACK + t

st_song_t *g_song;
st_sample_t g_samples[ST_SLOTS];
st_transport_t g_st = {.step = -1};

// ---------------------------------------------------------------- instruments (the sound: instr.c)

const st_instr_info_t ST_INSTR[ST_INSTRS] = {
        {"SAW LEAD", 0}, {"SQUARE", 0}, {"SOFT", 0},    {"CHIP", 0},     {"PLUCK", 1},    {"BELL", 1},
        {"KALIMBA", 1},  {"ORGAN", 1},  {"E-PIANO", 1}, {"STRINGS", 2},  {"WARM PAD", 2}, {"BRASS", 2},
        {"SUB BASS", 3}, {"ACID", 3},   {"FUNK", 3},    {"808 BASS", 3},
};

const char *const ST_SCALE_NAMES[SC_COUNT] = {"MAJOR", "MINOR", "DORIAN", "PENTA", "BLUES", "HARMONIC", "CHROMA"};
const char *const ST_CHORD_COLORS[4] = {"TRIAD", "7TH", "SUS4", "9TH"};
const char *const ST_TRACK_TYPES[4] = {"DRUMS", "SYNTH", "CHORDS", "VOICE"};

static const int8_t SCALES[SC_COUNT][12] = {
        {0, 2, 4, 5, 7, 9, 11, -1},
        {0, 2, 3, 5, 7, 8, 10, -1},
        {0, 2, 3, 5, 7, 9, 10, -1},
        {0, 2, 4, 7, 9, -1},
        {0, 3, 5, 6, 7, 10, -1},
        {0, 2, 3, 5, 7, 8, 11, -1},
        {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11},
};
static const char *const NOTE_NAMES[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};

static int scale_size(int sc)
{
    int n = 0;
    while (n < 12 && SCALES[sc][n] >= 0) {
        n++;
    }
    return n;
}

// the MIDI note of a synth row
static int row_midi(const st_track_t *tr, int row)
{
    int sc = g_song->scale < SC_COUNT ? g_song->scale : 0;
    int n = scale_size(sc);
    return 12 * (tr->octave + 1) + g_song->key + SCALES[sc][row % n] + 12 * (row / n);
}

// Chords: triads (and more) from the thirds of a 7-note scale. Other scales use major.
// Row 7 is chord I one octave up.
static int chord_notes(const st_track_t *tr, int row, int *out)
{
    int sc = g_song->scale;
    if (sc >= SC_COUNT || scale_size(sc) != 7) {
        sc = SC_MAJOR;
    }
    int d = row % 7;
    int base = 12 * (tr->octave + 1) + g_song->key + (row == 7 ? 12 : 0);
    int deg[5], n;
    switch (tr->color) {
    case 1:
        deg[0] = d;
        deg[1] = d + 2;
        deg[2] = d + 4;
        deg[3] = d + 6;
        n = 4;
        break;
    case 2:
        deg[0] = d;
        deg[1] = d + 3;
        deg[2] = d + 4;
        n = 3;
        break;
    case 3:
        deg[0] = d;
        deg[1] = d + 2;
        deg[2] = d + 4;
        deg[3] = d + 8;
        n = 4;
        break;
    default:
        deg[0] = d;
        deg[1] = d + 2;
        deg[2] = d + 4;
        n = 3;
        break;
    }
    for (int i = 0; i < n; i++) {
        out[i] = base + SCALES[sc][deg[i] % 7] + 12 * (deg[i] / 7);
    }
    return n;
}

static void chord_roman(int row, char *buf, int len)
{
    static const char *const UP[7] = {"I", "II", "III", "IV", "V", "VI", "VII"};
    static const char *const LO[7] = {"i", "ii", "iii", "iv", "v", "vi", "vii"};
    int sc = g_song->scale;
    if (sc >= SC_COUNT || scale_size(sc) != 7) {
        sc = SC_MAJOR;
    }
    int d = row % 7;
    int root = SCALES[sc][d];
    int third = SCALES[sc][(d + 2) % 7] + ((d + 2) >= 7 ? 12 : 0) - root;
    int fifth = SCALES[sc][(d + 4) % 7] + ((d + 4) >= 7 ? 12 : 0) - root;
    const char *r = third == 3 ? LO[d] : UP[d];
    snprintf(buf, len, "%s%s%s", r, fifth == 6 ? "o" : "", row == 7 ? "'" : "");
}

int studio_rows(int track)
{
    switch (g_song->track[track].type) {
    case TT_DRUMS:
        return DK_COUNT;
    case TT_SYNTH:
        return 32;
    default:
        return 8;
    }
}

void studio_row_name(int track, int row, char *buf, int len)
{
    const st_track_t *tr = &g_song->track[track];
    switch (tr->type) {
    case TT_DRUMS:
        snprintf(buf, len, "%s", DRUM_NAMES[row % DK_COUNT]);
        break;
    case TT_SYNTH: {
        int m = row_midi(tr, row);
        snprintf(buf, len, "%s%d", NOTE_NAMES[m % 12], m / 12 - 1);
        break;
    }
    case TT_CHORDS:
        chord_roman(row, buf, len);
        break;
    default:
        snprintf(buf, len, "%c%s", 'A' + row % 4, row >= 4 ? "+" : "");
        break;
    }
}

bool studio_row_home(int track, int row)
{
    const st_track_t *tr = &g_song->track[track];
    if (tr->type == TT_SYNTH) {
        return row % scale_size(g_song->scale < SC_COUNT ? g_song->scale : 0) == 0;
    }
    if (tr->type == TT_CHORDS) {
        return row == 0 || row == 7;
    }
    return false;
}

// ---------------------------------------------------------------- the MIDI stream

// one note of a MIDI file: t and dur in 1/48 beat from the start of the song
typedef struct {
    uint32_t t;
    uint16_t dur;
    uint8_t track, note, vel, pad;
} sev_t;

#define SEV_MAX 20000  // the notes that the file reader keeps

static sev_t *s_ev;  // PSRAM, SEV_MAX (made once, never freed)
static volatile int s_nev;
static volatile bool s_stream_ok;   // the audio task may play s_ev
static uint32_t s_ev_len;           // the length of the song in 1/48 beat
static int8_t s_ev_oct[ST_TRACKS];  // the octave of each track at the import
static double s_spos;               // the stream position now (1/48 beat)
static int s_sei;                   // the next event
static int s_bar_units = 192;       // 1/48 beat in one bar

// ---------------------------------------------------------------- sound

static uint32_t s_clock, s_next;
static int s_step = -1, s_pat, s_part;
static bool s_prev_playing;

// export
static volatile int s_exp_state = SEXP_OFF;
static int16_t *s_exp_buf;
static uint32_t s_exp_n, s_exp_t0, s_exp_bpm;
static midi_t *s_exp_midi;

static bool audible(int t)
{
    const st_track_t *tr = &g_song->track[t];
    if (tr->mute) {
        return false;
    }
    for (int i = 0; i < ST_TRACKS; i++) {
        if (g_song->track[i].solo) {
            return tr->solo;
        }
    }
    return true;
}

static int midi_channel(int t)
{
    return g_song->track[t].type == TT_DRUMS ? 9 : (t < 9 ? t : t + 1);
}

static void mlog(int t, int note, uint32_t d, uint32_t dur, int vel)
{
    if (s_exp_state != SEXP_REC || !s_exp_midi) {
        return;
    }
    uint32_t at = s_clock + d - s_exp_t0;
    if (at >= s_exp_n) {
        return;
    }
    uint32_t e = at + dur < s_exp_n ? at + dur : s_exp_n;
    uint32_t k0 = (uint32_t)((uint64_t)at * s_exp_bpm * 96 / (60u * AUDIO_SAMPLE_RATE));
    uint32_t k1 = (uint32_t)((uint64_t)e * s_exp_bpm * 96 / (60u * AUDIO_SAMPLE_RATE));
    midi_note(s_exp_midi, k0, k1, midi_channel(t), note < 0 ? 0 : note > 127 ? 127 : note, vel);
}

static void play_instr(int t, int midi, uint32_t d, uint32_t dur, int max_layers, bool preview)
{
    const st_track_t *tr = &g_song->track[t];
    int vol = tr->vol * g_song->master / 100;
    instr_play(tr->instr % ST_INSTRS, midi, d, dur, vol, tr->tone, max_layers, (uint8_t)(G_TRACK + t), false, !preview,
               NULL);
}

static void play_sample(int t, int row, uint32_t d, uint32_t dur, bool preview)
{
    const st_track_t *tr = &g_song->track[t];
    const st_sample_t *s = &g_samples[row % ST_SLOTS];
    if (!s->data || s->len < 64) {
        return;
    }
    float rate = row >= 4 ? powf(2.0f, tr->tune / 12.0f) : 1.0f;
    uint32_t full = (uint32_t)(s->len / rate);
    audio_voice_t v = {
            .delay = d,
            .dur = dur && dur < full ? dur : full,
            .f0 = 1,
            .f1 = 1,
            .wave = W_SAMPLE,
            .vol = (uint8_t)(tr->vol * g_song->master / 100),
            .attack_ms = 2,
            .shape = AUDIO_SUSTAIN,
            .group = (uint8_t)(G_TRACK + t),
            .sample = s->data,
            .sample_len = s->len,
            .rate = rate,
    };
    if (preview) {
        audio_play(&v);
    } else {
        audio_voice(&v);
    }
}

// steps that the note of this row lasts: the start step, then its tie steps
static int note_steps(const st_pattern_t *p, int step, int row, int len)
{
    uint32_t bit = 1u << row;
    int k = 1;
    while (step + k < len && (p->tie[step + k] & bit) && !(p->on[step + k] & bit)) {
        k++;
    }
    return k;
}

static void play_track(int t, const st_pattern_t *p, int step, uint32_t d, uint32_t step_len)
{
    const st_track_t *tr = &g_song->track[t];
    uint32_t on = p->on[step];
    int len = g_song->len;
    if (tr->type == TT_VOICE) {
        audio_release_group((uint8_t)(G_TRACK + t), 8);  // a new slice cuts the old one
    }
    for (int r = 0; r < 32 && on; r++) {
        uint32_t bit = 1u << r;
        if (!(on & bit)) {
            continue;
        }
        on &= ~bit;
        g_st.hits[t]++;
        g_st.row_hit[t] = (uint8_t)r;
        int k = note_steps(p, step, r, len);
        uint32_t dur = k == 1 ? step_len * tr->gate / 100 : k * step_len - step_len / 8;
        if (dur < AUDIO_SAMPLE_RATE / 100) {
            dur = AUDIO_SAMPLE_RATE / 100;
        }
        switch (tr->type) {
        case TT_DRUMS: {
            if (r >= DK_COUNT) {
                break;
            }
            bool accent = p->tie[step] & bit;
            int vel = (accent ? 127 : 92) * tr->vol / 100 * g_song->master / 100;
            drum_voice(tr->instr % KIT_COUNT, r, vel < 1 ? 1 : vel, tr->tune, d);
            mlog(t, drum_gm_note(r), d, step_len, accent ? 120 : 90);
            break;
        }
        case TT_SYNTH: {
            int m = row_midi(tr, r);
            play_instr(t, m, d, dur, 3, false);
            mlog(t, m, d, dur, 100);
            break;
        }
        case TT_CHORDS: {
            int notes[5];
            int n = chord_notes(tr, r, notes);
            for (int i = 0; i < n; i++) {
                // a little strum, and two layers at most: chords need many voices
                play_instr(t, notes[i], d + i * (AUDIO_SAMPLE_RATE / 400), dur, 2, false);
                mlog(t, notes[i], d, dur, 90);
            }
            break;
        }
        default:
            play_sample(t, r, d, k > 1 ? dur : 0, false);
            mlog(t, 60 + (r % 4) + (r >= 4 ? tr->tune : 0), d, dur, 100);
            break;
        }
    }
}

static int first_part(void)
{
    return g_song->chain[0] >= 0 ? 0 : -1;
}

static int next_part(int part)
{
    int p = part + 1;
    if (p >= ST_CHAIN || g_song->chain[p] < 0) {
        p = 0;
    }
    return p;
}

static void release_all(uint16_t ms)
{
    for (int t = 0; t < ST_TRACKS; t++) {
        audio_release_group((uint8_t)(G_TRACK + t), ms);
    }
}

static void do_step(uint32_t d, uint32_t step_len)
{
    bool playing = g_st.playing;
    if (!playing) {
        if (s_prev_playing) {
            release_all(120);
        }
        s_prev_playing = false;
        g_st.step = -1;
        return;
    }
    int len = g_song->len == 32 ? 32 : 16;
    if (!s_prev_playing) {
        s_step = -1;
        s_part = first_part();
        s_pat = (g_song->song_mode && s_part >= 0) ? g_song->chain[s_part] : g_st.edit;
    }
    s_prev_playing = true;
    s_step++;
    if (s_step >= len) {
        s_step = 0;
        if (g_song->song_mode && s_part >= 0) {
            s_part = next_part(s_part);
            s_pat = g_song->chain[s_part];
        } else {
            s_pat = g_st.edit;  // pattern mode: a new pattern starts at the bar line
        }
    }
    if (s_pat < 0 || s_pat >= ST_PATTERNS) {
        s_pat = 0;
    }
    g_st.step = (int8_t)s_step;
    g_st.pattern = (int8_t)s_pat;
    g_st.part = (int8_t)s_part;

    // export: from the first step of the loop or the song, for one pass
    if (s_exp_state == SEXP_REC && s_clock + d - s_exp_t0 >= s_exp_n) {
        s_exp_state = SEXP_DONE;
    }
    bool top = s_step == 0 && (!g_song->song_mode || s_part <= 0);
    if (s_exp_state == SEXP_WAIT && top) {
        s_exp_t0 = s_clock + d;
        s_exp_bpm = g_song->bpm;
        audio_capture(s_exp_buf, s_exp_n, d);
        s_exp_state = SEXP_REC;
    }

    // swing: the second 16th of each pair comes late
    uint32_t sd = d;
    if (s_step & 1) {
        sd += step_len * (uint32_t)(g_song->swing > 50 ? g_song->swing - 50 : 0) / 50;
    }
    for (int t = 0; t < ST_TRACKS; t++) {
        if (!audible(t)) {
            continue;
        }
        play_track(t, &g_song->pat[s_pat][t], s_step, sd, step_len);
    }
}

static void stream_play(const sev_t *e, uint32_t d, double ups)
{
    int t = e->track < ST_TRACKS ? e->track : 0;
    if (!audible(t)) {
        return;
    }
    const st_track_t *tr = &g_song->track[t];
    g_st.hits[t]++;
    uint32_t dur = (uint32_t)(e->dur / ups);
    if (dur < AUDIO_SAMPLE_RATE / 100) {
        dur = AUDIO_SAMPLE_RATE / 100;
    }
    if (dur > 8 * AUDIO_SAMPLE_RATE) {
        dur = 8 * AUDIO_SAMPLE_RATE;  // a held note: 8 s at most
    }
    if (tr->type == TT_DRUMS) {
        int row = e->note < DK_COUNT ? e->note : 0;
        g_st.row_hit[t] = (uint8_t)row;
        int vel = e->vel * tr->vol / 100 * g_song->master / 100;
        drum_voice(tr->instr % KIT_COUNT, row, vel < 1 ? 1 : vel, tr->tune, d);
        mlog(t, drum_gm_note(row), d, dur, e->vel);
    } else if (tr->type == TT_SYNTH || tr->type == TT_CHORDS) {
        int m = e->note + 12 * (tr->octave - s_ev_oct[t]);
        if (m < 12) {
            m = 12;
        }
        if (m > 120) {
            m = 120;
        }
        int row = m - 12 * (tr->octave + 1);
        g_st.row_hit[t] = (uint8_t)(row < 0 ? 0 : row > 31 ? 31 : row);
        play_instr(t, m, d, dur, 3, false);
        mlog(t, m, d, dur, e->vel);
    }
}

// One audio block of the stream: start the notes of this block with their exact delay.
static void stream_block(void)
{
    uint32_t bpm = g_song->bpm < 50 ? 50 : g_song->bpm > 200 ? 200 : g_song->bpm;
    double ups = 48.0 * bpm / (60.0 * AUDIO_SAMPLE_RATE);  // 1/48 beat for each sample
    if (!s_prev_playing) {
        s_spos = 0;
        s_sei = 0;
    }
    s_prev_playing = true;
    // export: from the start of the song, for one pass
    if (s_exp_state == SEXP_REC && s_clock - s_exp_t0 >= s_exp_n) {
        s_exp_state = SEXP_DONE;
    }
    if (s_exp_state == SEXP_WAIT) {
        release_all(10);
        s_spos = 0;
        s_sei = 0;
        s_exp_t0 = s_clock;
        s_exp_bpm = bpm;
        audio_capture(s_exp_buf, s_exp_n, 0);
        s_exp_state = SEXP_REC;
    }
    double end = s_spos + AUDIO_BLOCK * ups;
    int n = s_nev;
    while (s_sei < n && s_ev[s_sei].t < end) {
        const sev_t *e = &s_ev[s_sei++];
        uint32_t d = e->t > s_spos ? (uint32_t)((e->t - s_spos) / ups) : 0;
        if (d >= AUDIO_BLOCK) {
            d = AUDIO_BLOCK - 1;
        }
        stream_play(e, d, ups);
    }
    s_spos = end;
    if (s_spos >= s_ev_len) {  // the end of the file: from the start again
        s_spos = 0;
        s_sei = 0;
    }
    // the play head for the screen: the step, and the part while the chain has it
    int step = (int)(s_spos / 12.0);
    g_st.step = (int8_t)(step % ST_STEPS);
    int part = step / ST_STEPS;
    if (part < ST_CHAIN && g_song->chain[part] >= 0) {
        g_st.part = (int8_t)part;
        g_st.pattern = g_song->chain[part];
    } else {
        g_st.part = -1;
    }
}

static uint32_t step_samples(void)
{
    uint32_t bpm = g_song->bpm < 50 ? 50 : g_song->bpm > 200 ? 200 : g_song->bpm;
    return AUDIO_SAMPLE_RATE * 60 / (bpm * 4);
}

static void tick(void)
{
    uint32_t step_len = step_samples();
    uint32_t end = s_clock + AUDIO_BLOCK;
    static bool in_stream;
    if (s_stream_ok && g_song->song_mode && g_st.playing) {
        if (!in_stream) {
            // the stream starts (play, or a change from PATTERN mode): from its start
            release_all(30);
            s_spos = 0;
            s_sei = 0;
            in_stream = true;
        }
        stream_block();
        s_next = end;  // the pattern steps go on from here if the stream ends
        s_step = -1;
        s_clock = end;
        return;
    }
    while ((int32_t)(s_next - end) < 0) {
        uint32_t d = (int32_t)(s_next - s_clock) > 0 ? s_next - s_clock : 0;
        do_step(d, step_len);
        s_next += step_len;
    }
    s_clock = end;
    in_stream = false;
}

void studio_start(void)
{
    s_clock = 0;
    s_next = 0;
    s_step = -1;
    s_prev_playing = false;
    g_st.playing = false;
    g_st.step = -1;
    audio_set_tick(tick);
}

static void stop_tick(void)
{
    release_all(150);
    audio_set_tick(NULL);
}

void studio_stop(void)
{
    if (s_exp_state != SEXP_DONE) {
        studio_export_cancel();
    }
    g_st.playing = false;
    audio_set_tick(stop_tick);
}

void studio_preview(int track, int row)
{
    if (track < 0 || track >= ST_TRACKS) {
        return;
    }
    const st_track_t *tr = &g_song->track[track];
    uint32_t dur = AUDIO_SAMPLE_RATE / 4;
    switch (tr->type) {
    case TT_DRUMS:
        drum_play(tr->instr % KIT_COUNT, row % DK_COUNT, 100, tr->tune);
        break;
    case TT_SYNTH:
        play_instr(track, row_midi(tr, row), 0, dur, 3, true);
        break;
    case TT_CHORDS: {
        int notes[5];
        int n = chord_notes(tr, row, notes);
        for (int i = 0; i < n; i++) {
            play_instr(track, notes[i], (uint32_t)i * (AUDIO_SAMPLE_RATE / 400), dur, 2, true);
        }
        break;
    }
    default:
        play_sample(track, row, 0, 0, true);
        break;
    }
}

// ---------------------------------------------------------------- export

uint32_t studio_export_samples(void)
{
    if (s_stream_ok && g_song->song_mode) {
        uint32_t bpm = g_song->bpm < 50 ? 50 : g_song->bpm > 200 ? 200 : g_song->bpm;
        uint64_t n = (uint64_t)s_ev_len * 60u * AUDIO_SAMPLE_RATE / (48u * bpm);
        return n > EXPORT_MAX ? EXPORT_MAX : (uint32_t)n;
    }
    uint32_t parts = 1;
    if (g_song->song_mode && first_part() >= 0) {
        parts = 0;
        while (parts < ST_CHAIN && g_song->chain[parts] >= 0) {
            parts++;
        }
    }
    uint64_t n = (uint64_t)step_samples() * (g_song->len == 32 ? 32 : 16) * parts;
    return n > EXPORT_MAX ? EXPORT_MAX : (uint32_t)n;
}

void studio_export(int16_t *buf, uint32_t n, midi_t *midi)
{
    s_exp_buf = buf;
    s_exp_n = n;
    s_exp_midi = midi;
    if (midi) {
        for (int t = 0; t < ST_TRACKS; t++) {
            const st_track_t *tr = &g_song->track[t];
            if (tr->type == TT_SYNTH || tr->type == TT_CHORDS) {
                midi_program(midi, midi_channel(t), instr_gm(tr->instr % ST_INSTRS));
            } else if (tr->type == TT_VOICE) {
                midi_program(midi, midi_channel(t), 53);  // voice oohs
            }
        }
    }
    s_exp_state = SEXP_WAIT;
}

void studio_export_cancel(void)
{
    s_exp_state = SEXP_OFF;
    audio_capture_stop();
}

int studio_export_state(void)
{
    return s_exp_state;
}

// ---------------------------------------------------------------- voice samples

static int s_rec_slot = -1;

bool studio_rec_start(int slot)
{
    if (slot < 0 || slot >= ST_SLOTS || !g_samples[slot].data) {
        return false;
    }
    if (!audio_mic_start()) {
        return false;
    }
    s_rec_slot = slot;
    audio_mic_record(g_samples[slot].data, SAMPLE_MAX);
    return true;
}

bool studio_recording(void)
{
    return s_rec_slot >= 0;
}

int studio_rec_slot(void)
{
    return s_rec_slot;
}

float studio_rec_seconds(void)
{
    return s_rec_slot >= 0 ? audio_mic_recorded() / (float)AUDIO_SAMPLE_RATE : 0;
}

// Cut the quiet part at the start (the sample starts on the sound, so it is on
// the beat) and at the end, make it loud, and fade the two ends.
static void trim(st_sample_t *s, uint32_t n)
{
    int16_t *d = s->data;
    int peak = 0;
    for (uint32_t i = 0; i < n; i++) {
        int a = abs(d[i]);
        if (a > peak) {
            peak = a;
        }
    }
    int th = peak / 12 > 500 ? peak / 12 : 500;
    uint32_t a = 0, b = n;
    while (a < n && abs(d[a]) < th) {
        a++;
    }
    while (b > a && abs(d[b - 1]) < th / 2) {
        b--;
    }
    uint32_t pre = AUDIO_SAMPLE_RATE / 200;  // keep 5 ms before the sound
    a = a > pre ? a - pre : 0;
    b = b + AUDIO_SAMPLE_RATE / 20 < n ? b + AUDIO_SAMPLE_RATE / 20 : n;
    if (b <= a + 64) {
        s->len = 0;
        return;
    }
    uint32_t len = b - a;
    memmove(d, d + a, len * sizeof(int16_t));
    float g = peak > 0 ? 28000.0f / peak : 1.0f;
    if (g > 8) {
        g = 8;
    }
    uint32_t fade = AUDIO_SAMPLE_RATE / 200;
    for (uint32_t i = 0; i < len; i++) {
        float k = g;
        if (i < fade) {
            k *= (float)i / fade;
        }
        if (len - i < fade) {
            k *= (float)(len - i) / fade;
        }
        int v = (int)(d[i] * k);
        d[i] = (int16_t)(v > 32767 ? 32767 : v < -32767 ? -32767 : v);
    }
    s->len = len;
}

void studio_rec_stop(void)
{
    if (s_rec_slot < 0) {
        return;
    }
    audio_mic_record_stop();
    uint32_t n = audio_mic_recorded();
    audio_mic_stop();
    st_sample_t *s = &g_samples[s_rec_slot];
    trim(s, n > SAMPLE_MAX ? SAMPLE_MAX : n);
    s->dirty = true;
    s_rec_slot = -1;
}

float studio_sample_peak(int slot, int i, int n)
{
    const st_sample_t *s = &g_samples[slot % ST_SLOTS];
    if (!s->data || !s->len || n <= 0) {
        return 0;
    }
    uint32_t a = (uint32_t)((uint64_t)s->len * i / n), b = (uint32_t)((uint64_t)s->len * (i + 1) / n);
    int peak = 0;
    for (uint32_t k = a; k < b; k += 4) {
        int v = abs(s->data[k]);
        if (v > peak) {
            peak = v;
        }
    }
    return peak / 32768.0f;
}

// ---------------------------------------------------------------- song data

static void set_note(int pat, int t, int step, int row, int len)
{
    st_pattern_t *p = &g_song->pat[pat][t];
    p->on[step] |= 1u << row;
    for (int k = 1; k < len && step + k < ST_STEPS; k++) {
        p->tie[step + k] |= 1u << row;
    }
}

static void default_tracks(void)
{
    static const st_track_t T[ST_TRACKS] = {
            {TT_DRUMS, KIT_808, 0, 90, 70, 100, 0, 0, false, false},
            {TT_SYNTH, 12, 2, 80, 60, 80, 0, 0, false, false},    // sub bass
            {TT_CHORDS, 10, 3, 70, 55, 100, 0, 1, false, false},  // warm pad, 7th
            {TT_SYNTH, 4, 4, 70, 70, 60, 0, 0, false, false},     // pluck
            {TT_SYNTH, 5, 5, 60, 70, 80, 0, 0, false, false},     // bell
            {TT_VOICE, 0, 0, 90, 100, 100, -5, 0, false, false},
    };
    memcpy(g_song->track, T, sizeof(T));
}

bool studio_stream_on(void)
{
    return s_stream_ok;
}

int studio_stream_bars(void)
{
    return s_stream_ok ? (int)((s_ev_len + s_bar_units - 1) / s_bar_units) : 0;
}

int studio_stream_bar(void)
{
    return s_stream_ok && g_st.playing && g_song->song_mode ? 1 + (int)(s_spos / s_bar_units) : 0;
}

void studio_stream_drop(void)
{
    s_stream_ok = false;
    s_nev = 0;
}

void studio_clear(void)
{
    studio_stream_drop();
    memset(g_song, 0, sizeof(*g_song));
    g_song->magic = MAGIC;
    g_song->version = VERSION;
    g_song->size = sizeof(st_song_t);
    default_tracks();
    for (int i = 0; i < ST_CHAIN; i++) {
        g_song->chain[i] = -1;
    }
    g_song->chain[0] = 0;
    g_song->bpm = 110;
    g_song->swing = 50;
    g_song->key = 0;
    g_song->scale = SC_MAJOR;
    g_song->len = 16;
    g_song->master = 90;
}

// The demo: A minor, i - VI - III - VII (Am F C G), two bars each.
void studio_demo(void)
{
    studio_clear();
    g_song->bpm = 100;
    g_song->swing = 56;
    g_song->key = 9;
    g_song->scale = SC_MINOR;
    static const int8_t CHORD[4] = {0, 5, 2, 6};
    for (int p = 0; p < 4; p++) {
        int c = CHORD[p];
        // drums: kick, clap on 2 and 4, closed hats, an open hat before the next bar
        static const int8_t KICK[] = {0, 6, 8, 11};
        for (int i = 0; i < 4; i++) {
            if (p < 3 || i != 3) {
                set_note(p, 0, KICK[i], DK_KICK, 1);
            }
        }
        if (p == 3) {
            set_note(p, 0, 10, DK_KICK, 1);
        }
        set_note(p, 0, 4, DK_CLAP, 1);
        set_note(p, 0, 12, DK_CLAP, 1);
        for (int s = 0; s < 16; s += 2) {
            set_note(p, 0, s, DK_CHAT, 1);
        }
        g_song->pat[p][0].tie[4] |= 1u << DK_CLAP;  // an accent
        if (p == 3) {
            set_note(p, 0, 14, DK_OHAT, 1);
        }
        if (p == 0) {
            set_note(p, 0, 0, DK_CRASH, 1);
        }
        // bass on the chord root
        static const int8_t BS[] = {0, 3, 6, 8, 11, 14};
        static const int8_t BL[] = {2, 2, 2, 2, 2, 2};
        for (int i = 0; i < 6; i++) {
            set_note(p, 1, BS[i], c + (i == 4 ? 7 : 0), BL[i]);
        }
        // chords held for the bar
        set_note(p, 2, 0, c, 16);
        // pluck: the chord tones going up in 16ths
        static const int8_t UP[8] = {0, 2, 4, 7, 9, 7, 4, 2};
        for (int s = 0; s < 16; s++) {
            set_note(p, 3, s, c + UP[s % 8], 1);
        }
        // bell: a short melody on top, only in the second half of the song
    }
    // bell melody for patterns E..H: copies of A..D with a tune
    static const int8_t MEL[4][4][2] = {
            {{0, 4}, {4, 2}, {6, 3}, {8, 4}},
            {{0, 2}, {4, 0}, {8, 2}, {12, 4}},
            {{0, 4}, {6, 6}, {8, 4}, {12, 2}},
            {{0, 3}, {4, 4}, {8, 6}, {12, 7}},
    };
    for (int p = 0; p < 4; p++) {
        studio_copy_pattern(p, p + 4);
        for (int i = 0; i < 4; i++) {
            set_note(p + 4, 4, MEL[p][i][0], MEL[p][i][1], i == 3 ? 4 : 3);
        }
    }
    static const int8_t CH[ST_CHAIN] = {0, 1, 2, 3, 4, 5, 6, 7, 4, 5, 6, 7, -1, -1, -1, -1};
    memcpy(g_song->chain, CH, sizeof(CH));
    g_song->song_mode = 1;
}

void studio_copy_pattern(int from, int to)
{
    if (from == to || from < 0 || to < 0 || from >= ST_PATTERNS || to >= ST_PATTERNS) {
        return;
    }
    memcpy(g_song->pat[to], g_song->pat[from], sizeof(g_song->pat[0]));
}

// ---------------------------------------------------------------- MIDI import

#define IMP_MELODIC 5         // tracks 2..6
#define IMP_SEGS    ST_CHAIN  // at most one 2-bar part for each place in the chain

static int cmp_float_desc(const void *a, const void *b)
{
    const float *x = a, *y = b;  // [0] = the sort key
    return x[0] < y[0] ? 1 : x[0] > y[0] ? -1 : 0;
}

bool studio_import_midi(const char *path, char *info, int infolen)
{
    midi_notes_t mf;
    char err[40];
    if (!midifile_read_notes(path, &mf, err, sizeof(err))) {
        snprintf(info, infolen, "%s", err);
        return false;
    }
    // the channels: the number of notes, the mean pitch, the program, the loudness
    int count[16] = {0};
    float sum_p[16] = {0}, sum_v[16] = {0};
    int prog[16];
    for (int c = 0; c < 16; c++) {
        prog[c] = -1;
    }
    for (int k = 0; k < mf.n; k++) {
        const midi_note_t *a = &mf.notes[k];
        count[a->ch]++;
        sum_p[a->ch] += a->pitch;
        sum_v[a->ch] += a->vel;
        if (prog[a->ch] < 0) {
            prog[a->ch] = a->prog;
        }
    }
    // the melodic channels with the most notes (at most 5), then from low to high
    float rank[16][2];
    int nr = 0;
    for (int c = 0; c < 16; c++) {
        if (c == 9 || !count[c]) {
            continue;
        }
        rank[nr][0] = (float)count[c];
        rank[nr][1] = (float)c;
        nr++;
    }
    qsort(rank, nr, sizeof(rank[0]), cmp_float_desc);
    int nmel = nr < IMP_MELODIC ? nr : IMP_MELODIC;
    int dropped_ch = nr - nmel;
    for (int i = 0; i < nmel; i++) {
        rank[i][0] = sum_p[(int)rank[i][1]] / count[(int)rank[i][1]];
    }
    // the low parts first (a simple sort of at most 5)
    for (int i = 1; i < nmel; i++) {
        for (int j = i; j > 0 && rank[j][0] < rank[j - 1][0]; j--) {
            float t0 = rank[j][0], t1 = rank[j][1];
            rank[j][0] = rank[j - 1][0];
            rank[j][1] = rank[j - 1][1];
            rank[j - 1][0] = t0;
            rank[j - 1][1] = t1;
        }
    }
    int track_of[16];
    for (int c = 0; c < 16; c++) {
        track_of[c] = -1;
    }
    if (count[9]) {
        track_of[9] = 0;
    }
    for (int i = 0; i < nmel; i++) {
        track_of[(int)rank[i][1]] = 1 + i;
    }
    if (!count[9] && nmel == 0) {
        midifile_notes_free(&mf);
        snprintf(info, infolen, "NO NOTES TO IMPORT");
        return false;
    }

    // the octave of each melodic track: the 32-row window that holds the most notes
    int octave[ST_TRACKS] = {0};
    for (int i = 0; i < nmel; i++) {
        int c = (int)rank[i][1], best = -1, best_o = 3;
        for (int o = 0; o <= 7; o++) {
            int lo = 12 * (o + 1), in = 0;
            for (int k = 0; k < mf.n; k++) {
                const midi_note_t *a = &mf.notes[k];
                if (a->ch == c && a->pitch >= lo && a->pitch < lo + 32) {
                    in++;
                }
            }
            if (in > best) {
                best = in;
                best_o = o;
            }
        }
        octave[1 + i] = best_o;
    }

    // the grid: 4 steps in a beat; the first bar with a note is bar 1
    float spb = 4.0f / mf.tpb;  // steps for each tick
    int bar_steps = mf.ts_num * 16 / (mf.ts_den ? mf.ts_den : 4);
    if (bar_steps < 4 || bar_steps > 64) {
        bar_steps = 16;
    }
    int first = (int)floorf(mf.notes[0].on * spb + 0.5f);
    int origin = first / bar_steps * bar_steps;

    st_pattern_t *seg = heap_caps_calloc(IMP_SEGS * ST_TRACKS, sizeof(st_pattern_t), MALLOC_CAP_SPIRAM);
    if (!seg) {
        midifile_notes_free(&mf);
        snprintf(info, infolen, "NO MEMORY");
        return false;
    }
    int last_step = 0, folded = 0, cut_notes = 0;
    for (int k = 0; k < mf.n; k++) {
        const midi_note_t *a = &mf.notes[k];
        int t = track_of[a->ch];
        if (t < 0) {
            continue;
        }
        int s = (int)floorf(a->on * spb + 0.5f) - origin;
        int e = (int)floorf(a->off * spb + 0.5f) - origin;
        if (s < 0) {
            s = 0;
        }
        int len = e - s < 1 ? 1 : e - s;
        if (s + len > last_step) {
            last_step = s + len;
        }
        int sg = s / ST_STEPS, st = s % ST_STEPS;
        if (sg >= IMP_SEGS) {
            cut_notes++;
            continue;
        }
        st_pattern_t *p = &seg[sg * ST_TRACKS + t];
        int row;
        if (t == 0) {
            row = instr_gm_drum(a->pitch);
            p->on[st] |= 1u << row;
            if (a->vel >= 100) {
                p->tie[st] |= 1u << row;  // drums: the tie bit is an accent
            }
            continue;
        }
        row = a->pitch - 12 * (octave[t] + 1);
        if (row < 0 || row > 31) {
            folded++;
            while (row < 0) {
                row += 12;
            }
            while (row > 31) {
                row -= 12;
            }
        }
        uint32_t bit = 1u << row;
        p->on[st] |= bit;
        p->tie[st] &= ~bit;
        // the note holds for its steps (a note does not go on into the next pattern)
        for (int j = 1; j < len && st + j < ST_STEPS; j++) {
            if (p->on[st + j] & bit) {
                break;
            }
            p->tie[st + j] |= bit;
        }
    }

    // the patterns and the chain: equal parts use the same pattern
    studio_clear();
    int nseg = (last_step + ST_STEPS - 1) / ST_STEPS;
    if (nseg > IMP_SEGS) {
        nseg = IMP_SEGS;
    }
    int npat = 0, nparts = 0;
    bool cut = (last_step + ST_STEPS - 1) / ST_STEPS > IMP_SEGS || cut_notes > 0;
    for (int sg = 0; sg < nseg; sg++) {
        const st_pattern_t *ps = &seg[sg * ST_TRACKS];
        int p = -1;
        for (int q = 0; q < npat && p < 0; q++) {
            if (!memcmp(g_song->pat[q], ps, sizeof(g_song->pat[0]))) {
                p = q;
            }
        }
        if (p < 0) {
            if (npat >= ST_PATTERNS) {
                cut = true;
                break;
            }
            p = npat++;
            memcpy(g_song->pat[p], ps, sizeof(g_song->pat[0]));
        }
        g_song->chain[nparts++] = (int8_t)p;
    }
    for (int i = nparts; i < ST_CHAIN; i++) {
        g_song->chain[i] = -1;
    }
    free(seg);

    // the tracks
    if (count[9]) {
        st_track_t *tr = &g_song->track[0];
        tr->type = TT_DRUMS;
        tr->instr = KIT_ROCK;
        tr->vol = (uint8_t)(55 + sum_v[9] / count[9] * 40 / 127);
    }
    for (int i = 0; i < nmel; i++) {
        int c = (int)rank[i][1];
        st_track_t *tr = &g_song->track[1 + i];
        tr->type = TT_SYNTH;
        tr->instr = (uint8_t)instr_from_gm(prog[c] < 0 ? 0 : prog[c], sum_p[c] / count[c]);
        tr->octave = (int8_t)octave[1 + i];
        tr->vol = (uint8_t)(45 + sum_v[c] / count[c] * 40 / 127);
        tr->tone = 70;
        tr->gate = 90;
        tr->tune = 0;
        tr->color = 0;
    }
    // the tracks that the file does not use: empty SYNTH tracks (not CHORDS or VOICE)
    for (int t = 1 + nmel; t < ST_TRACKS; t++) {
        st_track_t *tr = &g_song->track[t];
        tr->type = TT_SYNTH;
        tr->instr = 4;
        tr->octave = 4;
    }
    // the whole file as a stream of notes (the tracks above)
    if (!s_ev) {
        s_ev = heap_caps_malloc(SEV_MAX * sizeof(sev_t), MALLOC_CAP_SPIRAM);
    }
    int nev = 0;
    uint32_t ev_end = 0;
    double origin_beats = origin / 4.0;
    for (int k = 0; k < mf.n && s_ev && nev < SEV_MAX; k++) {
        const midi_note_t *a = &mf.notes[k];
        int t = track_of[a->ch];
        if (t < 0) {
            continue;
        }
        double on = a->on / mf.tpb - origin_beats, off = a->off / mf.tpb - origin_beats;
        if (on < 0) {
            on = 0;
        }
        uint32_t t48 = (uint32_t)(on * 48.0 + 0.5);
        double dur = (off - on) * 48.0;
        if (dur < 1) {
            dur = 1;
        }
        if (dur > 65535) {
            dur = 65535;
        }
        s_ev[nev++] = (sev_t){
                t48, (uint16_t)dur, (uint8_t)t, (uint8_t)(t == 0 ? instr_gm_drum(a->pitch) : a->pitch), a->vel, 0};
        if (t48 + (uint32_t)dur > ev_end) {
            ev_end = t48 + (uint32_t)dur;
        }
    }
    s_bar_units = bar_steps * 12;
    for (int t = 0; t < ST_TRACKS; t++) {
        s_ev_oct[t] = (int8_t)octave[t];
    }
    // the song ends at the end of its last bar
    s_ev_len = (ev_end + s_bar_units - 1) / s_bar_units * s_bar_units;
    s_nev = nev;
    s_stream_ok = nev > 0 && s_ev_len > 0;
    float bpm = mf.bpm;
    g_song->bpm = (uint8_t)(bpm < 50 ? 50 : bpm > 200 ? 200 : bpm + 0.5f);
    g_song->scale = SC_CHROMATIC;
    g_song->key = 0;
    g_song->len = ST_STEPS;
    g_song->song_mode = 1;
    g_song->flags = ST_F_MIDI;
    int total_bars = (last_step + bar_steps - 1) / bar_steps;
    midifile_notes_free(&mf);
    snprintf(info, infolen, "%d TRACKS, %d PATTERNS, %d BARS", (count[9] ? 1 : 0) + nmel, npat, nparts * 2);
    if (cut && s_stream_ok) {
        snprintf(info, infolen, "%d TRACKS, %d BARS (EDIT: FIRST %d)", (count[9] ? 1 : 0) + nmel, total_bars,
                 nparts * 2);
    } else if (cut) {
        snprintf(info, infolen, "%d TRACKS, %d BARS OF %d (TOO LONG)", (count[9] ? 1 : 0) + nmel, nparts * 2,
                 total_bars);
    } else if (dropped_ch > 0) {
        snprintf(info, infolen, "%d TRACKS (%d PARTS LEFT OUT), %d BARS", (count[9] ? 1 : 0) + nmel, dropped_ch,
                 nparts * 2);
    } else if (folded > 0) {
        snprintf(info, infolen, "%d TRACKS, %d BARS (%d NOTES MOVED)", (count[9] ? 1 : 0) + nmel, nparts * 2, folded);
    }
    return nparts > 0;
}

// ---------------------------------------------------------------- files

// The song files are in the place of SAVE TO (export.h: the card or the board); a read finds a song of the other place.
static void song_path(int n, bool rd, char *buf, int len)
{
    char name[24];
    snprintf(name, sizeof name, "song_%d.bin", n);
    export_path("songs", name, rd, buf, len);
}

static void sample_path(int n, int slot, bool rd, char *buf, int len)
{
    char name[24];
    snprintf(name, sizeof name, "song_%d_%c.raw", n, 'a' + slot);
    export_path("songs", name, rd, buf, len);
}

bool studio_file_used(int n)
{
    char p[64];
    struct stat st;
    song_path(n, true, p, sizeof(p));
    return stat(p, &st) == 0;
}

bool studio_save(int n)
{
    if (!storage_ok()) {
        return false;
    }
    char p[64];
    song_path(n, false, p, sizeof(p));
    if (!storage_write(p, g_song, sizeof(*g_song))) {
        return false;
    }
    for (int i = 0; i < ST_SLOTS; i++) {
        st_sample_t *s = &g_samples[i];
        sample_path(n, i, false, p, sizeof(p));
        // the auto-save writes only changed samples; a save to a file writes all
        if (n == 0 && !s->dirty) {
            continue;
        }
        if (s->len) {
            storage_write(p, s->data, s->len * sizeof(int16_t));
        } else {
            remove(p);
        }
        if (n == 0) {
            s->dirty = false;
        }
    }
    return true;
}

bool studio_load(int n)
{
    if (!storage_ok()) {
        return false;
    }
    char p[64];
    song_path(n, true, p, sizeof(p));
    size_t got = 0;
    st_song_t *tmp = heap_caps_malloc(sizeof(st_song_t), MALLOC_CAP_SPIRAM);
    if (!tmp) {
        return false;
    }
    bool ok = storage_read(p, tmp, sizeof(*tmp), &got) && got == sizeof(*tmp) && tmp->magic == MAGIC &&
              tmp->size == sizeof(st_song_t);
    if (ok) {
        // keep the values in range: a bad file must not break the engine
        for (int t = 0; t < ST_TRACKS; t++) {
            st_track_t *tr = &tmp->track[t];
            if (tr->type > TT_VOICE) {
                tr->type = TT_SYNTH;
            }
            if (tr->octave < 0 || tr->octave > 7) {
                tr->octave = 3;
            }
            if (tr->vol > 100) {
                tr->vol = 100;
            }
            if (tr->tone > 100) {
                tr->tone = 100;
            }
            if (tr->gate < 10 || tr->gate > 100) {
                tr->gate = 80;
            }
            if (tr->color > 3) {
                tr->color = 0;
            }
        }
        for (int i = 0; i < ST_CHAIN; i++) {
            if (tmp->chain[i] >= ST_PATTERNS) {
                tmp->chain[i] = -1;
            }
        }
        if (tmp->scale >= SC_COUNT) {
            tmp->scale = SC_MAJOR;
        }
        if (tmp->key > 11) {
            tmp->key = 0;
        }
        if (tmp->len != 32) {
            tmp->len = 16;
        }
        if (tmp->swing < 50 || tmp->swing > 75) {
            tmp->swing = 50;
        }
        if (tmp->master > 100) {
            tmp->master = 90;
        }
        studio_stream_drop();
        memcpy(g_song, tmp, sizeof(*g_song));
        for (int i = 0; i < ST_SLOTS; i++) {
            st_sample_t *s = &g_samples[i];
            sample_path(n, i, true, p, sizeof(p));
            size_t bytes = 0;
            if (s->data && storage_read(p, s->data, SAMPLE_MAX * sizeof(int16_t), &bytes)) {
                s->len = (uint32_t)(bytes / sizeof(int16_t));
            } else {
                s->len = 0;
            }
            s->dirty = n != 0;
        }
    }
    free(tmp);
    return ok;
}

void studio_init(void)
{
    g_song = heap_caps_calloc(1, sizeof(st_song_t), MALLOC_CAP_SPIRAM);
    for (int i = 0; i < ST_SLOTS; i++) {
        g_samples[i].data = heap_caps_malloc(SAMPLE_MAX * sizeof(int16_t), MALLOC_CAP_SPIRAM);
        g_samples[i].len = 0;
    }
    if (!g_song) {
        return;
    }
    if (!studio_load(0)) {
        studio_demo();
    }
    g_st.edit = 0;
}
