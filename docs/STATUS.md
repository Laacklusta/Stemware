# Feature and validation status

Legend: Planned = specified but not implemented; Scaffold = interfaces or project structure exist; Implemented = code exists; Hardware-tested = exercised on a physical SP-01.

| Area | Status | Evidence required to advance |
|---|---|---|
| Portable application lifecycle | Implemented (host-portable core) | Host CI and board integration |
| Four-stem player transport model | Implemented (host-portable policy) | Connect decoder/DSP/I2S pipeline and compare behavior with original player |
| Stem gain, mute, solo and master gain | Implemented (Q15 control policy) | Audio quality, clipping and hardware mixer tests |
| Synchronized stem PCM cursors | Implemented (host-portable mixer) | Test real-time decoder/DMA pipeline and underrun behavior |
| IMA-ADPCM decoder | Shared C decoder and packed-nibble extraction now match Marisko's reference tables, nibble order, predictor saturation and step-index update; host tests cover low/high nibble order and decoder state | Compare full-song continuity and metadata extents against a read-only device/Rome reference; physical audio test remains outstanding |
| Pause/resume amplitude transition | Implemented (configurable linear envelope only) | Measure original tape-stop pitch/time curve; implement dedicated DSP effect |
| SP-1 board contract | Implemented (public board facts + regression test) | Verify exact board revision on the user's hardware |
| Zephyr integration | Default build remains inert; opt-in Marisko runtime compiles and links in a separate no-flash preflight; ELF/map checks verify the protected application slot | CI compiles both configurations; physical validation and user-approved device test remain outstanding |
| Guardian health policy | Portable core plus opt-in runtime integration for AUDIO/STORAGE/APP/CONTROLS heartbeats, per-block upload progress, elapsed-time-bounded (5 s) eMMC busy waits with Guardian progress and watchdog authorization | Verify bootloader watchdog adoption, timeout behavior and recovery on a bench device |
| Boot and recovery | Marisko-derived power loop integrated in opt-in runtime; Guardian fault path withholds watchdog reloads; bounded I2S shutdown | Validate SYSTEM_OFF handoff, RESETREAS behavior, watchdog reset and protected flash layout on hardware |
| Crash journal and safe mode | Implemented reset-retained two-register crash breadcrumb, repeated watchdog/lockup counter, and playback/navigation inhibit after 3 consecutive faults; journal clears only after 30 seconds of main-loop progress | Retention behavior and reset causes require board validation; GPREGRET is not cold-power persistent and no internal-flash journal is enabled |
| Audio codec and I2S drivers | Marisko CS42L42/TAS2505 codec and 24-bit I2S/ADPCM player integrated into opt-in runtime; compile-only preflight | Validate codec initialization, clocking, DMA, output routing and underrun recovery on device |
| Bluetooth policy and output routing | Implemented (portable state machine) | Unit tests; connect to CYW20706 A2DP-source driver and verify shared I2S clocks/format |
| Bluetooth radio, pairing and A2DP source | Planned | Matching Infineon BTSDK, module firmware, UART protocol, SBC source role and headphone tests |
| Controls and LEDs | Marisko SAADC, PWM, LED, battery and UI/power loop integrated into opt-in runtime; compile-only preflight | Verify analog ladder/fader thresholds and LED behavior on the user's board |
| Transfer staging and integrity | Implemented (ordered chunks + CRC-32) | Host tests; independent from the SP-1 wire protocol |
| Marisko-compatible song upload core | Implemented (CMD24/CMD25 state machine, 96-block Rome batch target, readback/retry recovery, abort/incomplete-commit protection) | Host fake-eMMC tests include persisted/non-persisted CMD25 ACK failures and exact-address recovery starting at block 57,888; exercise through Marisko eMMC adapter on a test device |
| Rome-compatible USB song protocol | Implemented (5-byte framing, PING/DISK_INFO/CATALOG_READ/READ_BLOCK and SONG_BEGIN/BLOCK/MULTIBLOCK/COMMIT; safe errors for unsupported diagnostics; Zephyr CDC ACM adapter drains failed batch tails and restores playback after failed/interrupted uploads) | Host byte-stream tests include 96-block Rome batches, read-only block inspection, catalog-read failures and audio-lock cleanup after block/commit errors; opt-in Zephyr compile preflight passes; physical upload remains untested |
| SP1F v3 disk metadata | Implemented (512-byte header, 8-block catalog, capacity checks, RAM-only reservations, reuse holes, audio/level extents, ordered durable commit/abort) | Host fake-eMMC tests cover reset before commit, occupied-slot conflict, and metadata flush failure; validate against actual device and real driver |
| Physical eMMC driver and library service | Marisko eMMC driver (MIT) and SP1F v3 block adapter integrated into opt-in runtime; formatter removed and no format command/API linked | Validate watchdog arbitration, geometry, interruption, metadata durability and power-cut behavior on a test device |

## Host validation

CMake builds the portable core as C11. GitHub Actions runs tests for Guardian deadlines and stalled-service identification, application service supervision, player transport transitions, and four-stem gain/mute/solo policy, Marisko-compatible CMD25 upload recovery, Rome USB framing, SP1F v3 catalog/allocation tests, and IMA-ADPCM decoder vectors. The browser WASM build includes the same ADPCM decoder used by the Marisko audio runtime, with isolated decoder vectors in the safety bench. Host tests now also cover the reset-retained crash journal state machine. The Zephyr scaffold's static check verifies that its current configuration remains fail-closed. These are host and compile/link checks, not SP-1 hardware tests. The Zephyr workflow builds the default inert configuration and opt-in hardware runtime separately. Both ELF/map outputs pass the conservative Marisko 0x20000–0xDF000 application-slot check and no-formatter symbol check. The same partition overlay is applied to default, hardware-preflight, and manual candidate builds. Compile/preflight builds disable BIN/HEX output; only the separately gated manual candidate workflow can create a BIN. Host regression tests also exercise the previously failing 57,888-block address range.

The bootloader's installed binary, image signature/validation rules, and Solderless update/recovery behavior remain unverified. Linker/map bounds are necessary but not sufficient to establish bootloader acceptance.

Nothing in this repository is an approved flashable release. A manual candidate BIN is only an experimental artifact, not a release. Hardware support must not be marked complete based on host compilation alone.
