# WINE HELPER: make the data pack of the photos from the chosen candidates (pics_find.py writes cand.json; pick.json
# of this folder names the chosen candidate of each picture, default 0). For each picture: the photo at 500 px (a
# standard thumbnail size of Wikimedia), the middle part at 4:3, then <name>_l.wnp (480 x 360) and <name>_s.wnp
# (200 x 150): "WNP1", the width and the height (2 bytes, low byte first), RGB565 with the bytes swapped. Also
# credits.txt ("<name>|<author>, <licence>"), v1.txt, and SOURCES.md (the page, the author and the licence of each
# photo) next to this file.
#   python -I pics.py <work folder (cand.json, cache)> <out pack folder (.../wine)>
import html
import io
import json
import os
import re
import sys
import time
import unicodedata
import urllib.request

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import gen_c  # noqa: E402

UA = 'wine-guide-pack-builder/1.0 (offline app; no contact)'


def get(url, tries=4):
    for i in range(tries):
        try:
            time.sleep(1.5)
            return urllib.request.urlopen(urllib.request.Request(url, headers={'User-Agent': UA}), timeout=40).read()
        except Exception as e:  # noqa: BLE001
            if i == tries - 1:
                raise
            time.sleep(30 * (i + 1) if '429' in str(e) else 3)


def plain(s):
    """The author as plain ASCII text (the fonts of the board have no accents)."""
    s = html.unescape(re.sub(r'<[^>]+>', '', s or '')).strip()
    s = unicodedata.normalize('NFKD', s).encode('ascii', 'ignore').decode()
    s = re.sub(r'\s+', ' ', s).replace('|', '/')
    return (s[:60] + '...') if len(s) > 63 else (s or 'unknown')


def wnp(im, w, h, path):
    im = im.resize((w, h), Image.LANCZOS)
    a = np.asarray(im.convert('RGB')).astype(np.uint16)
    c = ((a[:, :, 0] >> 3) << 11) | ((a[:, :, 1] >> 2) << 5) | (a[:, :, 2] >> 3)
    with open(path, 'wb') as f:
        f.write(b'WNP1' + bytes([w & 255, w >> 8, h & 255, h >> 8]))
        f.write(c.astype('>u2').tobytes())


def crop43(im):
    w, h = im.size
    if w * 3 > h * 4:
        nw = h * 4 // 3
        return im.crop(((w - nw) // 2, 0, (w - nw) // 2 + nw, h))
    nh = w * 3 // 4
    top = max(0, (h - nh) // 2 - (h - nh) // 6)  # a little above the middle (the subject is often high)
    return im.crop((0, top, w, top + nh))


def main():
    work, out = sys.argv[1], sys.argv[2]
    os.makedirs(out, exist_ok=True)
    os.makedirs(os.path.join(work, 'full'), exist_ok=True)
    cand = json.load(open(os.path.join(work, 'cand.json'), encoding='utf-8'))
    pp = os.path.join(HERE, 'pick.json')
    pick = json.load(open(pp, encoding='utf-8')) if os.path.exists(pp) else {}
    creds, rows, miss = [], [], []
    for name in gen_c.pics():
        lst = cand.get(name) or []
        k = pick.get(name, 0)
        if k is None or k >= len(lst):
            miss.append(name)
            continue
        m = lst[k]
        cache = os.path.join(work, 'full', '%s_%d.jpg' % (name, k))
        if not os.path.exists(cache) or os.path.getsize(cache) < 1000:
            try:
                data = get(m['thumb'])
            except Exception as e:  # noqa: BLE001
                print(name, 'download:', str(e)[:60])
                miss.append(name)
                continue
            open(cache, 'wb').write(data)
        im = Image.open(cache).convert('RGB')
        im = crop43(im)
        wnp(im, 480, 360, os.path.join(out, name + '_l.wnp'))
        wnp(im, 200, 150, os.path.join(out, name + '_s.wnp'))
        who, lic = plain(m['artist']), plain(m['lic'])
        creds.append('%s|%s, %s' % (name, who, lic))
        rows.append('| %s | [%s](%s) | %s | %s |' % (name, m['file'].replace('|', '/'), m['page'], who, lic))
        print(name, im.size, lic, flush=True)
    open(os.path.join(out, 'credits.txt'), 'w', encoding='ascii', newline='\n').write('\n'.join(creds) + '\n')
    open(os.path.join(out, 'v1.txt'), 'w', newline='\n').write('WINE HELPER photo pack 1\n')
    md = ['# The photos of WINE HELPER', '',
          'The photos of the data pack (`/sdcard/wine`) come from Wikimedia Commons. Each one has a free licence',
          '(CC0, public domain, CC BY or CC BY-SA); the app shows the author and the licence under the photo and on',
          'the page PHOTO CREDITS. `tools/pics_find.py` finds the candidates, `tools/pick.json` names the chosen one,',
          '`tools/pics.py` makes the pack.', '',
          '| Picture | File (page) | Author | Licence |', '|---|---|---|---|'] + rows
    open(os.path.join(HERE, '..', 'SOURCES.md'), 'w', encoding='utf-8', newline='\n').write('\n'.join(md) + '\n')
    print('pack: %d photos, missing: %s' % (len(creds), ' '.join(miss) or 'none'))


if __name__ == '__main__':
    main()
