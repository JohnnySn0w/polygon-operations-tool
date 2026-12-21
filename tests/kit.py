"""Check both verifier entry points with disposable files, never modifying a packaged kit."""
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import threading

windows = os.name == "nt"
runtime = Path("runtime/windows" if windows else "runtime/linux")
desktop = runtime / ("desktop.exe" if windows else "desktop")
original = Path(sys.argv[1]).resolve()
request = struct.Struct("<9i3i68s")

def background(folder, expected, issues):
    # Host emits START, then accepts CHECK_KIT without any camera or display.
    env = dict(os.environ, SDL_VIDEO_DRIVER="dummy")
    with subprocess.Popen([str(folder/desktop)], cwd=folder, env=env,
                          stdin=subprocess.PIPE,stdout=subprocess.PIPE) as host:
        timeout = threading.Timer(25,host.kill)
        timeout.start()
        try:
            for _ in range(15):
                data = host.stdout.read(request.size)
                event,*_,state,count,errors,path = request.unpack(data)
                if event == 11:  # KIT_EVENT
                    if state!=expected or errors!=issues or count<1:
                        raise RuntimeError(f"Bad kit result {state}, {count} checked, {errors} errors")
                    if issues and not path.rstrip(b"\0"):
                        raise RuntimeError("First failing path missing")
                    return
                host.stdin.write(struct.pack("<I",128 if event==1 else 0))
                host.stdin.flush()
            raise RuntimeError("No verification response")
        finally:
            timeout.cancel()
            host.kill()
            host.wait(timeout=5)

def check(folder, good, message):
    command = [str(folder/"Polygon.com")] if windows else ["sh","polygon.sh"]
    result = subprocess.run(command+["--verify"],cwd=folder,capture_output=True,timeout=35)
    output = result.stdout+result.stderr
    if (result.returncode==0)!=good or message not in output:
        raise RuntimeError(f"Unexpected verifier result {result.returncode} {output!r}")

check(original,True,b"0 mismatches")
background(original,2,0)
with tempfile.TemporaryDirectory(prefix="Kit check ",dir=".cache") as temp:
    root = Path(temp).resolve()
    shutil.copytree(original/runtime, root/runtime)
    for filename in ("Polygon.com","polygon.sh"):
        shutil.copy2(original/filename,root/filename)
    manifest = root/"SHA256SUMS"
    check(root,False,b"invalid SHA256SUMS")
    digest = hashlib.sha256(b"ok").hexdigest()
    manifest.write_bytes(f"# Polygon kit v1 2\n{digest}  a.bin\n{digest}  b.bin\n".encode())
    (root/"a.bin").write_bytes(b"ok")
    check(root,False,b"Missing/unreadable  b.bin")
    (root/"a.bin").write_bytes(b"no")
    check(root,False,b"Changed  a.bin")
    background(root,3,2)
    (root/"a.bin").write_bytes(b"ok")
    (root/"b.bin").write_bytes(b"ok")
    check(root,True,b"2 files checked")
    manifest.write_bytes(f"# Polygon kit v1 2\n{digest}  a.bin\n".encode())
    check(root,False,b"invalid SHA256SUMS")
    manifest.write_bytes(f"# Polygon kit v1 1\n{digest}  ../outside.bin\n".encode())
    check(root,False,b"invalid SHA256SUMS")
print("Passed native kit background and CLI checks for intact, missing, modified and malformed copies")
