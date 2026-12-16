#!/usr/bin/env python3
"""todos.py - prepare JPEG/PNG images for the DOS editor.

Output: 8-bit, uncompressed, palette-based BMP or 24-bit (RGB) uncompressed BMP images (what the editor imports).
Images larger than --max are scaled down (aspect ratio kept); smaller ones keep
their original resolution unless --upscale is given.

Usage:
    python todos.py                             every JPEG/PNG in the current folder
    python todos.py photo.jpg                   -> PHOTO.BMP
    python todos.py photo.png out.bmp           -> OUT.BMP
    python todos.py --max 1000x800              (default 320x240)
    python todos.py --colors 128                (default 240)
    python todos.py --no-dither
    python todos.py small.png --upscale         (also enlarge small images)
"""
import argparse
import re
import struct
import sys
from pathlib import Path

from PIL import Image, ImageOps

EXTENSIONS = {".jpg", ".jpeg", ".png"}


def dos_name(stem: str) -> str:
    """Letters, digits, _ and -, upper case, at most 8 characters (DOS 8.3)."""
    name = re.sub(r"[^A-Za-z0-9_-]", "", stem).upper()[:8]
    return name or "IMAGE"


def unique_name(stem: str, used: set) -> str:
    """DOS name that has not been handed out in this run (VACATION, VACATIO1, ...)."""
    base = dos_name(stem)
    name, n = base, 0
    while name in used:
        n += 1
        suffix = str(n)
        name = base[: 8 - len(suffix)] + suffix
    used.add(name)
    return name


def parse_size(text: str):
    m = re.fullmatch(r"(\d+)[xX](\d+)", text)
    if not m or int(m.group(1)) < 1 or int(m.group(2)) < 1:
        raise argparse.ArgumentTypeError("use the form WIDTHxHEIGHT, e.g. 320x240")
    return int(m.group(1)), int(m.group(2))


def load_rgb(path: Path) -> Image.Image:
    img = Image.open(path)
    img = ImageOps.exif_transpose(img)          # respect the camera's rotation
    if img.mode in ("RGBA", "LA") or (img.mode == "P" and "transparency" in img.info):
        img = img.convert("RGBA")
        bg = Image.new("RGBA", img.size, (255, 255, 255, 255))
        img = Image.alpha_composite(bg, img)    # transparent areas become white
    return img.convert("RGB")


def fit(img: Image.Image, max_w: int, max_h: int, upscale: bool) -> Image.Image:
    w, h = img.size
    scale = min(max_w / w, max_h / h)
    if scale > 1 and not upscale:
        scale = 1.0                             # fits already: keep the original resolution
    if scale == 1.0:
        return img
    new = (max(1, round(w * scale)), max(1, round(h * scale)))
    return img.resize(new, Image.LANCZOS)


def quantize(img: Image.Image, colors: int, dither: bool):
    pal_img = img.quantize(colors=colors)       # median cut: chooses the palette
    if dither:
        fs = Image.Dither.FLOYDSTEINBERG if hasattr(Image, "Dither") else Image.FLOYDSTEINBERG
        pal_img = img.quantize(palette=pal_img, dither=fs)   # same palette, error diffusion
    pixels = pal_img.tobytes()                  # one palette index per pixel, top-down
    used = max(pixels) + 1                      # keep the palette as short as possible
    flat = pal_img.getpalette()[: used * 3]
    flat += [0] * (used * 3 - len(flat))
    palette = [tuple(flat[i * 3:i * 3 + 3]) for i in range(used)]
    return pal_img.size, palette, pixels


def write_bmp(path: Path, size, palette, pixels: bytes) -> None:
    w, h = size
    n = len(palette)
    rowbytes = (w + 3) & ~3                     # rows are padded to 4 bytes
    pad = bytes(rowbytes - w)
    off = 54 + n * 4
    total = off + rowbytes * h
    out = bytearray()
    out += b"BM" + struct.pack("<IHHI", total, 0, 0, off)
    out += struct.pack("<IiiHHIIiiII", 40, w, h, 1, 8, 0, rowbytes * h, 2835, 2835, n, 0)
    for r, g, b in palette:
        out += bytes((b, g, r, 0))              # BMP stores colours as B,G,R,0
    for y in range(h - 1, -1, -1):              # bottom-up
        out += pixels[y * w:(y + 1) * w] + pad
    path.write_bytes(out)

def write_bmp24(path: Path, img: Image.Image) -> None:
    """24-bit BMP, no palette, no quantization."""
    w, h = img.size
    rowbytes = (w * 3 + 3) & ~3
    pad = bytes(rowbytes - w * 3)
    raw = img.tobytes()                         # R,G,B per pixel, top-down
    out = bytearray()
    out += b"BM" + struct.pack("<IHHI", 54 + rowbytes * h, 0, 0, 54)
    out += struct.pack("<IiiHHIIiiII", 40, w, h, 1, 24, 0, rowbytes * h, 2835, 2835, 0, 0)
    for y in range(h - 1, -1, -1):              # bottom-up
        row = bytearray(raw[y * w * 3:(y + 1) * w * 3])
        row[0::3], row[2::3] = row[2::3], row[0::3]     # RGB -> BGR
        out += row + pad
    path.write_bytes(out)

def convert(src: Path, dst: Path, args) -> str:
    """Converts one image and returns a one-line report."""
    original = load_rgb(src)
    img = fit(original, args.max[0], args.max[1], args.upscale)
    if args.truecolor:
        write_bmp24(dst, img)
        size, colours = img.size, "true colour"
    else:
        size, palette, pixels = quantize(img, args.colors, not args.no_dither)
        write_bmp(dst, size, palette, pixels)
        colours = f"{len(palette)} colours"
    note = "" if size == original.size else f" (scaled from {original.size[0]}x{original.size[1]})"
    return f"{src.name} -> {dst.name}: {size[0]}x{size[1]}{note}, {colours}, {dst.stat().st_size} bytes"


def main() -> None:
    ap = argparse.ArgumentParser(description="JPEG/PNG -> 24/8-bit BMP for the DOS editor")
    ap.add_argument("input", type=Path, nargs="?",
                    help="image to convert; leave out to convert every JPEG/PNG in the current folder")
    ap.add_argument("output", type=Path, nargs="?", help="output name (single file only)")
    ap.add_argument("--max", type=parse_size, default=(320, 240), metavar="WxH",
                    help="largest allowed size (default 320x240)")
    ap.add_argument("--colors", type=int, default=240,
                    help="palette size, 2..256 (default 240, leaves slots free for the UI)")
    ap.add_argument("--truecolor", action="store_true",
                    help="write a 24-bit BMP (no palette, no quantization)")
    ap.add_argument("--no-dither", action="store_true", help="flat colours, no dithering")
    ap.add_argument("--upscale", action="store_true", help="also enlarge images that are smaller")
    args = ap.parse_args()

    if not 2 <= args.colors <= 256:
        sys.exit("--colors must be between 2 and 256")

    if args.input is not None:                  # ---- one file ----
        if args.output:
            dst = args.output.with_name(dos_name(args.output.stem) + ".BMP")
        else:
            dst = args.input.with_name(dos_name(args.input.stem) + ".BMP")
        print(convert(args.input, dst, args))
        return

    # ---- whole folder ----
    if args.output:
        ap.error("an output name needs an input file")
    folder = Path.cwd()
    files = sorted(p for p in folder.iterdir()
                   if p.is_file() and p.suffix.lower() in EXTENSIONS)
    if not files:
        sys.exit(f"No .jpg, .jpeg or .png files found in {folder}")

    used, done, failed = set(), 0, 0
    for src in files:
        dst = src.with_name(unique_name(src.stem, used) + ".BMP")
        try:
            print(convert(src, dst, args))
            done += 1
        except Exception as e:                  # a broken file must not stop the rest
            print(f"{src.name}: FAILED ({e})")
            failed += 1
    print(f"\nConverted {done} of {len(files)} files" + (f", {failed} failed" if failed else ""))


if __name__ == "__main__":
    main()