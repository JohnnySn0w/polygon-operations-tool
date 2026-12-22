"""Stage only the pinned version of the Windows release and its matching Linux build."""
import json
import os
from pathlib import Path
import subprocess
import zipfile

from release import digest, require

VERSION = "v0.1.0-beta.22"
COMMIT = "e26c145cb4a9b43a860e4677f83ea0c1a816f2db"
ZIP_HASH = "b2f6ccbc0d83fa75f76d5f6816498f824efe15b002d17323081d4d1db3cce297"
REPO = "https://github.com/JohnnySn0w/modbus-work"
BASENAME = f"Polygon-Device-Configurator-windows-x64-{VERSION}"
WIN = "tools/windows/modbus/"
LINUX = "tools/linux/modbus/"
OLD = {WIN+"Polygon Device Configurator.exe", WIN+"README.txt",
       LINUX+"modbus-configurator", LINUX+"source-commit.txt"}


def stage(root):
    package = Path(".cache/modbus22.zip")
    if not package.exists():
        tmp = package.with_suffix(".download")
        subprocess.run(["curl", "-fsSL", "--proto", "=https", "--proto-redir", "=https",
                        "--retry", "4", "--max-time", "300",
                        f"{REPO}/releases/download/{VERSION}/{BASENAME}.zip", "-o", tmp], check=True)
        require(digest(tmp) == ZIP_HASH, "Modbus Windows release hash mismatch")
        tmp.replace(package)
    require(digest(package) == ZIP_HASH, "Unexpected cached Modbus package")
    with zipfile.ZipFile(package) as z:
        for info in z.infolist():
            if info.is_dir():
                continue
            require(info.filename.startswith(BASENAME+"/"), "Unexpected Modbus folder")
            target = root / WIN / info.filename.split("/", 1)[1]
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(z.read(info))
    win = root / WIN
    metadata = json.loads((win/"build-info.json").read_text())
    require(metadata["version"] == VERSION and metadata["source_commit"] == COMMIT
            and metadata["source_dirty"] is False and metadata["debug_symbols"] == "full"
            and digest(win/"Polygon Device Configurator.exe") == metadata["exe_sha256"]
            and digest(win/"modbus_configurator.pdb") == metadata["pdb_sha256"],
            "Modbus build or symbols mismatch")

    project = Path(".cache/modbus-22")
    if not project.exists():
        subprocess.run(["git", "clone", "--depth", "1", "--branch", VERSION,
                        REPO + ".git", project], check=True)
    git = ["git", "-C", project]
    require(subprocess.check_output(git+["rev-parse", "HEAD"], text=True).strip() == COMMIT
            and not subprocess.check_output(git+["status", "--porcelain"]), "Unexpected Modbus source")
    env = dict(os.environ, MODBUS_ROOT=str(project), POLYGON_DIST=str(root),
               POLYGON_BUILD_ID=f"{VERSION} | {COMMIT}")
    if os.getenv("GITHUB_ACTIONS") == "true":
        env.update(RUSTUP_TOOLCHAIN="1.91.0", CARGO_TARGET_DIR=str(Path(".cache/modbus-target").resolve()),
                   CARGO_PROFILE_RELEASE_DEBUG="1")
        manifest = project / "native/modbus-configurator/Cargo.toml"
        subprocess.run(["cargo", "fetch", "--locked", "--target", "x86_64-unknown-linux-gnu",
                        "--manifest-path", manifest], env=env, check=True)
    subprocess.run(["bash", "scripts/modbus-linux.sh"], env=env, check=True)
    linux = root / LINUX
    require((linux/"source-commit.txt").read_text().strip() == COMMIT, "Wrong Modbus revision")
    binary = linux/"modbus-configurator"
    with binary.open("rb") as exe:
        require(exe.read(5) == b"\x7fELF\x02", "Linux executable missing")
    (linux/"build-info.json").write_text(json.dumps(
        dict(version=VERSION, source_commit=COMMIT, source_dirty=False, exe_sha256=digest(binary)))+"\n")
    return {p.relative_to(root).as_posix(): digest(p) for folder in (win, linux)
            for p in folder.rglob("*") if p.is_file()}
