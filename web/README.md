# Stemware Test Console

A static browser simulator for the portable player and Guardian policy code.

## What it tests

- Four virtual stems with gain, mute and solo controls.
- Play, pause, stop and toggle transport.
- Configurable 300 ms amplitude ramp to exercise the current transport model.
- Guardian supervision of audio, storage and application/control service heartbeats.
- Fault injection: stall a service and observe the one-second deadline, withheld watchdog feed and one-shot recovery request.

## Limitations

This is a behavior simulator, not a build of the C firmware running in a browser. It does not decode audio, reproduce the tape-stop pitch effect, communicate with a physical SP-01, access its eMMC, or flash firmware. The current C test suite remains the authoritative test of the portable C implementation. Browser simulation is useful for interaction and state-machine demonstrations.

## GitHub Pages

The workflow at `.github/workflows/pages.yml` deploys `web/` when changes reach `main`. Merge the feature branch into `main`, then enable GitHub Pages with **GitHub Actions** as the build/deployment source in repository Settings if it is not already enabled.
