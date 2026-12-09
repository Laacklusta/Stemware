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

The script checks the external board definition and delegates to west. The build is a compile/link check only; the configuration disables BIN and HEX generation. Do not manually re-enable those outputs or flash the ELF.

## Integration sequence

1. **Board and boot contract:** verify exact SP-1 board revision, bootloader partition, image offset, reserved flash pages, reset reasons, and the bootloader's watchdog behavior.
2. **Clock and power ownership:** document which clocks and peripherals are already initialized by the bootloader. Do not reset them speculatively.
3. **Audio:** port codec/I²S behavior behind a narrow driver interface. The board clock topology is shared, but sample word size and DMA block size are firmware choices: Wakes uses 16-bit stereo at 48 kHz with 96-frame (2 ms) blocks; Marisko uses 24-bit samples right-aligned in 32-bit DMA words with 128-frame blocks. Both use the external 3.072 MHz SCK and CS42L42-mastered 48 kHz LRCK. The nRF52840 is clock-slave. Confirm codec reset/power sequencing, DMA buffer lifetime, and shutdown before enabling either path.
4. **Watchdog and recovery:** prove that the Zephyr watchdog driver can safely adopt/feed the bootloader-started watchdog without reconfiguring protected channels. Validate the SYSTEM_OFF recovery path and reset-reason handling.
5. **Storage:** establish the exact eMMC part, geometry, bus timing, partition map, filesystem, and interrupted-write behavior. Start with read-only diagnostics; never format during bring-up.
6. **Controls and Bluetooth:** map controls/LEDs against the exact revision. Keep CYBT UART disabled until signal ownership and protocol are verified. A2DP source firmware is a separate project.
7. **Fault injection:** test bounded service loops, missed heartbeats, audio underruns, storage timeouts, power loss, and recovery on a bench setup with debugger access.

## Current limits

- The default `src/main.c` remains inert. The opt-in Marisko runtime is compile-tested separately and remains unflashed/untested on hardware.
- The opt-in runtime routes Marisko driver watchdog requests through Guardian. Startup feeding is capped at 12 seconds; runtime feeding requires AUDIO, STORAGE, APP and CONTROLS heartbeats, with a 2-second service deadline. Each upload block reports progress so a long but advancing batch does not look hung. This policy is compile-tested, not yet hardware-validated.
- Marisko's CS42L42/TAS2505 codec and 24-bit I²S/ADPCM playback, SAADC, PWM, LED, battery, and control/power-loop sources are compiled. The opt-in runtime initializes them; default CI does not. Audio shutdown now waits for the I²S feed thread before powering down codecs/eMMC.
- The Marisko eMMC driver, SP1F v3 adapter, and restricted Rome-compatible USB CDC transport are compiled. The opt-in runtime initializes them and validates the existing header; no format command is exposed. No physical eMMC access has been performed.
- No CYW20706 firmware, UART commands, or A2DP source is present.
- This target is not a firmware release and must not be installed on the user's SP-01.
