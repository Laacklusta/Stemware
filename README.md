# Stemware

Stemware is an independent SP-01 firmware recreation with **one supported storage format: Marisko/Rome SP1F v3**. Stock TE album storage, its separate WAV importer/encoder, and dual-format runtime selection are out of scope. Marisko is the compatibility reference for the on-device disk format, IMA-ADPCM decoder, eMMC behavior, USB protocol, and board bring-up.

> **Status: an experimental SP-1 BIN now builds and passes static image-layout checks. It is not approved to flash, and no physical SP-1 has been validated with Stemware. Keep the currently installed Marisko firmware until the bootloader/recovery and hardware-validation gates are complete.**

## Supported media and transfer

- SP1F v3 512-byte block layout and Rome-compatible catalog.
- Four stereo stems encoded as eight-channel IMA-ADPCM, with predictor/index state carried correctly across blocks.
- ROMe-compatible CDC commands: PING, DISK_INFO, CATALOG_READ, read-only READ_BLOCK, SONG_BEGIN, SONG_BLOCK, SONG_MULTIBLOCK and SONG_COMMIT.
- CMD25 multi-block upload with bounded batches, failed-session closure, readback of rejected blocks, and exact-address retry only when the data did not persist.
- Catalog publication only after audio data and allocator metadata are flushed; incomplete uploads do not become visible songs.
- No format command or automatic disk initialization in the hardware runtime.

## Firmware features

- SP-1 controls, faders, LEDs, battery and power sequencing from the Marisko hardware reference.
- Marisko's eight-channel IMA-ADPCM decoder, four-stem mix, fader/mute/solo controls, 24-bit/48 kHz I²S output, prefetch, and RAM-cached loop playback in the opt-in hardware runtime.
- CS42L42/TAS2505 codec setup, SP-1 controls, LEDs, battery and power sequencing.
- Guardian service heartbeats, watchdog authorization, bounded eMMC waits, crash journal, and read-only safe mode after repeated faults.
- Portable four-stem transport/mixer and Bluetooth output policy; Bluetooth radio/audio integration is not yet complete.

## Remaining work

- Validate real playback, four-stem balance, faders, loop behavior, codec routing and underrun recovery on the physical SP-01.
- Implement and tune original-style DSP/tape-stop effects; these are not yet complete.
- Finish and validate the CYBT-353027-02 A2DP-source firmware/BSP and headphone audio bridge. Bluetooth must remain unavailable until this is proven.
- Complete live-device upload/readback tests, power-loss recovery tests, and physical boot/control/watchdog validation.
- Resolve the factory bootloader's `F` erase extent and image acceptance/recovery behavior before approving any flash. The experimental candidate is not a release.

## Host build

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

GitHub Actions runs native tests, WebAssembly tests, the default inert Zephyr build, and an opt-in hardware compile/link preflight. A separate candidate workflow emits a BIN only after the static layout checker confirms the vector table, load span, stack pointer, reset vector, configuration and absence of disk-formatting symbols. The candidate artifact is explicitly experimental and is never flashed by CI. See the latest [candidate workflow run](https://github.com/Laacklusta/Stemware/actions/runs/48463401800).

## Safety

The current Marisko install and bootloader remain protected. No device formatting, eMMC writes, or firmware flashing are part of CI. The Zephyr preflight is compile validation only—not proof of hardware behavior or a safe flash package.

See [docs/HARDWARE-TEST-PLAN.md](docs/HARDWARE-TEST-PLAN.md), [docs/BOOT-AND-SAFETY.md](docs/BOOT-AND-SAFETY.md), and [docs/MARISKO-UPLOAD.md](docs/MARISKO-UPLOAD.md).

## Licensing

Retain the applicable licenses and notices for all reference-derived components. Marisko-derived files are attributed in `platform/zephyr/marisko/NOTICE`; Wakes board-support provenance and third-party notices are tracked separately.
