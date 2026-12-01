# WINE HELPER: make ../wn_data.c and ../wn_data.h from wn_db.py (the content in C tables).
#   python -I gen_c.py
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import wn_db as d  # noqa: E402

APP = os.path.normpath(os.path.join(HERE, '..'))
HEAD = '// WINE HELPER: the content tables (made by apps/wine/tools/gen_c.py from wn_db.py; do not edit).\n'


def cs(s):
    out = '"'
    for ch in s:
        if ch == '"':
            out += '\\"'
        elif ch == '\\':
            out += '\\\\'
        else:
            out += ch
    return out + '"'


def txt(en, he):
    return '{%s, %s}' % (cs(en), cs(he))


def pics():
    """All the pictures of the pack, in a fixed order (the index is the picture id)."""
    p = [a[3] for a in d.FOODS] + [a[3] for a in d.OCCASIONS] + [g[4] for g in d.GRAPES] + [r[4] for r in d.REGIONS]
    return p


def main():
    P = pics()
    pid = {n: i for i, n in enumerate(P)}
    gid = {g[0]: i for i, g in enumerate(d.GRAPES)}
    rid = {r[0]: i for i, r in enumerate(d.REGIONS)}
    glid = {g[0]: i for i, g in enumerate(d.GLASSES)}
    bid = {b: i for i, b in enumerate(d.BOTTLES)}
    h = [HEAD, '#pragma once', '#include <stdint.h>', '',
         'typedef struct {', '    const char *en, *he;', '} wn_txt_t;', '',
         'typedef struct {', '    wn_txt_t name;', '    int16_t pic;  // the photo (-1: the app draws it)',
         '} wn_ans_t;', '',
         'typedef struct {', '    wn_txt_t title;', '    const wn_ans_t *ans;', '    uint8_t n;', '} wn_q_t;', '',
         'typedef struct {', '    wn_txt_t name, desc, label;',
         '    uint8_t grape[2], ngrape, region;',
         '    uint8_t col;  // WN_C_* bits',
         '    uint8_t body, sweet, tier, acid, tan, alc, il;',
         '    uint8_t food[9], occ[6];',
         '    uint8_t t_lo, t_hi, glass, bottle;',
         '    uint8_t r, g, b;  // the colour of the wine in the glass',
         '} wn_style_t;', '',
         'typedef struct {', '    wn_txt_t name, text;', '    uint8_t red;', '    int16_t pic;', '} wn_grape_t;', '',
         'typedef struct {', '    wn_txt_t name, text;', '    uint8_t il;', '    int16_t pic;', '} wn_region_t;', '',
         'typedef struct {', '    wn_txt_t title, text;', '} wn_taste_t;', '',
         'enum { WN_C_R = 1, WN_C_W = 2, WN_C_P = 4, WN_C_S = 8 };',
         'enum { WN_Q_FOOD, WN_Q_OCC, WN_Q_COL, WN_Q_BODY, WN_Q_SWEET, WN_Q_BUDGET, WN_NQ };']
    h.append('enum { ' + ', '.join('WN_F_%s' % a[0] for a in d.FOODS) + ' };')
    h.append('enum { ' + ', '.join('WN_O_%s' % a[0] for a in d.OCCASIONS) + ' };')
    h.append('enum { ' + ', '.join('WN_GL_%s' % g[0] for g in d.GLASSES) + ' };')
    h.append('enum { ' + ', '.join('WN_BT_%s' % b for b in d.BOTTLES) + ' };')
    h.append('enum { ' + ', '.join('WN_R_%s' % r[0] for r in d.REASONS) + ', WN_NREASON };')
    h.append('enum { ' + ', '.join('WN_N_%s' % n[0] for n in d.NOTES) + ', WN_NNOTE };')
    h.append('#define WN_NSTYLE %d' % len(d.STYLES))
    h.append('#define WN_NGRAPE %d' % len(d.GRAPES))
    h.append('#define WN_NREGION %d' % len(d.REGIONS))
    h.append('#define WN_NTASTE %d' % len(d.TASTE))
    h.append('#define WN_NGLASS %d' % len(d.GLASSES))
    h.append('#define WN_NPIC %d' % len(P))
    h += ['', 'extern const wn_q_t WN_Q[WN_NQ];', 'extern const wn_style_t WN_STYLE[WN_NSTYLE];',
          'extern const wn_grape_t WN_GRAPE[WN_NGRAPE];', 'extern const wn_region_t WN_REGION[WN_NREGION];',
          'extern const wn_txt_t WN_REASON[WN_NREASON];', 'extern const wn_txt_t WN_NOTE[WN_NNOTE];',
          'extern const wn_taste_t WN_TASTE[WN_NTASTE];', 'extern const wn_txt_t WN_GLASS[WN_NGLASS];',
          'extern const char *const WN_PIC[WN_NPIC];', '']
    c = [HEAD, '#include "wn_data.h"', '']
    for qi, q in enumerate(d.QUESTIONS):
        c.append('static const wn_ans_t A%d[] = {' % qi)
        for a in q[3]:
            pic = pid[a[3]] if len(a) > 3 else -1
            c.append('    {%s, %d},' % (txt(a[1], a[2]), pic))
        c.append('};')
    c.append('const wn_q_t WN_Q[WN_NQ] = {')
    for qi, q in enumerate(d.QUESTIONS):
        c.append('    {%s, A%d, %d},' % (txt(q[1], q[2]), qi, len(q[3])))
    c.append('};')
    c.append('const wn_style_t WN_STYLE[WN_NSTYLE] = {')
    bits = {'R': 1, 'W': 2, 'P': 4, 'S': 8}
    for s in d.STYLES:
        lab = s.get('label', ('', ''))
        col = sum(bits[ch] for ch in s['col'])
        g = [gid[x] for x in s['grapes']] + [0]
        lo, hi = s['temp'].split('-')
        c.append('    {%s,' % txt(s['en'], s['he']))
        c.append('     %s,' % txt(*s['desc']))
        c.append('     %s,' % txt(*lab))
        c.append('     {%d, %d}, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d,' %
                 (g[0], g[1], len(s['grapes']), rid[s['region']], col, s['body'], s['sweet'], s['tier'], s['acid'],
                  s['tan'], s['alc'], s['il']))
        c.append('     {%s}, {%s}, %s, %s, %d, %d, %d, %d, %d},' %
                 (', '.join(s['food']), ', '.join(s['occ']), lo, hi, glid[s['glass']], bid[s['bottle']], *s['rgb']))
    c.append('};')
    c.append('const wn_grape_t WN_GRAPE[WN_NGRAPE] = {')
    for g in d.GRAPES:
        c.append('    {%s, %s, %d, %d},' % (txt(g[1], g[2]), txt(g[5], g[6]), 1 if g[3] == 'R' else 0, pid[g[4]]))
    c.append('};')
    c.append('const wn_region_t WN_REGION[WN_NREGION] = {')
    for r in d.REGIONS:
        c.append('    {%s, %s, %d, %d},' % (txt(r[1], r[2]), txt(r[5], r[6]), r[3], pid[r[4]]))
    c.append('};')
    c.append('const wn_txt_t WN_REASON[WN_NREASON] = {')
    c += ['    %s,' % txt(r[1], r[2]) for r in d.REASONS]
    c.append('};')
    c.append('const wn_txt_t WN_NOTE[WN_NNOTE] = {')
    c += ['    %s,' % txt(n[1], n[2]) for n in d.NOTES]
    c.append('};')
    c.append('const wn_taste_t WN_TASTE[WN_NTASTE] = {')
    c += ['    {%s, %s},' % (txt(t[1], t[2]), txt(t[3], t[4])) for t in d.TASTE]
    c.append('};')
    c.append('const wn_txt_t WN_GLASS[WN_NGLASS] = {')
    c += ['    %s,' % txt(g[1], g[2]) for g in d.GLASSES]
    c.append('};')
    c.append('const char *const WN_PIC[WN_NPIC] = {')
    c += ['    "%s",' % p for p in P]
    c.append('};')
    open(os.path.join(APP, 'wn_data.h'), 'w', encoding='utf-8', newline='\n').write('\n'.join(h) + '\n')
    open(os.path.join(APP, 'wn_data.c'), 'w', encoding='utf-8', newline='\n').write('\n'.join(c) + '\n')
    print('wn_data: %d styles, %d grapes, %d regions, %d pictures' % (len(d.STYLES), len(d.GRAPES), len(d.REGIONS),
                                                                       len(P)))


if __name__ == '__main__':
    main()
