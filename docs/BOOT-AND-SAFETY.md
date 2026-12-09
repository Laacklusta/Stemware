# SP-1 boot and safety contract

Primary reference: [timknapen/SP-1-dev Bootloader Wiki](https://github.com/timknapen/SP-1-dev/wiki/Bootloader).

## Verified constraints recorded for this project

- The application is loaded at flash address `0x00020000`.
- The documented maximum application size is `0x000DEFFF`.
- The bootloader starts the watchdog; the application must service it or it resets after approximately five seconds.
- The bootloader may already have started LFCLK, HFCLK, PWM2, PWM3 and SAADC. Board initialization must not blindly assume those resources are stopped.
- There is no hard reset button or reset pin documented for the SP-1.
- The application must provide a tested route to `SYSTEM_OFF` to return to the bootloader, and clear `RESETREAS` as required by the documented handoff.

## Stemware policy

1. The bootloader watchdog is treated as already running at application entry.
2. Only Guardian's supervisor callback may feed it.
3. Guardian's service deadline is intentionally much shorter than the bootloader's five-second reset window. Initial host defaults are 1,000 ms service timeout and 100 ms supervisor period; these are policy defaults, not hardware measurements.
4. The application main loop and all service poll functions must be non-blocking and bounded.
5. Audio, storage, and control/application progress are independent health signals. Bluetooth is not a required service, so a Bluetooth failure cannot reboot an otherwise healthy local player.
6. Startup failures must not enter the normal running state. The board layer must preserve the bootloader's recovery path.

## Important unresolved hardware work

- Exact reset-to-bootloader sequence and required button/gesture mapping.
- Verified RESETREAS handling and whether the existing bootloader accepts the intended SYSTEM_OFF wake source.
- Actual SP-1 board revision, SDK/Zephyr integration, peripheral ownership, and watchdog register/driver behavior.
- Flash partition table and any protected boot metadata.

Do not flash this scaffold. It is a portable application core, not a complete board image. The public Wiki explicitly warns that the SP-1 has no easy power-cycle path and recommends testing with debugger access before loading new firmware.
