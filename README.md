# Stemware

Independent firmware recreation for the Teenage Engineering / Kanye West Stem Player SP-01.

Stemware aims to reproduce the original player experience while incorporating carefully researched reliability and transfer improvements. Marisko is a reference implementation and research source, not the firmware base.

> Status: portable firmware core in development; no flashable SP-01 image. The application lifecycle, four-stem transport/mixer policy, Guardian supervision, Bluetooth output policy, checksummed transfer staging, a Rome-compatible USB song-command server, Marisko-style CMD25 upload/recovery, and an SP1F v3 catalog/allocation layer exist as host-portable C. A compile-only Zephyr integration scaffold now links the portable core against the public Wakes SP-1 board definition. SP-1 hardware drivers, audio decoding and original DSP effects, persistent storage, controls, and the CYW20706 A2DP-source radio application are not yet implemented or hardware-verified. Do not flash experimental builds.

## Current core

- Ordered startup and bounded service polling for controls, storage and audio.
- Guardian-only watchdog feeding, exact service deadlines, fault-source diagnostics and one-shot reset request.
- Four-stem transport state machine with play, pause, stop and toggle.
- Frame-synchronous PCM mixing: all loaded stems advance together, including muted/solo-excluded stems.
- Per-stem Q15 gain, mute and solo controls plus master gain.
- Bluetooth headphone-output policy state machine (A2DP source driver still required).
- Marisko/Rome-compatible song-upload state machine: SONG_BEGIN, single-block CMD24 path, CMD25 multi-block batches, readback verification after ambiguous write rejection, exact-address retries, and commit/abort checks.
- Rome-compatible 5-byte USB command framing for PING, DISK_INFO, CATALOG_READ, and song upload commands, streaming data through fixed 512-byte buffers.
- SP1F v3 header/catalog allocation logic with capacity checks, provisional song entries, deleted-slot reuse, audio/level extents and commit/abort handling.
- Marisko's MIT-licensed eMMC driver and a Zephyr CDC ACM transport adapter are included in the compile-only target. They are not initialized by the application yet; watchdog authorization and physical-device validation remain blockers.
- Separate ordered, checksummed upload staging with per-chunk and whole-payload CRC-32.
- Configurable pause/resume amplitude envelope. This is only a transport/mixer primitive; it is not yet the original tape-stop pitch effect.
- SP-1 hardware contract capturing documented nRF52840, flash window, I2S pin mapping and audio format.

## Planned subsystems

| Component | Responsibility |
|---|---|
| firmware/audio | Audio decoding, synchronized four-stem DSP, tape effects and I2S DMA |
| firmware/bluetooth | CYBT-353027-02 A2DP-source control and Bluetooth audio routing |
| firmware/controls | Original buttons, gestures and LEDs |
| firmware/storage | SP1F v3 metadata (host-tested); Marisko eMMC driver compiles but is not activated |
| firmware/marisko_upload | Marisko-compatible song upload state machine and CMD25 recovery |
| firmware/usb | Host connection and high-throughput transfers |
| guardian | Watchdog policy, fault identification and reset request |
| platform/sp01 | Verified SP-1 hardware drivers and board configuration |
| platform/zephyr | Zephyr integration scaffold; currently compile-only and fail-closed |

## Build and test on a host

    cmake -S . -B build -DBUILD_TESTING=ON
    cmake --build build
    ctest --test-dir build --output-on-failure

GitHub Actions runs the same host tests and static safety checks for the Zephyr scaffold. This validates portable logic and the scaffold's fail-closed configuration only; it does not produce a flashable SP-1 image.

## Zephyr integration scaffold

See [docs/ZEPHYR-BACKEND.md](docs/ZEPHYR-BACKEND.md). On Windows, after setting up Wakes' pinned Zephyr 4.3.1 workspace, run:

    .\platform\zephyr\build.ps1 -WakesRoot C:\sp1-ws\wakes-sp1

The scaffold deliberately refuses hardware startup and disables BIN/HEX output. **Do not flash it.**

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
