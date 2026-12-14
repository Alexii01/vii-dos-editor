#!/usr/bin/env python3
"""fromdos.py - turn files exported by the DOS editor (PPM or BMP) into PNG, losslessly.

    python fromdos.py                 every .ppm and .bmp in the current folder
    python fromdos.py OUT.PPM         one file
"""
import sys
from pathlib import Path

from PIL import Image

EXTENSIONS = {".ppm", ".bmp"}


def main() -> None:
    if len(sys.argv) > 1:
        files = [Path(a) for a in sys.argv[1:]]
    else:
        files = sorted(p for p in Path.cwd().iterdir()
                       if p.is_file() and p.suffix.lower() in EXTENSIONS)
    if not files:
        sys.exit("No .ppm or .bmp files found")
    for src in files:
        dst = src.with_suffix(".png")
        try:
            Image.open(src).save(dst)
            print(f"{src.name} -> {dst.name}")
        except Exception as e:
            print(f"{src.name}: FAILED ({e})")


if __name__ == "__main__":
    main()