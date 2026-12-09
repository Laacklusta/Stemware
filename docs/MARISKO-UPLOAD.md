# Marisko-compatible SP-1 song upload path

Stemware's upload path is being implemented against the observed Marisko/Rome
wire protocol. This is an independent, portable C state machine; it does not
reuse Marisko's firmware runtime or assume its Zephyr task layout.

## Wire contract

The running firmware uses a 5-byte response/command envelope:

- byte 0: command (request) or status (response)
- bytes 1..4: unsigned payload length, little-endian
- response status 0 = OK; 0xFF = error

Song commands retained for Rome compatibility:

| Command | ID | Payload |
|---|---:|---|
| SONG_BEGIN | 0x04 | name[24], audio_blocks u32 LE, level_blocks u32 LE |
| SONG_BLOCK | 0x05 | one raw 512-byte block |
| SONG_COMMIT | 0x06 | empty |
| SONG_MULTIBLOCK | 0x09 | count u16 LE, followed by count × 512 raw bytes |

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
framing for PING and the four song commands, and streams incoming batch data
through one 512-byte buffer rather than allocating a 96-block batch in RAM. It covers CMD24 single blocks, CMD25 multi-block batches,
readback verification, exact-address retries, incomplete-upload rejection,
and abort-on-failure. The host regression test uses a fake eMMC and simulates
both false-negative and genuine write rejection cases.

The protocol server is transport-agnostic and covered by a byte-stream host test,
but it is not yet connected to the Zephyr USB CDC driver or a physical SP-1 eMMC
driver. The current Zephyr hardware backend remains fail-closed. No disk format, partition, EXT_CSD setting, or flash
operation is performed by these host tests.

## References and attribution

- Marisko firmware upload handler: https://github.com/jackiscool123123121/marisko/blob/main/app/src/usb.c
- Marisko eMMC driver: https://github.com/jackiscool123123121/marisko/blob/main/app/src/emmc.c
- Rome protocol client: https://github.com/jackiscool123123121/rome/blob/main/rome-core/src/proto.rs
- Rome encode/upload pipeline: https://github.com/jackiscool123123121/rome/blob/main/rome-core/src/lib.rs

Marisko and Rome are MIT-licensed projects. Their repositories remain the
authoritative references for their respective code and licenses. This Stemware
module is a separate implementation based on the documented/observed protocol
and behavior; it is not a copy of their runtime code.
