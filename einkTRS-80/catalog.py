"""Resolve the flat SD catalog. FPGA storage is authoritative on name collisions."""
from pathlib import Path
from hashlib import sha256

ROOT = Path(__file__).resolve().parent


def card_files():
    files = {}
    for folder in (ROOT.parent / "Basic_Code_Examples",
                   ROOT.parent / "Scott_Adams_Basic_version", ROOT / "fpga_storage"):
        for path in sorted(folder.rglob("*")):
            if path.suffix.lower() not in (".bas", ".dat", ".bin"):
                continue
            name = path.name.lower()
            previous = files.get(name)
            old_digest = None
            if previous:
                if folder != ROOT / "fpga_storage":
                    raise ValueError("duplicate library filename: " + path.name)
                if previous[0].read_bytes() != path.read_bytes():
                    old_digest = sha256(previous[0].read_bytes()).digest()
            files[name] = path, old_digest
    return [files[key] for key in sorted(files)]
