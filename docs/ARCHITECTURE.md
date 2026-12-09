# Architecture

## Independence

Stemware is a clean-room firmware project. Public Marisko code, documentation, and observed behavior may be used as research references where their licenses permit. No Marisko runtime or build architecture is assumed.

## Layering

1. **Hardware platform** — verified SP-01 pin assignments, clocks, power rails, peripherals, codec, Bluetooth module, and eMMC.
2. **Drivers** — narrow interfaces for audio codec, I2S, UART, GPIO, USB, storage, and watchdog.
3. **Services** — audio engine, Bluetooth manager, library/storage manager, USB transfer service, controls and LEDs.
4. **Application** — player state machine and user-facing behavior.
5. **Guardian** — independent health supervision, reset reason capture, boot validation, and recovery policy.

The portable C core must remain independent of Zephyr APIs. The first Zephyr target under `platform/zephyr` links that core but currently refuses hardware initialization. See [ZEPHYR-BACKEND.md](ZEPHYR-BACKEND.md).

## Audio model

The four stems must share one transport clock and one master transport state. Pause/resume tape effects apply to the summed mix so all stems wind down and back up together. Individual stem gain/mute/solo controls are applied in the mixer without allowing transport drift.

The DSP implementation must characterize the original pause/resume pitch and amplitude curves rather than guessing a generic tape-stop preset. Scrub, rewind, fast-forward, slow playback, loop, and gate remain separate behaviors with independently testable parameters.

## Bluetooth

Treat the dedicated CYBT-353027-02 module as a separate subsystem. UART control and I2S audio are distinct interfaces. Do not assume its command protocol, firmware image, pairing mode, sample rate, or clock-master relationship until verified from primary documentation or hardware traces.

Bluetooth failures must not block local playback or USB recovery. Connection state and audio-route state are separate state machines.

## Storage and transfers

Keep the on-device library format separate from the host transfer protocol. Use bounded chunks, integrity checks, explicit acknowledgements, resumable transfer metadata, and atomic library updates where the underlying filesystem permits. Never expose raw firmware-update writes through the song-upload path.

## Guardian policy

The application reports progress to the guardian. Only the guardian may feed the hardware watchdog, and only after all required critical services have reported healthy progress within their deadlines. Optional services such as Bluetooth must not cause a reboot loop if they fail.

Crash records should be small, versioned, checksummed, and written to a location whose power-loss behavior is known. Boot-attempt counters and image selection belong in a protected boot stage where possible.

## Recovery boundary

A watchdog reset can recover many software hangs. It cannot repair damaged boot code, erased flash, failed power rails, or every interrupted eMMC operation. Reliable anti-brick behavior requires a separately protected recovery bootloader and a verified rollback layout.
