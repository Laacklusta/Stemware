# SP-1 audio and stem block format

This note separates the audio byte stream directly corroborated by the Marisko decoder from metadata details that still need device-level confirmation.

## Critical compatibility boundary: stock TE vs Marisko

These are **two different on-disk formats** and must not be conflated:

| Format | Evidence | Layout | Compatibility |
|---|---|---|---|
| Stock TE album image | Community clean-room `storagethingies` decoder and Solderless encoder | 8192-byte TE sectors; 340 frames/sector; 24 bytes/frame; four stereo stems as eight signed 24-bit samples with a custom byte-interleaved layout; frame-to-block order `[0,2,1,3]`; tempo/envelope/sync side-data | Required for stock TE album compatibility |
| Marisko SP1F v3 | `softmodded/marisko` `disk.h` / `audio.c` and Rome v3 writer | 512-byte blocks; eight IMA-ADPCM channels; 128 samples/channel/block; per-channel predictor/index state; separate catalog and baked-level blocks | Current Stemware runtime/upload path; not byte-compatible with stock TE albums |

The original stock audio is **not IMA-ADPCM**. The public SP-1 Firmware Guide and its cited clean-room reference code describe packed 24-bit samples in a custom interleaved byte order. Marisko's SP1F v3 is a separate, compressed format. Therefore the shared IMA-ADPCM decoder and current Rome v3 upload path establish Marisko-format compatibility only; they do not establish stock TE song compatibility or original audio-engine parity.

Stemware now has a host-portable stock-TE **streaming encoder, signed 24-bit frame decoder, sector-frame address mapper, and album metadata builder** in `firmware/src/te_album.c`. It streams one 8192-byte sector at a time, packs signed 24-bit samples into the documented six-byte stereo stem layout, applies 0/2/1/3 frame-block ordering, and generates the tempo/clock and LED-envelope side-data plus album metadata/end marker. The decoder reverses the documented byte packing and maps logical frame indices to physical sector offsets. The album parser checks both `ALBUM_PRESENT` markers, capacity, song-count bounds, contiguous non-overlapping extents and metadata text before accepting an album. Host vectors cover block ordering, encoder/decoder round trips, side-data, metadata extents, parser capacity/ordering checks, terminal-marker validation and invalid input. This is format compatibility groundwork, not yet a stock-format player: a separate TE sector reader/decoder and the clean-room engine stages (transport/varispeed, effects, stem mixing and output packing) remain. The encoder is deliberately kept out of the nRF firmware build for now; it belongs in the host/import path and does not increase the device RAM/flash budget.

References: [SP-1 Firmware Guide audio format](https://marcabisamra.github.io/sp1-firmware-guide/audio.html), [original-firmware stem encoder reference](https://github.com/dot-Justin/SP-1-knowledgebase-skill/blob/main/references/21-original-firmware-stems.md), [Marisko SP1F format](https://github.com/softmodded/marisko/blob/main/app/src/disk.h), [clean-room audio engine notes](https://github.com/dot-Justin/SP-1-knowledgebase-skill/blob/main/references/12-audio-engine-internals.md).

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

Stemware's shared `sw_ima_adpcm_decode_nibble()` uses the same 89-entry IMA step table, 16-entry index table, predictor saturation and index clamping as Marisko. The runtime now also calls the shared low/high-nibble unpack helper; host tests cover packed-byte ordering and decoder state vectors, including a two-block golden vector emitted by the current ROMe Rust encoder to verify predictor/index continuity across blocks.

## Output path

Marisko configures nRF I2S0 for stereo, 48 kHz, 24-bit words. The SP-1 board clock topology uses external BCLK/LRCLK, with the nRF I2S peripheral in slave mode. The 16-bit decoded samples are mixed and expanded into the 24-bit output word by shifting the signed sample left by eight bits. The codec and I2S path still require physical validation on the user's exact board.

## SP1F v3 metadata and level blocks

The public source discrepancy is explained by the current Rome writer: upstream Marisko's older `app/src/disk.h` still declares v2, while Stemware's local disk adapter and Rome's current `src/disk.rs` both define v3. Marisko's audio implementation and Rome's encoder also describe the v3 baked-level data.

The current Rome v3 writer confirms:

- Block 0 is the 512-byte header: magic at bytes 0–3, version at byte 4, song count at bytes 8–9, and next-free block at bytes 12–15.
- Blocks 1–8 are the 4096-byte catalog: 128 entries of 32 bytes each.
- Each song entry stores a 24-byte name, audio start block, and **audio block count only**.
- The 8-channel audio payload follows the catalog. Baked levels follow that song's audio payload.
- Rome bakes four interleaved per-stem level bytes for every 16 audio blocks, then zero-pads the level bytes into 512-byte blocks.
- The upload protocol passes audio-block count and level-block count separately; the allocator advances by their sum, while the catalog stores only the audio-block count.

This matches Stemware's local v3 adapter and the earlier read-only device header report. The remaining evidence gap is a read-only comparison of the device's actual catalog entries and level extents against Rome's writer output. No formatting or device writes are part of this work.

## References

- [Marisko audio decoder](https://github.com/softmodded/marisko/blob/main/app/src/audio.c)
- [Marisko SP1F disk definitions](https://github.com/softmodded/marisko/blob/main/app/src/disk.h)
- [Stemware shared decoder](../firmware/src/ima_adpcm.c)
- [Stemware SP1F adapter](../firmware/src/sp1_disk.c)
