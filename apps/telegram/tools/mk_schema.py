# TELEGRAM: the TL schema (schema/api.tl of layer 222 + schema/mtproto.tl, from the Telethon repository) as a compact
# table for the board: apps/telegram/tg_schema.inc (each constructor of a TYPE: its id and the kinds of its fields,
# sorted by id) and apps/telegram/tg_ids.h (the ids of all constructors; the field numbers of the constructors that the
# app reads). With the table the app reads the fields that it needs and skips all others (tg_tl.c).
#   python apps/telegram/tools/mk_schema.py <folder with api.tl and mtproto.tl> [--out <folder>]
# (the two files are in telethon_generator/data/ of the Telethon repository, MIT; default out: apps/telegram)
import argparse, os, re, zlib
H = os.path.dirname(os.path.abspath(__file__))
ap = argparse.ArgumentParser()
ap.add_argument('schema')
ap.add_argument('--out', default=os.path.join(H, '..'))
args = ap.parse_args()
OUT = args.out
LAYER = None

# the kinds of a field (tg_tl.h has the same numbers)
K = {'#': 1, 'int': 2, 'long': 3, 'double': 4, 'int128': 5, 'int256': 6, 'string': 7, 'bytes': 7, 'true': 8, 'obj': 9}
VEC, COND = 0x10, 0x40

# the constructors whose field numbers the app needs (tg_ids.h: TGF_<cons>_<field>)
FIELDS = '''message messageService messageEmpty peerUser peerChat peerChannel dialog dialogFolder
messages.dialogs messages.dialogsSlice messages.dialogsNotModified messages.messages messages.messagesSlice
messages.channelMessages messages.messagesNotModified user userEmpty chat chatForbidden chatEmpty channel
channelForbidden updates updatesCombined updateShort updateShortMessage updateShortChatMessage updateNewMessage
updateNewChannelMessage updatesTooLong auth.sentCode auth.sentCodeSuccess auth.authorization
auth.authorizationSignUpRequired account.password passwordKdfAlgoSHA256SHA256PBKDF2HMACSHA512iter100000SHA256ModPow
config dcOption updates.state updates.difference updates.differenceSlice updates.differenceEmpty
updates.differenceTooLong messageMediaPhoto messageMediaDocument messageFwdHeader rpc_error
messageMediaWebPage webPage messageReplyHeader document documentAttributeFilename documentAttributeAudio
documentAttributeVideo documentAttributeSticker'''.split()


def parse(path, only_types):
    global LAYER
    out = []
    sec = 'types'
    for ln in open(path, encoding='utf-8'):
        ln = ln.strip()
        m = re.match(r'^// LAYER (\d+)', ln)
        if m:
            LAYER = int(m.group(1))
        if not ln or ln.startswith('//'):
            continue
        if ln == '---functions---':
            sec = 'functions'
            continue
        if ln == '---types---':
            sec = 'types'
            continue
        if only_types and sec != 'types':
            continue
        m = re.match(r'^([a-zA-Z0-9_.]+)#([0-9a-f]+)\s*(.*?)\s*=\s*([^;]+);$', ln)
        if not m:
            continue
        name, cid, rest, res = m.group(1), int(m.group(2), 16), m.group(3), m.group(4).strip()
        if name == 'vector':                    # (the Vector of the core: tg_tl.c reads it by hand)
            continue
        params = []
        for tok in rest.split():
            if tok.startswith('{'):
                continue
            pn, pt = tok.split(':', 1)
            params.append((pn, pt))
        out.append((name, cid, params, res))
    return out


def enc(params):
    b = bytearray([len(params)])
    slots = {}
    for pn, pt in params:
        cond = None
        m = re.match(r'^(flags\d*)\.(\d+)\?(.*)$', pt)
        if m:
            cond = (slots[m.group(1)], int(m.group(2)))
            pt = m.group(3)
        vec = 0
        m = re.match(r'^[Vv]ector<(.*)>$', pt)
        if m:
            vec = VEC
            pt = m.group(1)
        if pt == '#':
            slots[pn] = len(slots)
            k = K['#']
        elif pt in K:
            k = K[pt]
        else:
            k = K['obj']                        # (a boxed object of any type; Bool, Object and X too)
        if pt.startswith('%') or (pt.split('.')[-1][0].islower() and pt not in K):   # (updates.State is boxed)
            raise ValueError('a bare type: %s %s' % (pn, pt))
        b.append(k | vec | (COND if cond else 0))
        if cond:
            assert cond[0] < 4 and cond[1] < 32
            b.append(cond[0] << 5 | cond[1])
    return bytes(b)


cons = parse(os.path.join(args.schema, 'api.tl'), True) + parse(os.path.join(args.schema, 'mtproto.tl'), True)
layer = LAYER
seen = {}
for c in cons:
    seen[c[1]] = c                              # (mtproto.tl after api.tl: the same id once)
cons = sorted(seen.values(), key=lambda c: c[1])
blob = bytearray()
offs = []
keep = []
for c in cons:
    try:
        d = enc(c[2])
    except ValueError as e:                     # (msg_container, future_salts: tg_mt.c reads them by hand)
        print('  not in the table:', c[0], '-', e)
        continue
    keep.append(c)
    offs.append(len(blob))
    blob += d
cons = keep
assert len(blob) < 65536

ids = ',\n'.join('    ' + ', '.join('0x%08x' % c[1] for c in cons[i:i + 8]) for i in range(0, len(cons), 8))
offl = ',\n'.join('    ' + ', '.join('%d' % o for o in offs[i:i + 16]) for i in range(0, len(offs), 16))
bl = ',\n'.join('    ' + ', '.join('%d' % x for x in blob[i:i + 24]) for i in range(0, len(blob), 24))
os.makedirs(OUT, exist_ok=True)
open(os.path.join(OUT, 'tg_schema.inc'), 'w', newline='\n').write(
    '// TELEGRAM: the TL table of layer %d (made by tools/mk_schema.py; do not edit)\n'
    '#define TG_LAYER %d\n#define TG_NCONS %d\n'
    'static const uint32_t TG_CONS[TG_NCONS] = {\n%s\n};\n'
    'static const uint16_t TG_OFF[TG_NCONS] = {\n%s\n};\n'
    'static const uint8_t TG_DESC[%d] = {\n%s\n};\n' % (layer, layer, len(cons), ids, offl, len(blob), bl))

hdr = ['#pragma once', '// TELEGRAM: the ids of the TL constructors of layer %d, and the field numbers of the ones that the' % layer,
       '// app reads (made by tools/mk_schema.py; do not edit)']
by = {c[0]: c for c in cons}
for name, cid, params, res in cons:
    hdr.append('#define TGC_%s 0x%08xu' % (name.replace('.', '_'), cid))
for f in FIELDS:
    c = by.get(f)
    if not c:
        raise SystemExit('no constructor ' + f)
    for i, (pn, pt) in enumerate(c[2]):
        hdr.append('#define TGF_%s_%s %d' % (f.replace('.', '_'), pn, i))
# the ids of the functions (the requests: tg_api.c writes them by hand)
FUNCS = '''auth.sendCode auth.signIn auth.checkPassword auth.logOut account.getPassword help.getConfig messages.getDialogs
messages.getHistory updates.getState updates.getDifference messages.getPeerDialogs'''.split()
allf = {c[0]: c for c in parse(os.path.join(args.schema, 'api.tl'), False)}
for f in FUNCS:
    c = allf.get(f)
    if not c:
        raise SystemExit('no function ' + f)
    hdr.append('#define TGM_%s 0x%08xu' % (f.replace('.', '_'), c[1]))
open(os.path.join(OUT, 'tg_ids.h'), 'w', newline='\n').write('\n'.join(hdr) + '\n')
print('layer', layer, 'constructors', len(cons), 'table', len(blob) + 6 * len(cons), 'bytes')
