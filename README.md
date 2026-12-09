# Stemware

Independent firmware recreation for the Teenage Engineering / Kanye West Stem Player SP-01.

Stemware aims to reproduce the original player experience while incorporating carefully researched reliability and transfer improvements. Marisko is a reference implementation and research source, not the firmware base.

> Status: portable firmware core in development; no flashable SP-01 image. The application lifecycle, four-stem transport/mixer policy and Guardian supervision core exist as host-portable C. SP-1 hardware drivers, actual audio decoding/DSP, storage, controls and Bluetooth are not yet implemented or hardware-verified. Do not flash experimental builds.

## Current core

- Ordered startup and bounded service polling for controls, storage and audio.
- Guardian-only watchdog feeding, exact service deadlines, fault-source diagnostics and one-shot reset request.
- Four-stem transport state machine with play, pause, stop and toggle.
- Per-stem Q15 gain, mute and solo controls plus master gain.
- Configurable pause/resume amplitude envelope. This is only a transport/mixer primitive; it is not yet the original tape-stop pitch effect.
- SP-1 hardware contract capturing documented nRF52840, flash window, I2S pin mapping and audio format.

## Planned subsystems

| Component | Responsibility |
|---|---|
| firmware/audio | Audio decoding, synchronized four-stem DSP, tape effects and I2S DMA |
| firmware/bluetooth | CYBT-353027-02 control and Bluetooth audio routing |
| firmware/controls | Original buttons, gestures and LEDs |
| firmware/storage | eMMC, library metadata and safe writes |
| firmware/usb | Host connection and high-throughput transfers |
| guardian | Watchdog policy, fault identification and reset request |
| platform/sp01 | Verified SP-1 hardware drivers and board configuration |

## Build and test on a host

    cmake -S . -B build -DBUILD_TESTING=ON
    cmake --build build
    ctest --test-dir build --output-on-failure

GitHub Actions runs the same host tests. This validates portable logic only; it does not produce a flashable SP-1 image.

## SP-1 safety constraints

The public SP-1 developer Wiki documents an application start address of 0x00020000, an application maximum size of 0x000DEFFF, and a bootloader-started watchdog with an approximately five-second reset window. It also warns that the SP-1 has no hard reset button or reset pin and that the application must provide a tested SYSTEM_OFF route back to the bootloader.

Stemware treats the bootloader watchdog as already running. Only Guardian may feed it, after checking audio, storage and application progress. See docs/BOOT-AND-SAFETY.md.

## Safety principles

- Do not flash unverified images.
- Do not write firmware images to eMMC as if they were ordinary song storage.
- Treat power loss during storage or firmware updates as an expected fault.
- A software watchdog cannot recover corrupted boot code, damaged hardware, or every power-loss scenario.
- A protected recovery bootloader and validated update layout are required for meaningful rollback guarantees.

## License

License to be selected after provenance and licensing of any reference-derived material is reviewed.
