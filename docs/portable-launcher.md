# Polygon Operations Tool

Design proposal for Windows and Ubuntu. The agreed defaults are **Tool library** on launch and **portable** distribution on a USB drive.

## Operator experience

Open a tool manually, even with no device connected. When hardware arrives, offer a notification by default. Allow automatic opening of an application only for a confirmed device profile. Keep the launcher accessible through its window if the desktop has no tray support.

The Synetica bridge and IAQ Plus can both report `0483:5740`. Show a chooser for that ID. A port identifies a connection, and an adapter can serve multiple downstream devices. Never use a port number, shared USB ID or picture to select firmware. Never start a write, erase or lock operation on connection.

## Technology choice

The [architecture decision](architecture.md) evaluates a shared C launcher with Cosmopolitan, Clay and SDL3. The earlier Avalonia proposal remains a fallback. The inventory below describes integration targets, including work beyond the proof.

## Tool library and packaging

Each tool entry should declare the supported OS and architecture, package version, launch target, working directory, required runtime, device profiles and checks for external dependencies. Show what is bundled, installed locally, missing or unsupported for each operation. An unavailable programmer should not prevent viewing live readings.

| Tool | Candidate payload | Work still needed |
| --- | --- | --- |
| BlueEye Toolbox | Windows WPF release with adjacent firmware, tools and label template | Check J-Link and nrfjprog for bootloader work. Check Brother b-PAC for labels. Ubuntu needs a separate UI and replacements for Windows BLE and discovery calls. |
| Polygon Device Configurator | Native Windows and Ubuntu Rust releases with normal and offline launch actions | Test serial access with hardware. The Linux configurator cannot open bundled reference files yet. Keep configuration separate from firmware updates. |
| Synetica | Seven 915H images and five photos in the private review kit | Validate the USB DFU transition, version checks, post-service settings and recovery per board. |
| Multisensor | US 0.16.6 image review | Confirm the current board, memory layout and commissioning process before enabling writes. |

For each script, capture its interpreter, inputs, side effects, expected result and failure handling. Launch reviewed commands with explicit argument lists. Keep credentials and bench-specific data out of portable packages and logs. Only include redistributable dependencies. Offer a local installation check for drivers, USB permissions and vendor components that must stay on the host.

For confirmed STM32 workflows, evaluate the [STM32CubeProgrammer CLI](https://www.st.com/en/development-tools/stm32cubeprog.html) on both platforms. Verify redistribution terms and the required supporting files for the exact version before bundling. See the [firmware review](firmware-review.md) for the two different CubeProgrammer requirements in the supplied materials.

## Device artwork

Use verified product photos or CAD renders keyed by manufacturer, model and hardware revision. Keep source and review status with each asset. Show a generic USB symbol when identification is ambiguous.

The existing `modbus-work/native/modbus-configurator/assets/devices/` collection includes `bridge.png` and `iaq_plus.png`. Check those photos against the deployed variants and review visible labels before shipping. Obtain matching BlueEye and multisensor references before replacing the illustrative mockup drawings.
