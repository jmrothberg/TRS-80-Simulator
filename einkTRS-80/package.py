"""Package a built application and the editable first-use card contents."""
import argparse
from pathlib import Path
from zipfile import ZIP_DEFLATED, ZipFile

root = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("target", choices=("x4-classic", "x4-pro"), nargs="?", default="x4-classic")
target = parser.parse_args().target
images = root / ".pio/build" / target
out = root / "build"
out.mkdir(exist_ok=True)
with ZipFile(out / f"trs80-{target}-firmware.zip", "w", ZIP_DEFLATED) as bundle:
    for name in ("bootloader.bin", "partitions.bin", "firmware.bin"):
        bundle.write(images / name, name)
    # PlatformIO's combined image contains the matching OTA boot selector.
    boot = (images / "firmware.factory.bin").read_bytes()[0xe000:0x10000]
    if len(boot) != 8192:
        raise ValueError("incomplete firmware image")
    bundle.writestr("boot_app0.bin", boot)
    bundle.writestr("flash_args", "0x0 bootloader.bin\n0x8000 partitions.bin\n"
                    "0xe000 boot_app0.bin\n0x10000 firmware.bin\n")
    bundle.write(root / "README.md", "README.md")

with ZipFile(out / "trs80-sd-library.zip", "w", ZIP_DEFLATED) as card:
    for folder in ("Basic_Code_Examples", "Scott_Adams_Basic_version"):
        for path in sorted((root.parent / folder).rglob("*")):
            if path.suffix.lower() in (".bas", ".dat"):
                card.write(path, "TRS80/" + path.name)
