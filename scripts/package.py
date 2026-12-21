"""Pack a private bench copy with executable modes preserved for Linux."""
import argparse
from hashlib import sha256
import os
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--review-source", type=Path)
args = parser.parse_args()
root = Path(os.environ.get("POLYGON_DIST","dist"))
if args.review_source:
    from firmware import review
    review(args.review_source, root, verify=True)
    archive = Path("Polygon-Operations-Review.zip")
elif (root/"firmware").exists():
    raise SystemExit("Use --review-source with the original archive to verify the review kit.")
else:
    archive = Path("Polygon-Operations-PoC.zip")
required = ["Polygon.com", "polygon.sh", "runtime/linux/desktop", "runtime/linux/ape",
            "runtime/linux/libSDL3.so.0", "runtime/linux/libiconv.so.2",
            "runtime/windows/desktop.exe", "runtime/windows/SDL3.dll",
            "assets/Brandon_txt_bld.otf", "assets/Brandon_txt_reg.otf",
            "assets/bridge.png", "assets/iaq_plus.png", "assets/polygon.png"]
for item in required:
    if not (root/item).is_file():
        raise SystemExit(f"Missing {item}")
with ZipFile(archive, "w", compression=ZIP_DEFLATED, compresslevel=4) as z:
    for path in sorted(root.rglob("*")):
        if path.is_symlink():
            raise SystemExit(f"Unexpected symlink: {path}")
        if not path.is_file() or path.suffix in (".pdb",".log") or path.name=="preview.png":
            continue
        z.write(path, path.relative_to(root))
    z.write("docs/build.md","START-HERE.md")
    if args.review_source:
        z.write("docs/firmware-review.md","FIRMWARE-REVIEW.md")
with ZipFile(archive) as z:
    bad = z.testzip()
    if bad:
        raise SystemExit(f"Corrupt entry {bad}")
print(f"{archive}  {archive.stat().st_size:,} bytes")
print(sha256(archive.read_bytes()).hexdigest())
