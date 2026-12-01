# WINE HELPER: find candidate photos with a free licence on Wikimedia Commons for each picture of the pack. For each
# picture: the lead photo of its Wikipedia page (when it has one) and the first results of a Commons file search. Only
# files with CC0, Public domain, CC BY or CC BY-SA stay. It writes <work>/cand.json and small previews
# <work>/cand/<pic>_<n>.jpg, and contact sheets <work>/cand_sheet_<k>.png for a person to choose (pick.json).
#   python -I pics_find.py <work folder> [pic ids]
import io
import json
import os
import sys
import time
import urllib.parse
import urllib.request

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import wn_db  # noqa: E402

UA = 'wine-guide-pack-builder/1.0 (offline app; no contact)'
OK_LIC = ('cc0', 'public domain', 'pd', 'cc by', 'cc-by', 'cc by-sa', 'cc-by-sa')

# the search words of each picture: (the Wikipedia page or None, the Commons search)
SEARCH = {
    'f_meat': (None, 'grilled steak plate'), 'f_poultry': ('Roast chicken', 'roast chicken'),
    'f_fish': (None, 'grilled fish plate'), 'f_spicy': (None, 'spicy curry chili dish'),
    'f_cheese': ('Cheese platter', 'cheese platter'), 'f_pasta': ('Pizza Margherita', 'spaghetti tomato sauce'),
    'f_veg': ('Israeli salad', 'fresh salad bowl'), 'f_dessert': ('Chocolate cake', 'chocolate dessert'),
    'f_nofood': (None, 'glass of red wine'), 'o_everyday': (None, 'family dinner table'),
    'o_celebrate': (None, 'champagne toast glasses'), 'o_bbq': (None, 'barbecue grill meat skewers'),
    'o_romantic': (None, 'candlelight dinner table'), 'o_gift': (None, 'wine bottle gift'),
    'o_holiday': ('Passover Seder', 'shabbat dinner table'),
}
for g in wn_db.GRAPES:
    SEARCH[g[4]] = (g[1].split(' /')[0], g[1].split(' /')[0] + ' grapes')
REG_Q = {
    'r_galilee': 'vineyard Galilee', 'r_golan': 'vineyard Golan Heights', 'r_judean': 'vineyard Judean Hills',
    'r_negev': 'vineyard Negev', 'r_bordeaux': 'vineyard Bordeaux chateau', 'r_burgundy': 'vineyard Burgundy Cote',
    'r_beaujolais': 'vineyard Beaujolais', 'r_champagne': 'vineyard Champagne Marne', 'r_rhone': 'vineyard Rhone Hermitage',
    'r_provence': 'vineyard Provence', 'r_loire': 'vineyard Sancerre', 'r_alsace': 'vineyard Alsace village',
    'r_mosel': 'Mosel vineyards river', 'r_rioja': 'vineyard Rioja', 'r_riasbaixas': 'vineyard Rias Baixas',
    'r_penedes': 'vineyard Penedes', 'r_jerez': 'vineyard Jerez albariza', 'r_tuscany': 'vineyard Chianti Tuscany',
    'r_piedmont': 'vineyard Langhe Barolo', 'r_veneto': 'Valdobbiadene vineyards prosecco hills',
    'r_emilia': 'vineyard Emilia-Romagna Lambrusco', 'r_douro': 'Douro valley vineyards terraces',
    'r_austria': 'Wachau vineyards Danube', 'r_tokaj': 'Tokaj vineyard', 'r_mendoza': 'vineyard Mendoza Andes',
    'r_barossa': 'Barossa Valley vineyard', 'r_california': 'Napa Valley vineyard',
    'r_marlborough': 'Marlborough vineyard New Zealand',
}
for k, q in REG_Q.items():
    SEARCH[k] = (None, q)
# the pictures with no good first result: other words (the grapes Argaman and Marawi have no free photo of their own:
# a photo of grapes of the Land of Israel)
SEARCH.update({
    'r_veneto': (None, 'Valdobbiadene'), 'r_judean': (None, 'vineyard Tzora'), 'r_negev': (None, 'Negev vineyard'),
    'g_marawi': (None, 'Hebron grapes'), 'g_argaman': (None, 'red grapes Israel vineyard'),
    'r_california': (None, 'Napa Valley vineyards autumn'),
})


def get(url, tries=4):
    """One GET with a wait between the requests and a long wait after a 429 (too many requests)."""
    for i in range(tries):
        try:
            time.sleep(3.0)
            req = urllib.request.Request(url, headers={'User-Agent': UA})
            return urllib.request.urlopen(req, timeout=30).read()
        except Exception as e:  # noqa: BLE001
            if i == tries - 1:
                raise
            wait = 25 * (i + 1) if '429' in str(e) else 3 + 3 * i
            print('  wait %d s (%s) %s' % (wait, str(e)[:30], url[:140]), flush=True)
            time.sleep(wait)


def api(host, **q):
    q.update(format='json')
    return json.loads(get('https://%s/w/api.php?%s' % (host, urllib.parse.urlencode(q))))


def lead_file(page):
    r = api('en.wikipedia.org', action='query', prop='pageimages', piprop='name', titles=page, redirects=1)
    for p in r['query']['pages'].values():
        if 'pageimage' in p:
            return 'File:' + p['pageimage']
    return None


def search_files(q, n=5):
    r = api('commons.wikimedia.org', action='query', list='search', srsearch=q + ' filetype:bitmap', srnamespace=6,
            srlimit=n)
    return [x['title'] for x in r['query']['search']]


def info(files):
    r = api('commons.wikimedia.org', action='query', prop='imageinfo', titles='|'.join(files),
            iiprop='url|extmetadata|size|mime', iiurlwidth=500)
    out = {}
    for p in r.get('query', {}).get('pages', {}).values():
        if 'imageinfo' not in p:
            continue
        ii = p['imageinfo'][0]
        md = ii.get('extmetadata', {})
        lic = md.get('LicenseShortName', {}).get('value', '')
        out[p['title']] = dict(file=p['title'], thumb=ii.get('thumburl'), w=ii.get('width'), h=ii.get('height'),
                               mime=ii.get('mime'), lic=lic, licurl=md.get('LicenseUrl', {}).get('value', ''),
                               artist=md.get('Artist', {}).get('value', ''), page=ii.get('descriptionurl'))
    return out


def lic_ok(lic):
    l = lic.lower()
    return any(l.startswith(x) for x in OK_LIC) and 'nc' not in l and 'nd' not in l


def main():
    work = sys.argv[1]
    only = sys.argv[2:]
    os.makedirs(os.path.join(work, 'cand'), exist_ok=True)
    cpath = os.path.join(work, 'cand.json')
    cand = json.load(open(cpath, encoding='utf-8')) if os.path.exists(cpath) else {}
    for pid, (page, q) in SEARCH.items():
        if only and pid not in only:
            continue
        if pid in cand and not only:
            continue
        files = []
        if page:
            try:
                f = lead_file(page)
                if f:
                    files.append(f)
            except Exception as e:  # noqa: BLE001
                print('lead', pid, e)
        files += [f for f in search_files(q, 6) if f not in files]
        if len(files) < 2:  # few results: the words with no first word ("vineyard Judean Hills" -> "Judean Hills")
            files += [f for f in search_files(q.split(' ', 1)[-1], 6) if f not in files]
        inf = info(files[:6])
        got = []
        for f in files[:6]:
            m = inf.get(f)
            # (an original under 500 px comes as the file itself: the file server refuses many of those requests)
            if not m or not m['thumb'] or not lic_ok(m['lic']) or m['mime'] not in ('image/jpeg', 'image/png') or \
                    (m['w'] or 0) < 500 or 'unscaled' in m['thumb']:
                continue
            n = len(got)
            try:
                data = get(m['thumb'])
                os.makedirs(os.path.join(work, 'full'), exist_ok=True)
                open(os.path.join(work, 'full', '%s_%d.jpg' % (pid, n)), 'wb').write(data)
                im = Image.open(io.BytesIO(data)).convert('RGB')
            except Exception as e:  # noqa: BLE001
                print('img', pid, e)
                continue
            im.thumbnail((200, 200))
            im.save(os.path.join(work, 'cand', '%s_%d.jpg' % (pid, n)), quality=85)
            got.append(m)
            if len(got) >= 2:
                break
        cand[pid] = got
        print(pid, len(got), flush=True)
        json.dump(cand, open(cpath, 'w', encoding='utf-8'), indent=1, ensure_ascii=False)
        time.sleep(0.5)
    sheets(work, cand)


def sheets(work, cand):
    ids = list(cand)
    per = 12
    for k in range(0, len(ids), per):
        sh = Image.new('RGB', (5 * 204 + 120, per * 204), (30, 30, 30))
        d = ImageDraw.Draw(sh)
        for r, pid in enumerate(ids[k:k + per]):
            d.text((4, r * 204 + 90), pid, fill=(255, 255, 0))
            for n in range(len(cand[pid])):
                p = os.path.join(work, 'cand', '%s_%d.jpg' % (pid, n))
                if os.path.exists(p):
                    im = Image.open(p)
                    sh.paste(im, (120 + n * 204, r * 204))
                    d.text((122 + n * 204, r * 204 + 2), str(n), fill=(255, 0, 0))
        sh.save(os.path.join(work, 'cand_sheet_%d.png' % (k // per)))


if __name__ == '__main__':
    main()
