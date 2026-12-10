# SP-1 audio and stem block format

This note separates the audio byte stream directly corroborated by the Marisko decoder from metadata details that still need device-level confirmation.

## Confirmed audio payload layout

Marisko's `app/src/disk.h` and `app/src/audio.c` define the same 512-byte audio block and decoder structure now used by Stemware:

- Four independent stereo stems, represented as eight IMA-ADPCM channels.
- 128 decoded samples per channel per 512-byte block.
- Each channel occupies 64 bytes (128 4-bit samples).
- Channel order is stem 0 left, stem 0 right, stem 1 left, stem 1 right, stem 2 left, stem 2 right, stem 3 left, stem 3 right.
- Channel byte offset is `stem * 128 + channel_in_stem * 64`.
- Each byte is low-nibble first, then high-nibble.
- Each of the eight channels has independent predictor and step-index state. State carries across blocks; Marisko initializes all predictors and indices to zero at song start.
- Audio rate is 48 kHz. A 128-frame block represents approximately 2.667 ms.
- Marisko decodes every stem even when its fader is muted, preserving predictor synchronization.

Stemware's shared `sw_ima_adpcm_decode_nibble()` uses the same 89-entry IMA step table, 16-entry index table, predictor saturation and index clamping as Marisko. The runtime now also calls the shared low/high-nibble unpack helper; host tests cover packed-byte ordering and decoder state vectors.

## Output path

Marisko configures nRF I2S0 for stereo, 48 kHz, 24-bit words. The SP-1 board clock topology uses external BCLK/LRCLK, with the nRF I2S peripheral in slave mode. The 16-bit decoded samples are mixed and expanded into the 24-bit output word by shifting the signed sample left by eight bits. The codec and I2S path still require physical validation on the user's exact board.

## Disk metadata caveat — do not assume full-song compatibility yet

There is a version discrepancy in the public source references that must be resolved before declaring the complete song format proven:

- The currently fetched upstream Marisko `app/src/disk.h` declares `DISK_VERSION 2`.
- That same Marisko audio implementation describes baked per-stem level data as “disk v3”.
- Stemware's local disk adapter defines SP1F v3 metadata and the user's earlier read-only device inspection reported version 3.

The audio payload's 512-byte channel layout and IMA-ADPCM decoder are directly corroborated. The exact v3 header fields, level-array extent/length rules, and Rome upload metadata must still be compared against a real read-only device dump and the exact Rome writer revision. No formatting or device writes are part of this work.

## References

- [Marisko audio decoder](https://github.com/softmodded/marisko/blob/main/app/src/audio.c)
- [Marisko SP1F disk definitions](https://github.com/softmodded/marisko/blob/main/app/src/disk.h)
- [Stemware shared decoder](../firmware/src/ima_adpcm.c)
- [Stemware SP1F adapter](../firmware/src/sp1_disk.c)
