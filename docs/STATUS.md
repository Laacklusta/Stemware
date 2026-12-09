# Feature and validation status

Legend: `Planned` = specified but not implemented; `Scaffold` = interfaces or project structure exist; `Implemented` = code exists; `Hardware-tested` = exercised on a physical SP-01.

| Area | Target behavior | Status | Evidence required to advance |
|---|---|---|---|
| Boot and recovery | Protected recovery entry and validated application image | Planned | Identify boot ROM/bootloader, flash map, update mechanism, recovery transport |
| Guardian health policy | Supervisor-only watchdog feed; timeout latches fault and requests reset | Implemented (portable core) | Integrate real watchdog/reset drivers; test on SP-01 |
| Crash journal | Persistent reset reason and crash metadata | Planned | Verify safe persistent region and atomic write strategy |
| Boot validation | Detect repeated failed boots and enter safe mode | Planned | Persistent boot-attempt counter and power-cut tests |
| Rollback | Return to last known-good image | Planned | Verified dual-image layout and bootloader support |
| Four-stem playback | Synchronized four-track playback and mixing | Planned | Original format, timing, gain, pan, and playback reference tests |
| Tape pause/resume | Tape-stop on pause and tape-start on resume across the complete mix | Planned | Characterize original pitch/time envelope and compare recordings |
| Scrub / transport | Scrub, rewind, fast-forward, slow playback, loop | Planned | Control mapping and DSP behavior reference tests |
| Gate and FX | Original gate and other documented effects | Planned | Effect parameters and audio comparison |
| Bluetooth pairing | Original pairing behavior using the dedicated module | Planned | Module firmware/protocol, UART traces, pairing tests |
| Bluetooth audio | Route mix to Bluetooth while preserving local outputs | Planned | I2S format/clock, module routing, latency and coexistence tests |
| Controls and LEDs | Original buttons, gestures, status and LED feedback | Planned | Complete control map and state/LED reference |
| USB transfers | Reliable, high-throughput host transfers | Planned | Protocol, throughput, interruption and resume tests |
| eMMC | Safe library and file management | Planned | Device geometry, partition/filesystem layout, write barriers and power-cut tests |

## Guardian test result

The portable Guardian policy core compiles as C11 with `-Wall -Wextra -Werror`. Its host unit test passes for healthy service heartbeats, missed-heartbeat fault latching, reset request, and prevention of subsequent watchdog feeds. This is a host-side logic test only; no SP-01 watchdog or reset driver is connected yet.

Nothing in this repository is a flashable release. Hardware support must not be marked complete based on compilation alone.
