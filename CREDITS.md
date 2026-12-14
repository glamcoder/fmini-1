# Credits

Fmini-1 Pro is authored and maintained by [Georgiy Mogelashvili (@glamcoder)](https://github.com/glamcoder). It builds on [FMini-1 by Guilherme Ruppert](https://github.com/ruppert/fmini-1) and [Felucca by Leo Kuroshita and Hügelton Instruments](https://github.com/hugelton/Felucca).

Felucca is Leo Kuroshita's ([@kurogedelic](https://github.com/kurogedelic), [Hügelton Instruments](https://hugelton.com)). It uses and
thanks the work below; each keeps its own licence (see [LICENSE](LICENSE), [LICENSING.md](LICENSING.md) and [LICENSES/](LICENSES/)).

- **[Hügelton Instruments](https://hugelton.com)** (Leo Kuroshita, [@kurogedelic](https://github.com/kurogedelic)):
  Felucca itself; the PHASE engine's waveforms (a C port of the oscillator of
  [CrispyZebra](https://github.com/hugelton/CrispyZebra), GPL-3.0); the DRUM voices and kits; the Hügelton Sample
  Pack (the drum samples, GPL-3.0-only, not CC0); the [Fukiai](https://github.com/hugelton/Fukiai) icon
  font ([MIT](LICENSES/MIT-Fukiai.txt)); the ANALOG, LOFI, TRIO, WHEEL and NOISE engines
  ([Felucca-Engines](https://github.com/hugelton/Felucca-Engines), [MIT](LICENSES/MIT-Felucca-Engines.txt))
- Fonts: [Inter Tight](https://github.com/rsms/inter-tight) by The Inter Project Authors, [SIL OFL 1.1](LICENSES/OFL-InterTight.txt);
  the browser emulator's labels: [DotGothic16](https://github.com/fontworks-fonts/DotGothic16) by The DotGothic16 Project Authors, [SIL OFL 1.1](LICENSES/OFL-DotGothic16.txt)
- VOICE engine: after [klattsch](https://github.com/tgies/klattsch) by Tony Gies (MIT); formant data from Klatt (1980) and Hillenbrand et al. (1995)
- PHYS engine: models ported from [DaisySP](https://github.com/electro-smith/DaisySP) by Electrosmith and Emilie Gillet ([MIT](LICENSES/MIT-DaisySP.txt)) and from Emilie Gillet's [eurorack](https://github.com/pichenettes/eurorack) code ([MIT](LICENSES/MIT-Rings.txt))
- FM6 engine: msfa from [Dexed](https://github.com/asb2m10/dexed) by Google Inc. and Pascal Gauthier ([Apache-2.0](LICENSES/Apache-2.0-msfa.txt))
- FMINI filter (FMini-1 1.7.0): the Minimoog ladder's calibration (the singing pitch against the corner, the feedback lag pole, the critical loop gain,
  the cutoff and emphasis dials) read from the circuit notes of [CA-72](https://github.com/idlefoundry/ca-72) by idlefoundry (GPL-3.0-or-later); the
  integer implementation (tools/fmini_filter.py, firmware/src/eng_fmini.c) is written for this firmware
- Second core: its start, mailbox and guards from [X0X](https://github.com/charlesvestal/fm1-x0x) by [charlesvestal](https://github.com/charlesvestal)
  with the dual-core findings of [Melodee](https://github.com/keremimo/melodee) by [keremimo](https://github.com/keremimo); its audio split,
  measurements and hardening after [Jangada](https://github.com/zednaked/jangada) by [zednaked](https://github.com/zednaked) (all GPL-3.0)
- USB MIDI host (FMini-1, `firmware/src/usb_host.c`, `usb_host_desc.h`, the host part of `firmware/hal/fm1_usb.h`,
  `tests/usb_host_test.c`): from [Melodee](https://github.com/keremimo/melodee) (GPL-3.0-only, at `73b54d4`) by
  [keremimo](https://github.com/keremimo) (Kerem Kilic, Ellic Studio), with the enumeration, hub handling, input, descriptor
  parser and SIE / bus tests of [recursivefieldinstruments](https://github.com/recursivefieldinstruments) (Adrien Tibi,
  Recursive Field Instruments); adapted for FMini-1 ([USB_HOST.md](USB_HOST.md))
- Bluetooth MIDI (FMini-1, `firmware/src/ble/`, `firmware/hal/fm1_ble.h`, `fm1_ble_rf.h`, the `tests/ble_*` tests): the
  Bluetooth LE stack and the FM-1 radio driver of [Optimist](https://github.com/w0ts/optimist) (GPL-3.0-only OR MPL-2.0,
  at `517d1de`) by [w0ts](https://github.com/w0ts); the radio's start-up values (`firmware/hal/ble_rf_tables_v15.h`) are
  M-VAVE's / JieLi's (Apache-2.0); `firmware/src/midi_ble.c` after Optimist's `midi_ble.c`, `ble_devices.c`,
  `ble_connect.c` (GPL-3.0-only) ([BLUETOOTH.md](BLUETOOTH.md))
- Browser emulator: after [X0X](https://github.com/charlesvestal/fm1-x0x) by [charlesvestal](https://github.com/charlesvestal) (GPL-3.0), a Felucca fork whose browser build showed the way
- Chord mode's interaction was inspired by the Orchid ORC-1 by Telepathic Instruments. The implementation and graphics are original to this firmware.
- Package format and boot files: [JieLi AC79 SDK](https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK) ([Apache-2.0](LICENSES/Apache-2.0.txt); three of its files are in every package, none in this tree)
- Contributions: [keremimo](https://github.com/keremimo) (white-key scales, #2), [ChanceTheMaker](https://github.com/ChanceTheMaker)
  (TRS MIDI, bend, sustain and clock, palettes, favourites, editor display settings: #8, #10, #11, #12),
  [andreahaku](https://github.com/andreahaku) (sample recording and trim, #29; SLICE manual slices and tests, #27, #22),
  [spinkham](https://github.com/spinkham) (the boot fix for 0.9 projects, #111; the emulator's MIDI knobs, #182),
  [ugai](https://github.com/ugai) (the Try page's horizontal knob drag, #240),
  [zednaked](https://github.com/zednaked) (ratchets, #100),
  [jasonpersinger](https://github.com/jasonpersinger) (the ROOM reverb click fix, #121),
  [renebohne](https://github.com/renebohne) (MIDI Program Change, #179),
  [gospodindilly-ops](https://github.com/gospodindilly-ops) (the second core, #247)

## SMK-37 port

The SMK-37 board layer (input HAL, display, pad LEDs, flash map, update path, installers and their tests) is
genkigenki's (M. Geisler), from [genkigenki/Felucca](https://github.com/genkigenki/Felucca) branch `smk37`
(hugelton/Felucca#237), GPL-3.0, with the [fm1-to-smk37](https://github.com/genkigenki/fm1-to-smk37) kit's guide.

The SMK-37 browser emulator's panel (web/emu/smk/index.html: the keyboard's drawing, its finishes and controls) is adapted from
the simulator of [Felucca SMK](https://github.com/ChanceTheMaker/felucca-smk) by Chance Roth
([ChanceTheMaker](https://github.com/ChanceTheMaker)), GPL-3.0; here it runs FMini-1 (web/emu/felucca_web.c built with BOARD_SMK37).

## Historical media

The [original FMini-1 promo video](docs/fmini-ad.mp4) and its [poster](docs/fmini-ad-poster.jpg) are preserved from Guilherme Ruppert’s FMini-1 project.
