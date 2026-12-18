#!/usr/bin/env python3
"""Builds src/images/Sprites.h and Sprites.cpp, the art of SameGame on CHGame.

    python3 scripts/make_art.py            (from the sketch folder)

Every picture is a PNG in art/, named as the game names it (art/Word_Play.png
is Images::Word_Play), drawn at the size it appears on the 128 x 128 screen.
Edit them freely and run this again. A PNG may be indexed in the game's
palette (PAL below, index 15 = clear) or RGB(A): RGB(A) colours go to the
nearest palette colour, and see-through pixels, or magenta (255, 0, 255), to
clear.

  Block_NN_<Colour>.png   the blocks: NN px square for each board size, one
                          for each colour. Leave the last row and column
                          clear: that is the gap between blocks.
  Cursor_NN.png           the cursor's corners, (NN + 1) px square.
  Title_1 .. Title_4.png  さめがめ on the title screen, a kana each.
  Word_*.png, Arrow_*.png the menus' words and arrows. Their white is drawn
                          in the colour the game wants (glowing when
                          chosen, grey when not); other colours stay.
  Font.png                every other piece of text (score, HUD, messages):
                          the characters ' ' to '_' in ASCII order, in a
                          sheet of 16 x 4 cells, each 12 x 14 px. A
                          character's width is up to its rightmost pixel;
                          its white is drawn in the text's colour.
  Splash_*.png            the splash screen's pictures (from Dark Trails, the
                          CHGame Buttons Trail), in a palette of their own,
                          SPLASH_PAL, which the game loads while it shows
                          them (SameGame_CH.ino).

art/sheet.png is a preview of them all, 4x.

Each picture is in CHGame's span4 format (gfx_sprite4: w, h, then each
row's runs, colour 15 = clear).
"""

import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
ART = ROOT / "art"
OUT = ROOT / "src" / "images"
SHEET = "sheet.png"

CLEAR = 15

# The game's palette, as Palettes::Game in src/Palettes.h (RGB444 there, so
# each value here is a multiple of 17). 15 is clear in the art: the game uses
# that slot for the selection's glowing outline, which is drawn, not a picture.
PAL = [(0, 0, 0), (255, 255, 255), (17, 17, 34), (34, 51, 85), (119, 119, 170),
       (238, 51, 51), (136, 17, 34),        # red, and its shade
       (255, 204, 34), (170, 85, 17),       # yellow
       (51, 204, 68), (0, 102, 51),         # green
       (51, 153, 255), (17, 51, 170),       # blue
       (204, 85, 238), (102, 34, 119),      # purple
       (255, 0, 255)]

FONT = "Font"
FONT_CELL = (12, 14)
FONT_FIRST, FONT_COUNT = 32, 64
FONT_SPACE = 3          # the width of ' '
FONT_GAP = 1            # blank columns after each character (past its shadow)

# The splash screen's own colours (Dark Trails' / Bullion Dash's), as Palettes::Splash.
SPLASH_PAL = [(0, 0, 0), (255, 255, 255), (0, 0, 255), (37, 155, 255), (251, 0, 61), (253, 146, 9),
              (255, 255, 10), (15, 119, 64)] + [(0, 0, 0)] * 7 + [(255, 0, 255)]


def palette_of(name):
    return SPLASH_PAL if name.startswith("Splash_") else PAL


def load_png(path, pal):
    im = Image.open(path)
    if im.mode == "P":
        p = im.getpalette() or []
        if len(p) >= 45 and [tuple(p[i * 3:i * 3 + 3]) for i in range(15)] == pal[:15]:
            return [[im.getpixel((x, y)) & 15 for x in range(im.width)] for y in range(im.height)]
    im = im.convert("RGBA")
    cache = {}

    def colour(p):
        if p not in cache:
            # The nearest of all 16, so a near-magenta (an editor's colour management
            # can turn #FF00FF into #FB00FF) is still clear.
            if p[3] < 128:
                cache[p] = CLEAR
            else:
                cache[p] = min(range(16), key=lambda i: sum((a - b) ** 2 for a, b in zip(p[:3], pal[i])))
        return cache[p]
    return [[colour(im.getpixel((x, y))) for x in range(im.width)] for y in range(im.height)]


def span4(pixels):
    """w, h, then per row: the number of runs, then each run as (length - 1) << 4 | colour."""
    h = len(pixels)
    w = len(pixels[0]) if h else 0
    out = [w, h]
    for row in pixels:
        row = list(row)
        while row and row[-1] == CLEAR:
            row.pop()
        runs = []
        i = 0
        while i < len(row):
            c = row[i]
            n = 1
            while i + n < len(row) and row[i + n] == c and n < 16:
                n += 1
            runs.append(((n - 1) << 4) | c)
            i += n
        out.append(len(runs))
        out += runs
    return out


def c_bytes(data, per_line=24):
    return "\n".join("    " + ", ".join(f"0x{b:02x}" for b in data[i:i + per_line]) + ","
                     for i in range(0, len(data), per_line))


def main():
    pngs = sorted(p for p in ART.glob("*.png") if p.name != SHEET)
    skipped = [p.name for p in pngs if not p.stem.isidentifier()]
    if skipped:
        print("skipped (not a C name): " + ", ".join(skipped))
    pngs = [p for p in pngs if p.stem.isidentifier() and p.stem != FONT]
    if not pngs:
        sys.exit("no PNGs in art/")

    sprites = [(p.stem, load_png(p, palette_of(p.stem))) for p in pngs]

    h = ["// Generated by scripts/make_art.py from art/*.png: do not edit.", "", "#pragma once", "",
         "#include <stdint.h>", "", "namespace Images {", ""]
    cpp = ["// Generated by scripts/make_art.py from art/*.png: do not edit.", "", '#include "Sprites.h"', "",
           "namespace Images {", ""]
    total = 0
    for name, px in sprites:
        data = span4(px)
        total += len(data)
        h.append(f"    extern const uint8_t {name}[];{' ' * max(1, 28 - len(name))}// {len(px[0])} x {len(px)}")
        cpp.append(f"const uint8_t {name}[] = {{\n{c_bytes(data)}\n}};\n")
    # The font: a sprite for each character, cut to its width, and the widths.
    font = load_png(ART / f"{FONT}.png", PAL)
    cw, ch = FONT_CELL
    widths, names = [], []
    for i in range(FONT_COUNT):
        cx, cy = (i % 16) * cw, (i // 16) * ch
        cell = [row[cx:cx + cw] for row in font[cy:cy + ch]]
        used = [x for x in range(cw) if any(row[x] != CLEAR for row in cell)]
        if not used:
            widths.append(FONT_SPACE if i == 0 else 0)
            names.append("nullptr")
            continue
        w = max(used) + 1
        data = span4([row[:w] for row in cell])
        w += FONT_GAP
        total += len(data)
        name = f"Font_{FONT_FIRST + i:02X}"
        cpp.append(f"const uint8_t {name}[] = {{\n{c_bytes(data)}\n}};\n")
        widths.append(w)
        names.append(name)
    h += ["", f"    // {FONT}.png: characters {FONT_FIRST} .. {FONT_FIRST + FONT_COUNT - 1}, {ch} px high (nullptr: blank).",
          f"    constexpr uint8_t Font_First = {FONT_FIRST};",
          f"    constexpr uint8_t Font_Count = {FONT_COUNT};",
          f"    constexpr uint8_t Font_Height = {ch};",
          "    extern const uint8_t *const Font[Font_Count];",
          "    extern const uint8_t Font_Width[Font_Count];"]
    cpp.append("const uint8_t *const Font[Font_Count] = {\n    " + ", ".join(names) + ",\n};\n")
    cpp.append("const uint8_t Font_Width[Font_Count] = {\n    " + ", ".join(str(w) for w in widths) + ",\n};\n")

    h += ["", "}", ""]
    cpp += ["}", ""]

    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / "Sprites.h").write_text("\n".join(h))
    (OUT / "Sprites.cpp").write_text("\n".join(cpp))

    # A sheet of every sprite, 4x, on grey, to look at.
    x = y = rowh = 0
    W = 260
    place = []
    for name, px in sprites:
        w, hh = len(px[0]), len(px)
        if x + w > W:
            x, y, rowh = 0, y + rowh + 3, 0
        place.append((name, px, x, y))
        x += w + 3
        rowh = max(rowh, hh)
    sheet = Image.new("RGB", (W, y + rowh), (90, 90, 90))
    for name, px, ox, oy in place:
        pal = palette_of(name)
        for yy, row in enumerate(px):
            for xx, c in enumerate(row):
                if c != CLEAR:
                    sheet.putpixel((ox + xx, oy + yy), pal[c])
    sheet.resize((sheet.width * 4, sheet.height * 4), Image.NEAREST).save(ART / SHEET)
    print(f"{len(sprites)} sprites, {total} bytes. Sheet: {(ART / SHEET).relative_to(ROOT)}")


if __name__ == "__main__":
    main()
