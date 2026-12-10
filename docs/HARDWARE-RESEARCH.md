# SP-01 hardware research checklist

This file deliberately separates known project leads from verified electrical facts. Confirm every item against the actual board revision before enabling a driver.

## Public SP-1 references cross-checked for Stemware

- [Adafruit SP-1 pinout](https://learn.adafruit.com/hacking-the-teenage-engineering-sp-1/pinout): published GPIO map for faders, button ladders, LEDs, I2C, audio, eMMC, charger signals and CYBT reset. It identifies the CYBT-353027-02 module and Toshiba THGBMNG5D1LBAIL eMMC.
- [Marisko](https://github.com/softmodded/marisko): working firmware reference for the SP-1 nRF52840 board, CS42L42/TAS2505 setup, 24-bit/48 kHz audio, eMMC driver and USB upload implementation.
- [Wakes](https://github.com/Worldwave/Wakes): independent SP-1 firmware reference. Its board definition and pinctrl agree with Adafruit on the main I2S, I2C, LED, reset and eMMC assignments. Its eMMC source documents its tested single-bit bus timing and CMD25/CMD12 behavior.

The expanded, machine-checked pin contract lives in `platform/sp01/include/stemware/sp01_board.h` and `tests/test_sp01_board.c`. Pin macros use nRF GPIO numbering `port * 32 + pin` (for example P1.09 = 41).

### Audio clock topology

The public pinout identifies I2S DOUT P1.09, LRCLK P0.11, BCLK P0.12 and oscillator enable P0.13. Wakes' pinctrl explicitly configures nRF SCK and LRCK as inputs: the external 3.072 MHz oscillator drives BCLK and the CS42L42 is LRCLK master. Marisko uses the same SCK/LRCK slave pin configuration. This confirms the shared board clock topology; it does not establish Bluetooth-module clock wiring or prove the CYBT module can accept the current player stream.

### eMMC multi-block command cross-check

The pinned Wakes implementation at commit `4956b79cc4465cc6a5e88346c35d03ea69e3f333` makes an important read/write distinction that matches Stemware's CMD25 correction: Wakes uses CMD23 + CMD18 for closed-ended burst **reads**, but keeps burst **writes** open-ended as CMD25 terminated by CMD12. Its source comments report hardware verification of thousands of CMD25 blocks and explicitly warn against importing the read-side CMD23 sequence into the write path. This independently supports Stemware PR #2's removal of CMD23 before CMD25.

Wakes also documents readback verification after writes because earlier hardware runs observed stale data despite apparently accepted write tokens. Stemware's upload core therefore keeps post-write readback/retry and ambiguous-burst recovery as correctness requirements, not optional speed optimizations. Wakes' SPIM3 path additionally documents nRF52840 anomaly handling and a slow bit-banged retry path; those details must be preserved if the fast DMA path is ever changed.

### Audio payload cross-check

The Marisko reference `app/src/disk.h` and `app/src/audio.c` directly corroborate the 512-byte audio payload: four stereo stems/eight IMA-ADPCM channels, 128 samples per channel, 64 bytes per channel, low nibble first, and per-channel predictor/index state carried across blocks from an initial zero state. Stemware's shared decoder table and update algorithm were compared against the Marisko implementation and match. See `docs/AUDIO-FORMAT.md` for offsets and the Rome v3 header/catalog/level-block cross-check. The older upstream Marisko disk.h version constant is stale relative to Rome's v3 writer and audio-level comments.

## Scope boundaries

The published pinout and two firmware references are strong evidence for the listed nRF-side connections. They do not replace checking the exact PCB revision, module-side CYBT UART/I2S wiring, BT module firmware/programming path, or safe bootloader recovery before enabling those features.

### Bootloader validation gap

The Marisko board DTS proves the source-level partition declaration only. The installed bootloader binary, its image header/signature/CRC rules, accepted application length, and the exact Solderless update/recovery procedure have not been inspected. Stemware's linker/map checks cannot prove the bootloader will accept or safely install a candidate. This remains a hard stop before any flash attempt.

### Marisko flash partition evidence

Marisko's own `boards/arm/sp1/sp1.dts` declares a bootloader region at `0x00000000` with size `0x00020000`, followed by an application region at `0x00020000` with size `0x000BF000` (exclusive end `0x000DF000`). Stemware's build overlay deliberately adopts that smaller application boundary rather than Wakes' larger `0x00020000–0x000FF000` slot. This is the best available source-level match for a device currently running Marisko, but the installed bootloader binary and its actual validation/update behavior have not been independently inspected. Therefore the overlay is a conservative build constraint, not proof that a candidate is safe to flash.

## Research leads

- Main application MCU: nRF52840 has been identified in public SP-01 development research.
- Bluetooth: public research identifies a CYBT-353027-02 module, with UART control and I2S audio connections.
- Audio: previous SP-01 diagnostics in the project history identified a CS42L42 codec and TAS2505 speaker amplifier. Reconfirm board revision, bus addresses, rails, and register sequences before implementation.
- Storage: the device is understood to use eMMC. Exact part, bus mode, partition map, filesystem, and boot/storage separation remain to be verified.

## Required before a hardware build

- Board revision and high-resolution front/back PCB references.
- nRF52840 package, bootloader, SoftDevice/stack (if any), clock source, and flash/RAM map.
- GPIO map for buttons, touch/gesture sensing, LEDs, power control, and audio routing.
- I2C addresses and reset/power sequencing for every audio IC.
- I2S sample format, slot width, clock master, MCLK/BCLK/LRCLK rates, and routing.
- Bluetooth module firmware version, UART baud/flow control, documented command protocol, pairing sequence, and I2S clock relationship.
- eMMC part number, capacity, bus wiring, partition map, filesystem, and safe-write behavior.
- USB device descriptors, endpoints, transfer protocol, and recovery behavior.
- Bootloader recovery method and whether an immutable/protected stage exists.

Do not turn a research lead into a hard-coded pin or register value without corroboration.
