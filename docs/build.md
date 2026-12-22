# Reproduce the launcher proof

## Run the portable kit

Extract the entire ZIP into a trusted directory. On Windows x64 double-click **Polygon.com**. On Ubuntu x86-64 open a terminal in the extracted folder and run `sh polygon.sh`. The included APE loader selects the Linux path even under WSL. A filesystem mounted with noexec cannot run this kit. Copy it to an executable location. If the extractor lost permissions, run `chmod +x runtime/linux/ape runtime/linux/desktop Polygon.com tools/linux/modbus/modbus-configurator`.

The window starts centered on the display under the pointer, using about 80% of the work area width and 84% of its height. Maximize normally or use **F11** to enter and leave fullscreen. Cards move into one column on tall windows. The display manager can override initial placement.

Choose **Devices → Simulate USB** to see a shared STM32 ID. Simulation disables external tools and live ports. Choose **End simulation** in the status bar to resume live discovery. **Kit** lists the tools and firmware available on this platform. Tab and Shift+Tab change focus, Enter and Space activate a button. The title-bar close button exits. **To tray** appears only if SDL creates a tray menu. Use the menu to reopen or quit.

The Windows kit includes BlueEye Toolbox and the Rust Modbus configurator. The Ubuntu build includes the native Modbus configurator. **Open** starts the utility normally. **Offline** opens Modbus without starting its serial service. Confirm the device inside the application before working with hardware. BlueEye still needs Windows.

**Synetica Firmware → Identify model** shows the enclosure families and model options. **Multisensor Firmware → Review image** shows the US candidate. Both screens are read-only. The full release bundle includes reference photos, candidate images and FIRMWARE-REVIEW.md. **Check again** repeats the selected file's size and CRC check. Without that payload the screens show missing files. Escape returns one level within the Synetica guide.

The Linux configurator requires a graphical desktop with OpenGL, X11 or Wayland libraries, and libudev. The launch script defaults XDG_DATA_HOME to ~/.local/share when unset. Linux opening of bundled reference documents is unsupported in the upstream tool. The portable folder does not install graphics drivers or change serial device permissions.

## Send a support report

1. Reproduce the issue once. Note the time, the tool, what you clicked and what you expected. If the launcher closes, reopen it without starting another Modbus session.
2. Open **Kit → Diagnostics**. Choose **Include Modbus** for a configurator problem or **Save report** for launcher events only.
3. Find the new `Polygon-support-*.txt` beside `Polygon.com`. On read-only media, look in the local Logs folder shown on screen. Review the file, remove any sensitive information, and send it privately with the reproduction steps. Nothing uploads automatically.

If the UI cannot start, run `./Polygon.com --support` in PowerShell or `sh polygon.sh --support` on Ubuntu from the kit folder. Use `--support-modbus` for the combined report. If the executable itself cannot run, collect the launcher logs manually.

Launcher logs are under `%LOCALAPPDATA%\Polygon\Operations Tool\Logs` on Windows or `$XDG_DATA_HOME/Polygon/Operations Tool/Logs` on Linux (normally `~/.local/share/Polygon/Operations Tool/Logs`). The launcher keeps `launcher.log` and one rotated file, each about 512 KiB. Events include UTC time, elapsed milliseconds, build identifiers, startup, USB and tool state, exit codes, checks and serial errors. Launcher events omit commands, terminal output, serial payloads, hardware serial numbers and scanned labels.

The combined report adds the last 512 KiB of the most recently modified Device Configurator session log, which uses local timestamps. It may include device identifiers, activity, local file paths or an earlier session. For longer history, use **Diagnostics → Activity log → Export diagnostics** inside Modbus. If the configurator never started, there may be no new Modbus log. Remove exported reports before passing a USB stick to someone else.

## Check a USB copy

Open **Kit → Verify files** after extracting or copying the kit. The check runs in the background, hashes every listed file for both platforms and shows the first problem and total number of issues. Restore a failed copy from the trusted original and check again. For all failing paths use one of these commands from the extracted folder.

* Windows PowerShell — `Start-Process -FilePath .\Polygon.com -ArgumentList '--verify' -Wait -PassThru -RedirectStandardOutput "$env:TEMP\kit-out.txt" -RedirectStandardError "$env:TEMP\kit-errors.txt"` returns a process whose ExitCode is zero on success. Check the two files in the temporary folder for the summary and any failures.
* Ubuntu — `sh polygon.sh --verify`, or independently run `sha256sum -c SHA256SUMS`.

The verification command skips the window and artwork. It still needs the platform runtime. The manifest detects accidental corruption. It does not authenticate a modified kit or check extra files. Keep an independently trusted copy of the archive digest.

## Check Synetica USB DFU

1. Choose **Synetica Firmware → Identify model**. Check the enclosure, printed model and sensor. Open **Check DFU** on the image review screen. A detected STM32 bootloader can also lead you to this chooser through **Devices**.
2. Look for the CLI location and the independent USB inventory. **Find again** repeats the location check. If the CLI is missing, use a trusted [STM32CubeProgrammer installation](https://www.st.com/en/development-tools/stm32cubeprog.html). This build includes no ST installer or drivers.
3. Choose **Scan USB**. The only command is `STM32_Programmer_CLI -l usb`, the USB list operation in [ST's interface guide](https://wiki.st.com/stm32mpu/wiki/STM32CubeProgrammer). Compare the displayed serial with the intended unit. If several devices appear, isolate the intended one and repeat. The result expires after 30 seconds or a detected USB inventory change. Rescan after swapping identical devices, which may share an inventory bit.
4. For a dry run, choose **Devices → Simulate USB → Identify model**, select a model, then **Check DFU → Try scan**. This example uses a synthetic serial and runs no external tool. Rehearse **No device**, **Two devices**, **Expired** and **Scan error**, then choose **Try scan** to restore the single-device example. Select **End simulation** in the status bar before a live scan.

The CLI must be named STM32_Programmer_CLI.exe on Windows or STM32_Programmer_CLI on Linux. The optional POLYGON_CUBE_BIN environment variable names an absolute directory containing the CLI. Set it before starting the launcher. An invalid override stops discovery. Otherwise the launcher checks the following locations in order. Use trusted folders with the complete vendor installation and its dependencies.

| System | Portable kit | Local installation |
| --- | --- | --- |
| Windows | tools/windows/cube/bin | %ProgramFiles%/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin |
| Ubuntu | tools/linux/cube/bin | ~/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin, /opt/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin, /opt/STM32CubeProgrammer/bin |

The CLI runs without a shell. The scan sends no firmware path, connect, read-memory, erase or write command. Verify drivers on Windows and USB access on Ubuntu. The launcher does not elevate permissions. A successful scan establishes only that the CLI reported a DFU interface.

## Integrated terminal

Choose **Terminal** in the top bar. From Synetica serial setup, Escape returns to the same setup screen. Each session starts with a virtual device. Try `help`, `status` or `version` and press Enter. These commands are examples for the demo. Use the device-specific service procedure on real equipment.

Outside USB simulation, **List ports** enumerates Windows COM ports or Linux ttyACM and ttyUSB devices. Choose **Next port** to cycle through them. Close competing tools and verify the intended port before **Connect**. Opening a port can reset some boards. The terminal uses 115200 baud, eight data bits, no parity, one stop bit and no flow control. Use **CR** to cycle through CR, LF, CR + LF and Raw. Raw omits the line ending. Press Enter or **Send** to transmit. **Disconnect** or leave the page to close the connection.

Use up to 42 printable ASCII characters per send. **Clear** discards input and scrollback. **Older** and **Newer** move through up to 128 lines. Avoid entering join keys. Sessions are not saved. Use a suitable external terminal for binary protocols, ANSI emulation or different line settings.

## Multisensor practice

Open **Multisensor Firmware → Review image → Rehearse**. Use the sample or type a practice label and press Enter. A keyboard-style scanner can send the same input. The rehearsal accepts six hexadecimal digits or a 16-digit DevEUI, using its final six digits for the job. This is a training assumption based on the older workflow.

Choose **Upgrade** to preserve an identity or **New unit** to review the provisioning path with a placeholder. Review checks the US ELF again before each run. **Run rehearsal** copies the ELF in memory and compares the bytes. **Simulate mismatch** changes a byte of the temporary copy. **Simulate probe loss** stops halfway through. No board, device memory or EEPROM is involved. The wizard creates no keys or real identities. Start another label or leave to clear the practice data.

## Serial setup

On the Synetica image review screen choose **Serial setup**. The bench kit includes the [standalone Windows PuTTY 0.85 release](https://www.chiark.greenend.org.uk/~sgtatham/putty/releases/0.85.html) and notices/PuTTY.txt. On Ubuntu the launcher checks tools/linux/putty/putty and /usr/bin/putty. The Linux terminal is optional and supplied separately.

**Open PuTTY** starts the configuration window without specifying a session or opening a port. The launcher does not enter settings for you. For normal serial service, verify the port again after leaving DFU and use Serial, 115200 baud, 8 data bits, one stop bit and no parity. Confirm the unit before opening the connection. PuTTY can send commands, use saved defaults and persist preferences on the host. Keep logging off and keep device secrets out of the kit. Simulation disables the external launch.

## Build from a Windows checkout

Use PowerShell 7, curl.exe, a tar.exe supporting ZIP and Zstandard, and WSL2 Ubuntu with Python 3. Allow several GB for compilers and Rust build products. The build reads assets from a sibling modbus-work checkout. The BlueEye option requires the published BlueEye-Toolbox/release/BlueEye-Toolbox folder. Modbus compilation requires Rust MSVC with cached Cargo dependencies matching Cargo.lock and the Windows SDK. Use a fresh build directory for each distributable to avoid retaining optional packages from earlier runs.

```powershell
$env:POLYGON_DIST='dist-wide'
$env:WSLENV="POLYGON_DIST:$env:WSLENV"
./scripts/dependencies.ps1
wsl.exe -d Ubuntu --exec python3 scripts/unpack.py
wsl.exe -d Ubuntu --exec python3 scripts/localize.py
./scripts/desktop.ps1
./scripts/stage.ps1 -WithBlueEye -BuildModbus -WithPuTTY
wsl.exe -d Ubuntu --exec bash scripts/modbus-linux.sh
wsl.exe -d Ubuntu --exec bash scripts/core.sh
./scripts/test.ps1 -Kit $env:POLYGON_DIST
wsl.exe -d Ubuntu --exec python3 scripts/package.py
```

For a local full build set POLYGON_DIST to dist-lab before building. Replace the final packaging command with the following commands. Use the original reviewed ZIP. Keep it outside the checkout and the portable directory.

```powershell
$source = (wsl.exe -d Ubuntu --exec wslpath -u "$HOME/Downloads/Firmware_Production.zip").Trim()
wsl.exe -d Ubuntu --exec python3 scripts/firmware.py --import-zip "$source"
if ($LASTEXITCODE) { throw "Firmware intake failed" }
./scripts/test-cube.ps1 -Kit $env:POLYGON_DIST
./scripts/test-serial.ps1
wsl.exe -d Ubuntu --exec python3 tests/cube_payload.py
./scripts/test.ps1 -Kit $env:POLYGON_DIST
wsl.exe -d Ubuntu --exec python3 scripts/package.py --review-source "$source"
```

This creates Polygon-Operations-Lab.zip. Packaging also stages the guide and SHA256SUMS. Repackage after each change or add `--stage-only` to regenerate the local kit without writing a ZIP. Use `scripts/firmware.py --verify <source-zip> --kit <extracted-directory>` with Python 3 to compare an extracted copy. Updating the catalog in scripts/firmware.py requires a fresh review and a core rebuild. The build generates the C table from that same catalog. There is no runtime Python dependency.

### Optional CubeProgrammer payload

This ZIP uses an external CubeProgrammer installation for live DFU listing. The supplied archive only contained a legacy Windows 2.7.0 installer. Before bundling a release, review [ST's SLA0048](https://www.st.com/resource/en/license/SLA0048_STM32CubeProg.pdf) and the [release-specific materials](https://www.st.com/en/development-tools/stm32cubeprog.html). Check the ST processor restriction, reproduce required copyright, conditions and disclaimer, and review third-party and open-source requirements.

Prepare a clean platform directory with bin/STM32_Programmer_CLI (with .exe on Windows), all required runtime files and notices. The entire tree will be copied. Keep user data out of it. Before packaging run `python3 scripts/cube_payload.py windows <reviewed-folder> --release <x.y.z> --notice <relative-licence-path> --kit dist-lab`. Repeat --notice for each required file. For Linux select linux and preserve executable permissions. Use a fresh kit for updates. The script rejects symlinks and records file hashes. Packaging rechecks that inventory. The hashes detect changes after staging. They cannot establish provenance, legal compliance or compatibility. Check the CLI on a clean machine separately.

The dependency script verifies pinned downloads. The unpack step creates a dedicated Linux compiler cache and records its path in .cache/ccdir. Localize converts only the cached build tools to ELF so WSL does not invoke Windows for the compiler. Repeat these steps only after changing the compiler or losing its cache. Run core.sh again after editing layout or policy, and desktop.ps1 after changing SDL or OS code. Rebuild both sides after a wire format change.

For the Linux Modbus step use Rust 1.91, a C linker, strip, pkg-config and libudev development files. Populate the Linux Cargo cache once with `cargo fetch --locked --manifest-path ../modbus-work/native/modbus-configurator/Cargo.toml`. The build uses the sibling source tree unmodified, stages a stripped executable and records its source revision. A minimal WSL distribution may need extra graphics packages to run it. Use a normal Ubuntu desktop for physical tests.

The GUI build requests the Windows subsystem from Cosmopolitan through GetMessage. The desktop helper uses Zig's C compiler targeting Windows GNU and Linux glibc 2.35. The Linux host resolves SDL and iconv beside itself. The launcher is one cross-platform executable. Runtime libraries, desktop hosts, tools, artwork and fonts travel with it.

## Verification and limits

* **--test** checks ten viewport sizes, action hit boxes, VID/PID mapping, the arrival policy, simulated navigation, suppression of real tool starts and a child process that checks its working directory.
* **--smoke** starts the desktop helper with a hidden SDL window, inventories USB identifiers, attempts to construct a tray menu, resizes twice and checks pixels on all four output edges. No firmware or hardware commands are sent.
* **--snapshot library 1366x768** writes preview.png beside the executable using the actual Clay renderer. The view can also be devices, package, diagnostics, synetica, models, review, serial, multisensor, dfu, dfu-demo, terminal, barcode, job or result. Snapshots use illustrative device and CLI states.
* scripts/test.ps1 compares the launcher checksum across operating systems. Repeat against an extracted folder whose name contains spaces. For a physical acceptance test repeat with different USB drive letters, a clean Ubuntu desktop and an unplugged network.

The proof polls for known USB families every two seconds. It groups matching hardware of a given family, so a second identical device will not trigger a second arrival. A new family raises the window and shows the Devices view. There are no background writes, per-device rules, native toast notifications or auto-open yet. The renderer fits the available aspect ratio, caps the software frame at 2560 by 1600 and supports ASCII text. Kit status checks executables, selected BlueEye files and the presence of firmware images. It does not validate drivers. Treat the kit as a local, unsigned engineering build. Validate redistribution of vendor binaries, firmware, fonts, product images, third-party notices and source offers before field distribution.
