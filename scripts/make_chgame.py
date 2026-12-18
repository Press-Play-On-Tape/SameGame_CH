#!/usr/bin/env python3
"""Packs the game as build/SameGame_CH.chgame, the file CHGame shares games
in (the SD card menu installs from it; `chgame cart prepare` makes a card).

It carries both boards' programs, build/rev0/SameGame_CH.bin and
build/rev1/SameGame_CH.bin (build both first), with the game's details
from chgame.json, its menu picture docs/cart.png (128 x 128) and LICENSE, if
the sketch has one (add one to carry it).

    python3 scripts/make_chgame.py

On its own it writes the zip the way the CHGame repository's cart library
(tools/chcart/zipio.py) does: info.json first, then the rest sorted, deflated,
every date 1980-01-01. Given that repository, it uses the library itself,
which also checks the cart against the spec:

    python3 scripts/make_chgame.py --sdk ~/path/to/CHGame
    (or set CHGAME_SDK to that folder)
"""
import argparse
import io
import json
import os
import pathlib
import sys
import zipfile

from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parent.parent
BOARDS = ("rev0", "rev1")
NAME = "SameGame_CH"
EPOCH = (1980, 1, 1, 0, 0, 0)


def binaries():
    out = {}
    for board in BOARDS:
        image = ROOT / "build" / board / f"{NAME}.bin"
        if not image.exists():
            sys.exit(f"{image.relative_to(ROOT)} is missing: build {board} first")
        out[board] = image.read_bytes()
    return out


def with_sdk(sdk, out):
    sys.path.insert(0, str(pathlib.Path(sdk) / "tools"))
    from chcart import model, sources, zipio

    game = None
    for board, image in binaries().items():
        g = sources.from_sketch(ROOT, image, board)
        if game is None:
            game = g
        else:
            game.binaries.update(g.binaries)

    cart = model.Cart(title=game.title, games=[game], version=game.version, author=game.author,
                      license=game.license, url=game.url, sourceUrl=game.sourceUrl)
    data = zipio.write(cart, out)
    issues = []
    zipio.load(out, issues)
    for i in issues:
        print(f"  {i}")
    if any(i.error for i in issues):
        sys.exit(1)
    return data


def license_id():
    if not (ROOT / "LICENSE").exists():
        return ""
    head = (ROOT / "LICENSE").read_text(encoding="utf-8", errors="replace")[:400]
    for words, spdx in (("BSD 3-Clause", "BSD-3-Clause"), ("BSD 2-Clause", "BSD-2-Clause"),
                        ("MIT License", "MIT"), ("Apache License", "Apache-2.0")):
        if words in head:
            return spdx
    return ""


def without_sdk(out):
    meta = json.loads((ROOT / "chgame.json").read_text())
    gid = meta["id"]
    lic = license_id()

    picture = ROOT / meta.get("cartImage", "docs/cart.png")
    im = Image.open(picture)
    if im.size != (128, 128):
        sys.exit(f"{picture.relative_to(ROOT)} is {im.size}, not 128 x 128")

    files = {f"{gid}/cart.png": picture.read_bytes()}
    if (ROOT / "LICENSE").exists():
        files[f"{gid}/LICENSE"] = (ROOT / "LICENSE").read_bytes()
    for board, image in binaries().items():
        files[f"{gid}/{board}.bin"] = image

    game = {"id": gid, "title": meta["title"], "version": meta["version"], "author": meta["author"],
            "description": meta["description"], "genre": meta["genre"], "license": lic,
            "licenseFiles": [f"{gid}/LICENSE"] if f"{gid}/LICENSE" in files else [], "buttons": meta["buttons"],
            "binaries": [{"device": b, "filename": f"{gid}/{b}.bin"} for b in BOARDS],
            "cartImage": f"{gid}/cart.png"}
    manifest = {"schemaVersion": 1, "title": meta["title"], "version": meta["version"],
                "author": meta["author"], "license": lic, "games": [game]}

    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w") as z:
        for name in ["info.json"] + sorted(files):
            zi = zipfile.ZipInfo(name, EPOCH)
            zi.compress_type = zipfile.ZIP_DEFLATED
            zi.create_system = 0
            zi.external_attr = 0
            data = (json.dumps(manifest, indent=2, ensure_ascii=False) + "\n").encode() if name == "info.json" else files[name]
            z.writestr(zi, data, compresslevel=9)
    data = buf.getvalue()
    out.write_bytes(data)
    return data


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--sdk", default=os.environ.get("CHGAME_SDK"), help="the CHGame repository (optional)")
    ap.add_argument("--out", default=str(ROOT / "build" / f"{NAME}.chgame"))
    a = ap.parse_args()
    out = pathlib.Path(a.out)
    out.parent.mkdir(parents=True, exist_ok=True)

    if a.sdk:
        if not (pathlib.Path(a.sdk) / "tools" / "chcart").is_dir():
            sys.exit(f"{a.sdk} has no tools/chcart")
        data = with_sdk(a.sdk, out)
    else:
        data = without_sdk(out)

    print(f"{out.relative_to(ROOT) if out.is_relative_to(ROOT) else out}: {len(data)} B, "
          + ", ".join(f"{b} {(ROOT / 'build' / b / (NAME + '.bin')).stat().st_size} B" for b in BOARDS))


if __name__ == "__main__":
    main()
