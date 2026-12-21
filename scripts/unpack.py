"""Extract the pinned toolchain on a Linux filesystem with executable bits."""
import hashlib
import os
from pathlib import Path
import stat
import tempfile
from zipfile import ZipFile

archive = Path(".cache/cosmocc.zip")
with archive.open("rb") as f:
    digest = hashlib.sha256()
    for chunk in iter(lambda: f.read(1024 * 1024), b""):
        digest.update(chunk)
if digest.hexdigest() != "5b315854a1700760dbb9bd4b0278e924b55cbc368d233cce429c7e6d0ea2ca69":
    raise SystemExit("Unexpected cosmocc archive")
cache = Path.home() / ".cache"
cache.mkdir(exist_ok=True)
dest = Path(tempfile.mkdtemp(prefix="polygon-cosmocc-",dir=cache))
with ZipFile(archive) as z:
    for item in z.infolist():
        p = dest / item.filename
        mode = item.external_attr >> 16
        if stat.S_ISLNK(mode):
            p.symlink_to(z.read(item).decode())
        else:
            z.extract(item, dest)
            if mode & 0o111:
                os.chmod(p, 0o755)
Path(".cache/ccdir").write_text(str(dest))
print(dest)
