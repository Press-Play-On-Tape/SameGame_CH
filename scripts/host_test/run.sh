#!/bin/sh
# Plays SameGame on this computer (not the board): an autopilot through every
# screen, saving a frame of each to scripts/host_test/shots/*.ppm (and .png,
# 2x, if python3 has Pillow). See main.cpp for what it checks.
#
#     sh scripts/host_test/run.sh        (from anywhere)
#
# inc/ stands in for the CHGame library. UBSan traps rather than reports:
# its report printer crashes on this Mac.
set -e
cd "$(dirname "$0")"
rm -rf shots; mkdir -p shots
clang++ -std=c++17 -O1 -g -fsanitize=undefined -fsanitize-trap=undefined -Wall -Wno-unused-function \
    -Iinc -I../.. main.cpp $(find ../../src -name '*.cpp') -o samegame_host
./samegame_host
python3 -c "
import glob
from PIL import Image
for p in glob.glob('shots/*.ppm'): Image.open(p).resize((256, 256), Image.NEAREST).save(p[:-4] + '.png')
" 2>/dev/null || true
