# RECIPES: make the data pack of the SD card (/sdcard/recipes/) from the chosen photos (photos.json: the file, the
# licence, the focus point of each). Each picture is cut to the exact size of its place in each layout (a cover fit
# around the focus point), made smaller with Lanczos, sharpened a little, and written as RCP1: "RCP1", u16 w, u16 h,
# u32 the zlib length, then the RGB565 values high byte first (the byte order of the frame buffer) with zlib. A fine
# random dither before the 5/6/5 cut keeps the soft gradients smooth. It writes pack.txt and SOURCES.md (the credits).
#   python tools/mk_pack.py <photos folder with photos.json> <out folder>/recipes
import json
import os
import struct
import sys
import zlib

import numpy as np
from PIL import Image, ImageEnhance, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import mk_data  # noqa: E402  (the dish ids and the techniques)

# the sizes of the places: the dish pictures and the step pictures (the names in the app: rc_pic.inc)
DISH = {'c': (140, 88), 'hb': (236, 172), 'hx': (320, 120), 'ht': (300, 240), 'tb': (704, 190), 'tx': (352, 264),
        'tt': (704, 396), 'kb': (192, 192), 'kp': (192, 176), 'kx': (352, 84), 'kt': (300, 380)}
TECH = {'kb': (192, 192), 'kp': (192, 176), 'kx': (352, 84), 'kt': (300, 380)}


def cover(im, w, h, fx, fy):
    sw, sh = im.size
    k = max(w / sw, h / sh)
    nw, nh = max(w, int(round(sw * k))), max(h, int(round(sh * k)))
    big = im.resize((nw, nh), Image.LANCZOS)
    x = int(round(fx * nw - w / 2))
    y = int(round(fy * nh - h / 2))
    x = min(max(0, x), nw - w)
    y = min(max(0, y), nh - h)
    return big.crop((x, y, x + w, y + h))


def finish(im):
    im = im.filter(ImageFilter.UnsharpMask(radius=1.2, percent=60, threshold=2))
    im = ImageEnhance.Color(im).enhance(1.08)
    im = ImageEnhance.Contrast(im).enhance(1.04)
    return im


def rcp(im, seed):
    a = np.asarray(im.convert('RGB'), dtype=np.float32)
    rng = np.random.default_rng(seed)
    n = rng.uniform(-0.5, 0.5, a.shape[:2])
    r = np.clip((a[..., 0] / 255 * 31) + n, 0, 31).round().astype(np.uint16)
    g = np.clip((a[..., 1] / 255 * 63) + n, 0, 63).round().astype(np.uint16)
    b = np.clip((a[..., 2] / 255 * 31) + n, 0, 31).round().astype(np.uint16)
    c = (r << 11) | (g << 5) | b
    raw = c.astype('>u2').tobytes()
    z = zlib.compress(raw, 9)
    return b'RCP1' + struct.pack('<HHI', im.width, im.height, len(z)) + z


def main():
    src, out = sys.argv[1], sys.argv[2]
    photos = json.load(open(os.path.join(src, 'photos.json'), encoding='utf-8'))
    os.makedirs(out, exist_ok=True)
    ing, dishes, faults = mk_data.gather()
    ids = [d['id'] for d in dishes]
    missing, n, total = [], 0, 0
    jobs = [('d', i, DISH) for i in ids] + [('k', t, TECH) for t in mk_data.TECH]
    for kind, name, sizes in jobs:
        p = photos.get(name)
        if not p:
            missing.append(name)
            continue
        im = Image.open(os.path.join(src, p['file'])).convert('RGB')
        fx, fy = p.get('focus', [0.5, 0.5])
        for v, (w, h) in sizes.items():
            data = rcp(finish(cover(im, w, h, fx, fy)), zlib.crc32((name + v).encode()) & 0xFFFF)
            fn = os.path.join(out, '%s_%s_%s.rcp' % (kind, name, v))
            with open(fn, 'wb') as f:
                f.write(data)
            n += 1
            total += len(data)
    with open(os.path.join(out, 'pack.txt'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('RECIPES data pack 1\n%d pictures\n' % n)
    lines = ['# The photos of RECIPES', '', 'Each photo is a free-licence photo from Wikimedia Commons (or Openverse). The app '
             'shows a part of it, made smaller.', '', '| Picture | Author | Licence | Source |', '| --- | --- | --- | --- |']
    for kind, name, sizes in jobs:
        p = photos.get(name)
        if p:
            lines.append('| %s | %s | [%s](%s) | %s |' % (name, p.get('artist', '').replace('|', '/'), p.get('license', ''),
                                                       p.get('license_url', ''), p.get('page', '')))
    with open(os.path.join(out, 'SOURCES.md'), 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(lines) + '\n')
    print('pack: %d pictures, %.1f MB; no photo: %s' % (n, total / 1e6, ', '.join(missing) or 'none'))


if __name__ == '__main__':
    main()
