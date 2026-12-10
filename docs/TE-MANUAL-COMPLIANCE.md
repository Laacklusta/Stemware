# TE Stem Player manual compliance

Source: user-provided TE Stem Player manual.pdf (3 pages). This records the manual's stated behavior as Stemware's target specification and distinguishes documented behavior from implementation assumptions.

## Hardware controls (page 1)
- Volume: plus and minus buttons.
- Rocker: previous/next track; with Function held, rewind/fast-forward.
- Four faders: individual stem levels.
- Four track buttons, Play/Pause, Function.

## Power and mode selection (page 2)
- Hold Function for a couple of seconds to turn the device on or off.
- Four modes: Basic; Advanced; Advanced with Pocket Operator sync output; Advanced with MIDI clock output.
- To change mode, device must be on and not playing. Hold Function+Play for a couple of seconds. Top LEDs 1–4 flash to indicate selected mode. Press +/- or a track button to select; press Play to confirm.

## Basic mode (page 2)
- Play toggles play/pause; +/- controls master volume; faders set individual stem volume.
- Rocker skips track forward/backward. Hold Function and use rocker for fast-forward/rewind.
- Hold Play to loop one bar.
- Function+Play toggles slow playback.
- Track-button behavior clarified by the user: a short click toggles that stem off/on (mute persists until clicked again); holding temporarily solos it. Solo works even while the stem is toggled off. Releasing the hold restores the prior mute state and fader-based level.
- Function+Track activates an audio effect on the corresponding stem. Only Gate is used in Basic mode.

## Bluetooth (page 2)
- Hold both +/- buttons for a couple of seconds to scan for nearby Bluetooth speakers and headphones.
- Scanning is indicated on side LEDs. After restart, reconnecting may take up to 30 seconds.

## Advanced mode (pages 2–3)
- Short Function click enters track selection; top LEDs pulse. Press a track button to select active track. Alternatively, hold Function and use volume +/-.
- Selected track is indicated by a solid top LED; other tracks show VU intensity.
- Hold Function+Track to activate effects on active track.
- Effects: Filter, Chorus/Delay, Distortion, Gate. Each has four variations. While holding a track button to activate an effect, volume +/- selects variation. Chorus/Delay variations 1–2 are Chorus; 3–4 are Delay.
- Hold Play to activate loop. Side LEDs indicate loop mode. While holding Play, volume +/- sets loop divider and rocker moves loop.
- Looping stops when Play is released unless latched. Press Play to abort loop-mode latch.
- When not looping, Function+volume +/- sets loop divider.
- While holding Track, Play, or Rocker, a short Function press latches the active function (FX/loop/FFWD/REW).
- Short Function click while holding latched FX unlatches FX on active track.
- Hold all track buttons while clicking Function to remove all latched FX.
- Clicking Function while soloing one track also removes latched FX on that track.
- Press Play to unlatch loop. Use rocker to unlatch FFWD/REW.
- While using rocker to reverse or fast-forward, volume +/- selects playback speed.

## Power, connections and sync (page 3)
- When paused, side LEDs indicate battery charge.
- Device automatically turns off after a couple of minutes if not playing.
- Headphones connect to audio jack; built-in speaker is muted. Speaker is also muted when a Bluetooth receiver is connected.
- USB-C charges battery. Side LEDs indicate charging while off; no charging indication when charging is complete.
- Pocket Operator sync: mode 3, connect PO to sync jack, set PO sync mode to SY2.
- MIDI clock: mode 4, connect MIDI clock receiver to 3.5 mm MIDI jack, or use a 3.5 mm to DIN MIDI adapter.

## Initial source-to-code audit
These are observations from current main-branch source, not statements from the manual:
- Zephyr UI currently implements fader sampling, master volume, rocker track skip, Play, and a momentary one-bar loop path.
- Current Zephyr track-button handling is tap = toggle mute; hold >250 ms = momentary solo. This matches the user's clarification: mute is latched independently, a held solo temporarily overrides mute (including on a muted stem), and release restores the original mute/fader state.
- Function+Track currently routes to Gate. The manual requires this in Basic mode, but Advanced mode requires Filter, Chorus/Delay, Distortion and Gate with four variations each.
- Current loop implementation has divider control, but Advanced loop movement, latch/unlatch gestures and side-LED indication need further implementation/audit.
- No verified implementation was found for four user-selectable modes, Pocket Operator sync output, MIDI clock output, or the documented Bluetooth scan/reconnect workflow.
- Manual specifies Function+Play as slow-playback toggle in Basic mode; this must not be confused with mode selection, which is available only while on and not playing.
- Do not claim behavior is hardware-verified until tested on the user's SP-01.

## Implementation order
1. Preserve and regression-test Basic-mode track-button semantics: tap toggles mute; hold temporarily solos, overriding mute only until release.
2. Add explicit mode state and safe mode-selection gesture/LED feedback.
3. Implement Advanced active-track selection and FX type/variation/latch state.
4. Complete Advanced loop movement/divider/latch and FFWD/REW speed controls.
5. Implement Function+Play slow playback and separate mode-specific gestures.
6. Implement or explicitly disable modes 3/4 until Pocket Operator sync and MIDI clock electrical timing are validated.
7. Keep Bluetooth unavailable in release until the separate radio module and audio profile are integrated and hardware-tested.
8. Add host tests for each gesture/state transition; track hardware validation separately.
