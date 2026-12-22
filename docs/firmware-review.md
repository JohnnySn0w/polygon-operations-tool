# Firmware review for the portable kit

**Engineering review only.** The supplied Firmware_Production.zip contains 542 files. Only 18 sit outside folders marked Archived or Archived Firmware. Folder placement suggests which releases to investigate. It does not establish production approval or compatibility with a particular board.

## Identify a Synetica unit

Open **Synetica Firmware → Identify model**. Match the enclosure, read the printed model, then compare the module with the GSS and Sunrise photos. The square Zone and round IAQ have confusing local names. Do not infer the model from a shared STM32 USB identifier. Stop if the label, fitted sensors or radio variant disagree with the table.

All seven candidates are Intel HEX, version 7.17, marked 915H. The chart in Synetica/FIRMWARE VER.jpg and the corresponding folder names give the following mapping.

| Local name | Manufacturer model | Sensor options | File under firmware/synetica |
| --- | --- | --- | --- |
| IAQ | enLink Zone ENL-ZN-LVC | GSS | fw-zn-lvc_915H_release-7.17.hex |
| IAQ | enLink Zone ENL-ZN-LVCM | GSS | fw-zn-lvcm_915H_release-7.17.hex |
| IAQ+ | enLink IAQ ENL-IAQ-C | GSS and Sensirion | fw-aq-vcp+_915H_release-7.17.hex |
| IAQ+ | enLink IAQ ENL-IAQ-C | Sunrise and Sensirion | fw-aq-vcp+_915H_SRX_release-7.17.hex |
| OAQ | ENL-OAQ Basic | Base | fw-aq-vdp+_915H_release-7.17.hex |
| OAQ | ENL-OAQ-C | GSS | fw-aq-vcdp+_915H_release-7.17.hex |
| OAQ | ENL-OAQ-C | Sunrise | fw-aq-vcdp+_915H_SRX_release-7.17.hex |

The chart limits the air-quality mappings to the listed configurations and expresses uncertainty about other OAQ variants. Treat extra gas or sound options as unresolved. There is no current Modbus Bridge image in this set.

### What a programming adapter must cover

The Synetica folder includes the vendor’s *enLink Firmware Update Procedure V1.3* and Polygon’s *FirmwareUpdateProcessSynetica* dated October 8, 2025. The latter adds site-specific work after the firmware transfer. These notes describe dependencies and acceptance criteria. Follow a validated service procedure for any physical work.

1. Confirm the board and sensor options. Ensure an authorized operator has a secure way to restore device-specific LoRaWAN join settings. Keep those values out of the portable kit and logs.
2. Account for the board-specific power and boot controls, a data-capable micro USB cable, and the switch from the normal virtual serial port to USB DFU. Match the intended unit again after enumeration. The Polygon procedure calls for the latest Windows STM32CubeProgrammer at the time of service. Record the exact version tested before enabling automation.
3. On return to the normal port, the Windows procedure uses PuTTY at 115200 baud, 8 data bits, no parity and 1 stop bit. The COM number in the screenshot is an example. Verify restored join settings, ADR enabled and a 15-minute reporting interval. The ADR control toggles its state, so read it before making changes.
4. Verify the installed version and actual reports in ExactAire. Define recovery for power loss, failed verification and lost join settings. Test Ubuntu tooling and permissions independently.

## Review the US multisensor

**Multisensor Firmware → Review image** checks lorasensor-0.16.6-Release-LD_USA.elf. The standalone image and 0.16.6/US/lorasensor.elf in FW_MS_0.16.6_US.zip match byte for byte. The kit stores one copy. The 2026 Forward folder contains no corresponding commissioning procedure.

The Austin and St. Louis instructions reference 0.14.1. The archived 2024 setup references 0.15.1 and pins STM32CubeProgrammer 2.7.0. Its ST-LINK V2 and SWD fixture, PowerShell wrapper, Python loraprogtool.py and PyCRC belong to that older process. Barcode input participates in constructing device identity. The code also writes commissioning data to EEPROM. Changing only the firmware path risks changing a unit’s identity or join settings.

Before enabling programming, confirm the supported board revisions, fixture, supply, flash and EEPROM layout, bootloader preservation, tool version and recovery steps for 0.16.6. Separate upgrades that preserve existing identities from first-time provisioning. Obtain a redacted known-good bench result for each supported case.

## What travels on the USB drive

The optional firmware folder contains eight candidates, five reference photos and review.json. The manifest records the original member names, byte counts and SHA-256 digests. The importer requires the reviewed source archive with SHA-256 7d47454b4b801616927f81e095983aa30dc2be15cb081aeedad596f1b09b8af9. It checks Intel HEX records, the ARM ELF header and the duplicate ELF before staging. Packaging compares the entire staged firmware directory with the reviewed input.

The launcher checks file length and CRC32 when a candidate is selected or **Check again** is pressed. This detects accidental damage during copying. A match provides no assurance of authenticity, release approval or board compatibility. Restore missing or mismatched files from a trusted kit.

The source ZIP, setup programs, scripts, local configuration, procedures with sensitive information and older firmware stay out of this import. The Smart Controller files were all archived. The MultiTech IP67 R3 document covers a separate gateway provisioning workflow and contains access information. Keep the original ZIP restricted. No programmer, driver installation or device write is triggered by these two review screens.
