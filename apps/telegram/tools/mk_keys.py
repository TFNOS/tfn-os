# TELEGRAM: the RSA public keys of the Telegram servers (the PEM text of telethon/crypto/rsa.py of the Telethon
# repository, MIT, read as data) -> apps/telegram/tg_keys.inc: n (256 bytes, big endian), e, and the fingerprint (the
# low 64 bits of SHA1(n as a TL string + e as a TL string)). The server says in resPQ which fingerprints it takes.
#   python apps/telegram/tools/mk_keys.py <rsa.py of Telethon> [--out <folder>]   (default: apps/telegram)
import argparse, base64, hashlib, os, re, struct
H = os.path.dirname(os.path.abspath(__file__))
ap = argparse.ArgumentParser()
ap.add_argument('rsa')
ap.add_argument('--out', default=os.path.join(H, '..'))
args = ap.parse_args()
txt = open(args.rsa, encoding='utf-8').read()
pems = [(m.group(1), m.start()) for m in re.finditer(r'-----BEGIN RSA PUBLIC KEY-----(.*?)-----END RSA PUBLIC KEY-----', txt, re.S)]
# the keys of the first loop of the file are new (RSA_PAD); the keys of the second loop are old (SHA1 + data + random)
split = txt.index('add_key(pub, old=False)')


def der_int(b, i):
    assert b[i] == 2
    n = b[i + 1]
    i += 2
    if n & 0x80:
        k = n & 0x7f
        n = int.from_bytes(b[i:i + k], 'big')
        i += k
    return int.from_bytes(b[i:i + n], 'big'), i + n


def tl_bytes(x):
    b = x.to_bytes((x.bit_length() + 7) // 8, 'big')
    if len(b) < 254:
        r = bytes([len(b)]) + b
    else:
        r = bytes([254]) + len(b).to_bytes(3, 'little') + b
    return r + b'\0' * (-len(r) % 4)


rows = []
for p, at in pems:
    old = at > split
    d = base64.b64decode(''.join(p.split()))
    assert d[0] == 0x30
    i = 2 if d[1] < 0x80 else 2 + (d[1] & 0x7f)
    n, i = der_int(d, i)
    e, i = der_int(d, i)
    fp = struct.unpack('<q', hashlib.sha1(tl_bytes(n) + tl_bytes(e)).digest()[-8:])[0] & 0xFFFFFFFFFFFFFFFF
    rows.append((fp, n, e, old))
    print('key %016x  bits %d  e %d  %s' % (fp, n.bit_length(), e, 'old' if old else 'new'))
out = ['// TELEGRAM: the RSA public keys of the Telegram servers (made by tools/mk_keys.py; do not edit)',
       'typedef struct { uint64_t fp; uint32_t e; uint8_t old; uint8_t n[256]; } tg_rsa_t;   // old: SHA1 + data + random, no RSA_PAD',
       'static const tg_rsa_t TG_RSA[%d] = {' % len(rows)]
for fp, n, e, old in rows:
    nb = n.to_bytes(256, 'big')
    out.append('    {0x%016xULL, %d, %d, {%s}},' % (fp, e, old, ','.join('%d' % x for x in nb)))
out.append('};')
open(os.path.join(args.out, 'tg_keys.inc'), 'w', newline='\n').write('\n'.join(out) + '\n')
print(len(rows), 'keys')
