# Manual UX implementation status

This branch connects a first pass of the manual-driven controls to the Marisko-derived SP-1 hardware runtime. It remains experimental; no physical SP-01 has been tested with it.

## Physical control names (from the original printed guide)

Use the labels printed on the device/manual in user-facing text and code comments:

- **Function**: side function/power button; a sustained hold powers the player off.
- **Play / Pause**: side transport button.
- **Volume + / Volume −**: the two master-volume buttons.
- **Rocker**: the Previous / Next control. In Basic mode it skips tracks; Function + Rocker is fast-forward / rewind in the printed guide.
- **Faders**: four continuous per-stem level controls.
- **Track buttons**: four stem buttons below the faders.

The original guide also documents holding Volume + and Volume − together to scan for Bluetooth speakers/headphones. That gesture is not yet connected to the CYW20706 radio firmware. Keep the printed name “rocker” in the UI/manual; “Prev/Next” may remain an internal enum name.

## Connected to the runtime

- Basic-mode track tap toggles mute; a hold temporarily solos, including a muted stem, and release restores the original mute/fader state. This is the current Stemware interaction choice; confirm against the supplied illustrated/manual revision before calling it factory-identical.
- Basic Function+Track drives the existing rhythmic Gate DSP. Gate is momentary: releasing either Function or the Track button stops it; the portable state machine now guards against the other release accidentally toggling mute.
- Advanced mode selection uses Function+Play while paused, then +/- or one of the four track buttons to choose a mode, and Play to confirm.
- Advanced short Function click enters active-track selection; a track button selects the stem, and Function+volume changes the active stem while selecting.
- Advanced Function+Track selects Filter, Chorus/Delay, Distortion or Gate on the active stem. Volume +/- while holding the FX gesture changes its variation. Repeating the same FX gesture toggles that effect off.
- Advanced Function+volume adjusts the loop divider when not selecting a track or changing an active FX variation.
- Play-hold loop operation is connected to the existing RAM-cached loop engine; Function click while Play is held latches it, and a later Play press aborts the latch.
- Hardware runtime DSP implements per-stem one-pole Filter, short chorus/doubling delay, soft-clipped Distortion and rhythmic Gate. Chorus delay storage is bounded to 4 KiB total.
- Mode-selection and track-selection LED feedback is connected to existing PWM track LEDs.

## New portable audio work

- firmware/src/audio.c now supports Q16.16 source-frame rate control at 0.50x, 0.75x, 1.00x, 1.25x and 1.50x.
- Fractional-rate playback uses sample interpolation rather than repeating/dropping whole ADPCM blocks. One fractional transport phase is shared by all four stems; mute/gain changes do not freeze or desynchronize stem cursors.
- The portable core now exposes a linear tape-stop ramp that decelerates to zero over a caller-specified number of output frames and reaches the target exactly without integer overshoot.
- Host tests cover half-speed interpolation, synchronized cursor advance, rate restoration, ramp-to-zero, saturation and exhausted-source silence.
- **Important boundary:** this is a tested PCM resampler/mixer primitive, not yet the SP-1 hardware ADPCM integration. The hardware runtime still decodes 128-frame IMA-ADPCM blocks and does not currently route these controls through a decoder-safe PCM ring/resampling stage. Do not treat physical tape-stop or speed controls as complete.

## Still not implemented or safe to expose as finished

- Hardware playback speed/tape-stop needs a decoder-to-PCM pipeline and bounded ring buffer integrated with ADPCM predictor state, faders/effects and I2S feed thread. The new portable rate core is groundwork only.
- Advanced rocker fast-forward/rewind still needs a decoder-safe seek/replay engine; normal rocker behavior remains song skip.
- Loop rocker movement still needs a direction-aware, decoder-state-safe cache/replay implementation; the current adapter re-anchors rather than seeking.
- Modes 3 and 4 are selectable in the menu but their Pocket Operator sync and MIDI clock electrical outputs are not implemented. The board reference must confirm jack signal pins and output circuitry before enabling them.
- Bluetooth scan/reconnect/A2DP is not implemented in the radio module. The portable policy layer is not a radio driver. The CYW20706 module needs separate BTSDK source-role firmware, a verified programming/recovery route, confirmed board I2S wiring and an audio format/clock bridge.
- Automatic idle shutdown and battery/charging indications still require a full manual-to-runtime audit.
- Settings persistence for selected mode and FX state is not yet defined.

## Validation

- The hardware audio diagnostics now record last/worst complete `fill_block()` duration in addition to eMMC read timing. This separates render/decode/DSP cost from storage latency; the fields are exposed by `audio_get_diag()` for the diagnostic transport/UI to surface.
- Host regression tests include portable rate/resampler tests and must pass on the latest commit.
- Zephyr opt-in hardware-runtime compile and ELF/RAM preflight must pass on the latest commit.
- The CI preflight intentionally produces no BIN or HEX.
- No flash image from this branch is approved for the user's SP-01. Physical audio, LED, button-ladder, power, codec and recovery testing remains required.

## Board and Bluetooth reference investigation

- SP-1-dev board reference and module datasheet are the source of truth for hardware pin assignment; no PO/MIDI output pins are guessed or driven by this branch.
- The fitted CYBT-353027-02 is a CYW20706-family module. Infineon's mtb-example-btsdk-audio-watch is a concrete A2DP Source/SBC reference, not a drop-in SP-1 image. Bluetooth is intended only for wireless headphone output, not BLE-MIDI/HID.
- The nRF player audio path is 48 kHz / 24-bit stereo; the module source interface expects its configured I2S/PCM input format. Integration still needs a custom BSP, verified clock master and format conversion, separate radio firmware build, and proven programming/recovery path.

References:
- [SP-1 hardware overview](https://github-wiki-see.page/m/timknapen/SP-1-dev/wiki/Hardware-overview)
- [SP-1 Bluetooth module wiring](https://github-wiki-see.page/m/timknapen/SP-1-dev/wiki/Bluetooth-Module)
- [Infineon CYBT-353027-EVAL BSP](https://github.com/Infineon/TARGET_CYBT-353027-EVAL)
- [Infineon BTSDK audio-watch A2DP source example](https://github.com/Infineon/mtb-example-btsdk-audio-watch)
- [CYBT-353027-02 datasheet](https://www.infineon.com/assets/row/public/documents/30/49/infineon-cybt-353027-02-ez-bt-wiced-module-datasheet-en.pdf)
