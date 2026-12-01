#!/usr/bin/env python3
"""Make apps/ai_limits/al_roots.inc: the root certificates that AI LIMITS trusts for its HTTPS calls.

An app file cannot use the certificate bundle of the firmware (esp_crt_bundle_attach is not in the ABI). A list of PEM
roots in cert_pem does not work either: esp_tls parses each root at each connection, and each parsed root is a block of
2 KB or less, which this firmware puts in the internal RAM (CONFIG_SPIRAM_MALLOC_ALWAYSINTERNAL 2048). With 15 roots
the internal RAM ran out on the board (mbedtls_ssl_setup -0x008D, PSA_ERROR_INSUFFICIENT_MEMORY: the
hardware SHA driver could not get its DMA memory). So the app does what the bundle does: a CA callback finds the one
root whose subject is the issuer of a certificate of the server, and parses only that one, in place (no copy).
This file gives each root as DER, with the place of its subject name in the DER.

The hosts and their chains (at the last run of the tool):
    api.anthropic.com, chatgpt.com          Google Trust Services WE1 -> GTS Root R4 (-> GlobalSign Root CA)
    platform.claude.com, auth.openai.com    Let's Encrypt YE1/YE2 -> Root YE -> ISRG Root X2 (-> ISRG Root X1)
The other roots of the list are the big CAs of these CDNs, so a change of CA does not stop the app.

    python apps/ai_limits/tools/mk_roots.py

The source: the Mozilla list of certifi (the copy in pip). GlobalSign Root CA (R1) is not in it now; on Windows the
tool takes it from the root store of the system when it is there.
"""
import base64
import os
import re
import ssl
import sys

ROOTS = [
    'ISRG Root X1', 'ISRG Root X2',                         # Let's Encrypt
    'GTS Root R1', 'GTS Root R2', 'GTS Root R3', 'GTS Root R4',   # Google Trust Services (Cloudflare, Google)
    'GlobalSign Root CA',                                   # (R1: it signs GTS Root R4 in the chains above)
    'DigiCert Global Root CA', 'DigiCert Global Root G2',
    'Amazon Root CA 1', 'Amazon Root CA 3',
    'USERTrust RSA Certification Authority', 'USERTrust ECC Certification Authority',
    'SSL.com Root Certification Authority RSA', 'SSL.com Root Certification Authority ECC',
]

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, '..', 'al_roots.inc')


def certifi_ders():
    try:
        import certifi
        path = certifi.where()
    except ImportError:
        from pip._vendor import certifi
        path = certifi.where()
    text = open(path, encoding='utf-8').read()
    out = {}
    for m in re.finditer(r'# Label: "([^"]+)"\n(?:#[^\n]*\n)*-----BEGIN CERTIFICATE-----\n(.*?)-----END CERTIFICATE-----',
                         text, re.S):
        out[m.group(1)] = base64.b64decode(''.join(m.group(2).split()))
    return out


def windows_der(cn):
    """A root of the Windows store by its common name (None: not there, or not Windows)."""
    if not hasattr(ssl, 'enum_certificates'):
        return None
    for der, enc, trust in ssl.enum_certificates('ROOT'):
        if enc != 'x509_asn':
            continue
        try:
            subj = der[slice(*subject_span(der))]
        except (ValueError, IndexError):
            continue
        for m in re.finditer(rb'\x06\x03\x55\x04\x03[\x0c\x13](.)', subj):
            n = m.group(1)[0]
            if subj[m.end():m.end() + n].decode('latin-1') == cn:
                return bytes(der)
    return None


def tlv(b, i):
    """(tag, start of the value, end of the value) of the DER element at i"""
    tag, n = b[i], b[i + 1]
    if n & 0x80:
        k = n & 0x7f
        n = int.from_bytes(b[i + 2:i + 2 + k], 'big')
        start = i + 2 + k
    else:
        start = i + 2
    return tag, start, start + n


def subject_span(der):
    """(start, end) of the subject Name (the whole SEQUENCE, with its tag) in a certificate"""
    tag, c0, _ = tlv(der, 0)                    # Certificate
    tag, t0, t1 = tlv(der, c0)                  # TBSCertificate
    i = t0
    names = []
    while i < t1:
        tag, v0, v1 = tlv(der, i)
        if tag == 0x30:
            names.append((i, v1))
        i = v1
    # the SEQUENCEs of the TBS: signature, issuer, validity, subject, subjectPublicKeyInfo, ...
    if len(names) < 5:
        raise ValueError('not a certificate')
    return names[3]


def issuer_span(der):
    tag, c0, _ = tlv(der, 0)
    tag, t0, t1 = tlv(der, c0)
    i, names = t0, []
    while i < t1:
        tag, v0, v1 = tlv(der, i)
        if tag == 0x30:
            names.append((i, v1))
        i = v1
    return names[1]


VECTOR_HOSTS = ['api.anthropic.com', 'platform.claude.com', 'auth.openai.com', 'chatgpt.com']


def vectors(out_path):
    """--vectors: the chains that the four hosts send now (openssl s_client -showcerts), as the host test data: for
    each certificate its subject CN and its issuer name (DER). The test checks that the callback finds the right root."""
    import subprocess
    rows, k = [], 0
    for h in VECTOR_HOSTS:
        r = subprocess.run(['openssl', 's_client', '-connect', h + ':443', '-servername', h, '-showcerts'],
                           input=b'', capture_output=True, timeout=30)
        pems = re.findall(rb'-----BEGIN CERTIFICATE-----\r?\n(.*?)-----END CERTIFICATE-----', r.stdout, re.S)
        for p in pems:
            der = base64.b64decode(b''.join(p.split()))
            s0, s1 = subject_span(der)
            i0, i1 = issuer_span(der)
            m = re.search(rb'\x06\x03\x55\x04\x03[\x0c\x13](.)', der[s0:s1])
            name = der[s0:s1][m.end():m.end() + m.group(1)[0]].decode('latin-1') if m else '?'
            mi = re.search(rb'\x06\x03\x55\x04\x03[\x0c\x13](.)', der[i0:i1])
            iname = der[i0:i1][mi.end():mi.end() + mi.group(1)[0]].decode('latin-1') if mi else '?'
            hexs = ', '.join('0x%02x' % x for x in der[i0:i1])
            rows.append('static const uint8_t AL_V%d[] = {%s};  // %s: %s, issuer %s' % (k, hexs, h, name, iname))
            rows.append('#define AL_V%d_ISSUER "%s"' % (k, iname))
            k += 1
    with open(out_path, 'w', newline='\n') as f:
        f.write('// The issuers of the certificates that the hosts of AI LIMITS sent (made by ../tools/mk_roots.py --vectors;\n'
                '// do not edit): the host test finds their roots with the code of the CA callback.\n')
        f.write('\n'.join(rows) + '\n')
        f.write('static const uint8_t *const AL_VEC[] = {%s};\n' % ', '.join('AL_V%d' % i for i in range(k)))
        f.write('static const int AL_VEC_LEN[] = {%s};\n' % ', '.join('(int)sizeof AL_V%d' % i for i in range(k)))
        f.write('static const char *const AL_VEC_ISSUER[] = {%s};\n' % ', '.join('AL_V%d_ISSUER' % i for i in range(k)))
        f.write('#define AL_NVEC %d\n' % k)
    print('%s: %d certificates of %d hosts' % (os.path.relpath(out_path), k, len(VECTOR_HOSTS)))


def main():
    if '--vectors' in sys.argv:
        vectors(os.path.join(HERE, '..', 'test', 'al_chains.inc'))
        return 0
    have = certifi_ders()
    rows, arrays = [], []
    total = 0
    for name in ROOTS:
        der = have.get(name) or windows_der(name)
        if not der:
            print('NOTE: %s is not in certifi or in the store of this PC: left out' % name)
            continue
        s0, s1 = subject_span(der)
        i0, i1 = issuer_span(der)
        assert der[s0] == 0x30 and der[s0:s1] == der[i0:i1], '%s: not self-signed?' % name
        k = len(rows)
        hexs = ', '.join('0x%02x' % x for x in der)
        lines = []
        while hexs:
            cut = hexs[:114]
            if len(hexs) > 114:
                cut = cut[:cut.rfind(',') + 1]
            lines.append('    ' + cut.strip())
            hexs = hexs[len(cut):].lstrip()
        arrays.append('static const uint8_t AL_ROOT_%d[%d] = {  // %s\n%s\n};' % (k, len(der), name, '\n'.join(lines)))
        rows.append('    {AL_ROOT_%d, %d, %d, %d, "%s"},' % (k, len(der), s0, s1 - s0, name))
        total += len(der)
    out = ['// The root certificates of AI LIMITS (made by tools/mk_roots.py; do not edit): the DER of each root and the',
           '// place of its subject name in it. The CA callback of al_auth.inc parses only the root that a server needs.',
           'typedef struct {',
           '    const uint8_t *der;',
           '    uint16_t len, subj_off, subj_len;',
           '    const char *name;',
           '} al_root_t;', '']
    out += arrays
    out += ['', 'static const al_root_t AL_ROOTS[] = {'] + rows + ['};', '#define AL_NROOTS %d' % len(rows), '']
    with open(OUT, 'w', newline='\n') as f:
        f.write('\n'.join(out))
    print('%s: %d roots, %d bytes of DER' % (os.path.relpath(OUT), len(rows), total))
    return 0 if len(rows) >= len(ROOTS) - 1 else 1


if __name__ == '__main__':
    sys.exit(main())
