# RIM RUNNER: the music. New pieces made by this script from chord lines, arpeggios and motifs: a bright, rolling
# synth style for a hero who runs round and round (the motifs go up and come back to their start, as a lap). Each
# piece is a Standard MIDI file, deflated with zlib, in rr_music.c for libs/midi_bg (it reads MIDI files).
#   python rr_music.py            -> ../rr_music.c, ../rr_music.h (and out/*.mid for a listen on the PC)
# The tracks: RRM_TITLE (E dorian, 104 BPM), RRM_W0 DAWN (D major, 132), RRM_W1 ORBIT (F# dorian, 138), RRM_W2 FLIP
# (A mixolydian, 140), RRM_W3 TWIN (B minor, 144), RRM_W4 SHRINK (C harmonic minor, 150), RRM_CLEAR (a fanfare in
# D major), RRM_FAIL (a fall in A minor). The loops are seamless (16 bars).
import os
import random
import zlib

import mido

HERE = os.path.dirname(os.path.abspath(__file__))
APP = os.path.normpath(os.path.join(HERE, '..'))
OUT = os.path.join(HERE, 'out')
os.makedirs(OUT, exist_ok=True)
TPB = 480
VOICES = 14

# General MIDI programs (libs/instr: 81 SAW LEAD, 80 SQUARE, 38 SYNTH BASS, 33 SUB BASS, 24 PLUCK, 89 WARM PAD,
# 48 STRINGS, 61 BRASS, 16 ORGAN, 8 KALIMBA, 4 E-PIANO)
P_SAW, P_SQUARE, P_SBASS, P_BASS, P_PLUCK, P_PAD, P_STR, P_BRASS, P_ORGAN, P_KAL, P_EP = 81, 80, 38, 33, 24, 89, 48, 61, \
    16, 8, 4
CH_BASS, CH_ARP, CH_LEAD, CH_PAD, CH_DRUM = 0, 1, 2, 3, 9
KICK, SNARE, CLAP, HAT, OHAT, CRASH, TOM1, TOM2, TOM3, RIDE = 36, 38, 39, 42, 46, 49, 50, 47, 45, 51

MINOR = [0, 2, 3, 5, 7, 8, 10]
DORIAN = [0, 2, 3, 5, 7, 9, 10]
PHRYG = [0, 1, 3, 5, 7, 8, 10]
HARM = [0, 2, 3, 5, 7, 8, 11]
MAJOR = [0, 2, 4, 5, 7, 9, 11]


def deg(root, scale, d, octave=0):
    o, k = divmod(d, 7)
    return root + scale[k] + 12 * (o + octave)


class Song:
    def __init__(self, name, bpm, root, scale, bars, seed, loop=True):
        self.name, self.bpm, self.root, self.scale, self.bars, self.loop = name, bpm, root, scale, bars, loop
        self.R = random.Random(seed)
        self.ev = []
        self.progs = {}

    def note(self, ch, beat, pitch, vel, dur):
        self.ev.append((int(round(beat * TPB)), ch, int(pitch), max(1, min(127, int(vel))), int(round(dur * TPB))))

    def drum(self, beat, d, vel):
        self.note(CH_DRUM, beat, d, vel, 0.25)

    def write(self, path):
        m = mido.MidiFile(ticks_per_beat=TPB)
        t = mido.MidiTrack()
        m.tracks.append(t)
        t.append(mido.MetaMessage('set_tempo', tempo=mido.bpm2tempo(self.bpm), time=0))
        msgs = []
        for ch, p in self.progs.items():
            msgs.append((0, 0, mido.Message('program_change', channel=ch, program=p, time=0)))
        end = self.bars * 4 * TPB
        for tick, ch, p, v, d in self.ev:
            if tick >= end:
                continue
            off = min(tick + d, end) if self.loop else tick + d
            msgs.append((tick, 1, mido.Message('note_on', channel=ch, note=p, velocity=v, time=0)))
            msgs.append((off, 0, mido.Message('note_off', channel=ch, note=p, velocity=0, time=0)))
        msgs.sort(key=lambda x: (x[0], x[1]))
        last = 0
        for tick, _, msg in msgs:
            msg.time = tick - last
            last = tick
            t.append(msg)
        t.append(mido.MetaMessage('end_of_track', time=max(0, end - last)))
        m.save(path)
        return open(path, 'rb').read()


# ---------------------------------------------------------------- the parts
def drums(s, style, fill_every=4, start=0):
    """style: 'four' (a kick on each beat), 'half' (half time), 'break' (a broken beat), 'pound' (16th kicks)"""
    R = s.R
    for b in range(start, s.bars):
        t0 = b * 4
        if b % 8 == 0 or b == start:
            s.drum(t0, CRASH, 96)
        for k in range(8):
            s.drum(t0 + k * 0.5, HAT, 64 if k % 2 == 0 else 44)
        if style == 'four':
            for k in range(4):
                s.drum(t0 + k, KICK, 110)
            s.drum(t0 + 1, CLAP, 100)
            s.drum(t0 + 3, CLAP, 100)
            s.drum(t0 + 1.5, OHAT, 58)
            s.drum(t0 + 3.5, OHAT, 58)
        elif style == 'half':
            s.drum(t0, KICK, 108)
            s.drum(t0 + 1.5, KICK, 92)
            s.drum(t0 + 2, SNARE, 100)
        elif style == 'break':
            for k in (0, 0.75, 1.75, 2.5):
                s.drum(t0 + k, KICK, 108 if k in (0, 2.5) else 94)
            s.drum(t0 + 1, SNARE, 104)
            s.drum(t0 + 3, SNARE, 104)
            if R.random() < 0.5:
                s.drum(t0 + 3.75, SNARE, 66)
        else:
            for k in range(8):
                s.drum(t0 + k * 0.5, KICK, 112 if k % 2 == 0 else 90)
            s.drum(t0 + 1, SNARE, 108)
            s.drum(t0 + 3, SNARE, 108)
        if (b + 1) % fill_every == 0:
            for k, d in enumerate((TOM1, TOM1, TOM2, TOM2, TOM3, TOM3)):
                s.drum(t0 + 2.5 + k * 0.25, d, 86 + k * 4)


def bass(s, prog_ch, pattern, prog=P_SBASS, octave=-2):
    """pattern: a list of (beat, the step over the root in scale degrees, length, velocity) for one bar"""
    s.progs[CH_BASS] = prog
    for b in range(s.bars):
        d = prog_ch[b % len(prog_ch)]
        for off, step, dur, vel in pattern:
            s.note(CH_BASS, b * 4 + off, deg(s.root, s.scale, d + step, octave), vel + s.R.randint(-3, 3), dur)


def arp(s, prog_ch, prog=P_PLUCK, octave=0, steps=(0, 2, 4, 7, 4, 2), rate=0.25, vel=70, start=0):
    s.progs[CH_ARP] = prog
    for b in range(start, s.bars):
        d = prog_ch[b % len(prog_ch)]
        n = int(4 / rate)
        for k in range(n):
            st = steps[k % len(steps)]
            v = vel + (10 if k % 4 == 0 else 0)
            s.note(CH_ARP, b * 4 + k * rate, deg(s.root, s.scale, d + st, octave), v, rate * 0.9)


def pad(s, prog_ch, prog=P_PAD, octave=0, vel=50, every=2):
    s.progs[CH_PAD] = prog
    for b in range(0, s.bars, every):
        d = prog_ch[b % len(prog_ch)]
        for k in (0, 2, 4):
            s.note(CH_PAD, b * 4, deg(s.root, s.scale, d + k, octave), vel, every * 4 - 0.2)


def lead(s, prog_ch, motif, prog=P_SAW, octave=1, start=0, vel=96, vary=True):
    """motif: (beat, degree, length) for 2 bars, moved to the chord of each pair of bars; the 3rd pair goes higher"""
    s.progs[CH_LEAD] = prog
    for b in range(start, s.bars, 2):
        d = prog_ch[b % len(prog_ch)]
        var = ((b - start) // 2) % 4
        for off, dg, dur in motif:
            dd = dg + d
            if vary and var == 2 and off >= 4:
                dd += 2
            if vary and var == 3 and off >= 6:
                dd -= 1
            s.note(CH_LEAD, b * 4 + off, deg(s.root, s.scale, dd, octave), vel + (6 if off % 1 == 0 else 0), dur * 0.92)


# ---------------------------------------------------------------- the pieces
MIXO = [0, 2, 4, 5, 7, 9, 10]


def title():
    s = Song('title', 104, 52, DORIAN, 16, 5)
    ch = [0, 3, 5, 4]
    drums(s, 'half', 8, start=4)
    bass(s, ch, [(0, 0, 1.6, 96), (1.75, 4, 0.25, 80), (2, 0, 1.0, 90), (3.5, 4, 0.5, 84)], P_BASS)
    arp(s, ch, P_KAL, 1, (0, 2, 4, 6, 7, 6, 4, 2), 0.25, 58)
    pad(s, ch, P_PAD, 0, 44, 1)
    lead(s, ch, [(0, 0, 0.5), (0.5, 2, 0.5), (1, 4, 0.5), (1.5, 6, 0.5), (2, 7, 1.5), (4, 6, 0.5), (4.5, 4, 0.5),
                 (5, 2, 1.0), (6, 0, 2.0)], P_EP, 1, start=8, vel=84)
    return s


def dawn():
    s = Song('dawn', 132, 50, MAJOR, 16, 13)
    ch = [0, 4, 5, 3, 0, 4, 1, 4]
    drums(s, 'four', 8)
    bass(s, ch, [(0, 0, 0.45, 100), (0.5, 0, 0.2, 80), (1, 7, 0.4, 86), (1.5, 0, 0.4, 92), (2.5, 0, 0.4, 88),
                 (3, 4, 0.4, 86), (3.5, 7, 0.4, 84)], P_SBASS)
    arp(s, ch, P_PLUCK, 1, (0, 2, 4, 7), 0.25, 56)
    pad(s, ch, P_STR, 0, 40, 2)
    lead(s, ch, [(0, 4, 0.5), (0.5, 5, 0.5), (1, 7, 1.0), (2, 9, 0.75), (2.75, 7, 0.25), (3, 4, 1.0),
                 (4, 2, 0.5), (4.5, 4, 0.5), (5, 5, 1.0), (6, 4, 1.0), (7, 2, 1.0)], P_SAW, 1, start=4, vel=86)
    return s


def orbit():
    s = Song('orbit', 138, 54, DORIAN, 16, 23)
    ch = [0, 0, 6, 6, 5, 5, 3, 4]
    drums(s, 'break', 4)
    bass(s, ch, [(0, 0, 0.4, 104), (0.75, 0, 0.2, 84), (1.5, 7, 0.4, 92), (2, 0, 0.4, 96), (2.75, 0, 0.2, 82),
                 (3, 2, 0.4, 90), (3.5, 4, 0.4, 92)], P_SBASS)
    arp(s, ch, P_SQUARE, 1, (0, 4, 7, 9, 7, 4), 0.25, 50)
    pad(s, ch, P_PAD, 0, 42, 2)
    lead(s, ch, [(0, 7, 1.0), (1, 6, 0.5), (1.5, 4, 0.5), (2, 2, 1.0), (3, 4, 1.0), (4, 6, 0.5), (4.5, 7, 0.5),
                 (5, 9, 1.0), (6, 7, 2.0)], P_SAW, 1, start=4, vel=88)
    return s


def flip():
    s = Song('flip', 140, 57, MIXO, 16, 33)
    ch = [0, 0, 6, 3, 0, 0, 4, 6]
    drums(s, 'break', 4)
    bass(s, ch, [(0, 0, 0.3, 106), (0.5, 7, 0.3, 84), (1, 0, 0.3, 94), (1.75, 0, 0.2, 82), (2.5, 4, 0.3, 90),
                 (3, 6, 0.4, 92), (3.5, 7, 0.4, 88)], P_SBASS)
    arp(s, ch, P_PLUCK, 1, (0, 2, 4, 6, 4, 2), 0.25, 58)
    lead(s, ch, [(0, 4, 0.5), (0.5, 6, 0.5), (1, 7, 0.75), (1.75, 6, 0.25), (2, 4, 1.0), (3.5, 2, 0.5),
                 (4, 1, 1.0), (5, 2, 0.5), (5.5, 4, 0.5), (6, 0, 2.0)], P_BRASS, 1, start=4, vel=88)
    pad(s, ch, P_PAD, 0, 38, 2)
    return s


def twin():
    s = Song('twin', 144, 47, MINOR, 16, 43)
    ch = [0, 5, 2, 6, 0, 5, 3, 4]
    drums(s, 'four', 4)
    bass(s, ch, [(k * 0.5, 7 if k % 2 else 0, 0.4, 102 if k % 2 == 0 else 84) for k in range(8)], P_SBASS)
    arp(s, ch, P_KAL, 2, (0, 4, 2, 4, 7, 4), 0.25, 50)
    pad(s, ch, P_STR, 0, 40, 2)
    lead(s, ch, [(0, 0, 0.5), (0.5, 2, 0.5), (1, 4, 1.0), (2.5, 2, 0.5), (3, 4, 1.0), (4, 7, 0.5), (4.5, 6, 0.5),
                 (5, 4, 0.5), (5.5, 2, 0.5), (6, 0, 2.0)], P_SAW, 1, start=4, vel=88)
    return s


def shrink():
    s = Song('shrink', 150, 48, HARM, 16, 53)
    ch = [0, 0, 5, 4, 0, 0, 3, 4]
    drums(s, 'pound', 4)
    bass(s, ch, [(k * 0.25, (0, 0, 7, 0)[k % 4], 0.22, 102 if k % 4 == 0 else 82) for k in range(16)], P_SBASS)
    arp(s, ch, P_PLUCK, 1, (0, 2, 4, 6), 0.25, 54)
    lead(s, ch, [(0, 4, 1.0), (1, 5, 0.5), (1.5, 6, 0.5), (2, 7, 1.5), (3.5, 6, 0.5), (4, 4, 1.0), (5, 2, 0.5),
                 (5.5, 1, 0.5), (6, 0, 2.0)], P_SAW, 1, start=4, vel=86)
    pad(s, ch, P_PAD, 0, 38, 2)
    return s


def clear():
    s = Song('clear', 132, 62, MAJOR, 2, 61, loop=False)
    s.progs[CH_LEAD] = P_SAW
    s.progs[CH_ARP] = P_KAL
    s.progs[CH_BASS] = P_SBASS
    for b, d, l in ((0, 0, 0.5), (0.5, 2, 0.5), (1, 4, 0.5), (1.5, 6, 0.5), (2, 7, 1.5), (3.5, 9, 2.0)):
        s.note(CH_LEAD, b, deg(62, MAJOR, d, 0), 100, l * 0.95)
        s.note(CH_ARP, b, deg(62, MAJOR, d + 7, 0), 70, l * 0.95)
    for b, d in ((0, 0), (2, 4), (3.5, 0)):
        s.note(CH_BASS, b, deg(62, MAJOR, d, -2), 100, 1.4)
    s.drum(0, CRASH, 96)
    s.drum(3.5, CRASH, 96)
    for k in range(7):
        s.drum(k * 0.5, KICK if k % 2 == 0 else SNARE, 92)
    return s


def fail():
    s = Song('fail', 96, 57, MINOR, 2, 71, loop=False)
    s.progs[CH_LEAD] = P_EP
    s.progs[CH_PAD] = P_PAD
    s.progs[CH_BASS] = P_BASS
    for b, d, l in ((0, 4, 0.75), (0.75, 3, 0.75), (1.5, 2, 0.75), (2.25, 1, 0.75), (3, 0, 2.6)):
        s.note(CH_LEAD, b, deg(57, MINOR, d, 1), 88, l * 0.95)
    for k in (0, 2, 4):
        s.note(CH_PAD, 0, deg(57, MINOR, k, 0), 50, 5.4)
    s.note(CH_BASS, 0, deg(57, MINOR, 0, -2), 92, 2.0)
    s.note(CH_BASS, 2, deg(57, MINOR, -3, -2), 92, 3.4)
    return s


OWN = {}  # the name of a track (NAMES) -> a MIDI file that takes its place


class Own:
    """a MIDI file in place of a made piece: the same fields that main() reads"""

    def __init__(self, name, path, loop):
        m = mido.MidiFile(path)
        self.name, self.loop, self.path = name.lower(), loop, path
        ticks = max(sum(msg.time for msg in t) for t in m.tracks)
        self.bars = max(1, int(round(ticks / m.ticks_per_beat / 4)))
        tempo = next((msg.tempo for t in m.tracks for msg in t if msg.type == 'set_tempo'), 500000)
        self.bpm = int(round(mido.tempo2bpm(tempo)))
        self.ev = [0] * sum(1 for t in m.tracks for msg in t if msg.type == 'note_on')

    def write(self, path):
        return open(self.path, 'rb').read()


SONGS = [title, dawn, orbit, flip, twin, shrink, clear, fail]
NAMES = ['TITLE', 'W0', 'W1', 'W2', 'W3', 'W4', 'CLEAR', 'FAIL']
KITS = [2, 2, 2, 2, 2, 2, 2, 2]
GAINS = [92, 64, 86, 52, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100]
# the master level of each track, percent (the same measure as LONG SHOT: the drums keep a part of their level at
# a low velocity, so a level of about 50 keeps the sum of the notes under the limiter)
LEVELS = [50, 48, 48, 48, 48, 46, 36, 42]


def c_bytes(name, b):
    out = ['static const uint8_t %s[%d] = {' % (name, len(b))]
    for k in range(0, len(b), 24):
        out.append('    ' + ', '.join('0x%02X' % x for x in b[k:k + 24]) + ',')
    out.append('};')
    return out


def main():
    c = ['// RIM RUNNER: the music (made by apps/rim_runner/tools/rr_music.py; do not edit).',
         '// New pieces as Standard MIDI files, deflated (zlib), for libs/midi_bg.',
         '#include <stdint.h>', '#include "rr_music.h"', '']
    rows, lens = [], []
    for k, (fn, nm) in enumerate(zip(SONGS, NAMES)):
        s = Own(nm, OWN[nm], nm not in ('CLEAR', 'FAIL')) if nm in OWN else fn()
        raw = s.write(os.path.join(OUT, '%s.mid' % s.name))
        z = zlib.compress(raw, 9)
        c += c_bytes('RRZ_' + nm, z)
        beats = s.bars * 4
        rows.append('    RR_TRACK("%s", RRZ_%s, %d, 0x%02x, 0.0f, %.1ff, %d, 0.0f, %.1ff, %d, %d, {%s}),  // RRM_%s' % (
            s.name, nm, len(raw), 1 << min(k, 7), beats, 1 if s.loop else 0, beats, KITS[k], LEVELS[k],
            ', '.join(str(g) for g in GAINS), nm))
        lens.append(int(beats * 60000 / s.bpm))
        print('%s: %d bars at %d BPM, %d notes, midi %d B, zlib %d B, %d ms' % (s.name, s.bars, s.bpm, len(s.ev), len(raw),
                                                                             len(z), lens[-1]))
    c.append('')
    c.append('// name, the data, the raw size, the phases, the loop start and end (beats), seamless, the entry, the end,')
    c.append('// the drum kit, the level, the gain of each channel')
    c.append('#define RR_TRACK(n, z, raw, ph, ls, le, sm, en, end, kit, lv, ...) '
             '{n, ph, ls, le, sm, en, end, kit, lv, __VA_ARGS__, z, sizeof z, raw}')
    c.append('const bg_track_t RR_TRACKS[] = {')
    c += rows
    c.append('};')
    c.append('const int RR_TRACK_COUNT = (int)(sizeof(RR_TRACKS) / sizeof(RR_TRACKS[0]));')
    h = ['#pragma once', '#include "midi_bg/midi_bg.h"',
         '// RIM RUNNER: the music (rr_music.c, made by apps/rim_runner/tools/rr_music.py; do not edit).',
         '// Start: midi_bg_init(RR_TRACKS, RR_TRACK_COUNT, RR_MUSIC_VOICES), then midi_bg_start(); midi_bg_service() in',
         '// each frame; midi_bg_end() before the app goes. A loop: midi_bg_play_track(RRM_*, 0, true). A jingle',
         '// (RRM_CLEAR, RRM_FAIL): midi_bg_play_track(RRM_*, 0, false), then midi_bg_stop() after RR_*_MS.',
         'enum { %s, RRM_COUNT };' % ', '.join('RRM_' + n for n in NAMES),
         '#define RR_MUSIC_VOICES %d' % VOICES,
         '#define RR_CLEAR_MS %d' % lens[6], '#define RR_FAIL_MS %d' % lens[7],
         'extern const bg_track_t RR_TRACKS[];', 'extern const int RR_TRACK_COUNT;', '']
    with open(os.path.join(APP, 'rr_music.c'), 'w', newline='\n') as f:
        f.write('\n'.join(c) + '\n')
    with open(os.path.join(APP, 'rr_music.h'), 'w', newline='\n') as f:
        f.write('\n'.join(h))
    print('MUSIC OK')


if __name__ == '__main__':
    main()
