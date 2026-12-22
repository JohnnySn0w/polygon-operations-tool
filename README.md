# Polygon Operations Tool

Portable desktop launcher for a field technician's Windows and Ubuntu USB kit. Open the Tool library without a network connection, see which utilities are present, and choose the right one when hardware appears.

[![The tool library with BlueEye, Modbus, Synetica and Multisensor](docs/screenshots/library.png)](docs/screenshots/README.md)

[Browse all eight screenshots](docs/screenshots/README.md)

[Download the portable Windows and Ubuntu kit](https://github.com/JohnnySn0w/polygon-operations-tool/releases/tag/v0.1.0-beta.3) · [All releases](https://github.com/JohnnySn0w/polygon-operations-tool/releases)

**Need help with a device?** Reproduce the problem, open **Kit → Diagnostics** and choose **Include Modbus** or **Save report**. Review the timestamped text file before sending it privately. [Report locations and startup troubleshooting](docs/build.md#send-a-support-report)

**Experimental.** The terminal starts with a virtual device. Commands sent after manually connecting to a live port can change device settings. The external utilities have their own controls. Use a trusted copy of the whole folder.

| Read first | Purpose |
| --- | --- |
| [Architecture](docs/architecture.md) | Scope, process boundaries, runtime and tradeoffs |
| [Device and tool integrations](docs/portable-launcher.md) | Existing applications, script inventory and device art |
| [Device workflows](docs/workflows.md) | Matching rules, flash safeguards and fault handling |
| [Firmware review](docs/firmware-review.md) | Synetica model and sensor table, US multisensor release and commissioning gaps |
| [Build and verification](docs/build.md) | Reproduce the proof of concept and check a USB kit |
| [Bench results](docs/verification.md) | Observed platform behavior, checksums and remaining hardware checks |
| [GitHub releases](docs/releases.md) | Build, test and publish portable beta ZIPs in GitHub Actions |

Target platforms for the proof are Windows x64 and Ubuntu x86-64. A shared executable does not make a Windows vendor application run on Linux.

Extract the portable kit and start `Polygon.com` on Windows or `sh polygon.sh` on Ubuntu. Open **Kit → Verify files** after copying the kit. Press F11 for fullscreen. The Modbus card offers normal and offline modes on both platforms. BlueEye is available on Windows only. The Synetica and Multisensor cards support offline identification and file review. They cannot program a device.

Choose **Terminal** in the top bar and enter `help`, `status` or `version`. To practice a multisensor job, choose **Multisensor Firmware → Review image → Rehearse → Use sample**. The wizard checks the US image and simulates transfer, verification failure and probe loss in memory.

Choose **Synetica Firmware → Identify model**, select the model and sensor, then open **Check DFU**. **Scan USB** lists USB interfaces through a local STM32CubeProgrammer installation. See the [setup instructions](docs/build.md#check-synetica-usb-dfu). For a hardware-free walkthrough, choose **Devices → Simulate USB → Identify model**.

**Serial setup** on the Synetica image screen shows the line settings. Windows includes PuTTY. Ubuntu can use a locally installed PuTTY. **Open PuTTY** opens configuration with no port or session arguments. Only connect after confirming the intended device.
