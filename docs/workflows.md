# Device and programming workflows

## Discovery

Inventory existing devices at start without generating a storm of notifications. Poll or subscribe to OS events without opening serial ports. Normalize transport, instance ID, USB VID/PID, optional serial, product string and current path. Keep a physical device distinct from its interfaces and from any sensor downstream of a bridge.

| Observation | Library action |
| --- | --- |
| No connected equipment | Offer the complete manual library. |
| Shared STM32 identifier 0483:5740 | Ask the user to distinguish a Modbus Bridge from another enLink product. Never infer IAQ Plus. |
| STM32 bootloader 0483:DF11 | Offer manual model selection. Keep an open review in place. Only an operator can request the USB list. |
| Nordic 1915:521F or 1915:C00A | Suggest BlueEye dongle tools only. Never claim the sensor itself was identified. |
| FTDI 0403:6001 or unknown adapter | Generic serial route. Require user selection. |
| Independently confirmed product and revision | Offer a matching tool. Permit an opt-in open-only rule where tested. |
| Multiple devices or conflicting evidence | Show candidates. Require a fresh selection before acquiring a port. |

Evidence comes from modbus-work's adapter.rs and docs/evidence/enlink-iaq-plus-live-readings.md and BlueEye-Toolbox's Transport/SnifferDfu.cs. Recheck on real hardware. Ignore unrelated USB peripherals. Coalesce repeated events. Removing a device invalidates the pending target. Expect bootloaders to enumerate with a different identity and require a verified association before continuing.

## Catalog and adapter contract

The proof uses a compiled allowlist. A future versioned catalog should map each stable tool ID to a display name, icon, supported operating systems and architectures, approved package digest, executable and working directory, dependency checks, supported operations and device match evidence. It may select a reviewed adapter. It must never authorize free-form shell commands.

An adapter reports readiness per capability, validates typed inputs, obtains exclusive ownership of the selected transport, launches a pinned executable with an argument vector, normalizes progress and releases ownership. Return separate outcomes for missing prerequisite, user cancellation, timeout, disconnect, nonzero exit, verification failure and success. Do not log secrets, keys or complete vendor transcripts.

## Script intake

For each script obtain its owner, revision, interpreter and version, supported boards, transport and wiring, required files, arguments, working directory, elevation needs, side effects, prompts, timeouts, exit codes and recovery instructions. Capture a known-good bench run with secrets removed. Keep test fixtures separate from production device profiles.

* The current BlueEye release already includes app flashing. Original bootloader batch files perform recovery and one can set readback protection. Never expose them as one-click launcher actions.
* Review the enLink banner, snapshot and menu tools separately from configuration writers. Exclude credential capture and developer packaging scripts from operator bundles.
* The [firmware review](firmware-review.md) distinguishes Synetica USB DFU and its serial follow-up from the archived multisensor ST-LINK provisioning scripts. The launcher leaves the manual review open when a device arrives. The selection represents a reference file only and is never bound to a port.

## Future write sequence

Identify device → check revision, supply, probe and firmware compatibility → show exact target and planned changes → explicit operator confirmation → acquire exclusive access and recheck identity → program → verify → reconnect and read version → record outcome.

Never trigger this sequence from a plug event. Block ambiguous identity and unapproved images. On power loss, unplug or verification failure mark the result unknown and preserve recovery guidance. Avoid retries of erase or protection commands. Do not offer process termination during a critical write. Require an explicit recovery recipe for each supported board.
