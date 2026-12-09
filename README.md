# Stemware

Independent firmware recreation for the Teenage Engineering / Kanye West Stem Player SP-01.

Stemware aims to reproduce the original player experience while incorporating carefully researched reliability and transfer improvements. Marisko is a **reference implementation and research source**, not the firmware base.

> **Status: project scaffold / hardware bring-up not yet verified.**
> This repository does not yet contain a flashable SP-01 firmware image. Do not flash experimental builds to a player.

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

## Development

The initial repository is intentionally hardware-neutral. A concrete build target will be selected only after the SP-01 board definition, boot chain, memory map, and peripheral wiring are verified. This avoids producing a misleading generic image that could damage a device.

## Safety

- Do not flash unverified images.
- Do not write firmware images to eMMC as if it were ordinary song storage.
- Power loss during storage or firmware updates must be treated as an expected fault case.
- A software watchdog cannot recover from a corrupted first-stage bootloader or every power-loss scenario; a separately protected recovery path is required.

## License

License to be selected after the provenance and licensing of any reference-derived material is reviewed. Stemware's independent code and documentation must retain clear attribution for external references.
