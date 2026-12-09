# Feature and validation status

Legend: Planned = specified but not implemented; Scaffold = interfaces or project structure exist; Implemented = code exists; Hardware-tested = exercised on a physical SP-01.

| Area | Status | Evidence required to advance |
|---|---|---|
| Portable application lifecycle | Implemented (host-portable core) | Host CI and board integration |
| Four-stem player transport model | Implemented (host-portable policy) | Connect decoder/DSP/I2S pipeline and compare behavior with original player |
| Stem gain, mute, solo and master gain | Implemented (Q15 control policy) | Audio quality, clipping and hardware mixer tests |
| Synchronized stem PCM cursors | Implemented (host-portable mixer) | Test real-time decoder/DMA pipeline and underrun behavior |
| Pause/resume amplitude transition | Implemented (configurable linear envelope only) | Measure original tape-stop pitch/time curve; implement dedicated DSP effect |
| SP-1 board contract | Implemented (public board facts + regression test) | Verify exact board revision on the user's hardware |
| Zephyr integration | Scaffold (compile-only, fail-closed; CI compile passes on supported runner) | Hardware activation requires separate safety review |
| Guardian health policy | Implemented (portable core) | Connect real SP-1 watchdog/reset drivers; hardware fault injection |
| Boot and recovery | Planned | Confirm SYSTEM_OFF handoff, RESETREAS behavior and protected flash layout |
| Crash journal, safe mode and rollback | Planned | Verify safe persistent region and bootloader support |
| Audio codec and I2S drivers | Planned; board format/clock contract verified | Codec initialization, clocking and DMA validation on device; Wakes reference is 16-bit stereo, 48 kHz, 96-frame blocks |
| Bluetooth policy and output routing | Implemented (portable state machine) | Unit tests; connect to CYW20706 A2DP-source driver and verify shared I2S clocks/format |
| Bluetooth radio, pairing and A2DP source | Planned | Matching Infineon BTSDK, module firmware, UART protocol, SBC source role and headphone tests |
| Controls and LEDs | Planned | Complete control map and LED reference tests |
| Transfer staging and integrity | Implemented (ordered chunks + CRC-32) | Host tests; independent from the SP-1 wire protocol |
| Marisko-compatible song upload core | Implemented (CMD24/CMD25 state machine, 96-block Rome batch target, readback/retry recovery, abort/incomplete-commit protection) | Host fake-eMMC tests; connect to physical eMMC driver |
| Rome-compatible USB song protocol | Implemented (5-byte framing, SONG_BEGIN/BLOCK/MULTIBLOCK/COMMIT, streaming 512-byte buffer) | Host byte-stream test; connect to Zephyr USB CDC ACM transport |
| SP1F v3 disk metadata | Implemented (512-byte header, 8-block catalog, capacity checks, provisional entry, reuse holes, audio/level extents, commit/abort) | Host fake-eMMC tests; validate against actual device and real driver |
| Physical eMMC driver and library service | Planned | Port/adapter, watchdog arbitration, geometry, interruption and power-cut tests |

## Host validation

CMake builds the portable core as C11. GitHub Actions runs tests for Guardian deadlines and stalled-service identification, application service supervision, player transport transitions, and four-stem gain/mute/solo policy, Marisko-compatible CMD25 upload recovery, Rome USB framing, and SP1F v3 catalog/allocation tests. The Zephyr scaffold's static check verifies that its current configuration remains fail-closed. These are host-side checks, not SP-1 hardware tests.

Nothing in this repository is a flashable release. Hardware support must not be marked complete based on host compilation alone.
