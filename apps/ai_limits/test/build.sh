#!/bin/sh
# The host test of AI LIMITS (test_ai_limits.c) for the 3.49 (640 x 172) and the 320 x 240 frame, then PNG pictures, then
# a syntax check of the script of the setup page (node, when it is there).
#   sh apps/ai_limits/test/build.sh
# clang from PATH (on a PC with no LLVM: the zig wrapper of the skill tfn-usb-app-install, scripts/hostbin/).
# SAN = the sanitizers (default: UBSan that traps; with a real clang on Linux: SAN="-fsanitize=address,undefined").
set -e
cd "$(dirname "$0")"
R=../../..
M=$R/main
H=$R/tests/host
Q=${QRCODE:-$R/managed_components/espressif__qrcode}  # (after an ESP-IDF build; QRCODE= another copy)
CC=${CC:-clang}
SAN=${SAN:--fsanitize=undefined -fsanitize-trap=undefined}
F="-g -O1 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -Wno-unused-function $SAN"
SRC="test_ai_limits.c $M/gfx.c $M/mfont.c $M/uikit.c $M/kfont.c $M/qr.c $M/tz.c $Q/esp_qrcode_main.c $Q/esp_qrcode_wrapper.c $Q/qrcodegen.c"
INC="-I inc -I $H/common -I $M -I $R/libs -I $Q/include -I $Q"
mkdir -p out
rm -f out/*.raw out/*.png
$CC $F -I $H/inc349 $INC -o test_349.exe $SRC -lm
$CC $F -I $H/incs3 $INC -o test_s3.exe $SRC -lm
./test_349.exe out 349
./test_s3.exe out s3
python $H/png.py out > /dev/null
echo "pictures: $(ls out/*.png | wc -l) in apps/ai_limits/test/out/"
# the script of the setup page (a C string of al_web.inc): node must read it
python - ../al_web.inc out/page.html out/page.js <<'EOF'
import re, sys
src = open(sys.argv[1], encoding='utf-8').read()
body = src.split('static const char AL_PAGE[] =', 1)[1].split(';\n', 1)[0]
page = ''.join(re.findall(r'"((?:[^"\\]|\\.)*)"', body))
page = page.encode().decode('unicode_escape')
open(sys.argv[2], 'w', encoding='utf-8').write(page)
open(sys.argv[3], 'w', encoding='utf-8').write(page.split('<script>', 1)[1].split('</script>', 1)[0])
print('setup page: %d bytes' % len(page))
EOF
if command -v node > /dev/null; then node --check out/page.js && echo "setup page script: OK (node --check)"; fi
