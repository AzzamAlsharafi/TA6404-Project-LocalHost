"""Verify exact experiment input bytes against the SHA-256 manifest."""
from pathlib import Path
import hashlib

root = Path(__file__).resolve().parent.parent
manifest = root / "datasets" / "SHA256SUMS"
count = 0
for line in manifest.read_text(encoding="utf-8").splitlines():
    expected, name = line.split("  ", 1)
    path = root / name
    if hashlib.sha256(path.read_bytes()).hexdigest() != expected:
        raise SystemExit(f"Input checksum mismatch: {name}")
    count += 1
if count != 50:
    raise SystemExit(f"Expected 50 input files, found {count}")
print(f"SHA-256 verified: {count} input files.")
