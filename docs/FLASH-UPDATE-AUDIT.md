# SP-1 application update-path audit

## Factory Solderless bootloader protocol

The archived Solderless firmware utility source (`dot-Justin/SP-1-knowledgebase-skill`, snapshot 2026-05-18) independently documents the factory bootloader host protocol:

- Factory bootloader USB identity is reported as VID:PID `2367:1701`; custom running firmware uses a different identity (`2FE3:0101`).
- The bootloader occupies the first 128 KiB (`0x00000–0x1FFFF`).
- Bootloader entry is documented as holding Track 1 + Track 4 while connecting USB-C, then releasing after the Track 1 LED lights.
- Firmware writes start at `0x00020000`; the Solderless utility defines exclusive `FLASH_END=0x000FF000`, page size 4096, first page `0x20`, and last page `0xFE`. Page `0xFF` is reserved.
- The host sends `0x46` (`F`, erase/format app slot), then `0x45` firmware chunks with absolute addresses, followed by two `0x48` (`H`) commit/finalize commands.

The bootloader is documented as write-only: the host cannot read the installed application back. Preserve the exact known-good Marisko BIN separately before any update; if that image is unavailable, rollback is not established. The bootloader reference also describes GPREGRET-based parser-mode selection, so Stemware deliberately keeps its crash journal out of GPREGRET/GPREGRET2 and uses a validated `.noinit` SRAM record instead.

These are host-tool constants and protocol behavior, not an independent dump or disassembly of the bootloader itself.

## Independent protocol cross-check

The public [SP-1 Firmware Guide protocol reference](https://marcabisamra.github.io/sp1-firmware-guide/protocol.html) independently reproduces the Solderless host protocol from the archived source:

- USB CDC framing is COBS + zero delimiter, with a `0x51` magic byte, sequence, opcode, payload length, and CRC-8.
- `R` is a state query, not a bootloader-version query. Its five-byte state payload is raw numeric bytes (for example `[0,0,1,0,0]`), not ASCII characters.
- `F` is described as app-slot erase/format; `E` writes addressed chunks up to 240 bytes; `H` is called twice to commit/finalize.
- The factory bootloader is reported to enter with Track 1 + Track 4 held while connecting USB-C. This is a host/protocol reference, not proof that every board revision or current device has identical behavior.

This cross-check strengthens confidence in the host-side packet format and command sequence. It does **not** expose the bootloader's implementation of `F` or establish its erase range. The guide itself cites Solderless host code as its source of record; it is not a bootloader disassembly.

## What the checked-in Rome flasher does

Reviewed `Laacklusta/rome/src/flash.rs`:

- Firmware write origin: `0x00020000`.
- Tool-side exclusive upper bound: `0x000F0000`.
- Flash page size: 4096 bytes; first page number: `0x20`.
- Firmware data is sent in 240-byte chunks with absolute destination addresses beginning at `0x20000`.
- Before data transfer, the host sends bootloader command `F` (the UI labels this phase “erasing”).
- After data transfer, the host sends `H` twice for commit/finalize.

The host-side source proves the protocol sequence and the addresses it requests. It does **not** prove what the installed bootloader erases in response to `F`, how it validates the image, whether it checks a signature/CRC/vector table, or what happens after interrupted programming.

**Important distinction:** both the archived Solderless utility and ROMe send command `F` with an empty payload. The host does not send a start/end address or page count with that erase request. `FLASH_END` and the page loop constrain the firmware file length and subsequent write addresses; they do not establish the erase extent of command `F`. The bootloader implementation (or a verified hardware trace plus flash readback) is needed to determine whether `F` clears only the Marisko-sized `0x20000–0xDEFFF` region or the larger factory slot through `0xFEFFF`. Until then, the difference between Marisko's `0xDF000` app end and the Solderless `0xFF000` host limit is a hard unresolved erase-scope risk.

## Stemware's conservative link boundary

Marisko's SP-1 board DTS declares the app at `0x00020000` with length `0x000BF000`, exclusive end `0x000DF000`. Stemware's overlay and ELF/map checker enforce this smaller boundary. The app candidate must never load below `0x20000` or reach `0xDF000`; the bootloader range `0x00000–0x1FFFF` is excluded from the application image.

The checked-in `Laacklusta/rome/src/flash.rs` fork sets its own tool-side exclusive bound to `0xF0000`; the archived Solderless utility sets `0xFF000`. Both are larger than Stemware's conservative `0xDF000` linker boundary. The different host-side bounds are an important compatibility detail. Stemware's linker boundary is narrower, but that alone cannot prove the bootloader's erase command respects the Marisko partition end; Solderless describes `F` as erasing the app slot, and the exact physical erase extent has not been independently verified.

## Current automated checks

- ELF load segments remain within `0x20000–0xDF000`.
- Linker map FLASH origin and exclusive end match the conservative partition.
- Vector table symbol is at `0x20000`.
- Initial stack pointer is aligned and inside the nRF52840's 256 KiB SRAM range.
- Reset vector is a Thumb address inside the application partition.
- A manually generated BIN, if ever produced, must match the ELF span and pass the same stack/reset-vector checks.
- eMMC format/mkfs symbols are rejected from the linked image.

## Hard stop before flashing

The source archive documents the expected factory bootloader identity and entry gesture, but the exact installed bootloader binary, command-`F` erase scope, image acceptance rules, and recovery behavior have not been independently verified on this device. The Solderless recovery procedure has not been re-demonstrated against this exact board/bootloader combination. No candidate image is approved, and no flash command should be run until those items are resolved and the user explicitly approves a hardware test.

References: [Rome flasher source](https://github.com/Laacklusta/rome/blob/main/src/flash.rs), [Solderless bootloader protocol/source archive](https://github.com/dot-Justin/SP-1-knowledgebase-skill/blob/main/references/15-bootloader-protocol.md), [Solderless firmware utility source](https://github.com/dot-Justin/SP-1-knowledgebase-skill/blob/main/assets/solderless-2026-05-18/utility/js/firmware.js), [Solderless flash constants](https://github.com/dot-Justin/SP-1-knowledgebase-skill/blob/main/assets/solderless-2026-05-18/utility/js/protocol.js), [Marisko SP-1 board DTS](https://github.com/softmodded/marisko/blob/main/boards/arm/sp1/sp1.dts), [Stemware image-layout checker](../platform/zephyr/tests/check_image_layout.py).
