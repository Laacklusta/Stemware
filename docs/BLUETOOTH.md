# Bluetooth headphone output

**Profile confidence:** A2DP source is Stemware's current intended target, but the original TE firmware's Bluetooth profile has not been publicly verified. The community reference library says stock TE headphone output is presumed, not confirmed. Do not describe A2DP source as a recovered stock behavior yet.

A newer public SP-1 project, [Tape Looper 4.0](https://github.com/chattock/sp1-tape-looper), demonstrates Bluetooth **audio input** (A2DP sink) using the same CYBT-353027 family, but explicitly says Bluetooth headphone output is not included. Its release also relies on separately licensed Infineon/Cypress radio components that are not all present in its public source checkout. It is a valuable integration lead, not proof of the stock profile or a drop-in module image.

Reference: [community Bluetooth-module research](https://github.com/dot-Justin/SP-1-knowledgebase-skill/blob/main/references/07-bluetooth-module.md).
Stemware's target is Bluetooth Classic A2DP **source** mode: Stemware sends the mixed player audio to wireless headphones. This is intentionally not BLE-MIDI/HID, and it is not the factory A2DP-sink direction (phone sends audio into the player).

## What is implemented

`firmware/src/bluetooth.c` is a portable, event-driven policy state machine. It handles enable/disable, pairing requests, reconnect-to-last-peer requests, connection events, stream start/stop, output-route switching, and failure fallback. It deliberately does not pretend to implement the CYW20706 radio protocol.

Bluetooth is optional: its failure must not stop local playback or count as an audio/storage/application Guardian failure. The board adapter should leave the local output route active until the A2DP source reports that streaming has actually started. It should restore local output when the stream stops, disconnects, or errors.

## Confirmed SDK direction

Infineon's CYW20706 documentation describes A2DP source audio as samples arriving from a hardware codec over I2S; sink mode sends samples from the module to the codec. The A2DP source audio utility documents SBC encoding and recommends at least an 8 KB transport buffer. See:

- [CYW20706 audio utilities](https://infineon.github.io/btsdk-docs/BT-SDK/20706-A2_Bluetooth/API/group__wicedbt__audio__utils.html)
- [CYW20706 A2DP APIs](https://infineon.github.io/btsdk-docs/BT-SDK/20706-A2_Bluetooth/API/group__wicedbt__av.html)
- [Infineon I2S direction explanation](https://community.infineon.com/t5/Knowledge-Base-Articles/PCM-I2S-Clock-setting-in-CYW20706/ta-p/246335)

## Hardware work still required

1. Confirm the exact CYBT-353027-02 module firmware and whether it can be replaced with an A2DP-source application.
2. Obtain the matching Infineon BTSDK version, source-role sample, and licensing/build instructions.
3. Confirm the SP-01 module I2S pins, clock master, word width, sample rate, and electrical routing against the exact board revision.
4. Implement the UART control and I2S DMA adapter; don't guess the module's HCI/UART command protocol.
5. Test pairing, reconnect, headphone compatibility, latency, buffer underruns, and fallback on a development board before any player flash.

The existing SP-01 main audio path is documented as 48 kHz / 24-bit stereo, while CYW20706's documented I2S port uses 16-bit channel words. The adapter must explicitly convert/pack samples and establish compatible clocks; direct pin-to-pin assumptions are unsafe.

## Updated SDK research

Infineon's public `mtb-example-btsdk-audio-watch` is a concrete CYW20706-family A2DP-source reference, not just a generic API listing. Its build configuration enables the A2DP source role, and its README documents an I2S-input media route for feeding PCM from external hardware. The sample lists the CYW920706WCDEVAL target and the CYBT-353027-EVAL family in its supported-board documentation.

This narrows the remaining work but is not a drop-in firmware for the SP-1 module:

1. The sample's BSP pin map is for an evaluation board. Stemware needs a custom BSP for the exact SP-1 module wiring and its UART/I2S pins.
2. The nRF52840 player currently emits 24-bit/48 kHz I2S while the CYW20706 source path must be configured for the documented module-side I2S format and clock ownership. Do not connect clocks or data based on signal names alone.
3. The Bluetooth module has its own application firmware and flash. It needs a separate, reproducible BTSDK build and a verified module programming/recovery path; building the nRF image does not update it.
4. Pairing, source stream start/stop, reconnect, and audio-route switching must be integrated with Stemware's portable Bluetooth state machine and tested with real headphones.

Reference implementation: https://github.com/Infineon/mtb-example-btsdk-audio-watch
SDK source and board support: https://github.com/Infineon/wiced_btsdk

Until the custom BSP, module firmware build, pin/clock audit, and recovery path are complete, Bluetooth remains explicitly unavailable in the experimental nRF runtime. Do not mark the firmware ready to flash on the assumption that the sample can simply be loaded onto the existing module.
