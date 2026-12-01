# HOME FRONT: the places and the areas of Pikud HaOref (apps/home_front/hf_places.inc) from the district lists of
# the site (districts_heb.json, districts_eng.json). The Hebrew name of a place is the name in the alerts (the match);
# the English name is for the screen; shelter = the seconds to the protected space (migun_time).
#   python apps/home_front/tools/mk_places.py [<folder with the two files>]   (no folder: the files from the site)
import json
import os
import sys
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(os.path.join(HERE, "..", "hf_places.inc"))
SITE = "https://www.oref.org.il/districts/districts_%s.json"


def load(lang):
    if len(sys.argv) > 1:
        return json.load(open(os.path.join(sys.argv[1], "districts_%s.json" % lang), encoding="utf-8-sig"))
    rq = urllib.request.Request(SITE % lang, headers={"Referer": "https://www.oref.org.il/", "User-Agent": "Mozilla/5.0"})
    return json.loads(urllib.request.urlopen(rq, timeout=30).read().decode("utf-8-sig"))


def cstr(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


he = {x["id"]: x for x in load("heb")}
en = {x["id"]: x for x in load("eng")}
assert set(he) == set(en), "the two lists have other places"
areas = {}
for i, x in he.items():
    areas.setdefault(x["areaid"], [x["areaname"], en[i]["areaname"]])
aids = sorted(areas, key=lambda a: areas[a][0])                 # (the order of the Hebrew names)
aix = {a: k for k, a in enumerate(aids)}
places = sorted(he, key=lambda i: (aix[he[i]["areaid"]], he[i]["label_he"]))
for i in places:
    assert len(he[i]["label_he"].encode()) < 64, he[i]["label_he"]      # (OREF_LABEL in libs/oref/oref_core.inc)
L = ["// HOME FRONT: the places of Pikud HaOref (made by apps/home_front/tools/mk_places.py from the district lists of",
     "// www.oref.org.il; do not edit). The places are in the order of their area, then of their Hebrew name.",
     "typedef struct { const char *name[2]; } hf_area_t;        // English, Hebrew",
     "typedef struct { uint8_t area; uint8_t shelter; const char *name[2]; } hf_place_t;   // shelter: seconds",
     "#define HF_NAREA %d" % len(aids), "#define HF_NPLACE %d" % len(places),
     "static const hf_area_t HF_AREAS[HF_NAREA] = {"]
for a in aids:
    L.append("    {{%s, %s}}," % (cstr(areas[a][1]), cstr(areas[a][0])))
L.append("};")
L.append("static const hf_place_t HF_PLACES[HF_NPLACE] = {")
for i in places:
    L.append("    {%d, %d, {%s, %s}}," % (aix[he[i]["areaid"]], he[i]["migun_time"], cstr(en[i]["label"]), cstr(he[i]["label_he"])))
L.append("};")
# the first place of each area, and the English order of the areas and of the places in each area
first = [0] * (len(aids) + 1)
for k, a in enumerate(aids):
    first[k] = next(n for n, i in enumerate(places) if he[i]["areaid"] == a)
first[len(aids)] = len(places)
L.append("static const uint16_t HF_AREA0[HF_NAREA + 1] = {%s};" % ", ".join(map(str, first)))
L.append("static const uint8_t HF_AREA_EN[HF_NAREA] = {%s};" % ", ".join(
    str(k) for k in sorted(range(len(aids)), key=lambda k: areas[aids[k]][1])))
en_ord = []
for k in range(len(aids)):
    en_ord += sorted(range(first[k], first[k + 1]), key=lambda n: en[places[n]]["label"])
L.append("static const uint16_t HF_PLACE_EN[HF_NPLACE] = {%s};" % ", ".join(map(str, en_ord)))
L.append("")
open(OUT, "w", encoding="utf-8", newline="\n").write("\n".join(L))
print("wrote", OUT, len(aids), "areas,", len(places), "places")
