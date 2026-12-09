# Stemware

Independent firmware recreation for the Teenage Engineering / Kanye West Stem Player SP-01.

Stemware aims to reproduce the original player experience while incorporating carefully researched reliability and transfer improvements. Marisko is a **reference implementation and research source**, not the firmware base.

> **Status: early development scaffold; no flashable SP-01 image.**
> The portable Guardian policy core is implemented and host-tested. Device drivers and player features are not yet implemented or hardware-verified. Do not flash experimental builds to a player.

## Project goals

- Original four-stem playback and mixing behavior.
- Original controls, gestures, LED feedback, and output behavior.
- Original-style tape stop/start on pause and resume, plus scrub, rewind, fast-forward, slow playback, looping, and gate effects.
- Bluetooth pairing and Bluetooth audio using the SP-01's dedicated Bluetooth module.
- Reliable USB music transfer and eMMC storage management, informed by public Marisko research without inheriting its architecture.
- Stemware Guardian: watchdog supervision, crash records, boot validation, safe mode, recovery transport, and rollback-capable updates.

## Design principles

1. **Independent implementation.** Recreate documented behavior; do not treat Marisko as a codebase to fork.
2. **Hardware facts before assumptions.** Keep board-specific pins, clocks, codec setup, Bluetooth UART commands, and storage geometry behind explicit platform interfaces until verified against the SP-01 hardware.
3. **Never risk the only boot path.** Recovery and update design must be validated before enabling unattended firmware updates.
4. **Fail safe.** A watchdog must be fed only by a supervisor after checking subsystem health, not by a timer that continues running when the application is deadlocked.
5. **No false claims.** Features remain marked planned until implemented and tested on real hardware.

## Planned architecture

| Component | Responsibility |
|---|---|
| `firmware/boot/` | Boot validation, image selection, recovery entry |
| `firmware/app/` | Main application and lifecycle |
| `firmware/audio/` | Four-stem mixer, DSP, tape transport effects |
| `firmware/bluetooth/` | Bluetooth module control and audio routing |
| `firmware/controls/` | Buttons, gestures, LEDs |
| `firmware/storage/` | eMMC, library metadata, safe writes |
| `firmware/usb/` | Host connection and high-throughput transfers |
| `guardian/` | Watchdog policy, crash journal, boot health |
| `platform/sp01/` | Verified SP-01 hardware drivers and board configuration |
| `docs/` | Reverse-engineering notes, protocols, test plans |

## Current feature status

See [docs/STATUS.md](docs/STATUS.md) for the implementation and validation matrix. A feature being listed as a goal does not mean it is already working.

## Build and test the Guardian core

The portable C11 Guardian policy library can be built and tested on a host with CMake:

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

This verifies the health-supervision policy only. The platform must still connect `feed_watchdog`, `record_fault`, and `request_reboot` to verified SP-01 drivers. The application must report meaningful progress; a periodic timer alone must never satisfy the health checks.

## Hardware bring-up

The initial repository is intentionally hardware-neutral. A concrete firmware build target will be selected only after the SP-01 board definition, boot chain, memory map, peripheral wiring, and recovery path are verified. This avoids producing a misleading generic image that could damage a device. See [docs/HARDWARE-RESEARCH.md](docs/HARDWARE-RESEARCH.md).

## Safety

- Do not flash unverified images.
- Do not write firmware images to eMMC as if it were ordinary song storage.
- Power loss during storage or firmware updates must be treated as an expected fault case.
- A software watchdog cannot recover from a corrupted first-stage bootloader or every power-loss scenario; a separately protected recovery bootloader is required.

## License

License to be selected after the provenance and licensing of any reference-derived material is reviewed. Stemware's independent code and documentation must retain clear attribution for external references.
