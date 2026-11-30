# RIM RUNNER: the sound effects. Takes the chosen CC0 effects from the downloaded packs of a PC library of effects
# (its dl/ folder; not in git), cuts each one (the silence at the start, a maximum length with a fade), sets its
# peak (no clip: the peak of each effect is at most 0.7 of the full scale), writes apps/rim_runner/sfx/<name>.mp3 (mono,
# 24000 Hz, 48 kbps) and SOURCES.md, then makes rr_sfx.c / rr_sfx.h with libs/tfsfx/mk_sfx_c.py.
#   python -I apps/rim_runner/tools/mk_sfx.py <the folder of the library>
import os
import subprocess
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
if len(sys.argv) < 2:
    sys.exit('give the folder of the effect library (its dl/ folder has the downloaded packs)')
LIB = sys.argv[1]
OUT = os.path.join(REPO, 'apps', 'rim_runner', 'sfx')
SR = 24000

K_DIG = ('Kenney Digital Audio', 'https://kenney.nl/assets/digital-audio', 'digital-audio/files/Audio/')
K_SCI = ('Kenney Sci-fi Sounds', 'https://kenney.nl/assets/sci-fi-sounds', 'sci-fi-sounds/files/Audio/')
K_IMP = ('Kenney Impact Sounds', 'https://kenney.nl/assets/impact-sounds', 'impact-sounds/files/Audio/')
K_UIS = ('Kenney Interface Sounds', 'https://kenney.nl/assets/interface-sounds', 'interface-sounds/files/Audio/')
O_SCI = ('OGA 50 CC0 Sci-Fi SFX', 'https://opengameart.org/content/50-cc0-sci-fi-sfx', 'oga_50_cc0_sci_fi_sfx/files/')
O_RET = ('OGA 50 CC0 retro / synth SFX', 'https://opengameart.org/content/50-cc0-retro-synth-sfx',
         'oga_50_cc0_retro_synth_sfx/files/')

# the name in the game, the pack, the file, the maximum length (ms), the peak (0..1), the pitch, what it is
PICK = [
    ('hop', K_DIG, 'phaseJump1.ogg', 260, 0.45, 1.1, 'a hop along the rim'),
    ('launch', K_DIG, 'phaserUp6.ogg', 520, 0.55, 1.0, 'the jump across'),
    ('land', K_IMP, 'impactGeneric_light_001.ogg', 220, 0.60, 0.9, 'the hero lands'),
    ('gem', K_UIS, 'glass_002.ogg', 420, 0.55, 1.2, 'the hero takes a gem'),
    ('open', K_DIG, 'powerUp7.ogg', 800, 0.60, 1.0, 'the gate opens'),
    ('hit', K_SCI, 'impactMetal_002.ogg', 380, 0.65, 1.0, 'a spike or a bar hits the hero'),
    ('fall', K_DIG, 'phaserDown3.ogg', 700, 0.55, 0.9, 'the hero falls through a gap'),
    ('flip', K_DIG, 'zapThreeToneUp.ogg', 420, 0.45, 1.0, 'the gravity turns'),
    ('win', K_SCI, 'forceField_002.ogg', 700, 0.55, 1.0, 'the hero goes through the window into the other wheel'),
    ('charge', K_DIG, 'phaserUp2.ogg', 300, 0.35, 1.3, 'the hold aims a jump'),
    ('click', K_UIS, 'select_002.ogg', 160, 0.45, 1.0, 'a key of the title'),
    ('star', K_DIG, 'pepSound3.ogg', 300, 0.50, 1.0, 'a star on the clear card'),
]


def decode(path, rate):
    # the pitch: first at SR (the packs are 44100 Hz), then asetrate (pitch and speed together), then SR again
    af = 'aresample=%d,asetrate=%d,aresample=%d' % (SR, int(SR * rate), SR) if rate != 1.0 else None
    cmd = ['ffmpeg', '-nostdin', '-v', 'error', '-i', path]
    if af:
        cmd += ['-af', af]
    cmd += ['-ac', '1', '-ar', str(SR), '-f', 'f32le', 'pipe:1']
    p = subprocess.run(cmd, capture_output=True, check=True)
    return np.frombuffer(p.stdout, dtype='<f4').astype(np.float64)


def shape(x, max_ms, peak):
    a = np.abs(x)
    on = np.argmax(a > a.max() * 0.03) if a.max() > 0 else 0
    x = x[max(0, on - 24):]
    n = min(len(x), int(SR * max_ms / 1000))
    x = x[:n].copy()
    f = min(n, int(SR * 0.03))
    x[n - f:] *= np.linspace(1, 0, f) ** 2
    m = np.abs(x).max()
    if m > 0:
        x *= peak / m
    return x


def encode(x, path):
    pcm = (np.clip(x, -1, 1) * 32767).astype('<i2').tobytes()
    subprocess.run(['ffmpeg', '-nostdin', '-v', 'error', '-y', '-f', 's16le', '-ar', str(SR), '-ac', '1', '-i', 'pipe:0',
                    '-c:a', 'libmp3lame', '-b:a', '48k', '-ar', str(SR), '-ac', '1', path], input=pcm, check=True)


def main():
    os.makedirs(OUT, exist_ok=True)
    rows = []
    for name, pack, f, ms, peak, rate, what in PICK:
        src = os.path.join(LIB, 'dl', pack[2] + f)
        x = shape(decode(src, rate), ms, peak)
        encode(x, os.path.join(OUT, name + '.mp3'))
        rows.append('| %s.mp3 | %s | %s (%s) | %s |' % (name, what, pack[0], f, pack[1]))
        print('%-8s %5d ms  peak %.2f' % (name, len(x) * 1000 // SR, np.abs(x).max()))
    md = ['# The sound effects of RIM RUNNER', '',
          'All of them have the CC0 licence (public domain). `apps/rim_runner/tools/mk_sfx.py` cuts each one from its',
          'pack (the silence at the start, a maximum length with a fade, a peak of 0.7 of the full scale or less) and',
          'writes mono MP3 files (24000 Hz, 48 kbps). `rr_sfx.c` has them as C data, so a board with no SD card plays',
          'them too (`libs/tfsfx/mk_sfx_c.py apps/rim_runner/sfx apps/rim_runner/rr_sfx RR <names>`).', '',
          '| File | What | Pack (file) | Page |', '|---|---|---|---|'] + rows
    with open(os.path.join(OUT, 'SOURCES.md'), 'w', encoding='utf-8', newline='\n') as fo:
        fo.write('\n'.join(md) + '\n')
    subprocess.check_call([sys.executable, os.path.join(REPO, 'libs', 'tfsfx', 'mk_sfx_c.py'), OUT,
                           os.path.join(REPO, 'apps', 'rim_runner', 'rr_sfx'), 'RR'] + [p[0] for p in PICK])


if __name__ == '__main__':
    main()
