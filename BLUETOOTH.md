# Bluetooth MIDI (FM-1)

Fmini-1 Pro can connect the FM-1 to a **Bluetooth LE MIDI** device, such as a ROLI Piano M (LUMI Keys), another synth, or a
phone or tablet app that offers a BLE-MIDI port. The FM-1 is the one that connects (the *central*): you pick the
device on the FM-1, and it plays the FM-1 as a USB MIDI device would. No cable, hub or 5 V supply is needed.

> **Status: validated on one FM-1 (2.6.10) with a ROLI LUMI Keys.** It connected from the list without a pairing code,
> quickly; the radio started with no audible click; ten minutes of dense playing, switching it off with a chord held
> (the notes stopped) and back on (it reconnected almost at once), walking out of range and back, a power cycle (OFF
> after it, the device found again at ON), switching BLUETOOTH on and off, FORGET and a new pick, Bluetooth beside USB
> HOST and beside a computer, and the rollback install all passed; the latency is good for playing. Not tried: a
> Piano M, a phone app with a PIN, the battery drain. Re-checked after the review fixes (the device list while
> connected, DISCONNECT, the search paused while the list is open): as expected. The stack and the radio driver come from
> [Optimist](https://github.com/w0ts/optimist).

## Using it

1. `GLO` > **MIDI SETTINGS** > **BLUETOOTH** (the last line), then **ALGORITHM** opens its page.
2. **BLUETOOTH**: turn **ALGORITHM** to switch it **ON**. The first time after a power-on this starts the radio (the
   sound may click once). Bluetooth is **never saved**: every power-on starts with it OFF.
3. Wake the device and make it discoverable as a Bluetooth MIDI device (on the Piano M, as its manual says for
   Bluetooth; it must not be connected to a phone or computer at the same time).
4. **DEVICE** > **ALGORITHM** opens the list of nearby BLE-MIDI devices (the FM-1 listens for them while the list is
   open). Turn **SELECT** to the device and **ALGORITHM** to connect.
5. The page shows the state:

   | State | Meaning |
   | --- | --- |
   | `CONNECTING` | the FM-1 is setting up the link |
   | `PAIRING` | the device asked for pairing; it runs by itself (Just Works) |
   | `TYPE THIS PIN ON IT` + six digits | the device can type (a phone, a computer): enter the digits there |
   | `CONNECTED` + name | MIDI flows both ways; `BT MIDI READY` is shown once |
   | `LOOKING FOR` + name | the remembered device is being looked for |
   | `FAILED: …` | see *When it fails* below; it stays until you act |
   | `NO RADIO CALIBRATION` | this FM-1 has no stored radio calibration (below): Bluetooth cannot start |
   | `2ND CORE IS ON` | the second core runs (Fmini-1 Pro has no setting for it; please report this) |

While a device is connected the list shows only that one, as `CONNECTED`: the radio has one link and cannot scan
meanwhile (and a connected device stops advertising). **ALGORITHM** on it disconnects, and the list starts searching;
the device stays remembered. While the list is open the FM-1 also stops looking for the remembered device (its
connection attempts would hold the scan off) and looks again when you leave the list without a pick.

The device you connected to is **remembered** (with its pairing keys). Whenever BLUETOOTH is ON and nothing is connected,
the FM-1 looks for it by itself: every few seconds for the first 30 s, then every 10 s. So after a power-on, switching
BLUETOOTH ON is enough to get it back. **FORGET DEVICE** drops it (pair again from the list afterwards; you may have to
forget the FM-1 on the device too).

What the device sends counts as **USB** MIDI: `MIDI IN` must be `USB` or `ALL` (the default), `MIDI CHANNEL` filters it
as usual, and `MIDI CLOCK USB` follows its clock. Notes, velocity, pitch bend, CCs (including the `MIDI CC`
assignments), Program Change, aftertouch, clock and Start / Continue / Stop / Song Position are taken. SysEx is
ignored. TRS MIDI and a USB connection (a computer, or USB HOST) keep working at the same time. What the FM-1 plays on
its own keys goes to the device too.

When the link ends (out of range, the device switched off, BLUETOOTH OFF), every held note is released, so nothing
hangs; notes held from TRS or USB at that moment are released too.

## When it fails

| Message | What to do |
| --- | --- |
| `NOT FOUND` | the device was not heard for 10 s: is it on, advertising, and not connected to something else? |
| `FAILED: NO MIDI` | it connected but has no BLE-MIDI service |
| `FAILED: PAIRING nn` | the pairing was refused (`nn` is the Bluetooth reason): forget the FM-1 on the device, try again |
| `FAILED: KEY` | the device forgot the pairing: pick it again from the list |
| `FAILED: LOST nn` | the link dropped six times while being set up: move closer, try again |
| `FAILED: GATT nn` | the device answered something unexpected while the MIDI port was being set up |

## What it does not do

- The FM-1 only connects **out**. It never advertises, so a phone or a computer cannot find or connect to the FM-1
  (connect from the FM-1 instead, to an app that offers a BLE-MIDI port).
- One device at a time. Bluetooth audio is not part of this.
- No LE Secure Connections (legacy pairing only: Just Works, or the PIN shown on the FM-1). A device that insists on
  Secure Connections fails with `FAILED: PAIRING`.
- Firmware updates and the web editor never go over Bluetooth.

## The radio's calibration

The radio needs the calibration M-VAVE's factory firmware stores on every FM-1 (four small records in the stock
firmware's settings area at flash `0x0E8000`). Fmini-1 Pro reads it in place and never writes there; Fmini-1 Pro's own storage
does not reach that area. If it is missing (an FM-1 whose flash was erased or rewritten there by other firmware), the page
says `NO RADIO CALIBRATION` and nothing is transmitted.

## Installing and going back

As for any Fmini-1 Pro build: the web installer, or `python3 tools/fm1_install.py fmini-1-pro-fm1-<version>.fwsc`. To go back,
install the previous release. The update loader is unchanged, and Bluetooth is OFF at every power-on (the radio is
only started when you switch it ON), so a problem with the radio can never stop the FM-1 from starting or from being
updated. The remembered device is kept in its own flash object; older firmware ignores it.

## For developers

- `FELUCCA_BLE` (`firmware/src/felucca.c`): 1 for the FM-1 build of Fmini-1 Pro, 0 for the SMK-37, Felucca's own UI, the
  browser emulator and the update loader.
- `firmware/src/ble/`, `firmware/hal/fm1_ble.h`, `fm1_ble_rf.h`, `ble_rf_tables_v15.h`: Optimist's stack, radio driver
  and the radio's start-up values (w0ts/optimist at `517d1de2136f2b426257b8154dc39b7dd425068c`), with two Fmini-1 Pro
  switches in `ble_cfg.h`: `BLE_ADVERTISE` 0 (central only: no advertising) and `BLE_BIG` (the three big blocks in the
  `.pool` section, for the RAM budget; the PLL table too, `FM1_BLE_BIG`). How the stack and the radio work:
  Optimist's `docs/BLE-STACK.md` and `docs/BLE-HW-FACTS.md`.
- `firmware/src/midi_ble.c`: the firmware's side (after Optimist's `io/midi/midi_ble.c`, `ble_devices.c`,
  `ble_connect.c`): the radio's start, MIDI in (a ring drained in the 2 kHz TIMER5 slot of the UART into
  `midi_enqueue`, as USB) and out (`midi_out_event`), released notes (`midi_in_overflow`), the device list, a pick, the
  remembered device and its search, the flash object `OBJ_BLE` (`storage.c`, 0xBA000 / 0xBB000). The page and the list:
  `fmini_app.c` (`fa_bt_*`, `fa_gl` 9 and 10).
- Threads: the stack runs in the two BLE interrupts (priority 2, below the audio and TIMER5); the main loop calls it with
  them held (`fm1_ble_irqs_hold`). The radio's start-up runs once, from the main loop, at the first ON.
- The second core: Optimist holds it while the radio's program runs; Fmini-1 Pro cannot start it again after boot, so
  Bluetooth is refused while it runs (`2ND CORE IS ON`; Fmini-1 Pro's own UI never turns it on).
- Tests: `tests/ble_*_test.c` (Optimist's: primitives and crypto, the stack against simulated peers, the WL82 driver
  against a fake engine, the scanner, the central role), `tests/midi_ble_test.c` (midi_ble.c against a scriptable
  stand-in, `tests/midi_ble_test_stack.h`), `tests/fmini_app_test.c` (the page and the list); none tests the radio itself.

## Hardware acceptance checklist

Record the firmware version (`GLO` > `ABOUT`) and the devices used.

**A. Nothing else changed (BLUETOOTH never switched ON)**

- [ ] A1. The FM-1 starts, plays, and a computer sees it as USB MIDI and USB audio; the editor and the installer connect.
- [ ] A2. USB HOST with the Piano M (dock) or the EP-40 (cable) works as before.

**B. The radio**

- [ ] B1. BLUETOOTH ON: no `NO RADIO CALIBRATION`; note whether the sound clicks once.
- [ ] B2. BLUETOOTH OFF and ON again, ten times, playing meanwhile: no freeze, no stuck note.
- [ ] B3. Turn the FM-1 off and on: BLUETOOTH is OFF.

**C. ROLI LUMI Keys / Piano M**

- [ ] C1. The list shows it (note its name, and how long it takes to appear).
- [ ] C2. Pick it: `CONNECTED` and `BT MIDI READY`; note whether it asked for pairing and how long it took.
- [ ] C3. Notes, velocity, pitch bend; the MIDI MONITOR's USB count rises.
- [ ] C4. Hold a chord and switch the Piano M off: the notes stop, `BT MIDI LOST`, then `LOOKING FOR PIANO M`.
- [ ] C5. Switch it on again: it reconnects by itself (note how long it takes).
- [ ] C6. Restart the FM-1, BLUETOOTH ON: it reconnects without the list.
- [ ] C7. Ten minutes of dense playing: no lag you can hear, no stuck notes, no freezes; note the latency against USB.
- [ ] C8. Walk away until it drops; come back: it reconnects.
- [ ] C9. FORGET DEVICE, then pick it again from the list.

**D. Others (any you have)**

- [ ] D1. An iPhone / iPad app with a BLE-MIDI port (e.g. a synth app): connect from the FM-1; note whether a PIN is
  asked and whether typing it works.
- [ ] D2. The EP-40 if it offers BLE-MIDI, otherwise any other BLE-MIDI controller.
- [ ] D3. USB HOST and Bluetooth at the same time (the EP-40 on USB, the Piano M on Bluetooth): both play.

**E. After testing**

- [ ] E1. BLUETOOTH OFF; A1 again.
- [ ] E2. Install the previous release (rollback), then this one again.
