"""Exercise the native helper through the kit's binary protocol, using only the test CLI."""
import os
from pathlib import Path
import struct
import subprocess
import sys
import threading

kit = Path(sys.argv[1]).resolve()
fake = Path(".cache/Fake Cube").resolve()
windows = os.name == "nt"
desktop = kit / ("runtime/windows/desktop.exe" if windows else "runtime/linux/desktop")
cli = fake / ("STM32_Programmer_CLI.exe" if windows else "STM32_Programmer_CLI")
if not cli.is_file():
    raise SystemExit("Build the process fixture with scripts/test-cube.ps1 first")

# Keep in sync with src/wire.h.
request = struct.Struct("<9i3i16s12s40s")
FIND_CUBE, SCAN_USB, CUBE_EVENT = 64, 32, 10
CUBE_CUSTOM, DFU_SINGLE = 3, 3
env = dict(os.environ, SDL_VIDEO_DRIVER="dummy", POLYGON_CUBE_BIN=str(fake), POLYGON_TEST_CLI="ok")
with subprocess.Popen([str(desktop)], cwd=kit, env=env, stdin=subprocess.PIPE, stdout=subprocess.PIPE) as host:
    timeout = threading.Timer(15, host.kill)
    timeout.start()
    try:
        for step in range(12):
            data = host.stdout.read(request.size)
            if len(data) != request.size:
                raise RuntimeError("Desktop exited before the scan completed")
            event, *_, source, state, count, version, index, serial = request.unpack(data)
            flags = 0
            if event == 1:
                flags = FIND_CUBE
            elif event == CUBE_EVENT:
                if source != CUBE_CUSTOM:
                    raise RuntimeError("Test override was ignored")
                if state == 0:
                    flags = SCAN_USB
                elif state == DFU_SINGLE:
                    if count != 1 or index.rstrip(b"\0") != b"USB1" or serial.rstrip(b"\0") != b"1234567890ABCDEF":
                        raise RuntimeError("Unexpected DFU reply")
                    print("Passed native host USB scan over the launcher protocol")
                    break
                elif state != 1:
                    raise RuntimeError(f"Unexpected scan state {state}")
            host.stdin.write(struct.pack("<I", flags))
            host.stdin.flush()
        else:
            raise RuntimeError("No DFU result")
    finally:
        timeout.cancel()
        # Stop the dummy host blocked in a pipe read before closing the launcher end.
        host.kill()
        host.wait(timeout=5)
