# Zephyr SP-1 backend scaffold

## What this is

`platform/zephyr` is the first integration target for Stemware's portable C core. It uses the public SP-1 board definition from [Worldwave/Wakes](https://github.com/Worldwave/Wakes), pinned for this integration reference at commit `4956b79cc4465cc6a5e88346c35d03ea69e3f333`.

The Wakes board definition is supplied as an external `BOARD_ROOT`; Stemware does not copy Wakes firmware sources into this repository. This keeps the portable player/mixer/Guardian code independent and avoids silently importing unrelated synthesizer firmware.

## Safety lock

**This target is compile-only. Do not flash it.**

The default `prj.conf` leaves `CONFIG_STEMWARE_ENABLE_SP1_HARDWARE` disabled. In that configuration, the Zephyr adapter refuses controls initialization and the app idles before touching hardware.

CI also performs a second **compile-only preflight** with `prj_hardware_preflight.conf`, which explicitly selects the Marisko-derived hardware runtime. That branch compiles the real SP-1 controls, LEDs, eMMC, CS42L42/TAS2505, 24-bit I²S player, Rome-compatible USB upload server, and Guardian watchdog integration. Both builds disable BIN/HEX output, and CI verifies neither produces a flashable image. The preflight is a compile/link check only; it does not run on a physical SP-1.

This separation is deliberate. The SP-1 bootloader may already own clocks and a running watchdog; Wakes documents that the device has no hardware reset pin and that CYBT UART pins must not be driven by UART0. Compilation cannot prove safe startup, codec power sequencing, eMMC timing, or recovery on the actual board. Do not enable the hardware option for a device build until the checklist below and bench validation are complete.

## Windows build

Prerequisites follow Wakes' pinned toolchain: Zephyr 4.3.1 and Zephyr SDK 0.17.4, plus CMake, Ninja, Python, and west. Follow [Wakes' Windows build guide](https://github.com/Worldwave/Wakes/blob/main/docs/BUILD.md) for first-time workspace setup and its required Zephyr patches.

Expected layout:

```text
C:\sp1-ws\
  zephyr\
  modules\
  tools\
  wakes-sp1\
```

From a PowerShell terminal at the Stemware checkout:

```powershell
.\platform\zephyr\build.ps1 -WakesRoot C:\sp1-ws\wakes-sp1
```

The script runs the static safety checks, builds the default inert configuration, then builds the opt-in Marisko runtime with the no-flash preflight overlay. It parses both ELFs and linker maps to verify the vector table and every load segment remain inside the 0x20000–0xFF000 application slot, checks the bootloader clock/watchdog configuration, and confirms no eMMC formatter is linked. It then fails if either output directory contains a BIN or HEX. This is compile/link validation only; do not manually re-enable those outputs or flash the ELF. A separate manual-only GitHub Actions workflow, `release-candidate.yml`, is the sole supported path for generating an experimental BIN; it verifies BIN size and slot placement and never flashes a device.

## Next validation sequence

1. **Boot and clock ownership:** verify the exact SP-1 board revision, bootloader partition, image offset, reserved flash pages, reset reasons and watchdog behavior. Confirm which clocks/peripherals the bootloader already owns.
2. **Audio bench test:** validate Marisko's CS42L42/TAS2505 reset and power sequencing, external 3.072 MHz SCK, codec-mastered 48 kHz LRCK, 24-bit samples in 32-bit DMA words, speaker/headphone routing, underrun recovery and clean shutdown.
3. **Controls and power:** verify fader/button ladder thresholds, LEDs, battery reporting, physical power-on/off gestures and SYSTEM_OFF return to the bootloader.
4. **Storage read-only test:** confirm eMMC identity, capacity, header/catalog parsing and block reads without changing any data. The runtime refuses invalid headers and exposes no format command.
5. **Upload test:** on a recoverable bench unit, test a small song first, then larger uploads. Exercise CMD25 acknowledgement rejection, readback verification, exact-address retry, USB disconnect and power loss. Confirm the existing library remains intact after every failed test.
6. **Guardian fault injection:** stall AUDIO, STORAGE, APP and CONTROLS independently; verify that watchdog reloads stop and the device recovers through the documented power-off/reset route.
7. **Bluetooth:** adapt and validate CYW20706 A2DP-source firmware only after the wired audio path and module signal ownership are established.

## Integration state

- Marisko-derived controls, battery, LEDs, codec/I²S playback, eMMC, USB CDC upload and power loop are integrated behind `CONFIG_STEMWARE_ENABLE_SP1_HARDWARE`.
- Guardian supervises AUDIO, STORAGE, APP and CONTROLS. Startup watchdog feeding is capped at 12 seconds; runtime heartbeats have a 2-second deadline. Upload progress refreshes STORAGE and APP per block.
- The default build remains inert. CI separately compiles the opt-in runtime, with BIN/HEX disabled in both builds.
- Bluetooth A2DP source and physical SP-1 validation remain outstanding.

## Current limits

- The default `src/main.c` remains inert. The opt-in Marisko runtime is compile-tested separately and remains unflashed/untested on hardware.
- The opt-in runtime routes Marisko driver watchdog requests through Guardian. Startup feeding is capped at 12 seconds; runtime feeding requires AUDIO, STORAGE, APP and CONTROLS heartbeats, with a 2-second service deadline. Each upload block reports progress so a long but advancing batch does not look hung. This policy is compile-tested, not yet hardware-validated.
- Marisko's CS42L42/TAS2505 codec and 24-bit I²S/ADPCM playback, SAADC, PWM, LED, battery, and control/power-loop sources are compiled. The opt-in runtime initializes them; default CI does not. Audio shutdown now waits for the I²S feed thread before powering down codecs/eMMC.
- The Marisko eMMC driver, SP1F v3 adapter, and restricted Rome-compatible USB CDC transport are compiled. The opt-in runtime initializes them and validates the existing header; no format command is exposed. No physical eMMC access has been performed.
- No CYW20706 firmware, UART commands, or A2DP source is present.
- This target is not a firmware release and must not be installed on the user's SP-01.
