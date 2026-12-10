# Stemware

Stemware is an independent SP-01 firmware recreation with **one supported storage format: Marisko/Rome SP1F v3**. Stock TE album storage, its separate WAV importer/encoder, and dual-format runtime selection are out of scope. Marisko is the compatibility reference for the on-device disk format, IMA-ADPCM decoder, eMMC behavior, USB protocol, and board bring-up.

> **Status: compile/preflight only. No flashable release is approved and no physical SP-1 has been validated with Stemware. Keep the currently installed Marisko firmware until the release and recovery gates are complete.**

## Supported media and transfer

- SP1F v3 512-byte block layout and Rome-compatible catalog.
- Four stereo stems encoded as eight-channel IMA-ADPCM, with predictor/index state carried correctly across blocks.
- ROMe-compatible CDC commands: PING, DISK_INFO, CATALOG_READ, read-only READ_BLOCK, SONG_BEGIN, SONG_BLOCK, SONG_MULTIBLOCK and SONG_COMMIT.
- CMD25 multi-block upload with bounded batches, failed-session closure, readback of rejected blocks, and exact-address retry only when the data did not persist.
- Catalog publication only after audio data and allocator metadata are flushed; incomplete uploads do not become visible songs.
- No format command or automatic disk initialization in the hardware runtime.

## Firmware features

- SP-1 controls, faders, LEDs, battery and power sequencing from the Marisko hardware reference.
- CS42L42/TAS2505 codec setup and 24-bit, 48 kHz I²S audio path.
- Guardian service heartbeats, watchdog authorization, bounded eMMC waits, crash journal, and read-only safe mode after repeated faults.
- Portable four-stem transport/mixer policy and Bluetooth output policy.

## Remaining work

- Integrate the SP1F block decoder and stem mixer into a complete synchronized hardware playback path, including looping and original-style DSP/tape-stop effects.
- Finish and validate the CYBT-353027-02 A2DP-source firmware/BSP and headphone audio bridge.
- Complete live-device upload/readback tests, power-loss recovery tests, and physical boot/audio/control/watchdog validation.
- Verify the application image and bootloader recovery scope before any flashable release.

## Host build

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

GitHub Actions runs native tests, WebAssembly tests, and two Zephyr builds: the default inert target and an opt-in hardware compile/link preflight. Routine builds suppress BIN/HEX output and verify that no flashable image is generated.

## Safety

The current Marisko install and bootloader remain protected. No device formatting, eMMC writes, or firmware flashing are part of CI. The Zephyr preflight is compile validation only—not proof of hardware behavior or a safe flash package.

See [docs/HARDWARE-TEST-PLAN.md](docs/HARDWARE-TEST-PLAN.md), [docs/BOOT-AND-SAFETY.md](docs/BOOT-AND-SAFETY.md), and [docs/MARISKO-UPLOAD.md](docs/MARISKO-UPLOAD.md).

## Licensing

Retain the applicable licenses and notices for all reference-derived components. Marisko-derived files are attributed in `platform/zephyr/marisko/NOTICE`; Wakes board-support provenance and third-party notices are tracked separately.
