# Marisko-compatible SP-1 song upload path

Stemware's upload path implements the observed Marisko/Rome wire protocol as an independent, portable C state machine. It uses Marisko's low-level eMMC driver and is hosted by the opt-in Marisko-derived SP-1 runtime, but the Rome command parser and upload state machine remain Stemware code.


## Read-only firmware identification

Stemware exposes a private, read-only USB query at command `0xF0` with an empty payload. A successful response has the standard five-byte status/length header followed by 11 bytes: ASCII `STEMWARE` and a three-byte semantic version (`major`, `minor`, `patch`). Version `1.0.0` is the initial identity response. This command does not access eMMC, alter settings, or affect playback. Legacy Marisko firmware does not implement this private query and returns the normal unsupported-command response. Existing Rome commands, including the empty PING response, remain unchanged.

## Wire contract

The running firmware uses a 5-byte response/command envelope:

- byte 0: command (request) or status (response)
- bytes 1..4: unsigned payload length, little-endian
- response status 0 = OK; 0xFF = error

Commands retained for Rome compatibility:

| Command | ID | Request payload | Response payload |
|---|---:|---|---|
| PING | 0x01 | empty | empty |
| DISK_INFO | 0x02 | empty | raw 512-byte SP1F header |
| SONG_BEGIN | 0x04 | name[24], audio_blocks u32 LE, level_blocks u32 LE | song index u16 LE |
| SONG_BLOCK | 0x05 | one raw 512-byte block | empty |
| SONG_COMMIT | 0x06 | empty | empty |
| CATALOG_READ | 0x08 | empty | all 8 catalog blocks (4096 bytes) |
| READ_BLOCK | 0x0C | block address u32 LE | raw 512-byte block (read-only) |
| SONG_MULTIBLOCK | 0x09 | count u16 LE, followed by count × 512 raw bytes | empty |

Optional zero-payload diagnostics not implemented by Stemware (EXTCSD_DUMP,
CODEC_DIAG and BATTERY) return a normal protocol ERR response without closing
the USB session, so Rome can continue to catalog inspection. Unknown commands
with payloads are rejected and the transport drains to a quiet boundary before
accepting another command. READ_BLOCK is implemented as a read-only diagnostic;
no arbitrary-write or format command is exposed.

The fast path is CMD25 multi-block eMMC streaming. Rome sends up to 96 blocks
per USB batch in one coalesced bulk write and waits for one response after the
entire batch. The eMMC CMD25 session remains open across USB batches and is
closed at commit. The song extent contains audio blocks followed by optional
VU-level blocks; the catalog entry records only the audio block count while
the allocator advances past both regions.

## Recovery behavior

For a rejected CMD25 block, Stemware follows Marisko's hardware-proven recovery
shape:

1. End the current multi-block session.
2. Read the exact failed eMMC block back.
3. If it matches the bytes sent, treat the rejection as a false negative.
4. Otherwise, start a fresh CMD25 session at that exact block address and retry.
5. Never retry by continuing an uncertain stream offset.
6. Abort the provisional catalog entry if recovery fails.
7. Do not commit a song until every declared audio and level block is accounted
   for and the storage adapter has closed/flushed the write session.

This matters because a data-response rejection does not necessarily mean that
the NAND write failed. Conversely, a matching success indication is not a
substitute for the final eMMC cache flush and catalog commit.

## Portable core added

`firmware/src/marisko_upload.c` implements the upload state machine through a
storage adapter. `firmware/src/marisko_usb.c` implements the 5-byte command/response
framing for PING, DISK_INFO, CATALOG_READ and the song commands, and streams incoming batch data
through one 512-byte buffer rather than allocating a 96-block batch in RAM. It covers CMD24 single blocks, CMD25 multi-block batches,
readback verification, exact-address retries, incomplete-upload rejection,
and abort-on-failure. The host regression test uses a fake eMMC and simulates
both false-negative and genuine write rejection cases.

The protocol server is covered by byte-stream host tests and has a Zephyr
CDC ACM transport adapter in `platform/zephyr/src/marisko_usb_zephyr.c`. The
storage callbacks are connected through `platform/zephyr/src/marisko_emmc.c`
to Marisko's MIT-licensed low-level eMMC driver. The opt-in runtime also
initializes Marisko's codec/I²S player, pauses audio before upload, restores the previous playback state after failed or interrupted uploads, and loads
the newly committed song into the paused player after commit. Upload failures release the audio/storage interlock immediately rather than waiting for USB disconnect. The default
build remains inert; a separate CI preflight compiles the opt-in runtime with
BIN/HEX output disabled. Neither build performs hardware I/O.

## SP1F v3 metadata

`firmware/src/sp1_disk.c` implements the Marisko/Rome SP1F v3 layout through
a block-I/O interface:

- block 0: 512-byte header
- blocks 1–8: 128 catalog entries, 32 bytes each
- block 9 onward: sequential song extents
- catalog `block_count` stores audio blocks only; level blocks follow the
  audio extent, and the allocator advances over both

The allocator validates the existing magic/version, song count, data
start, and device capacity. It does not expose a format operation and refuses
to allocate when the header is absent or invalid. A new song reservation is
held in RAM only: neither the catalog entry nor `next_free_block` is changed
at SONG_BEGIN. Aborting or losing power during transfer therefore leaves no
visible partial song and does not advance the allocator.

Commit flushes the audio/level extent first, advances and flushes the allocator,
then writes and flushes the catalog entry. A reset between the allocator and
catalog writes can leave unused space, but cannot publish an incomplete song
or allow a later upload to overwrite a published song. If catalog publication
fails, the adapter clears the attempted entry before trying to roll back the
allocator. Validation/read failures never clear an existing catalog entry.

The host fake-block-device tests simulate reset both immediately after
reservation and after data blocks have been written but before commit. They
also test an occupied catalog slot appearing between reservation and commit,
ensuring a failed commit does not erase the other entry, and verify metadata
flush-failure cleanup. This is not yet evidence of compatibility with the
user's physical eMMC contents.

## Zephyr hardware adapter status

The Marisko MIT-licensed eMMC implementation is now vendored under
`platform/zephyr/marisko/` and compiled by the SP-1 Zephyr workflow. The
Stemware adapter in `platform/zephyr/src/marisko_emmc.c` maps its streaming
CMD25 begin/write/end calls into the portable disk/upload interfaces.
`platform/zephyr/src/marisko_usb_zephyr.c` supplies the CDC ACM bulk transport;
raw Rome/libusb clients are allowed even if CDC DTR is not asserted.

The driver has two Stemware safety changes:
- The SPIM3 DMA wait is bounded to 5 ms; a timeout returns a failed block so
  the upload recovery path can stop, read back, and retry.
- Legacy direct watchdog reloads are routed through a callback hook. The
  opt-in runtime installs Guardian as that hook: AUDIO, STORAGE, APP and
  CONTROLS must report progress before the bootloader watchdog is fed. Startup
  feeding is capped at 12 seconds and the runtime service deadline is 2 seconds.
- The upload adapter reports each successfully written block to Guardian and
  publishes atomic progress to the Marisko UI. The eMMC driver separately
  reports progress from its bounded busy/ready polling loops, allowing normal
  NAND garbage-collection delays without treating a live storage operation as
  a hung application. Audio playback/loop controls are interlocked during
  uploads, and the I²S feed thread must stop before the codec/eMMC rails are
  powered down.

The default Zephyr build keeps the hardware option disabled. The opt-in
runtime is compile-tested separately and now binds Marisko's driver feed hook
to Guardian: AUDIO, STORAGE, APP and CONTROLS must report progress before watchdog
reloads are allowed. Startup watchdog feeding is time-bounded, and power-off
waits for the I²S feed thread to stop before codec/eMMC power-down. Both CI
builds suppress BIN/HEX output. This is not yet hardware validation; do not
enable the option on the player until the bootloader watchdog, codec/power
sequencing, and a physical read-only eMMC check have been reviewed.

## References and attribution

- Marisko firmware upload handler: https://github.com/jackiscool123123121/marisko/blob/main/app/src/usb.c
- Marisko eMMC driver: https://github.com/jackiscool123123121/marisko/blob/main/app/src/emmc.c
- Rome protocol client: https://github.com/jackiscool123123121/rome/blob/main/rome-core/src/proto.rs
- Rome encode/upload pipeline: https://github.com/jackiscool123123121/rome/blob/main/rome-core/src/lib.rs

Marisko and Rome are MIT-licensed projects. Their repositories remain the
authoritative references for their respective code and licenses. This Stemware
module is a separate implementation based on the documented/observed protocol
and behavior; it is not a copy of their runtime code.
