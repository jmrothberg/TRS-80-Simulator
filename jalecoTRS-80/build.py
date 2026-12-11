"""Build the NROM cartridge and package it like the stock Jaleco games."""
import os
from pathlib import Path
import runpy
import subprocess
from zipfile import ZIP_DEFLATED, ZipFile
import json

ROOT = Path(__file__).resolve().parent
OUT = ROOT / "build"
NAME = "TRS80 BASIC"
# Destination bit for each bit (LSB first) of the plain NES image.
KY_BITS = (6, 0, 3, 2, 5, 4, 7, 1)


def build():
    OUT.mkdir(exist_ok=True)
    font = runpy.run_path(str(ROOT.parent / "microTRS-80/font5x8.py"))["FONT"]
    patterns = bytearray()
    for tile in range(256):
        columns = font.get(chr(tile & 127), (0,) * 5)
        for y in range(8):
            pixels = sum(((col >> y) & 1) << (6 - x) for x, col in enumerate(columns))
            if tile & 127 == ord("_") and y == 7:
                pixels = 0x7C
            patterns.append(pixels ^ (255 if tile & 128 else 0))
        patterns.extend(bytes(8))
    (OUT / "font.chr").write_bytes(patterns)
    lines = (ROOT.parent / "einkTRS-80/fpga_storage/hello.bas").read_text().splitlines()
    if len(lines) > 8 or any(len(line) > 56 for line in lines):
        raise ValueError("HELLO listing exceeds cartridge editor limits")
    (OUT / "hello.h").write_text("static const char *const hello[] = {" +
                                 ", ".join(map(json.dumps, lines)) + "};\n")
    # Keep assembler/compiler intermediates out of the source directory.
    cc = os.environ.get("CL65", "cl65")
    for src in ("console.s", "basic.c"):
        subprocess.run([cc, "-t", "none", "-O", "-I", ".", "--asm-include-dir", ".",
                        "-c", "-o", Path(src).stem + ".o", ROOT / src], cwd=OUT, check=True)
    image = OUT / (NAME + ".nes")
    subprocess.run([cc, "-t", "none", "-C", ROOT / "nrom.cfg", "-Ln", "labels.txt",
                    "-o", image, "console.o", "basic.o"], cwd=OUT, check=True)
    package_ky(image)


def package_ky(image):
    table = bytes(sum(((c >> i) & 1) << bit for i, bit in enumerate(KY_BITS)) for c in range(256))
    with ZipFile(image.with_suffix(".zip"), "w", ZIP_DEFLATED) as archive:
        archive.writestr(image.stem + ".ky", image.read_bytes().translate(table))


if __name__ == "__main__":
    build()
