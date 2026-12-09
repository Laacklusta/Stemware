# Feature and validation status

Legend: Planned = specified but not implemented; Scaffold = interfaces or project structure exist; Implemented = code exists; Hardware-tested = exercised on a physical SP-01.

| Area | Status | Evidence required to advance |
|---|---|---|
| Portable application lifecycle | Implemented (host-portable core) | Host CI and board integration |
| Four-stem player transport model | Implemented (host-portable policy) | Connect decoder/DSP/I2S pipeline and compare behavior with original player |
| Stem gain, mute, solo and master gain | Implemented (Q15 control policy) | Audio quality, clipping and hardware mixer tests |
| Pause/resume amplitude transition | Implemented (configurable linear envelope only) | Measure original tape-stop pitch/time curve; implement dedicated DSP effect |
| SP-1 board contract | Scaffold (public Wiki facts captured) | Verify exact board revision and SDK definitions |
| Guardian health policy | Implemented (portable core) | Connect real SP-1 watchdog/reset drivers; hardware fault injection |
| Boot and recovery | Planned | Confirm SYSTEM_OFF handoff, RESETREAS behavior and protected flash layout |
| Crash journal, safe mode and rollback | Planned | Verify safe persistent region and bootloader support |
| Audio codec and I2S drivers | Planned | Codec initialization, clocking and DMA validation on device |
| Bluetooth pairing and audio | Planned | Module firmware/protocol, UART traces and I2S coexistence tests |
| Controls and LEDs | Planned | Complete control map and LED reference tests |
| USB transfers and eMMC library | Planned | Protocol, geometry, interruption, resume and power-cut tests |

## Host validation

CMake builds the portable core as C11. GitHub Actions runs tests for Guardian deadlines and stalled-service identification, application service supervision, player transport transitions, and four-stem gain/mute/solo policy. These are host-side tests, not SP-1 hardware tests.

Nothing in this repository is a flashable release. Hardware support must not be marked complete based on host compilation alone.
