# USB MIDI host (FM-1)

Fmini-1 Pro can make the FM-1's USB-C port the **host** of a class-compliant USB-MIDI controller, so a keyboard such as a
ROLI Piano M (LUMI Keys) plays the FM-1 with no computer, phone or separate MIDI host box in between.

> **Status: validated on one FM-1 (2.6.9).** On one FM-1 a ROLI LUMI Keys played the FM-1 through a StarTech
> DKT30CSDHPD3 hub (see *Tested setups*): connect, notes, velocity, pitch bend, hot-plug, no hung notes, ten minutes of
> dense playing. A Teenage Engineering EP-40 Riddim worked on a plain USB-C cable: notes both ways, its clock and
> Start / Stop, hot-plug. TRS MIDI IN (from the EP-40) played alongside the LUMI Keys. Still open: MPE (not
> USB-specific: the host passes all 16 channels unchanged), other controllers and hubs, a device with no MIDI IN
> endpoint (an OUT-only synth: covered by the tests only).
> The host code comes from [Melodee](https://github.com/keremimo/melodee).

## Using it

1. `GLO` > **MIDI SETTINGS** > **USB HOST** (the last line). Turn **ALGORITHM** to switch it **ON**.
2. Connect the controller (see *Power and cables* below). The line shows the state:

   | State | Meaning |
   | --- | --- |
   | `OFF` | the port is the computer's USB device (MIDI, USB audio, the web editor and the installer), as always |
   | `SEARCHING` | the port is a host and waits for a device |
   | `CONNECTED` | a USB-MIDI device is playing; its name (the device's product string) is shown below the line |
   | `NO MIDI` | something answered but has no USB-MIDI interface (a stick, or a hub with no MIDI device on it). Behind a hub this is also the state after the controller is unplugged: plug a controller into the hub and it connects |
   | `LOW SPEED` | a low-speed device (unsupported) |

   Short messages (`USB MIDI READY`, `NO USB MIDI`, `USB LOW SPEED`, `USB MIDI LOST`) appear when this changes.
3. Turn it **OFF** to give the port back to a computer. **USB HOST is never saved: every power-on starts as a USB
   device**, so the web installer, the editor and USB audio always work after a restart.

What the hosted device sends counts as **USB** MIDI: `MIDI IN` must be `USB` or `ALL` (the default), `MIDI CHANNEL` filters
it as usual, and `MIDI CLOCK USB` follows its clock. Notes, velocity, pitch bend, mod wheel, sustain, CCs (including the
`MIDI CC` assignments), Program Change, aftertouch, clock and Start / Continue / Stop / Song Position are taken. SysEx from
the device is ignored (so a controller can never start an update or talk to the editor protocol). The TRS `MIDI IN` jack
keeps working at the same time.

What the FM-1 plays on its own keys goes to the device as USB MIDI (when the device has a MIDI OUT endpoint), exactly what a
computer would receive.

When the device is unplugged, stops answering, or USB HOST is turned off, every held note is released (also notes held
from TRS at that moment), so nothing hangs. Plugging the device in again reconnects it.

While the FM-1 is a host there is no computer connection: no USB MIDI or USB audio to a computer, no web editor and no
updates over USB. Entering host mode stops a running USB audio stream.

## Devices

- Full-speed, class-compliant **USB-MIDI 1.0** devices: bulk or interrupt endpoints, input and/or output (input-only
  controllers and output-only synths both work). The first USB-MIDI interface found is used; one device at a time.
- Directly, or behind a hub (a hub, or two hub chips in one case: up to two levels, seven ports each). While one device
  plays, other hub ports are not scanned.
- Not supported: low-speed devices, MIDI 2.0, more than one MIDI device at once, MIDI over USB audio-class 2.0 streaming
  only, SysEx in either direction, device-specific LED / mode protocols.
- Output to a hosted synth: turning USB HOST off (or unplugging) while an FM-1 key is held does not send that synth a
  note-off; release the key first, or send All Notes Off from the synth.
- **MPE** controllers: MPE sends each note on its own channel. Set `MIDI CHANNEL` to `ALL`, or switch the controller to
  single-channel mode (the ROLI Piano M / LUMI Keys does this in ROLI's app or with its mode buttons).

## Power and cables (read this before buying adapters)

**The FM-1 does not supply 5 V (VBUS) on its USB-C port.** Its port is wired as a device (a power sink); the firmware
switches the USB controller to host mode, but nothing on the board can power a device. A USB device that gets no 5 V from
its cable usually does not connect at all, even if it has its own battery, because it waits for VBUS before it attaches.

So the bus needs 5 V from somewhere else. Configurations, from the most to the least likely to work:

1. **A powered USB hub that puts 5 V on its upstream port too**, connected to the FM-1 with a plain USB-C-to-USB-A OTG
   adapter (or a USB-C-to-USB-B / C-to-C cable as the hub needs), the controller on one of the hub's downstream ports.
   Many self-powered hubs only connect when they see 5 V from the host; such a hub stays silent here (`SEARCHING`).
2. **A USB-C OTG adapter with power pass-through** ("OTG + charging" Y-adapter or a USB-C dongle with a PD charging input
   and USB-A ports) plugged into the FM-1, a charger on its power input, the controller on its USB-A port. Adapters that
   negotiate power with a PD controller may refuse to give 5 V to the USB-A side when the USB-C side does not present
   itself as a power source (the FM-1 presents itself as a sink); simple passive Y-adapters do not have that problem.
   With such an adapter the FM-1 is usually charged at the same time.
3. A passive OTG adapter or a plain USB-C cable alone (no external power): works only with a device that attaches without VBUS
   (a battery-powered EP-40 does). Does not work with the ROLI LUMI Keys.

USB-C role negotiation (CC lines, Power Delivery) is not used by this feature: the FM-1 does not drive its CC pins as a
source, and the firmware chooses the host role itself. A USB-C-to-USB-C cable from the FM-1 straight to another USB-C
device therefore has nobody supplying VBUS and nobody taking the host role on the CC lines; use a hub or adapter as above.

### Tested setups

| Setup | Result |
| --- | --- |
| StarTech **DKT30CSDHPD3** USB-C dock: a USB-C charger in its PD charging input, its own attached USB-C cable into the FM-1, the LUMI Keys on a USB-A port | works; the FM-1 and the LUMI Keys charge from it |
| The same dock with the FM-1 and the LUMI Keys both on its USB-A ports | nothing (no host on the hub's cable: the FM-1 must be on the dock's own cable) |
| A plain USB-C cable from the FM-1 to the LUMI Keys | `SEARCHING` (no 5 V) |
| A plain USB-C cable from the FM-1 to a Teenage Engineering **EP-40** Riddim (on its batteries) | works: the EP-40 attaches without 5 V from the cable. Its pads and sequencer play the FM-1, the FM-1's keys play its pads (notes 36-83), `MIDI CLOCK USB` follows its clock and Start / Stop. Notes played in its keys mode did not reach the FM-1: no USB packet arrived at all (the MIDI MONITOR's count stayed), so the EP-40 apparently sends nothing over USB in that mode; parked |
| Anker PowerExpand Elite 13-in-1 (Thunderbolt 3 dock) | not expected to work: its USB ports need a Thunderbolt computer (not tried) |

Never connect two power sources that both drive VBUS into each other (for example a powered hub that back-powers *and* a
pass-through adapter with a charger). Use one source of 5 V.

## Installing and going back

Install the `.fwsc` like any Fmini-1 Pro release: the web installer (<https://fmini1-pro.glamcoder.org/>, Chrome or Edge, or
a local copy of it for your own build: [BUILDING.md](BUILDING.md)) or `python3 tools/fm1_install.py fmini-1-pro-fm1-<version>.fwsc`.

To go back, install the previous release (for example v2.6.8 from the GitHub Releases page) the same way. The update
loader and the recovery paths are not changed by this feature; the FM-1 starts as a USB device on every power-on, so the
installer can always reach it. If an install fails and the FM-1 no longer starts, recovery needs
[FM-1-transporter](https://github.com/kurogedelic/FM-1-transporter). Installing firmware is at your own risk.

## For developers

- `FELUCCA_USB_HOST` (build flag; `firmware/src/felucca.c`): 1 for the FM-1 build of Fmini-1 Pro, 0 for the SMK-37 and
  Felucca's own UI. The update loader is always built without it. `FELUCCA_USB_HOST=0 ./build.sh` builds the FM-1 without it.
- `firmware/src/usb_host.c` (enumeration, hubs, the endpoint poll), `firmware/src/usb_host_desc.h` (descriptor walk,
  packet filter, product string), `firmware/hal/fm1_usb.h` (`fm1_usb_host_attach`, `fm1_usb_line`), the hooks in
  `firmware/src/usb.c` (`usb_poll`, `usb_retry`, `usb_detach`, `midi_out_event`), `main.c` (`uh_task` in the main loop),
  the line in `fmini_app.c` (`fa_uh_*`).
- Threads: the main loop enumerates with blocking control transfers (the UI pauses for up to a few seconds with a hub or a
  device that does not answer; the audio, the keys and TRS MIDI run in interrupts and are not affected). Once a device is
  running, the 2 kHz TIMER5 poll owns the controller and never waits. Incoming events go to the existing MIDI ring
  (`midi_enqueue`, source 1 = USB) and are played by the audio interrupt as any USB MIDI; a packet waits in the endpoint
  while the ring is too full (room is kept for TRS). A session that ends sets `midi_in_overflow`, which the audio
  interrupt already uses to release every held note after a lost note-off; so does switching USB HOST on while a
  computer was connected (its note-offs cannot arrive any more).
- A device with no IN endpoint behind a hub gives TIMER5 nothing to notice an unplug with while no output is pending, so
  the main loop reads its hub port every 250 ms between OUT packets (`uh_out_only_check`; TIMER5 pauses meanwhile,
  since FADDR and INDEX are shared).
- Tests: `tests/usb_host_test.c` (in `tests/run_tests.sh`, also under ASan/UBSan) runs the production code against a model
  of the SIE, a keyboard, hubs and a mass-storage stick; `tests/fmini_app_test.c` covers the MIDI SETTINGS line. Neither
  tests the USB controller itself: its register sequences come from the AC79 SDK's USB0 host code.
- Source and licence: Melodee (GPL-3.0-only) at `73b54d4946c945a17b28bd99462dbaa07afecca2`, by Kerem Kilic (keremimo) with
  the enumeration, hub handling, input and tests of recursivefieldinstruments (Adrien Tibi). An MPL-2.0 port of the same
  code lives in [felucca-bsp](https://github.com/hugelton/felucca-bsp) (`chip/usb_host.c`,
  `1469240242ff4bd7a5d8b0fe4ea910cb3c894daa`); it was read for comparison, nothing was copied from it.

## Hardware acceptance checklist

Record the firmware version (`GLO` > `ABOUT`) and the exact hub / adapter models used. Steps marked *(regression)* check
that nothing else changed.

**A. Device mode (regression; USB HOST never touched)**

- [ ] A1. Power on with a computer attached: the FM-1 appears as USB MIDI (and USB audio); the computer's notes play it.
- [ ] A2. USB audio: record the FM-1 on the computer (44.1 and 48 kHz).
- [ ] A3. The web editor connects and reads / writes a patch.
- [ ] A4. The web installer sees the FM-1 (identity / version), without installing.
- [ ] A5. TRS MIDI IN from another source plays as before.

**B. Switching**

- [ ] B1. `USB HOST` ON with nothing attached: `SEARCHING`; the computer (if attached) loses the FM-1; audio keeps playing
  from the keys without glitches.
- [ ] B2. `USB HOST` OFF: within about a second the computer sees the FM-1 again (MIDI, audio, editor).
- [ ] B3. Turn the FM-1 off and on with USB HOST ON before: it starts as a USB device (`OFF`).
- [ ] B4. With USB HOST ON, `OCT-` + `OCT+` held 5 s still enters UBOOT; cancel it.

**C. ROLI LUMI Keys / Piano M (each cabling you try: hub model / adapter model / power source)**

- [ ] C1. USB HOST ON, plug the Piano M: `CONNECTED`, its name under the line, `USB MIDI READY` shown. Note how many
  seconds it takes.
- [ ] C2. Notes and velocity play; the `MIDI MONITOR` (`GLO` > `MIDI SETTINGS`) shows them with the `USB` count rising.
- [ ] C3. Pitch bend / glide strip, any CC it sends; sustain if a pedal is attached to the Piano M.
- [ ] C4. MPE: with MPE on in the Piano M and `MIDI CHANNEL ALL`, notes play; with `MIDI CHANNEL 1` only channel 1 plays.
- [ ] C5. Hold a chord and unplug the Piano M: every note stops at once, `USB MIDI LOST`, the line goes `SEARCHING` (behind a hub then `NO MIDI`).
- [ ] C6. Plug it in again: `CONNECTED` again and it plays (repeat C5 / C6 five times).
- [ ] C7. Hold a chord and turn USB HOST OFF: notes stop; the computer sees the FM-1 again.
- [ ] C8. Play the Piano M and a TRS MIDI source together: both play; unplugging the Piano M releases the TRS notes held
  at that moment (expected) and TRS keeps working.
- [ ] C9. Ten minutes of dense playing (fast trills, chords, bends, POLY mode with the 2nd core OFF and ON): no clicks,
  dropouts, hung notes or freezes; the screen keeps updating.
- [ ] C10. The FM-1's own keys light / play the Piano M's keys if it reacts to incoming notes (MIDI OUT to the device).
- [ ] C11. Battery: the FM-1 and the Piano M on battery with the chosen power source; note whether either charges.

**D. EP-40 (or another class-compliant USB-MIDI device with MIDI OUT and clock)**

- [ ] D1. `CONNECTED` with its name.
- [ ] D2. Its sequencer plays the FM-1 (MIDI IN); `MIDI CLOCK USB`: the FM-1's ARP / SEQ follow its tempo, Start / Stop.
- [ ] D3. The FM-1's keys reach the EP-40 (MIDI OUT) on the FM-1's channel.
- [ ] D4. Unplug during playback: no hung notes on the FM-1; the FM-1's SEQ stops within half a second without clock.

**E. Hubs and odd devices**

- [ ] E1. The Piano M behind a hub; then plug it into another port of the hub while USB HOST stays ON.
- [ ] E2. A USB stick (or a hub with nothing usable): `NO MIDI`, nothing else happens; unplug it, plug the Piano M: works.
- [ ] E3. A low-speed device (a cheap USB keyboard or mouse): `LOW SPEED`, nothing else happens.

**F. After testing**

- [ ] F1. USB HOST OFF; A1-A4 again.
- [ ] F2. Install the previous release with the web installer (rollback) and then this one again.
