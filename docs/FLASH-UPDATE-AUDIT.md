# SP-1 application update-path audit

## Factory Solderless bootloader protocol

The archived Solderless firmware utility source (`dot-Justin/SP-1-knowledgebase-skill`, snapshot 2026-05-18) independently documents the factory bootloader host protocol:

- Factory bootloader USB identity is reported as VID:PID `2367:1701`; custom running firmware uses a different identity (`2FE3:0101`).
- The bootloader occupies the first 128 KiB (`0x00000–0x1FFFF`).
- Bootloader entry is documented as holding Track 1 + Track 4 while connecting USB-C, then releasing after the Track 1 LED lights.
- Firmware writes start at `0x00020000`; the Solderless utility defines exclusive `FLASH_END=0x000FF000`, page size 4096, first page `0x20`, and last page `0xFE`. This is 223 pages (913,408 bytes). Page `0xFF` (`0xFF000–0xFFFFF`) is reserved.
- The host sends `0x46` (`F`, described by the source/docs as app-slot erase), then `0x45` firmware chunks with absolute addresses, followed by two `0x48` (`H`) commit/finalize commands.
- The archived source is now directly inspected: `assets/solderless-2026-05-18/utility/js/protocol.js` contains the flash constants, and `firmware.js` sends the empty-payload `F` command before writing addressed chunks.

The bootloader is documented as write-only: the host cannot read the installed application back. Preserve the exact known-good Marisko BIN separately before any update; if that image is unavailable, rollback is not established. The bootloader reference also describes GPREGRET-based parser-mode selection, so Stemware deliberately keeps its crash journal out of GPREGRET/GPREGRET2 and uses a validated `.noinit` SRAM record instead.

These are host-tool constants and protocol behavior, not an independent dump or disassembly of the bootloader itself.

## Independent protocol cross-check

The public [SP-1 Firmware Guide protocol reference](https://marcabisamra.github.io/sp1-firmware-guide/protocol.html) independently reproduces the Solderless host protocol from the archived source:

- USB CDC framing is COBS + zero delimiter, with a `0x51` magic byte, sequence, opcode, payload length, and CRC-8.
- `R` is a state query, not a bootloader-version query. Its five-byte state payload is raw numeric bytes (for example `[0,0,1,0,0]`), not ASCII characters.
- `F` is described as app-slot erase/format; `E` writes addressed chunks up to 240 bytes; `H` is called twice to commit/finalize.
- The guide gives the same app bounds: `0x20000–0xFF000`, pages `0x20–0xFE`, with page `0xFF` reserved.
- The factory bootloader is reported to enter with Track 1 + Track 4 held while connecting USB-C.

The archived Solderless host source and guide now agree on the intended erase target: the complete application slot, `0x20000–0xFEFFF` (exclusive end `0xFF000`), not eMMC and not the first 128 KiB bootloader. The erase request itself is still an empty-payload `F` opcode; neither host source nor guide contains the bootloader's erase implementation. Treat this as a well-supported protocol contract, not a verified bootloader disassembly or a hardware erase trace.

## What the checked-in Rome flasher does

Reviewed `Laacklusta/rome/src/flash.rs`:

- Firmware write origin: `0x00020000`.
- Tool-side exclusive upper bound: `0x000F0000`.
- Flash page size: 4096 bytes; first page number: `0x20`.
- Firmware data is sent in 240-byte chunks with absolute destination addresses beginning at `0x20000`.
- Before data transfer, the host sends bootloader command `F` (the UI labels this phase “erasing”).
- After data transfer, the host sends `H` twice for commit/finalize.

The host-side source proves the protocol sequence and the addresses it requests. It does **not** expose the bootloader's implementation of `F`, image validation rules (signature/CRC/vector table), or behavior after interrupted programming.

**Important distinction:** both the archived Solderless utility and ROMe send command `F` with an empty payload. The host does not send a start/end address or page count with that erase request. The Solderless source labels `F` as app-slot erase, and the guide documents the intended slot as `0x20000–0xFF000`; the exact erase loop remains unverified without bootloader source/disassembly or a hardware trace.

The Wakes/Marisko board DTS declares `slot0_partition` at `0x20000` with size `0xDF000`, which ends at `0xFF000`. Stemware's linker is deliberately narrower: its `FLASH` region ends at absolute `0xDF000` (load size `0xBF000`), leaving the upper 128 KiB of the declared app slot unused by the image. That gap is still inside the intended bootloader erase range. The separate page `0xFF` storage/settings partition begins at `0xFF000` and is outside the documented erase pages `0x20–0xFE`.

## Stemware's conservative link boundary

Marisko's SP-1 board DTS declares the app at `0x00020000` with length `0x000BF000`, exclusive end `0x000DF000`. Stemware's overlay and ELF/map checker enforce this smaller boundary. The app candidate must never load below `0x20000` or reach `0xDF000`; the bootloader range `0x00000–0x1FFFF` is excluded from the application image.

The checked-in `Laacklusta/rome/src/flash.rs` fork sets its own tool-side exclusive bound to `0xF0000`; the archived Solderless utility sets `0xFF000`. Both are larger than Stemware's conservative `0xDF000` linker boundary. The candidate image is only about 79 KiB, far below either limit. The full app-slot erase is expected to clear `0x20000–0xFEFFF`, while the linked image itself remains constrained to `0x20000–0xDEFFF`.

## Current automated checks

- ELF load segments remain within `0x20000–0xDF000`.
- Linker map FLASH origin and exclusive end match the conservative partition.
- Vector table symbol is at `0x20000`.
- Initial stack pointer is aligned and inside the nRF52840's 256 KiB SRAM range.
- Reset vector is a Thumb address inside the application partition.
- A manually generated BIN, if ever produced, must match the ELF span and pass the same stack/reset-vector checks.
- eMMC format/mkfs symbols are rejected from the linked image.

## Hard stop before flashing

The source archive and independent guide now establish the expected factory bootloader identity, entry gesture, and intended application-slot erase range. Still unverified on this exact device are the installed bootloader binary/revision, actual erase implementation, image acceptance/finalization behavior, and recovery after interrupted programming.

The user's earlier description of flashing a Marisko v0.1 release matches a public [Marisko v0.1.0 release](https://github.com/jackiscool123123121/marisko/releases/tag/v0.1.0): its `marisko.bin` is 69,316 bytes, with GitHub's published SHA-256 digest `a00e549ded479a930bb2af409343e480200fed828f1f8273721b192fc2fc034b`. This is a plausible recovery image if that exact v0.1.0 release was flashed. The user has not yet confirmed the tag or the downloaded file, so do not call it an exact rollback until its identity is confirmed. Preserve the original download separately if available. The unrelated `softmodded/marisko` v0.0.1 release is not the likely v0.1.0 image and should not be substituted.

No candidate image is approved, and no flash command should be run until the recovery image is preserved, the bootloader entry is verified on this device, the remaining acceptance/recovery checks are addressed, and the user explicitly approves a hardware test.

References: [Rome flasher source](https://github.com/Laacklusta/rome/blob/main/src/flash.rs), [Solderless bootloader protocol/source archive](https://github.com/dot-Justin/SP-1-knowledgebase-skill/blob/main/references/15-bootloader-protocol.md), [Solderless firmware utility source](https://github.com/dot-Justin/SP-1-knowledgebase-skill/blob/main/assets/solderless-2026-05-18/utility/js/firmware.js), [Solderless flash constants](https://github.com/dot-Justin/SP-1-knowledgebase-skill/blob/main/assets/solderless-2026-05-18/utility/js/protocol.js), [SP-1 Firmware Guide protocol reference](https://marcabisamra.github.io/sp1-firmware-guide/protocol.html), [Wakes SP-1 board DTS](https://github.com/Worldwave/Wakes/blob/main/boards/teenageengineering/stem_player/stem_player.dts), [Stemware image-layout checker](../platform/zephyr/tests/check_image_layout.py).
