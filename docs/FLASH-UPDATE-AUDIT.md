# SP-1 application update-path audit

## What the checked-in Rome flasher does

Reviewed `Laacklusta/rome/src/flash.rs`:

- Firmware write origin: `0x00020000`.
- Tool-side exclusive upper bound: `0x000F0000`.
- Flash page size: 4096 bytes; first page number: `0x20`.
- Firmware data is sent in 240-byte chunks with absolute destination addresses beginning at `0x20000`.
- Before data transfer, the host sends bootloader command `F` (the UI labels this phase “erasing”).
- After data transfer, the host sends `H` twice for commit/finalize.

The host-side source proves the protocol sequence and the addresses it requests. It does **not** prove what the installed bootloader erases in response to `F`, how it validates the image, whether it checks a signature/CRC/vector table, or what happens after interrupted programming.

## Stemware's conservative link boundary

Marisko's SP-1 board DTS declares the app at `0x00020000` with length `0x000BF000`, exclusive end `0x000DF000`. Stemware's overlay and ELF/map checker enforce this smaller boundary. The app candidate must never load below `0x20000` or reach `0xDF000`; the bootloader range `0x00000–0x1FFFF` is excluded from the application image.

Rome's tool-side upper bound (`0xF0000`) is 0x11000 bytes beyond Marisko's app-partition end. Stemware's own linker boundary is narrower, but that alone cannot prove that the bootloader's erase command respects the same boundary.

## Current automated checks

- ELF load segments remain within `0x20000–0xDF000`.
- Linker map FLASH origin and exclusive end match the conservative partition.
- Vector table symbol is at `0x20000`.
- Initial stack pointer is aligned and inside the nRF52840's 256 KiB SRAM range.
- Reset vector is a Thumb address inside the application partition.
- A manually generated BIN, if ever produced, must match the ELF span and pass the same stack/reset-vector checks.
- eMMC format/mkfs symbols are rejected from the linked image.

## Hard stop before flashing

The exact installed bootloader binary and its command-`F` erase scope, image acceptance rules, and recovery behavior have not been independently verified. The Solderless recovery procedure has not been demonstrated against this exact board/bootloader combination. No candidate image is approved, and no flash command should be run until those items are resolved and the user explicitly approves a hardware test.

References: [Rome flasher source](https://github.com/Laacklusta/rome/blob/main/src/flash.rs), [Marisko SP-1 board DTS](https://github.com/softmodded/marisko/blob/main/boards/arm/sp1/sp1.dts), [Stemware image-layout checker](../platform/zephyr/tests/check_image_layout.py).
