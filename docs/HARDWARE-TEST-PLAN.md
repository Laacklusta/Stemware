# Experimental SP-1 hardware test plan

**This is a checklist for a future experimental candidate, not approval to flash.** The Zephyr runtime has passed compile/link and ELF-layout checks, but it has not been tested on a physical SP-1.

## Before flashing

With the currently working Marisko firmware still installed, perform a read-only inspection from Windows:

```powershell
rome info --port COM7
```

Replace `COM7` if Device Manager shows a different port. This command reads the disk header and song catalog; do not run `rome format`, `rome probe`, `rome stress`, or `rome flash` as part of this check. Save the complete output.

- Confirm the current Marisko installation can read the eMMC and report a valid **SP1F version 3** disk header. If it reports unformatted, version 1, or any read error, stop. Stemware intentionally has no disk-format API.
- Back up the song library and settings with the currently working Marisko/Rome tools. Verify that the backup can be read.
- Preserve the **exact Marisko BIN that is currently installed**, not merely a similarly named public release. The user identified the public [Marisko v0.8.0 release](https://github.com/jackiscool123123121/marisko/releases/tag/v0.8.0) as the correct rollback BIN. Its `marisko.bin` is 73,020 bytes and its published SHA-256 is `e4067cfa5037d1ca467137ae12e643065ceaff8cfe3994e0e71d8b6bc324e672`. Verify the local file with `Get-FileHash -Algorithm SHA256` before relying on it as rollback. The bootloader protocol has no documented flash-read command, so this preserved release download is the recovery source.
- Verify the factory bootloader entry gesture (Track 1 + Track 4 held while connecting USB-C) and confirm its reported VID:PID `2367:1701` before any update. The running custom firmware reports `2FE3:0101`. A documented gesture is not proof that the installed bootloader can recover this particular unit.
- **Completed read-only check on 2026-12-09:** the user's device entered the factory bootloader and enumerated as COM4 (`VID:PID 2367:1701`). A single `R` (`0x52`) request at 115200 baud returned a CRC-valid `0x53` response with state payload `[0,0,1,0,0]` (`00100`). No erase, write, finalize, mode-change, or reboot command was sent. This confirms the status-query handshake only; it does not validate erase/write/finalize or recovery behavior.
- The candidate is linked at **0x00020000** and its BIN is about 79 KiB. The conservative Zephyr linker region ends at **0x000DF000**; the actual current image is much smaller. No application image may be written below `0x20000`.
- Archived Solderless host source documents its empty-payload `F` command as erasing the full application slot **0x00020000–0x000FEFFF** (exclusive end **0x000FF000**), pages `0x20–0xFE`. Page `0xFF` beginning at `0x000FF000` is reserved, and the factory bootloader at `0x00000000–0x0001FFFF` is outside the documented slot. This is the documented host-side intent, not a verified disassembly/trace of the installed bootloader's erase implementation.
- Consequently, assume the full application slot will be erased, not just the bytes occupied by the candidate. Never perform a full-chip erase. Do not flash until the exact recovery image is preserved, the installed bootloader entry/recovery path is demonstrated, and the user explicitly approves a test.

## Crash recovery behavior under development

Stemware records a compact crash/watchdog breadcrumb in Zephyr's `.noinit` SRAM section. It deliberately avoids GPREGRET because the factory bootloader uses that register for its parser-mode selection. Three consecutive fatal/watchdog/lockup events cause a safe-mode boot that allows USB header/catalog/block reads but rejects all song upload/commit writes, while blocking playback and song navigation. The breadcrumb is cleared only after 30 seconds of main-loop progress. This RAM record is reset-retained only if the bootloader leaves SRAM intact; it is not cold-power persistent. No unverified internal flash or eMMC area is used for crash logging. Verify retention across watchdog reset, software reset, SYSTEMOFF wake and full power removal on a sacrificial/bench setup before relying on it.

## First boot (no song upload yet)

1. Confirm that the device returns from the bootloader into Stemware and does not enter a reset loop.
2. Check LEDs, faders, buttons, battery reporting and the power gesture.
3. Confirm USB CDC enumeration (SP-1 USB VID:PID 2FE3:0101) and that the Windows host can open the COM port.
4. Use read-only disk-info and catalog requests. Confirm the existing library is still present.
5. Test wired speaker and headphone output with an existing song. Bluetooth headphone output is not implemented in this candidate.

## Upload test

1. Upload one small test song first. Keep playback paused during the transfer.
2. Confirm the upload completes, the new catalog entry appears, and the song plays.
3. Only then test a larger song. Watch the per-batch progress and verify the original songs remain available.
4. The upload path has host tests for both “ACK failed but data persisted” and “write rejected” recovery at block 57,888. Physical behavior still needs confirmation.
5. If an upload fails, stop and preserve the log. Do not format the eMMC or retry repeatedly on a device that is reporting storage errors.

## Recovery and fault testing

- Do not deliberately inject watchdog faults until ordinary boot, playback and upload have been stable.
- Perform fault-injection tests only when the Marisko recovery path has been verified and the song library is backed up.
- If the device fails to boot, use the verified bootloader/Solderless recovery route to restore the known-good Marisko application. Do not erase the bootloader or factory module data.

## Known limitations

- No physical SP-1 validation has been completed.
- The Solderless host source and independent protocol guide document the intended application-slot erase range (0x20000–0xFF000, pages 0x20–0xFE). The exact installed bootloader implementation, image acceptance/finalization rules, and interrupted-update recovery remain unverified. The candidate's narrower linker boundary does not narrow the bootloader's erase operation. See docs/FLASH-UPDATE-AUDIT.md.
- The SP1F v2/v3 metadata discrepancy in public Marisko references remains unresolved even though the audio payload decoder/layout matches.
- Bluetooth A2DP source/headphone support is still outstanding.
- This candidate is experimental and is not a daily-use release until the above tests pass.
