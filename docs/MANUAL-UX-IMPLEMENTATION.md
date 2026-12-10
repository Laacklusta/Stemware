# Manual UX implementation status

This branch now connects a first pass of the manual-driven controls to the Marisko-derived SP-1 hardware runtime. It remains an experimental, compile-tested firmware change; no physical SP-01 has been tested with it.

## Connected to the runtime

- Basic-mode track tap toggles mute; a hold temporarily solos, including a muted stem, and release restores the original mute/fader state.
- Basic Function+Track continues to drive the existing rhythmic Gate DSP.
- Advanced mode selection uses Function+Play while paused, then +/- or one of the four track buttons to choose a mode, and Play to confirm.
- Advanced short Function click enters active-track selection; a track button selects the stem, and Function+volume changes the active stem while selecting.
- Advanced Function+Track selects Filter, Chorus/Delay, Distortion or Gate on the active stem. Volume +/- while holding the FX gesture changes its variation. Repeating the same FX gesture toggles that effect off.
- Advanced Function+volume adjusts the loop divider when not selecting a track or changing an active FX variation.
- Play-hold loop operation is connected to the existing RAM-cached loop engine; Function click while Play is held latches it, and a later Play press aborts the latch.
- The new DSP implements per-stem one-pole Filter, short chorus/doubling delay, soft-clipped Distortion and rhythmic Gate. Chorus delay storage is 4 KiB total and bounded to 256 samples per channel/stem.
- Mode-selection and track-selection LED feedback is connected to the existing PWM track LEDs.

## Still not implemented or not safe to expose as finished

- Basic Function+Play slow playback is not yet connected to a pitch/time-stretch engine.
- Advanced rocker fast-forward/rewind and its speed levels are not connected to a decoder-safe seek/rate engine. The current ordinary rocker behavior remains song skip; do not mistake it for FF/REW.
- Loop rocker movement still needs a direction-aware, decoder-state-safe implementation; the current audio adapter only re-anchors.
- Modes 3 and 4 are selectable in the menu but their Pocket Operator sync and MIDI clock electrical outputs are not implemented. Do not use those modes as working sync outputs.
- Bluetooth scan/reconnect/A2DP is not implemented in the radio module. The portable policy layer is not a radio driver. The CYW20706 module needs a separate BTSDK source-role firmware, a verified programming/recovery route, confirmed board I2S wiring and a 16-bit/24-bit audio bridge.
- Automatic idle shutdown and battery/charging indications still require a full manual-to-runtime audit.
- Settings persistence for selected mode and FX state is not yet defined.

## Validation

- Host regression tests pass.
- Zephyr opt-in hardware-runtime compile and ELF/RAM preflight must pass on the latest commit.
- The CI preflight intentionally produces no BIN or HEX.
- No flash image from this branch is approved for the user's SP-01. Physical audio, LED, button-ladder, power, codec and recovery testing remains required.

## Additional investigation (Dec 10)

- Confirmed the fitted CYBT-353027-02 / CYW20706 can act as an A2DP source for generic headset/speaker sinks using SBC. Infineon's official `mtb-example-btsdk-audio-watch` includes A2DP Source and supports the CYBT-353027-EVAL BSP; it is a candidate reference project, not drop-in firmware for the SP-1 module. The reference is at https://github.com/Infineon/mtb-example-btsdk-audio-watch and Infineon confirms the source-role support at https://community.infineon.com/t5/Studio-Bluetooth/CYBT-353027-02-be-used-as-an-audio-source/td-p/643096.
- SP-1-dev hardware overview states the module is UART-configured and receives audio over I2S; the existing nRF audio output is 48 kHz/24-bit. Integration must verify whether the Bluetooth module's I2S input is independent/shared and whether its reference app expects PCM at a different width/rate.
- Loop rocker currently routes to the loop-move API but the API deliberately re-anchors instead of jumping the ADPCM block pointer. ADPCM predictor history carries across blocks, so raw pointer seeking without replaying predictor state would glitch audio. A proper decoder replay/seek path remains necessary.
- Speed/tape-stop remains unimplemented. Do not emulate it by repeating or dropping whole 128-frame blocks; that produces obvious stutter and is not a valid musical speed control.
- PO/MIDI jack pin assignment is not yet verified from the source tree's hardware pinout. Do not drive guessed pins or connect external gear until the exact pinout and safe output circuit are confirmed.
