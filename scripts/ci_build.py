"""Build both launcher hosts and a new portable ZIP from the pinned release dependencies."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import zipfile

import modbus
from firmware import entries, SOURCE
from package import pack
from release import REPOSITORY, SEED, SEED_HASH, config, digest, require, verify


REBUILT = {"Polygon.com", "polygon.sh", "runtime/linux/ape", "runtime/linux/desktop",
           "runtime/windows/desktop.exe", "START-HERE.md", "FIRMWARE-REVIEW.md"}


def extract(archive, root, skip=()):
    # Only called after checking the entire archive and its paths.
    with zipfile.ZipFile(archive) as z:
        for info in z.infolist():
            if info.filename in skip:
                continue
            path = Path(z.extract(info, root))
            path.chmod(0o755 if info.external_attr >> 16 & 0o111 else 0o644)


def check_payload(seed, candidate, replacements):
    """Allow only the launcher and its two guides to differ from the approved kit."""
    with zipfile.ZipFile(seed) as original, zipfile.ZipFile(candidate) as current:
        expected = (set(original.namelist()) - modbus.OLD) | replacements.keys()
        require(expected == set(current.namelist()), "Unexpected kit file list")
        for name, sha in replacements.items():
            require(hashlib.sha256(current.read(name)).hexdigest() == sha, f"Changed Modbus file: {name}")
        for name in set(original.namelist()) - REBUILT - modbus.OLD - {"SHA256SUMS"}:
            require(original.read(name) == current.read(name), f"Changed fixed dependency: {name}")
        review = json.loads(current.read("firmware/review.json"))
        require(review["source_sha256"] == SOURCE, "Firmware source pin changed")
        catalog = {"firmware/" + name: (size, crc) for _, name, size, crc in entries()}
        actual = {i.filename: (i.file_size, i.CRC) for i in current.infolist()
                  if i.filename.startswith("firmware/") and i.filename != "firmware/review.json"}
        require(actual == catalog, "Firmware catalog differs from the approved release")


def build_hosts(root):
    zig = ".cache/linux/ziglang/zig"
    sdl = ".cache/SDL3-3.4.22"
    linux = root / "runtime/linux"
    for target in ("x86_64-linux-gnu.2.35", "x86_64-windows-gnu"):
        obj = f".cache/{target}.o"
        subprocess.run([zig, "build-obj", "src/digest.zig", "-target", target, "-O", "ReleaseFast",
                        "-femit-bin=" + obj], check=True)
        command = [zig, "cc", "-target", target, "-std=c11", "-O2", "-Wall",
                   f"-I{sdl}/include", "src/desktop.c", obj]
        if "linux" in target:
            command.extend([linux/"libSDL3.so.0", linux/"libiconv.so.2", "-Wl,-rpath,$ORIGIN",
                            "-o", linux/"desktop"])
        else:
            command.extend(["-g0", "-Wl,--subsystem,windows", f"{sdl}/lib/x64/SDL3.lib",
                            "-lsetupapi", "-o", root/"runtime/windows/desktop.exe"])
        subprocess.run(command, check=True)
    subprocess.run(["bash", "scripts/core.sh"], check=True, env=dict(os.environ, POLYGON_DIST=str(root)))


def test_kit(archive, root):
    extract(archive, root)
    env = dict(os.environ, SDL_VIDEO_DRIVER="dummy")
    for action in ("--test", "--smoke", "--verify"):
        subprocess.run(["sh", root/"polygon.sh", action], env=env, check=True, timeout=90)
    subprocess.run(["python3", "tests/kit.py", root], check=True, timeout=180)
    subprocess.run(["python3", "tests/support.py", root], check=True, timeout=180)


def build(seed, output):
    pin = config(SEED)
    require(pin["sha256"] == SEED_HASH, "Unexpected dependency pin")
    verify(seed, pin)
    require(not output.exists(), "Use a fresh output path")
    with tempfile.TemporaryDirectory(dir=".cache") as folder:
        root = Path(folder).resolve() / "kit"
        extract(seed, root, REBUILT | modbus.OLD | {"SHA256SUMS"})
        replacements = modbus.stage(root)
        build_hosts(root)
        shutil.copyfile("docs/build.md", root/"START-HERE.md")
        shutil.copyfile("docs/firmware-review.md", root/"FIRMWARE-REVIEW.md")
        candidate = root.parent / "candidate.zip"
        pack(root, candidate, normalized=True)
        details = {"bytes": candidate.stat().st_size, "sha256": digest(candidate)}
        verify(candidate, details)
        check_payload(seed, candidate, replacements)
        test_kit(candidate, root.parent / "extracted kit")
        shutil.move(candidate, output)
        return details


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--seed", type=Path)
    source.add_argument("--download", action="store_true")
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    if args.download:
        url = (f"https://github.com/{REPOSITORY}/releases/download/{SEED}/"
               f"Polygon-Operations-{SEED}-windows-ubuntu-x64.zip")
        args.seed = Path(".cache/dependencies.zip")
        subprocess.run(["curl", "-fsSL", "--proto", "=https", "--proto-redir", "=https",
                        "--retry", "4", "--max-time", "300", url, "-o", args.seed], check=True)
    build(args.seed, args.output)
