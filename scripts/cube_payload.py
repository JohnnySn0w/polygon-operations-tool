"""Stage a reviewed CubeProgrammer tree without running its installer or CLI."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
from tempfile import TemporaryDirectory

CLI = {"windows": "bin/STM32_Programmer_CLI.exe", "linux": "bin/STM32_Programmer_CLI"}
RECORD = "polygon-cube.json"


def inventory(root, platform, release, notices):
    if platform not in CLI or not re.fullmatch(r"\d+\.\d+\.\d+", release):
        raise ValueError("Expected a platform and three-part release version")
    files = {}
    for path in sorted(root.rglob("*")):
        if path.is_symlink():
            raise ValueError(f"Use a self-contained release, found link {path}")
        if path.is_dir():
            continue
        name = path.relative_to(root).as_posix()
        if name == RECORD:
            continue
        if (not path.is_file() or len(name)>410 or ".." in name or
                not re.fullmatch(r"[A-Za-z0-9 ._+/()-]+", name) or
                path.suffix.lower() in (".log", ".pdb") or path.name=="preview.png"):
            raise ValueError(f"Unsupported payload entry {name}")
        files[name] = hashlib.sha256(path.read_bytes()).hexdigest()
    required = [CLI[platform], *notices]
    if not notices or any(n not in files or not (root/n).stat().st_size for n in required):
        raise ValueError("CLI and all declared licence and notice files must be present")
    if any(n==CLI[platform] for n in notices):
        raise ValueError("Notices must be separate from the CLI")
    return dict(platform=platform, release=release, notices=notices, files=files)


def verify(root, platform):
    record = json.loads((root/RECORD).read_text(encoding="utf-8"))
    if record != inventory(root, platform, record["release"], record["notices"]):
        raise ValueError(f"Changed CubeProgrammer payload for {platform}")


def stage(source, kit, platform, release, notices):
    dest = kit/"tools"/platform/"cube"
    if dest.exists() or dest.resolve().is_relative_to(source.resolve()):
        raise ValueError("Use a fresh kit outside the source tree")
    record = inventory(source, platform, release, notices)
    dest.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=dest.parent) as tmp:
        folder = Path(tmp)/"payload"
        for name in record["files"]:
            (folder/name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source/name, folder/name)
        if platform=="linux":
            (folder/CLI[platform]).chmod(0o755)
        (folder/RECORD).write_text(json.dumps(record,indent=2)+"\n",encoding="utf-8")
        verify(folder, platform)
        folder.rename(dest)


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("platform",choices=CLI)
    parser.add_argument("source",type=Path)
    parser.add_argument("--kit",type=Path,default=os.getenv("POLYGON_DIST","dist"))
    parser.add_argument("--release",required=True)
    parser.add_argument("--notice",action="append",required=True)
    args=parser.parse_args()
    stage(args.source,args.kit,args.platform,args.release,args.notice)
