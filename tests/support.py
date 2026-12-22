"""Smoke test a report in isolated per-user storage. Never touch an operator's logs."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time

source = Path(sys.argv[1]).resolve()
windows = os.name == "nt"


def run(option):
    cmd = [str(kit/"Polygon.com")] if windows else ["sh", "polygon.sh"]
    result = subprocess.run(cmd+[option], cwd=kit, env=env, capture_output=True, timeout=60)
    if result.returncode:
        raise RuntimeError(f"{option}: {result.stderr!r} {result.stdout!r}")
    return result.stdout


def report(option):
    before = set(kit.glob("Polygon-support-*.txt"))
    run(option)
    created, = set(kit.glob("Polygon-support-*.txt")) - before
    return created.read_bytes()


with tempfile.TemporaryDirectory(prefix="support test ") as folder:
    root = Path(folder)
    kit = root/"portable"
    kit.mkdir()
    for name in ("Polygon.com", "polygon.sh"):
        shutil.copy2(source/name, kit/name)
    for name in ("assets", "runtime"):
        shutil.copytree(source/name, kit/name)
    env = dict(os.environ, LOCALAPPDATA=str(root), XDG_DATA_HOME=str(root), SDL_VIDEO_DRIVER="dummy")
    logs = root/"Polygon/Operations Tool/Logs"
    modbus = root/"Polygon/Device Configurator/Logs"
    env["SDL_VIDEO_DRIVER"] = "test-invalid-driver"
    try:
        run("--smoke")
    except RuntimeError:
        pass
    else:
        raise AssertionError("Expected video initialization failure")
    assert b"desktop.error stage=video" in report("--support")
    env["SDL_VIDEO_DRIVER"] = "dummy"
    run("--smoke")
    active = logs/"launcher.log"
    assert active.exists(), f"Smoke test did not create {active}"
    data = active.read_bytes()
    for event in (b"session.start", b"renderer.ready", b"desktop.start", b"usb mask=",
                  b"-> terminal", b"-> rehearsal", b"desktop.exit", b"stopped=1"):
        assert event in data, (event, data[-800:])
    assert b"ABC123" not in data and b"Demo link" not in data
    assert b"No Modbus" not in report("--support")
    assert b"No readable Modbus" in report("--support-modbus")
    modbus.mkdir(parents=True, exist_ok=True)
    (modbus/"diagnostics-100.log").write_text("old session")
    os.utime(modbus/"diagnostics-100.log", (1000000000, 1000000000))
    (modbus/"diagnostics-201.log").write_text("modbus sample")
    (modbus/"diagnostics-private.log").write_text("unrelated file")
    assert b"modbus sample" not in report("--support")
    combined = report("--support-modbus")
    assert b"modbus sample" in combined
    assert b"old session" not in combined and b"unrelated file" not in combined
    for _ in range(2):
        active.write_bytes(b"x"*524288)
        run("--support")
        assert active.stat().st_size < 524288
        assert (logs/"launcher.previous.log").stat().st_size == 524288

    # The real CLI initializes its log before requesting a graphics context.
    # Only exercise offline mode, with an isolated HOME and no live ports.
    binary = source/("tools/windows/modbus/Polygon Device Configurator.exe" if windows
                     else "tools/linux/modbus/modbus-configurator")
    if binary.is_file():
        env.update(HOME=str(root), DISPLAY="", WAYLAND_DISPLAY="")
        startup = None
        if windows:
            startup = subprocess.STARTUPINFO()
            startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
            startup.wShowWindow = subprocess.SW_HIDE
        with subprocess.Popen([str(binary), "--offline"], cwd=binary.parent, env=env,
                              stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, startupinfo=startup) as child:
            try:
                until = time.monotonic()+20
                path = modbus/f"diagnostics-{child.pid}.log"
                while time.monotonic()<until and child.poll() is None:
                    if path.exists() and b"Embedded build" in path.read_bytes():
                        break
                    time.sleep(.1)
                if not path.exists():
                    raise RuntimeError(f"Modbus did not start, exit={child.poll()}")
                actual = report("--support-modbus")
                assert b"offline true" in actual and b"Embedded build" in actual, actual[-500:]
            finally:
                if child.poll() is None:
                    child.kill()
                child.wait(timeout=10)
        print("Collected a real offline Modbus session")
print("Passed launcher logging, report separation, session selection and rotation checks")
