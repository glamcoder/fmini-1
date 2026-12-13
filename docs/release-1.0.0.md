# Fmini-1 Pro 1.0.0

Fmini-1 Pro is authored and maintained by Georgiy Mogelashvili (@glamcoder). It builds on FMini-1 by Guilherme Ruppert and Felucca by Leo Kuroshita and Hügelton Instruments. Full component credits and licence notices are in [Credits](../CREDITS.md) and [Licensing](../LICENSING.md).

This release starts the Fmini-1 Pro version series. Its base includes PR #10 at `0d3384237966ff0a0b2be8df69c15a596adc4f6f`. It includes FM-1 chord mode, USB MIDI host and Bluetooth LE MIDI, plus the Lunar Console firmware and web interface. FM-1 chord mode, USB MIDI host and BLE MIDI are FM-1 features.

| Hardware | Package |
| --- | --- |
| M-VAVE FM-1 | `fmini-1-pro-fm1-1.0.0.fwsc` |
| SMK-37 Pro | `fmini-1-pro-smk37-1.0.0.fwsc` |
| SMK-37 Elite | `fmini-1-pro-smk37-elite-1.0.0.fwsc` |
| MKE-P37 | `fmini-1-pro-smk37-mke-1.0.0.fwsc` |

Before upgrading, export your presets and settings using the editor. Choose the package for your exact hardware model. After upgrading, reselect the **Fmini-1 Pro** MIDI or USB audio port in any DAW project that stored the old port name. The editor recognises the legacy firmware as a separate version series and accepts existing backup formats.

For browser emulator saves, use the [save transfer page](https://fmini1-pro.glamcoder.org/emulator-saves/) to import a transfer file created on the old site. Browser saves are tied to the website that created them.

Automated builds and simulated upgrades cover the four package targets. Validate install, interrupted upgrade recovery and return to stock on each hardware revision before advertising that path as verified.
