# Stemware

Stemware is an independent SP-01 firmware recreation. Marisko, Wakes and Solderless are research/reference sources for board behavior, hardware initialization, eMMC and USB protocol details—not the intended final firmware base. The current opt-in compile-only hardware backend still contains isolated Marisko-derived prototype components while Stemware's portable player, storage, Guardian and stock-media cores are developed toward an original integrated runtime.

> **Status: opt-in hardware runtime compiles, but no flashable image is published and no physical SP-1 has been tested with Stemware.** The default Zephyr configuration remains inert. CI separately compiles the Marisko-derived hardware runtime with BIN/HEX generation disabled. Do not flash experimental builds.

## Current implementation

- Marisko's SP-1 control and power loop: faders, buttons, gestures, LEDs, battery and SYSTEM_OFF path.
- Marisko CS42L42/TAS2505 codec initialization and 24-bit, 48 kHz I²S/ADPCM playback.
- Marisko's MIT-licensed one-bit eMMC driver and Stemware's SP1F v3 adapter.
- Rome-compatible CDC protocol: PING, DISK_INFO, CATALOG_READ, read-only READ_BLOCK, SONG_BEGIN, SONG_BLOCK, SONG_MULTIBLOCK and SONG_COMMIT.
- CMD25 multi-block upload with Marisko's recovery strategy: close the failed session, read back the rejected block, and retry at the exact address only when the data did not persist.
- RAM-only upload reservations; catalog entries are published only after audio data and allocator metadata are flushed. Power-loss and catalog-conflict cases have fake-eMMC regression tests. Separately, the portable transfer-staging module provides per-chunk and whole-payload CRC-32; it is not part of the legacy Rome wire format.
- Guardian integration in the opt-in runtime: AUDIO, STORAGE, APP and CONTROLS heartbeats authorize watchdog reloads. Upload blocks and bounded eMMC busy-poll loops report progress; stalled services stop watchdog feeding.
- Bounded I²S shutdown before codec/eMMC power-down.
- Atomic upload status and playback interlocks prevent UI controls from restarting audio during eMMC transfers.
- Host-portable four-stem mixer, player policy, Bluetooth output policy and checksummed transfer staging remain separately tested components.

## Not yet complete

- Physical SP-1 validation of boot, codec clocks, speaker/headphone output, controls, eMMC reads/writes and watchdog recovery.
- A2DP-source firmware/integration for the CYBT-353027-02 Bluetooth module. This is Stemware's intended headphone-output target, but the original TE Bluetooth profile is not publicly verified and Bluetooth is unavailable in the current hardware runtime.
- Stock TE album compatibility: the current hardware runtime reads Marisko/Rome SP1F v3 IMA-ADPCM media, while stock TE albums use a separate 8192-byte-sector, custom-interleaved 24-bit format. The stock-format decoder/storage path and full original-style audio engine are not integrated.
- Original Stem Player DSP/tape-stop effects and full integration of the portable mixer into the Marisko playback engine.
- A verified flash/recovery package and safe rollback procedure.

## Build and test on a host

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

GitHub Actions runs the host tests plus two Zephyr builds:

1. Default inert configuration.
2. Opt-in hardware runtime compile/link preflight.

Both routine Zephyr builds suppress BIN/HEX output and CI verifies that no flashable image was generated. A separate manual-only workflow can build an experimental BIN artifact after explicit confirmation; it does not flash the device. Any candidate remains unvalidated until the staged checks in [docs/HARDWARE-TEST-PLAN.md](docs/HARDWARE-TEST-PLAN.md) pass. This is compile validation, not hardware validation.

## Zephyr configuration

See [docs/ZEPHYR-BACKEND.md](docs/ZEPHYR-BACKEND.md).

- Default: `CONFIG_STEMWARE_ENABLE_SP1_HARDWARE=n`; no hardware startup.
- Preflight only: `platform/zephyr/prj_hardware_preflight.conf` selects the Marisko-derived runtime while keeping BIN/HEX disabled.
- A flashable release is intentionally withheld until the hardware test and recovery checklist is completed.

## SP-1 safety constraints

The SP-1 bootloader owns the protected lower flash region and may already have its watchdog running. The runtime preserves the bootloader's watchdog channels, limits startup feeding to a bounded grace period, and then requires independent AUDIO, STORAGE, APP and CONTROLS progress before Guardian permits reloads.

The device has no hardware reset pin. The opt-in power-off path stops the I²S feed thread before powering down the codec and eMMC rails, then returns through SYSTEM_OFF. These behaviors are compile-tested only; physical recovery still needs validation.

See [docs/BOOT-AND-SAFETY.md](docs/BOOT-AND-SAFETY.md) and [docs/MARISKO-UPLOAD.md](docs/MARISKO-UPLOAD.md).

## Licensing

Stemware's original code and all reference-derived components must retain their applicable licenses and notices. Marisko-derived files are attributed in `platform/zephyr/marisko/NOTICE`; Wakes board-support provenance and third-party notices are tracked separately. See the repository license and notices before redistribution.
