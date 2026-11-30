# RECIPES: make the font atlases of the app (rc_font.c) from Rubik (SIL Open Font License 1.1).
# The atlases use the kfont_t form of tfn/kfont.h (4-bit alpha, the advance in quarter px), so the text code of the app
# (rc_text.inc) and ui_text_c() can both draw them.
#   python tools/mk_font.py [path of Rubik-VariableFont_wght.ttf]
import os
import sys

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'rc_font.c')
TTF = sys.argv[1] if len(sys.argv) > 1 else r'C:\Windows\Fonts\Rubik-VariableFont_wght.ttf'

# (the C name, the pixel size of the em, the weight)
FACES = [('RF_S', 15, 420), ('RF_M', 18, 420), ('RF_L', 22, 480), ('RF_XL', 27, 500), ('RF_XXL', 34, 560),
         ('RF_H', 44, 600), ('RF_TT', 30, 700), ('RF_NUM', 56, 600)]
CPS = list(range(32, 127)) + list(range(0x5D0, 0x5EB)) + [0x5BE, 0x5F3, 0x5F4, 0xB0, 0xB7, 0xBC, 0xBD, 0xBE, 0xD7, 0x2013,
                                                         0x2022, 0x2153, 0x2154, 0x20AA]
NUM_CPS = [c for c in CPS if c < 127 and (chr(c).isdigit() or chr(c) in ' :.-+/')]


def face(name, px, wght):
    f = ImageFont.truetype(TTF, px)
    try:
        f.set_variation_by_axes([wght])
    except Exception:
        pass
    asc, desc = f.getmetrics()
    glyphs, data = [], bytearray()
    for cp in sorted(NUM_CPS if name == 'RF_NUM' else CPS):
        ch = chr(cp)
        adv = f.getlength(ch)
        # the glyph on a big canvas at the pen (8, asc + 8): the box of the ink gives ox, oy
        S = px * 3
        im = Image.new('L', (S, S), 0)
        ImageDraw.Draw(im).text((8, 8), ch, font=f, fill=255, anchor='ls' if False else None)
        # PIL draws with the top of the ascent at y = 8: the baseline is at 8 + asc
        bb = im.getbbox()
        if bb is None:
            w = h = 0
            ox = oy = 0
            pix = b''
        else:
            x0, y0, x1, y1 = bb
            w, h = x1 - x0, y1 - y0
            ox, oy = x0 - 8, y0 - (8 + asc)
            pix = im.crop(bb).tobytes()
        off = len(data)
        q = [(v + 8) // 17 for v in pix]
        for i in range(0, len(q), 2):
            lo = q[i]
            hi = q[i + 1] if i + 1 < len(q) else 0
            data.append(lo | (hi << 4))
        glyphs.append((cp, int(round(adv * 4)), ox, oy, w, h, off))
    return asc, desc, glyphs, data


def main():
    lines = ['// RECIPES: the fonts of the app (made by apps/recipes/tools/mk_font.py; do not edit).',
             '// The font is Rubik, Copyright 2015 The Rubik Project Authors: SIL Open Font License 1.1.',
             '#include "rc_font.h"', '']
    for name, px, wght in FACES:
        asc, desc, glyphs, data = face(name, px, wght)
        lines.append('static const uint8_t %s_A4[%d] = {' % (name, len(data)))
        for i in range(0, len(data), 40):
            lines.append('    ' + ','.join(str(b) for b in data[i:i + 40]) + ',')
        lines.append('};')
        lines.append('static const kglyph_t %s_G[%d] = {' % (name, len(glyphs)))
        for g in glyphs:
            lines.append('    {%d, %d, %d, %d, %d, %d, %d},' % g)
        lines.append('};')
        lines.append('const kfont_t %s = {%d, %d, %d, %s_G, %s_A4};' % (name, asc, int(round(px * 1.32)), len(glyphs),
                                                                       name, name))
        lines.append('')
    with open(OUT, 'w', encoding='utf-8', newline='\n') as fo:
        fo.write('\n'.join(lines))
    print('wrote', OUT, os.path.getsize(OUT))


if __name__ == '__main__':
    main()
