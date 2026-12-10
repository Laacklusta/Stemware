# Manual UX implementation status

This branch adds a portable, host-testable physical-control state machine for the documented TE Stem Player interaction model. It is firmware logic, not a desktop companion application.

Implemented in the portable state layer:
- Four selectable modes (Basic, Advanced, Advanced + PO sync, Advanced + MIDI clock) and the Function+Play hold-to-select flow while paused.
- Basic track tap-to-mute and >250 ms hold-to-solo. Solo temporarily overrides a pre-existing mute and does not alter fader state.
- Basic Function+Play slow-playback toggle state.
- Advanced active-track selection, effect hold/latch/unlatch state, four effect variations, loop hold/latch/unlatch, loop divider, FFWD/REW latch, and speed selection.
- LED presentation state for mode selection, track selection, loop divider, and speed.

Important integration boundary:
- This layer models controls and emits state; it does not itself drive the SP-1 audio DSP, loop buffer, pitch/time-stretch engine, LED PWM, Bluetooth radio, PO sync electrical output, or MIDI clock pin.
- The current Zephyr board runtime still delegates to the Marisko hardware runtime and the current UI loop does not yet route every state in this API into those hardware functions.
- Bluetooth pairing/A2DP, PO sync and MIDI clock must remain unavailable in user-facing release behavior until their physical interfaces and timing are implemented and tested.
- No build produced by this branch is approved to flash. The device remains untouched.
