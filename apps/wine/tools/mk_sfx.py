# WINE HELPER: the sound effects. Takes the chosen CC0 effects from the downloaded packs of a PC library of effects
# (its dl/ folder; not in git), cuts each one (the silence at the start, a maximum length with a fade), sets its
# peak (no clip: the peak of each effect is at most 0.7 of the full scale), writes apps/wine/sfx/<name>.mp3 (mono,
# 24000 Hz, 48 kbps) and SOURCES.md, then makes wn_sfx.c / wn_sfx.h with libs/tfsfx/mk_sfx_c.py.
#   python -I apps/wine/tools/mk_sfx.py <the folder of the library>
import os
import subprocess
import sys

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.normpath(os.path.join(HERE, '..', '..', '..'))
if len(sys.argv) < 2:
    sys.exit('give the folder of the effect library (its dl/ folder has the downloaded packs)')
LIB = sys.argv[1]
OUT = os.path.join(REPO, 'apps', 'wine', 'sfx')
SR = 24000

K_DIG = ('Kenney Digital Audio', 'https://kenney.nl/assets/digital-audio', 'digital-audio/files/Audio/')
K_SCI = ('Kenney Sci-fi Sounds', 'https://kenney.nl/assets/sci-fi-sounds', 'sci-fi-sounds/files/Audio/')
K_IMP = ('Kenney Impact Sounds', 'https://kenney.nl/assets/impact-sounds', 'impact-sounds/files/Audio/')
K_UI = ('Kenney UI Audio', 'https://kenney.nl/assets/ui-audio', 'ui-audio/files/Audio/')
K_IF = ('Kenney Interface Sounds', 'https://kenney.nl/assets/interface-sounds', 'interface-sounds/files/Audio/')
O_SCI = ('OGA 50 CC0 Sci-Fi SFX', 'https://opengameart.org/content/50-cc0-sci-fi-sfx', 'oga_50_cc0_sci_fi_sfx/files/')
O_RET = ('OGA 50 CC0 retro / synth SFX', 'https://opengameart.org/content/50-cc0-retro-synth-sfx',
         'oga_50_cc0_retro_synth_sfx/files/')

# the name in the app, the pack, the file, the maximum length (ms), the peak (0..1), the pitch, what it is
PICK = [
    ('tap', K_IF, 'click_002.ogg', 120, 0.35, 1.0, 'a tap on a card or a key'),
    ('next', K_IF, 'glass_002.ogg', 300, 0.35, 1.0, 'the next question'),
    ('result', K_IMP, 'impactGlass_light_000.ogg', 700, 0.45, 1.2, 'the glasses touch: the result'),
    ('back', K_IF, 'back_002.ogg', 200, 0.30, 1.0, 'back'),
]


def decode(path, rate):
    af = 'asetrate=%d,aresample=%d' % (int(SR * rate), SR) if rate != 1.0 else None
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
    md = ['# The sound effects of WINE HELPER', '',
          'All of them have the CC0 licence (public domain). `apps/wine/tools/mk_sfx.py` cuts each one from its',
          'pack (the silence at the start, a maximum length with a fade, a peak of 0.7 of the full scale or less) and',
          'writes mono MP3 files (24000 Hz, 48 kbps). `wn_sfx.c` has them as C data, so a board with no SD card plays',
          'them too (`libs/tfsfx/mk_sfx_c.py apps/wine/sfx apps/wine/wn_sfx WN <names>`).', '',
          '| File | What | Pack (file) | Page |', '|---|---|---|---|'] + rows
    with open(os.path.join(OUT, 'SOURCES.md'), 'w', encoding='utf-8', newline='\n') as fo:
        fo.write('\n'.join(md) + '\n')
    subprocess.check_call([sys.executable, os.path.join(REPO, 'libs', 'tfsfx', 'mk_sfx_c.py'), OUT,
                           os.path.join(REPO, 'apps', 'wine', 'wn_sfx'), 'WN'] + [p[0] for p in PICK])


if __name__ == '__main__':
    main()
