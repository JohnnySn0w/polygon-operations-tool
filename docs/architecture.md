# Architecture and scope

## Product contract

One offline kit should work on a bench computer with no developer tools. Open the Tool library first. Show readiness per operation, including missing prerequisites, before asking a technician to connect anything. Keep manual launch available when identification fails. Make installation optional and keep auto-start off for removable media.

The first proof tests the riskiest integration boundary. A shared C application draws the library, selects a tool and reacts to device arrival. Native code talks to the desktop. Existing utilities continue to own their serial sessions. The future programming service, installer, update channel and native notifications are separate milestones.

## Process boundaries

```text
Polygon.com   Cosmopolitan APE
  ├── catalog, readiness, selection, connection policy
  ├── read-only firmware catalog and optional local review files
  ├── Clay layout → software renderer → RGBA frames
  ├── one native host chosen at startup
  │     ├── Windows x64  SDL3, Plug and Play
  │     └── Linux x64    SDL3, USB sysfs
  │     ├── optional list-only CubeProgrammer child
  │     └── events and device summaries return over private pipes
  └── approved child programs, each in its own working directory
        ├── BlueEye Toolbox and its firmware/tools
        ├── Polygon Device Configurator
        └── future script and programmer adapters
```

The parent owns navigation, rendering, dispatch and the lifetime of its desktop helper. The host owns the SDL event loop, window, tray and OS-specific discovery. It passes structured events, never command lines. Frames are sent on change. Bound and validate message lengths and handle either side exiting without waiting indefinitely. A launched utility has an independent lifetime so closing the launcher cannot terminate an update.

### Terminal and training

The core owns the practice job, virtual terminal, text editing, scrollback and navigation. The native helper enumerates ports locally, opens the selected name on request, applies 115200 8N1 and handles bounded reads and writes. It does not take arbitrary device paths from the UI. The return pipe carries an extra fixed-size message only when a serial action is requested. Both programs must ship together.

Simulation cannot open a real port. Leaving the terminal releases the port. The Linux lock is cooperative. Close other serial software first. The multisensor simulation uses a scratch copy of the reviewed ELF and has no transport adapter.

### Offline package verification

The packager produces a sorted SHA-256 list with a file count for the staged payload. It checks every archived file against that list before reporting success. The desktop helper streams files through Zig's standard SHA-256 implementation on an SDL worker thread. The launcher receives the counts and first failure over the existing fixed-length request union. Both the command-line verifier and the desktop check use the same reader. A manifest beside the files is useful for checking copies. Signing remains a release gate.

### USB DFU preflight

The core can ask the native host to locate the CLI or list USB DFU interfaces. Paths and command strings never travel over the pipe. The host uses SDL process streams to drain a bounded response while continuing to service the window. A scan expires after ten seconds and a completed result after thirty. USB inventory changes invalidate a pending scan. Only the parsed status, source type, count, version, index and temporary serial are returned. No transcript or serial is saved by the launcher.

The Windows child starts in the CLI directory. The packaged Linux SDL does not support setting the child working directory. Linux uses the absolute executable path and inherits the kit directory. Validate shared library resolution against a real installation before rollout. Replace the core and both native hosts together when upgrading from the previous wire protocol.

### Display and input

The native helper chooses the display under the pointer, falls back to the primary display and sizes the window against the usable work area. Start and resize messages carry both the layout dimensions and the pixel dimensions. The core uses the former for Clay and the latter for rasterization. A uniform scale keeps text, icons and device photos proportionate. Large displays use a bounded frame of at most 2560 by 1600 pixels. The host maps pointer coordinates into layout units independently of the pixel cap. Always update the host and core together when the protocol changes.

The normal library has two columns. When the window width falls below 86% of its height it switches to a single column. F11 toggles desktop fullscreen. Windows maximize and regular resizing use the same path. Smoke tests sample the edges of the SDL target to catch bars introduced after rasterization.

### Decision record

* **Try Cosmopolitan, Clay and SDL3.** One build of the business logic and layout can travel between platforms. Clay emits geometry and text commands. Draw those using a small CPU renderer, with fonts and photos kept offline. The cost is owning focus, input, accessibility, scaling and rendering tests. Treat those as production requirements.
* **Keep SDL in native helpers.** [Cosmopolitan 5.1.0's loader](https://github.com/jart/cosmopolitan/blob/5.1.0/libc/dlopen/dlopen.c) can compile an auxiliary program at runtime on Linux. A prebuilt helper linked to SDL avoids relying on a system compiler. Measure redraw time and idle CPU before adding animation. A single physical file is optional. An installer or self-extracting package must preserve the same folder contract.
* **Reuse released tools.** Preserve the working directory, ancillary firmware, profiles, docs and notices for each package. A failure in a vendor tool should leave the library usable. Keep packaging separate from serial/BLE protocols. Do not copy a developer's workspace, caches, saved credentials or recordings.
* **Fallback.** If the prototype cannot meet accessibility, support or packaging requirements, retain the catalog and workflow contracts and evaluate two native Avalonia builds. Port a tool only when the workflow requires it.

## Delivery and ownership

The kit root is the directory containing the executable. Never depend on a USB drive letter, the caller's working directory or a sibling repository at runtime. Shared resources live under assets. Each platform has a host and its native runtime beside it. Tools use separate platform and product directories. The first build targets x64 only.

Production packaging should pin source revisions, license records and hashes in a signed release manifest. Validate relative paths, resolve links within the kit and verify dependencies before starting any executable. Trust comes from an independently distributed release key. A checksum next to a mutable program only detects accidental corruption. Stage updates in a new directory and switch when no job is active. Roll back the whole kit as a unit.

Keep portable preferences optional. With read-only media run with defaults and offer a local copy. Never copy credentials or patient/customer data to USB. Leave diagnostics off by default. Store opt-in redacted events locally, segregated by Windows user or Linux account. Existing tools may already write to their own user profiles.

## Milestones and release gates

1. **Portable launcher proof.** Render the same library on both platforms, check real package paths, exercise simulated plug/unplug and launch a harmless child from a path containing spaces. Verify the same APE hash before and after Linux startup.
2. **Bench pilot.** Test removable media with changing paths, disconnected networks, Ubuntu desktop tray availability, missing permissions, multiple devices, duplicate arrival events, keyboard navigation, DPI and external program exit. Record actual identifiers and photos by board revision.
3. **Tool integration.** Audit scripts and distribution rights, prove the required drivers and interpreters on clean hosts, validate the native Linux Modbus build on physical equipment, then prioritize BlueEye serial/BLE parity. Gate operations individually.
4. **Programming.** Add read-only identity probes, then one model-specific programming recipe at a time. Require recorded bench evidence for interruption, recovery and readback before enabling field writes.
5. **Release.** Sign and verify the kit, provide optional local installation, publish the compatibility matrix and test rollback from an offline copy.
