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

## Module identity and I2S role details (cross-checked)

Infineon's product page identifies CYBT-353027-02 as a CYW20707-based module; the module datasheet describes the core more generally as CYW2070x and documents its 512 KB external serial flash, 24 MHz crystal, UART/HCI, SPI, and Bluetooth audio interface. The SP-1 community pin map identifies module UART on nRF P1.01–P1.04, SPI chip-select P1.05, and active-low reset P0.10. This gives a confirmed wiring lead, but does not prove the currently installed module application accepts HCI commands or a BTSDK image through those pins.

For A2DP source mode, the CYW20706 audio utility expects I2S samples from an external codec and sends SBC over Bluetooth. Its documented I2S operation uses 16-bit stereo words and 44.1/48 kHz rates; source role is clock-dependent and the module audio firmware controls its own I2S/PCM clocks. Stemware must therefore provide a real format/clock bridge or use the module's supported audio interface—not assume its 16-bit source input can be directly connected to Stemware's existing 24-bit I2S stream.

Sources:
- Infineon module product page: https://www.infineon.com/part/CYBT-353027-02
- Module datasheet: https://www.infineon.com/assets/row/public/documents/30/49/infineon-cybt-353027-02-ez-bt-wiced-module-datasheet-en.pdf
- SP-1 community module wiring: https://github-wiki-see.page/m/timknapen/SP-1-dev/wiki/Bluetooth-Module
- Infineon CYW20706 I2S role and clock explanation: https://community.infineon.com/t5/Knowledge-Base-Articles/PCM-I2S-Clock-setting-in-CYW20706/ta-p/246335

## Confirmed CYBT-353027-02 silicon and module interface

The exact evaluation-board support package for **CYBT-353027-EVAL** identifies the fitted CYBT-353027-02 as **CYW20706A2** (`CHIP=20706`, `CHIP_REV=A2`). Its README independently describes the module as CYW20706-based. This resolves the earlier generic CYW2070x naming in the module datasheet; use the evaluation BSP's 20706A2 target as the working silicon identity unless a board-level marking or revision proves otherwise.

The module datasheet defines the relevant module-side signals:

| Module signal | Module pad / silicon pin | Function |
|---|---|---|
| HCI UART TX | Pad 10 | BT-to-host transmit |
| HCI UART RX | Pad 12 | Host-to-BT receive |
| HCI UART RTS | Pad 15 | Flow-control output |
| HCI UART CTS | Pad 17 | Flow-control input |
| I2S clock | Pad 2 / P1 | I2S_CLK |
| I2S word select | Pad 3 / P11 | I2S_WS |
| I2S data in | Pad 4 / P3 | I2S_DI |
| I2S data out | Pad 18 / P9 | I2S_DO |
| Reset | Pad 5 | Active-low XRES |

The datasheet requires XRES to remain low until **50 ms after VDDIN is stable**. The module's VDDIN range is 2.3–3.6 V. That reset timing and supply behavior must be checked against Stemware's power sequencing before enabling the radio.

The SP-1 community pin map identifies the nRF52840-side HCI UART pins as CTS P1.01, RXD P1.02, RTS P1.03, TXD P1.04, module SPI chip-select P1.05, and active-low reset P0.10. This is the host-side wiring reference; the module datasheet above is the module-side electrical reference. The remaining I2S connections must be traced on the SP-1 board revision rather than inferred from the module's pin names.

The public Infineon `mtb-example-btsdk-audio-watch` README documents **BR/EDR A2DP source** operation, including I2S-input PCM as a source route. The Infineon BTSDK board list includes CYBT-353027-EVAL under CYW20706A2. Its example makefile also has a CYW920706WCDEVAL target. These provide a realistic software starting point, but the SP-1 still needs a custom target/BSP and an audio-clock/format bridge.

References:
- [Infineon CYBT-353027-EVAL BSP](https://github.com/Infineon/TARGET_CYBT-353027-EVAL) — exact `CHIP=20706`, `CHIP_REV=A2` configuration.
- [Infineon BTSDK audio-watch example](https://github.com/Infineon/mtb-example-btsdk-audio-watch) — A2DP source and I2S-input example.
- [Infineon BTSDK board support](https://github.com/Infineon/wiced_btsdk) — CYBT-353027-EVAL listed under CYW20706A2.
- [CYBT-353027-02 datasheet](https://www.infineon.com/assets/row/public/documents/30/49/infineon-cybt-353027-02-ez-bt-wiced-module-datasheet-en.pdf) — module interface and reset timing.
- [SP-1 Bluetooth host-side wiring notes](https://github-wiki-see.page/m/timknapen/SP-1-dev/wiki/Bluetooth-Module).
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
