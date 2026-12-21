# Proof of concept verification

## Terminal and multisensor lab build

The dist-lab launcher SHA-256 was `cc13c0655241658d973cd9427c37c9aea65ae5b3216c9e025123ce859d563010`. Polygon-Operations-Lab.zip measured 151,410,671 bytes with SHA-256 `9e5d2e754ef3cc2a29ed87fea2ee59b2f2b288644699970e025f910fbf2660ef`.

* A fresh extraction passed the firmware comparison, kit verifier, DFU fixture, navigation, rendering and 20-frame SDL smoke tests on Windows and Ubuntu under WSL. The hidden windows exercised terminal and practice label text events.
* Run `./scripts/test-serial.ps1` to reproduce the native duplex, port-name guard, read, write and disconnect checks. A Windows named pipe exercised byte transfer. A Linux pseudo-terminal also exercised the actual open, raw 115200 8N1 settings and terminal close path. No Windows COM driver or physical device was exercised.
* The core tests covered simulation isolation, CRLF, overflow, scrollback, exit cleanup, short and long practice labels, extra Enter, both job paths, memory-copy comparison and simulated interruption. An altered ELF in a separate disposable kit stopped at Review and offered only Recheck.
* Windows and Ubuntu `tests/cube_payload.py` exercised optional payload handling using synthetic files. The real CubeProgrammer release, physical barcode scanner, bootloader transitions and commissioning procedure remain unverified.

## Offline bench build

The dist-bench launcher SHA-256 was `336be0b2d6a8e8c4970d9f919b0e379fc8848ff71b9216c6fc0c0bec3872603f`. Polygon-Operations-Bench.zip measured 151,379,244 bytes with SHA-256 `9d0feab292dd8c9d49a18e16d3fce8ad093c228a0a4d94dde1dc103d4815054f`.

* Verified the Windows standalone PuTTY 0.85 executable against the upstream SHA-256 list and its Authenticode signature. Started it without arguments and observed the PuTTY Configuration window, then closed the test process. No connection was opened. The Ubuntu test environment lacked PuTTY and GTK, so the local Linux terminal launch remains untested.
* From a fresh extraction containing spaces, Windows and Ubuntu under WSL passed the layout and smoke tests and the simulated DFU host test. Eight firmware images and five photos matched the reviewed source ZIP. Both operating systems matched all 52 entries in the packaged SHA-256 list.
* Run `python tests/kit.py dist-bench` from Windows and `python3 tests/kit.py dist-bench` from Ubuntu after packaging. Both passed the background and command-line checks, including missing files, same-size content changes and malformed lists in disposable folders.
* The serial setup and scan scenarios cover navigation and operator guidance. Physical programming, driver access, post-service reporting and removable media still require bench validation.

## USB DFU build

The dist-dfu launcher SHA-256 was `a1dd2685c4730a904ff8f17d664d5d52c61d56da553456b16e8eb3dfdd074e97`. Polygon-Operations-DFU.zip measured 150,342,628 bytes with SHA-256 `5619ff7b671763b5a8dc060f79ac431b2c971055a27fcfe7505fbafa33dfe23e`.

* Windows and Ubuntu under WSL passed the library and DFU layout checks, simulated review flow, discovery and scan guards, native smoke tests and firmware comparison after extraction into a folder with spaces.
* Run `./scripts/test-cube.ps1 -Kit dist-dfu` from PowerShell to compile the stand-in outside the kit. It accepts only the USB listing arguments when invoked by the adapter. Both platforms passed argument, process, parser, timeout, expiry, overflow and nonzero exit tests. The parser fixtures cover no devices, one serial, multiple devices, mismatched counts, malformed results and unrelated serials.
* After building the stand-in, run `python tests/desktop_scan.py dist-dfu` in Windows and `python3 tests/desktop_scan.py dist-dfu` in Ubuntu. Each test uses a dummy display and the actual native host. Both returned the expected simulated serial over the launcher pipes.
* No installed CubeProgrammer CLI or physical DFU unit was available. Repeat the scan with a known installation, record the CLI version and compare the result with the vendor UI before enabling further operations. WSL had no USB inventory or tray. Physical Ubuntu USB access remains untested.

## Private firmware review build

The dist-prod launcher SHA-256 was `4d56055424a32dd5299355ae72050465bacb94560ea102146f753d280894d6da`. Polygon-Operations-Review.zip measured 150,324,844 bytes with SHA-256 `a1bc2b04b365ca8404eb5affddd09dc77d1237c3e277a95ccc5dd7109ed1218e`. These identifiers describe the tested build only.

* Compared the extracted firmware directory with the pinned source archive, including eight images, five photos and the generated manifest. The two source ELF copies agreed. The importer rejected malformed HEX, a wrong source digest and an incomplete staging folder.
* Ran the Windows and WSL Ubuntu tests from dist-prod and a freshly extracted folder with spaces. Both passed the model routes, image and photo checks, layout, arrival handling, child probe and nine-frame SDL smoke test. Windows reported no matching USB devices and a tray. WSL reported unavailable USB inventory and no tray.
* Inspected the actual Windows render for the family chooser, OAQ variants, portrait IAQ-C review, library and US multisensor. A separate test copy showed different warnings for a missing ELF and an ELF with a single flipped bit.
* No physical programming, firmware execution, driver installation or commissioning was tested. The [firmware review](firmware-review.md) lists the open compatibility questions.

## Earlier launcher build

Local bench run on 2026-12-21. The source tree contains build scripts and code. The generated dist-wide folder and ZIP are excluded from Git.

| Check | Windows x64 | Ubuntu 22.04 x86-64 under WSL2 |
| --- | --- | --- |
| Identical Polygon.com before and after runs | Passed | Passed via packaged APE loader |
| Clay layout, navigation, USB matching, simulation guards | Passed | Passed |
| Child process checks its own working directory | Passed | Passed |
| Hidden SDL3 window and nine frames with simulated input | Passed, Windows video driver | Passed, X11 video driver |
| Startup client area on the test displays | 2048 × 1273 | 2048 × 1344 |
| SDL output edge samples on resize | Passed | Passed |
| Tray menu creation | Available | Unavailable, launcher keeps its window |
| Live inventory | No matching devices reported | USB sysfs unavailable |
| Staged programs detected | BlueEye and Modbus | Native Modbus |
| Offline Modbus capture | 34 PNG views, exit 0 | 34 PNG views, exit 0 |
| Extracted ZIP at a different path containing spaces | Passed | Passed |

The executable SHA-256 was `a8b635448b6b043a147cc0aaac1fd03741002c93eba36f6667bedd5b67497e95`. The local archive measured 146,566,590 bytes. Its SHA-256 was `8d767b3d9b583c6a0f4eb8873a4fe542453a21ea78ca439f13e73e1fa43abc9a`. Rebuilds may have different hashes.

Layout tests covered 640 × 420 through 3840 × 2160, including 16:9, 16:10, ultrawide and portrait windows. The hidden native windows resized to 1366 × 768 and 960 × 800. The hardware-free tests did not exercise a physical monitor switch or the F11 key itself.

The launch test used the desktop helper in probe mode. Separately, both bundled Modbus binaries ran directly with `--offline --capture-views <new-folder> --exit-after-capture`. The Ubuntu test used WSLg with software rendering and additional Ubuntu graphics libraries staged in a private cache. Those libraries are not part of the USB kit. A normal graphical Linux installation is assumed. The upstream Rust build warns that opening reference documents is Windows-only. No serial connection or programming operation was tested. The release remains unsigned.

## Physical checks still open

1. Start from a USB drive on clean Windows and Ubuntu desktops, with networking disconnected. Check a drive-letter change, a read-only drive and a Linux noexec mount. Verify missing runtime files are diagnosed before field rollout.
2. Use real BlueEye, Modbus Bridge and IAQ Plus units. Record actual IDs at rest and during enumeration. Check repeated arrivals, unplug while minimized, identical adapters, tray reopen and permissions. Verify discovery leaves the port available.
3. Open each packaged program, check its resource paths and confirm no writes occur on launch. Verify behavior when a tool is already open. Certify each firmware path separately with an approved test unit.
4. Review native desktop notifications, assistive technology, display scaling, distribution rights and integrity verification before release.
