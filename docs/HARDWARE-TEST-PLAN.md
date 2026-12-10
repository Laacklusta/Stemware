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
- Keep the exact working Marisko firmware image and a tested Solderless recovery procedure available before replacing anything. The documented factory bootloader entry gesture is Track 1 + Track 4 held while connecting USB-C; the archived utility reports factory bootloader VID:PID `2367:1701` (distinct from the running custom firmware's `2FE3:0101`). Do not treat this documented gesture as proof that recovery has been tested on this particular unit.
- Use an application-only update. The image is linked for **0x00020000** and must never be written below that address. Current CI constrains the application region to Marisko's declared **0x00020000–0x000DEFFF** range (exclusive end **0x000DF000**). The candidate deliberately uses Marisko's smaller declared application partition: **0x00020000–0x000DEFFF** (exclusive end **0x000DF000**), even though Wakes exposes a larger slot.
- Preserve the bootloader at **0x00000000–0x0001FFFF**. Leave **0x000DF000–0x000FFFFF** untouched; this conservatively preserves the extra region not included in Marisko's app partition as well as Wakes' final reserved page. Never perform a full-chip erase.
- Keep the device on stable USB power with a well-charged battery. Do not interrupt a write.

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
- The installed bootloader's exact image acceptance and Solderless recovery path are not independently verified; linker/map checks alone do not authorize flashing. Rome's current flasher accepts images up to 0xF0000 from app origin 0x20000 and sends an erase command before writing; Stemware is constrained to the smaller Marisko app partition ending at 0xDF000, but the bootloader's actual erase scope and validation rules remain unknown. See docs/FLASH-UPDATE-AUDIT.md.
- The SP1F v2/v3 metadata discrepancy in public Marisko references remains unresolved even though the audio payload decoder/layout matches.
- Bluetooth A2DP source/headphone support is still outstanding.
- This candidate is experimental and is not a daily-use release until the above tests pass.
