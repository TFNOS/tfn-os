# RECIPES: make rc_data.c (the tables of the app) from tools/dishes_a.py and tools/dishes_b.py (SCHEMA.md).
# It checks the data first (keys, units, lengths, signs) and stops at a fault.
#   python tools/mk_data.py
import importlib.util
import json
import os
import sys
import unicodedata

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'rc_data.c')

AREAS = ['veg', 'herb', 'meat', 'fish', 'dairy', 'bakery', 'grain', 'spice', 'pantry', 'sweet', 'nuts', 'frozen']
AREA_HE = ['ירקות ופירות', 'עשבי תיבול', 'קצביה', 'דגים', 'מקרר: חלב וביצים', 'מאפייה', 'אורז, קטניות ודגנים',
           'תבלינים', 'מזווה', 'אפייה ומתוקים', 'אגוזים ופירות יבשים', 'קפואים']
UNITS = ['g', 'kg', 'ml', 'l', 'cup', 'tbsp', 'tsp', 'pc', 'clove', 'bunch', 'pinch', 'can', 'pkg', 'slice',
         'handful', 'taste']
UNIT_HE = [('גרם', 'גרם'), ('ק"ג', 'ק"ג'), ('מ"ל', 'מ"ל'), ('ליטר', 'ליטר'), ('כוס', 'כוסות'), ('כף', 'כפות'),
           ('כפית', 'כפיות'), ("יח'", "יח'"), ('שן', 'שיני'), ('צרור', 'צרורות'), ('קורט', 'קורטים'),
           ('קופסה', 'קופסאות'), ('חבילה', 'חבילות'), ('פרוסה', 'פרוסות'), ('חופן', 'חופנים'), ('', '')]
KITCHENS = {'mar': 'מרוקאי', 'irq': 'עיראקי', 'kur': 'כורדי', 'yem': 'תימני', 'per': 'פרסי', 'tun': 'תוניסאי',
            'lub': 'לובי', 'ash': 'אשכנזי', 'arb': 'ערבי', 'bal': 'בלקני', 'tlv': 'תל אביבי'}
KINDS = {'soup': 'מרקים', 'main': 'עיקריות', 'side': 'תוספות ורחוב', 'bake': 'מאפים', 'sweet': 'קינוחים'}
TECH = ['chop', 'saute', 'fry', 'deepfry', 'simmer', 'boil', 'bake', 'roast', 'knead', 'roll', 'shape', 'stuff',
        'mix', 'blend', 'grill', 'soak', 'rice', 'rest', 'layer', 'serve', 'stir', 'syrup', 'spice', 'season']
BAD_SIGNS = set('()[]{}<>')


def load(name):
    p = os.path.join(HERE, name)
    spec = importlib.util.spec_from_file_location(name[:-3], p)
    m = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(m)
    return m


def cstr(s):
    return '"' + s.replace('\\', '\\\\').replace('"', '\\"') + '"'


def check_text(where, s, lo, hi, faults):
    if not isinstance(s, str):
        faults.append('%s: not a text' % where)
        return
    if not lo <= len(s) <= hi:
        faults.append('%s: %d characters (%d-%d): %s' % (where, len(s), lo, hi, s))
    if BAD_SIGNS & set(s):
        faults.append('%s: a bracket: %s' % (where, s))


def gather():
    ing, dishes, faults = {}, [], []
    for fn in ('dishes_a.py', 'dishes_b.py'):
        if not os.path.exists(os.path.join(HERE, fn)):
            faults.append('no file ' + fn)
            continue
        m = load(fn)
        for k, v in m.ING.items():
            if k in ing and ing[k] != tuple(v):
                faults.append('ING %s: two names %s / %s' % (k, ing[k], v))
            ing.setdefault(k, tuple(v))
        dishes += m.DISHES
    return ing, dishes, faults


def validate(ing, dishes, faults):
    ids = set()
    for k, (name, area) in ing.items():
        if area != 'none' and area not in AREAS:
            faults.append('ING %s: area %s' % (k, area))
        check_text('ING ' + k, name, 1, 24, faults)
    for d in dishes:
        w = d.get('id', '?')
        if w in ids:
            faults.append('two dishes ' + w)
        ids.add(w)
        if d['kitchen'] not in KITCHENS or d['kind'] not in KINDS:
            faults.append('%s: kitchen or kind' % w)
        check_text(w + ' name', d['name'], 2, 18, faults)
        check_text(w + ' intro', d['intro'], 30, 130, faults)
        check_text(w + ' tip', d.get('tip', ''), 0, 130, faults)
        keys = [i[0] for i in d['ings']]
        for i in d['ings']:
            key, qty, unit, det = i
            if key not in ing:
                faults.append('%s: no ING %s' % (w, key))
            if unit not in UNITS:
                faults.append('%s: unit %s' % (w, unit))
            if (qty is None) != (unit == 'taste'):
                faults.append('%s: qty/taste %s' % (w, key))
            check_text('%s detail %s' % (w, key), det, 0, 44, faults)
        for n, s in enumerate(d['steps']):
            check_text('%s step %d' % (w, n + 1), s['t'], 20, 180, faults)
            if s['k'] not in TECH:
                faults.append('%s step %d: tech %s' % (w, n + 1, s['k']))
            for k in s['i']:
                if k not in keys:
                    faults.append('%s step %d: ingredient %s not in the dish' % (w, n + 1, k))
    return faults


def credit(p):
    # the author in the letters of the fonts of the app (ASCII and Hebrew: the marks of other letters go), and the
    # licence
    if not p:
        return ''
    a = unicodedata.normalize('NFKD', p.get('artist', '') or 'unknown')
    a = ''.join(c for c in a if (32 <= ord(c) < 127 or 0x5D0 <= ord(c) <= 0x5EA) and c not in '()[]{}<>"')
    a = ' '.join(a.split())[:34] or 'unknown'
    return '%s · %s' % (a, p.get('license', ''))


def write(ing, dishes):
    order = list(KINDS)
    dishes = sorted(dishes, key=lambda d: (order.index(d['kind']), d['name']))
    keys = sorted(ing, key=lambda k: (AREAS.index(ing[k][1]) if ing[k][1] in AREAS else 99, ing[k][0]))
    kix = {k: n for n, k in enumerate(keys)}
    L = ['// RECIPES: the tables of the recipes (made by apps/recipes/tools/mk_data.py from tools/dishes_*.py; '
         'do not edit).', '#include "rc_data.h"', '']
    L.append('const rc_ing_t RC_ING[] = {')
    for k in keys:
        name, area = ing[k]
        L.append('    {%s, %s},  // %s' % (cstr(name), str(AREAS.index(area)) if area in AREAS else 'RC_AREA_NONE', k))
    L.append('};')
    L.append('const int RC_NING = %d;' % len(keys))
    di, st, si, dl = [], [], [], []
    for d in dishes:
        i0, s0 = len(di), len(st)
        keys_d = [i[0] for i in d['ings']]
        for key, qty, unit, det in d['ings']:
            di.append('    {%d, %d, %sf, %s},' % (kix[key], UNITS.index(unit), repr(float(qty)) if qty is not None
                                                  else '-1.0', cstr(det)))
        for s in d['steps']:
            j0 = len(si)
            for k in s['i']:
                si.append(keys_d.index(k))
            st.append('    {%s, %d, %d, %d, %d},' % (cstr(s['t']), j0, len(s['i']), TECH.index(s['k']), s['m']))
        dl.append('    {%s, %s, %s, %s, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d},' % (
            cstr(d['id']), cstr(d['name']), cstr(d['intro']), cstr(d.get('tip', '')), list(KITCHENS).index(d['kitchen']),
            order.index(d['kind']), d['level'], d['serves'], d['total'], d['active'], i0, len(d['ings']), s0,
            len(d['steps'])))
    L += ['const rc_di_t RC_DI[] = {'] + di + ['};']
    L += ['const rc_step_t RC_STEP[] = {'] + st + ['};']
    L += ['const uint8_t RC_SI[] = {', '    ' + ', '.join(str(x) for x in si) + ',', '};']
    L += ['const rc_dish_t RC_DISH[] = {'] + dl + ['};', 'const int RC_NDISH = %d;' % len(dishes)]
    L.append('const rc_unit_t RC_UNIT[RC_U_COUNT] = {' + ', '.join('{%s, %s}' % (cstr(a), cstr(b)) for a, b in UNIT_HE)
             + '};')
    L.append('const char *const RC_KITCHEN[] = {' + ', '.join(cstr(v) for v in KITCHENS.values()) + '};')
    L.append('const int RC_NKITCHEN = %d;' % len(KITCHENS))
    L.append('const char *const RC_KIND[] = {' + ', '.join(cstr(v) for v in KINDS.values()) + '};')
    L.append('const int RC_NKIND = %d;' % len(KINDS))
    L.append('const char *const RC_AREA[] = {' + ', '.join(cstr(v) for v in AREA_HE) + '};')
    L.append('const int RC_NAREA = %d;' % len(AREAS))
    L.append('const char *const RC_TECH[] = {' + ', '.join(cstr(v) for v in TECH) + '};')
    L.append('const int RC_NTECH = %d;' % len(TECH))
    # the credits of the photos (tools/photos.json): "<author> · <licence>" for each dish and each technique
    pj = os.path.join(HERE, 'photos.json')
    photos = json.load(open(pj, encoding='utf-8')) if os.path.exists(pj) else {}
    L.append('const char *const RC_CREDIT_D[] = {' + ', '.join(cstr(credit(photos.get(d['id']))) for d in dishes) + '};')
    L.append('const char *const RC_CREDIT_T[] = {' + ', '.join(cstr(credit(photos.get(t))) for t in TECH) + '};')
    with open(OUT, 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(L) + '\n')
    print('wrote %s: %d dishes, %d ingredients, %d steps, %d shop items' % (OUT, len(dishes), len(di), len(st),
                                                                          len(keys)))


def main():
    ing, dishes, faults = gather()
    faults = validate(ing, dishes, faults)
    if faults:
        print('\n'.join(faults))
        sys.exit('DATA FAULTS: %d' % len(faults))
    write(ing, dishes)


if __name__ == '__main__':
    main()
