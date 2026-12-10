# Stock TE album encoding and accelerated upload plan

## What the Solderless reference actually does

The archived Solderless Stem Loader is a clean-room reference for the stock Teenage Engineering album image and factory bootloader upload protocol. Its encoder accepts signed 24-bit, 48 kHz PCM with up to eight channels (missing channels are silent), then creates the stock album sectors.

The legacy transfer path is intentionally conservative and slow:

- Serial port opened at 115200 baud.
- Each write command (0x39) carries 136 bytes: a 32-bit chunk counter, a 32-bit absolute eMMC byte offset, and 128 data bytes.
- The host sends chunks without waiting for an acknowledgement for each chunk. The browser requests 115200 baud, but this is USB CDC and that setting is not proof of the actual USB data rate; do not calculate real throughput from the baud field alone.
- It polls the device write counter at sector boundaries (64 chunks = 8192 bytes) and uses the device's album verification command at completion.
- The official Solderless help reports roughly ten minutes of transfer time per minute of audio.

The official help's ten-minutes-per-minute figure is the clearest available performance estimate. The archive's separate ~10 KB/s estimate is only a baud-rate calculation, not a verified measurement, and is inconsistent with that official estimate. This factory-bootloader path is not the same as Stemware's Marisko/Rome 5-byte USB protocol, and the two media formats are not interchangeable.

Reference source snapshot:
- `assets/solderless-2026-05-18/stemloader/js/stemloader.js`
- `assets/solderless-2026-05-18/stemloader/js/wav-converter.js`
- `assets/solderless-2026-05-18/stemloader/js/sp-1_protocol.js`
- `assets/solderless-2026-05-18/stemloader/help/help.md`
- [SP-1 knowledgebase source archive](https://github.com/dot-Justin/SP-1-knowledgebase-skill/tree/main/assets/solderless-2026-05-18)

## First implementation milestone

`firmware/src/te_album.c` is a host-portable streaming encoder for the documented stock format. It:

- Reads one signed 24-bit sample at a time through a callback, so it does not need to allocate the whole song.
- Emits one 8192-byte TE sector at a time.
- Encodes 340 frames per sector, 24 bytes per frame, and block order 0, 2, 1, 3.
- Packs each stereo stem as L-middle, L-high, R-high, L-low, R-low, R-middle.
- Generates the sector tempo/MIDI-clock fields and four peak-envelope LED bytes.
- Builds the 8192-byte album metadata sector, song extents, and terminal ALBUM_PRESENT sector.

The native host test covers signed sample packing, all four physical block positions, sector boundary behavior, tempo/clock and LED side-data, album metadata offsets, end marker, and invalid input. The builder caps albums at 59 songs: although the reference parser reports a 60-song validation ceiling, 60 entries × 136 bytes plus the 82-byte header exceed the 8192-byte metadata sector. It also enforces the reference encoder's 0x76000-sector eMMC capacity. This is an encoder/metadata milestone, not proof of stock playback compatibility.

## Streaming stock-TE playback reader milestone

`firmware/src/te_player.c` now reads stock TE album song extents lazily: it maps absolute album-sector positions, caches one 8192-byte sector, decodes the custom 24-bit/eight-channel frame layout and converts each channel to signed PCM16 for the common mixer. It supports frame seek and bounds-checks the track extent; it never loads an entire song into RAM. Native tests encode a 341-frame fixture across a sector boundary, verify eight-channel playback values, cache reuse, seek, EOF and invalid extent rejection.

This is a portable reader primitive, not yet the live audio task. `firmware/src/te_mix.c` now supplies the next layer: a Q15 four-stem stereo mixer for TE channel order (drums, bass, vocals, other), applying each stem's gain and saturating to PCM16. Native tests cover stem isolation, full-scale mixing and clipping. The opt-in Zephyr runtime still starts Marisko's SP1F v3 IMA-ADPCM player and its disk validator; a full stock-TE runtime must select a verified stock media mode, feed this reader+mixer into the I2S path, and not invoke the Marisko catalog path on stock media.

## Read-only library mount and Zephyr USB/eMMC adapters

`firmware/src/te_library.c` now mounts a stock TE album by reading metadata sector 0 and the terminal marker sector, then validates the complete album extents and exposes the parsed song list. It never formats or repairs media. Song selection initializes the streaming player; exact frame count is not stored in the metadata layout currently parsed, so the primitive uses the full sector extent (340 frames per sector) rather than guessing a final partial sector. The final-sector padding behavior still needs confirmation against factory playback.

`platform/zephyr/src/te_emmc_zephyr.c` maps stock TE 8192-byte sectors to 16 native eMMC 512-byte blocks and exposes transactional upload callbacks. The target validation callback performs a read-only storage classification and accepts only a valid stock TE library; it rejects SP1F v3, blank, unknown, and corrupt media.

`platform/zephyr/src/te_usb_zephyr.c` adds a separate CDC ACM ring-buffer protocol adapter for the portable stock TE USB server. Startup validates a stock TE album read-only before it enables the protocol. Its 10-second exact-read timeout and RX-overflow handling abort incomplete transactions safely. This adapter must not run concurrently with the Marisko/Rome USB server on the same CDC endpoint.

These are hardware-facing compile/preflight components only: no stock TE mode is selected in the current opt-in runtime, and no device upload or flash has been performed. They still need a mode-selection path, Guardian progress reporting and bench validation.

## Transactional fast-upload core

Stemware now has a portable raw-eMMC transaction core in `firmware/src/te_upload.c`. It is intentionally not connected to USB or the Zephyr hardware runtime yet.

The transaction contract is:

1. Begin with a validated total album-sector count.
2. Stream only the data sectors (song sectors plus terminal marker) to eMMC blocks starting at LBA 16. The metadata sector at LBA 0 is deliberately withheld.
3. Accept batches of up to 96 native 512-byte blocks (six TE sectors) and verify CRC32 for each batch.
4. Use open-ended CMD25 multi-block writes, exact-address readback after a rejected block, and fresh-session retry at that address.
5. Flush all data and verify the terminal marker from the final eMMC block.
6. Validate the metadata against the on-device terminal marker, write the 16 metadata blocks at LBA 0 last, flush, and read back all metadata blocks byte-for-byte.

This order prevents an incomplete transfer from publishing a valid stock album header. A failed or interrupted transfer can still overwrite the old song data (and the user has accepted losing songs), but it does not touch MCU flash or the bootloader. A partial metadata write may leave the library invalid; the runtime must reject it safely rather than format or guess.

Native fake-eMMC tests cover normal multi-batch uploads, CRC rejection, persisted-write false negatives, exact-address retries, incomplete transfers, and malformed metadata. The uploader is host-tested only and is not yet callable from the player.

## Desktop album-image packer milestone

The optional desktop CMake target `te_album_pack` consumes one supported 8-channel WAV per track and writes a raw stock-TE album image (`.tealbum`) to disk. It uses the same shared C WAV parser, album metadata builder, and sector encoder—not a second implementation. It streams generated sectors to the output file using large-file seek support and writes the metadata/root sector at offset zero only after all tracks and the end marker finish. A second target, `te_album_pack_stems`, accepts four separate stereo stem WAVs per track and combines them in drums/bass/vocals/other L/R channel order before passing the resulting 8-channel WAV to that same parser/encoder.

Build it from a desktop checkout:

```powershell
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --config Release --target te_album_pack te_album_pack_stems
```

Usage is one tuple per track, in playlist order.

Combined WAV input:

```text
te_album_pack <output.tealbum> <album-title> <track-title> <artist> <bpm> <8ch-24bit-48kHz.wav> [track tuple ...]
```

Four-stem input:

```text
te_album_pack_stems --stems <output.tealbum> <album-title> <track-title> <artist> <bpm> <drums.wav> <bass.wav> <vocals.wav> <other.wav> [track tuple ...]
```

Combined-WAV mode requires classic integer PCM, signed 24-bit, 48 kHz, with 1–8 interleaved channels; missing channels are silent. Four-stem mode requires each input to be classic PCM 16-bit stereo at 48 kHz, pads shorter stems with silence, and converts samples to signed 24-bit. Neither mode resamples or accepts compressed/non-PCM sources; convert them first when they don't meet these strict formats.

For folder-oriented use, `tools/te_album_pack_folder.py` discovers track subfolders in case-insensitive alphabetical order and invokes the file-backed stems packer. Each track subfolder must contain `drums.wav`, `bass.wav`, `vocals.wav`, and `other.wav`. The album title defaults to the folder name; `--artist` and `--bpm` supply defaults, while optional `artist.txt` and `bpm.txt` inside a track folder override them. This standalone Python wrapper requires strict PCM16 stereo 48 kHz sources. ROMe's one-step folder command instead runs its existing audio decoder/resampler first, so it accepts source formats supported by ROMe and normalizes them to 48 kHz PCM16. Example:

```powershell
python tools/te_album_pack_folder.py build/te_album_pack_stems "Album Folder" album.tealbum --artist "Artist Name" --bpm 80
```

For the lower-level prebuilt-image path, the resulting `album.tealbum` is input to ROMe `te-album`. The current ROMe portable-build workflow is also being updated to bundle the packer beside `Rome.exe`, enabling the one-step `rome te-album-folder <folder> --artist ... --bpm ...` command; this remains experimental until its Windows package build and device-side runtime integration are verified. The combined-WAV `te_album_pack` currently preloads source WAV buffers, so large albums can require substantial desktop RAM. The four-stem `te_album_pack_stems` is file-backed: it opens at most four source files for the active track, caches one frame, and uses the encoder's one-sector scratch buffer; it writes the generated album image sector-by-sector. Both tools create host-side images only; neither connects to or writes the SP-1.

## Portable USB upload server milestone

`firmware/src/te_usb.c` adds a separate five-byte envelope server for the stock-TE transaction, rather than extending the Marisko/SP1F commands with incompatible semantics. The command set is:

- `0x1F CAPABILITIES`: eight-byte protocol descriptor (version 1, max 96 blocks/batch, 512-byte blocks, 8192-byte TE sectors, CRC32 and storage-mode validation required). The ROMe client uses this handshake to refuse Marisko/unknown firmware before opening an album transaction.
- `0x20 ALBUM_BEGIN`: four-byte total TE-sector count.
- `0x21 ALBUM_BATCH`: six-byte descriptor (block count u16 LE + CRC32 u32 LE), followed by count × 512 raw bytes. Batch count is bounded by the transaction core's 96-block limit.
- `0x22 ALBUM_COMMIT`: exactly one 8192-byte metadata sector; publication occurs only after data flush, end-marker validation, metadata write and readback.
- `0x23 ALBUM_ABORT`: zero-payload abort.

The portable byte-stream test drives the complete command sequence against fake eMMC: capabilities negotiation, begin, a 32-block data batch containing one audio sector and the end marker, commit, ACK framing, CRC rejection/resynchronization and read-only rejection. A failed batch only retains transport synchronization when its CRC failed after the entire payload was consumed; any other mid-batch failure disconnects rather than parsing leftover raw bytes as a command. This core is host-tested but is not yet wired into the Zephyr CDC adapter or the ROMe host client.

## Why this encoder is not yet the fast upload implementation

Stock TE album images are laid out from the beginning of eMMC as an album image: metadata sector, song sectors, and a terminal marker sector. Marisko/Rome SP1F v3 instead places a 512-byte header and catalog at the start of eMMC and stores IMA-ADPCM song extents after that catalog. Replacing one with the other changes the entire disk interpretation.

Stemware must therefore choose an explicit storage mode. The safe future design is a separate stock-TE album mode with its own catalog/image validation and a transactional write sequence. It must not write stock album sectors into an SP1F v3 disk or vice versa.

The accelerated path should expose this transaction core through Stemware's own firmware USB bulk/CDC transport with a bounded receive ring and the existing CMD25 multi-block eMMC driver. One 8192-byte TE sector is sixteen native 512-byte eMMC blocks. A host can send larger framed batches, the device can stream them into CMD25, and the device should acknowledge only after each durable batch boundary. Add sequence numbers, CRC32, explicit offsets, bounded retries, and a resumable journal; do not copy Solderless's fire-and-forget semantics.

The factory bootloader's 0x39 protocol remains a compatibility/reference path only. We have not established its erase scope or its exact write behavior sufficiently to use it for Stemware firmware updates. Album data writes are a different operation from MCU flash updates; do not conflate their safety properties.

## WAV/PCM importer milestone

`firmware/src/te_wav.c` now provides a bounded, non-owning RIFF/WAVE parser for integer PCM at 48 kHz, signed 24-bit, with 1–8 channels. It walks RIFF chunks with size/padding bounds checks, rejects unsupported format/rate/depth/channel/layout combinations, reads signed little-endian 24-bit samples, and maps missing SP-1 channels to silence. A native regression test feeds the parsed WAV sample callback directly into the stock TE sector encoder and decodes the resulting frame to check the bridge. The parser accepts only classic PCM format tag 1; WAVE_FORMAT_EXTENSIBLE, resampling, and channel remixing are intentionally rejected rather than guessed.

## Streaming album-import milestone

`firmware/src/te_import.c` now accepts an ordered list of parsed track WAVs, preflights all track views, builds the stock metadata sector, and streams each encoded track to an album-sector sink at its declared extent. It emits the terminal marker as the final sector and returns metadata separately, which fits the uploader's metadata-last transaction. No complete album image is allocated; the per-song encoder retains its one-sector scratch buffer. Native tests exercise a two-track album with a sector-boundary-crossing track, verify the metadata extents/title mapping and final marker, and reject a failing sink. This is still a host-side import layer; it is not connected to the SP-1 USB or eMMC runtime.

## Remaining engineering work

1. Add a read-only storage-mode inspector that uses the existing `sw_te_parse_album` validator to classify stock TE media versus SP1F v3 and unknown/corrupt layouts without modifying storage.
2. Add host album-folder orchestration: discover/order track WAV files, metadata editing, file-backed streaming reads and preflight capacity planning.
3. Implement and compare the stock-format player reader/DSP against the clean-room reference.
4. Wire this portable TE USB server to the Zephyr CDC transport and a storage-mode-guarded raw-eMMC adapter; add checkpoints/resume and Guardian interlocks.
5. Add a ROMe host client command for folder-based stock-TE albums, with batch CRCs, progress and abort handling; run end-to-end host fake-transport tests.
6. Only after a read-only device inspection confirms the selected storage mode and safe extents should a physical album write be considered. No formatting or firmware flashing is authorized by this document.
