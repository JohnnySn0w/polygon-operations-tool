"""Synthetic packaging checks. No vendor software is loaded."""
import sys
from tempfile import TemporaryDirectory
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"scripts"))
from cube_payload import CLI, stage, verify

with TemporaryDirectory(dir=".cache") as temp:
    root=Path(temp)
    for platform,exe in CLI.items():
        source=root/platform
        (source/"bin").mkdir(parents=True)
        (source/exe).write_bytes(b"fixture")
        try:
            stage(source,root/"kit",platform,"0.0.0",["LICENSE.txt"])
        except ValueError:
            pass
        else:
            raise AssertionError("Missing notice accepted")
        (source/"LICENSE.txt").write_bytes(b"fixture only")
        stage(source,root/"kit",platform,"0.0.0",["LICENSE.txt"])
        dest=root/"kit"/"tools"/platform/"cube"
        verify(dest,platform)
        (dest/exe).write_bytes(b"changed")
        try:
            verify(dest,platform)
        except ValueError:
            pass
        else:
            raise AssertionError("Changed payload accepted")
print("Cube payload staging and notice checks passed")
