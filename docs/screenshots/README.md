# Launcher screenshots

These 1280 × 800 Windows captures show the current source build with the full lab kit. USB discovery, terminal replies and the practice label use simulated input. The [build guide](../build.md) covers Windows and Ubuntu.

| Tool library | USB device selection |
| --- | --- |
| [![Four tool cards and their actions](library.png)](library.png) | [![A shared STM32 identifier with two possible device families](devices.png)](devices.png) |
| **Synetica enclosure identification** | **Sensor module comparison** |
| [![Zone, IAQ and OAQ enclosures with printed model codes](synetica.png)](synetica.png) | [![GSS and Sunrise modules for enLink OAQ](models.png)](models.png) |
| **Firmware review** | **Multisensor rehearsal** |
| [![OAQ-C Sunrise file check and service options](review.png)](review.png) | [![Upgrade rehearsal with a sample barcode and simulated failure options](job.png)](job.png) |
| **Serial terminal** | **Portable kit** |
| [![Demo terminal showing status and version replies](terminal.png)](terminal.png) | [![Bundled applications and firmware with the Verify files action](package.png)](package.png) |

[See the Diagnostics screen and report instructions](../remote-support.md) for beta 3.

## Refresh the gallery

From the repository root, run the [capture script](../../scripts/screenshots.ps1) in PowerShell with the path to a freshly built, staged Windows lab kit.

```powershell
./scripts/screenshots.ps1 -Kit dist-beta3
```

The script calls the launcher's `--snapshot` renderer and copies each `preview.png` here. Review the images before committing. The script overwrites the preview in the selected kit.
