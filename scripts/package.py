"""Pack a private bench copy with executable modes preserved for Linux."""
import argparse
from hashlib import sha256
import os
import re
import shutil
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED, ZipInfo


def pack(root, archive, *, stage_only=False, normalized=False):
    """Write a manifest and a portable ZIP from an already validated staging tree."""
    required = ["Polygon.com", "polygon.sh", "runtime/linux/desktop", "runtime/linux/ape",
                "runtime/linux/libSDL3.so.0", "runtime/linux/libiconv.so.2",
                "runtime/windows/desktop.exe", "runtime/windows/SDL3.dll",
                "assets/Brandon_txt_bld.otf", "assets/Brandon_txt_reg.otf",
                "assets/bridge.png", "assets/iaq_plus.png", "assets/polygon.png"]
    for item in required:
        if not (root/item).is_file():
            raise SystemExit(f"Missing {item}")
    for path in root.rglob("*"):
        if path.is_symlink():
            raise SystemExit(f"Unexpected symlink: {path}")
    for platform in ("windows","linux"):
        cube=root/"tools"/platform/"cube"
        if cube.exists():
            from cube_payload import verify
            verify(cube,platform)
    manifest = root/"SHA256SUMS"
    files = {}
    for path in root.rglob("*"):
        if not path.is_file() or path.suffix == ".log" or (path.suffix==".pdb" and path!=root/"tools/windows/modbus/modbus_configurator.pdb") or path.name=="preview.png" or path==manifest:
            continue
        name = path.relative_to(root).as_posix()
        if path.match("Polygon-support-*.txt"):
            continue
        if len(name)>439 or ".." in name or not re.fullmatch(r"[A-Za-z0-9 ._+/()-]+",name):
            raise SystemExit(f"Unsupported kit filename: {name}")
        files[name] = sha256(path.read_bytes()).hexdigest()
    lines = [f"# Polygon kit v1 {len(files)}"]+[f"{files[name]}  {name}" for name in sorted(files)]
    manifest.write_bytes(("\n".join(lines)+"\n").encode("ascii"))
    if stage_only:
        print(f"Staged {len(files)} files for verification")
        return
    with ZipFile(archive, "w", compression=ZIP_DEFLATED, compresslevel=4) as z:
        for name in sorted(files) + [manifest.name]:
            # Normalize timestamps and file modes across Windows, WSL and hosted runners.
            info = ZipInfo(name)
            info.create_system = 3
            executable = name in {"Polygon.com", "polygon.sh", "runtime/linux/ape", "runtime/linux/desktop",
                                  "tools/linux/modbus/modbus-configurator", "tools/linux/putty/putty"}
            if not normalized:
                executable = executable or (root/name).stat().st_mode & 0o111
            info.external_attr = (0o100755 if executable else 0o100644) << 16
            z.writestr(info, (root/name).read_bytes(), compress_type=ZIP_DEFLATED, compresslevel=4)
    with ZipFile(archive) as z:
        for name,digest in files.items():
            if sha256(z.read(name)).hexdigest()!=digest:
                raise SystemExit(f"Changed while packaging: {name}")
        if z.read(manifest.name)!=manifest.read_bytes():
            raise SystemExit("Manifest mismatch")
    print(f"{archive}  {archive.stat().st_size:,} bytes")
    print(sha256(archive.read_bytes()).hexdigest())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--review-source", type=Path)
    parser.add_argument("--stage-only", action="store_true")
    args = parser.parse_args()
    root = Path(os.environ.get("POLYGON_DIST","dist"))
    if args.review_source:
        from firmware import review
        review(args.review_source, root, verify=True)
        archive = Path("Polygon-Operations-Lab.zip")
    elif (root/"firmware").exists():
        raise SystemExit("Use --review-source with the original archive to verify the review kit.")
    else:
        archive = Path("Polygon-Operations-PoC.zip")
    shutil.copyfile("docs/build.md",root/"START-HERE.md")
    if args.review_source:
        shutil.copyfile("docs/firmware-review.md",root/"FIRMWARE-REVIEW.md")
    pack(root, archive, stage_only=args.stage_only)
