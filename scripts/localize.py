"""WSL handles MZ through Windows interop. Make only our cached build tools ELF."""
from pathlib import Path
import subprocess

root = Path(".cache/ccdir").read_text().strip()
assert Path(root).parent == Path.home()/".cache" and Path(root).name.startswith("polygon-cosmocc-")
loader = Path(root)/"bin/ape-x86_64.elf"
converter = Path(root)/"bin/assimilate"
for f in Path(root).rglob("*"):
    if f == converter or f.is_symlink() or not f.is_file() or not f.stat().st_mode & 0o111:
        continue
    with f.open("rb") as h:
        if h.read(4) != b"MZqF":
            continue
    subprocess.run([loader,converter,"-ec",f],check=True)
