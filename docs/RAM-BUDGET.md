# SP-1 RAM budget and measurement plan

## Current compile-time baseline

The latest opt-in Zephyr hardware preflight, including compile-checking the portable stock-TE USB protocol (commit `8d4614b`, run [#48456006035](https://github.com/Laacklusta/Stemware/actions/runs/48456006035)), reported:

- RAM region: 256 KiB (262,144 bytes)
- Linker-reported RAM use: 227,588 bytes (86.82%)
- Remaining linker-reported RAM: 34,556 bytes (13.18%)

This is a link-time allocation figure, not a runtime peak measurement. It does not establish stack high-water marks or prove sufficient margin under worst-case USB, audio, and storage concurrency.

## Largest intentional allocations

| Allocation | Configured size | Purpose |
|---|---:|---|
| I2S TX memory slab | 48 × 1,024 = 49,152 B | 128-frame stereo 32-bit DMA blocks; about 128 ms queued audio |
| Shared audio cache | 64 × 512 + 24,576 = 57,344 B | 32 KiB eMMC prefetch plus baked-level cache, or a 48 KiB loop cache; union overlays the alternatives |
| Main thread stack | 4,096 B | Zephyr main thread |
| Audio feed thread stack | 2,048 B | I2S feed and decode thread |
| UI thread stack | 1,024 B | Controls and LED UI |
| USB device thread stack | 2,048 B | CDC ACM/USB stack configuration |
| System workqueue stack | 2,048 B | Zephyr system workqueue |
| ISR stack | 2,048 B | Interrupt handling |
| Idle stack | 256 B | Idle thread |

The two largest audio allocations account for about 104 KiB of statically reserved memory. The shared cache is a union: the prefetch and baked-level arrays overlap the loop-cache view and are not all independently added on top of one another.

These configured sizes explain major contributors, but the exact RAM map must be read from the generated linker map and section-size report. Additional driver pools, kernel objects, USB buffers, globals, and alignment contribute to the total.

## Diagnostic CI

The Zephyr preflight now compiles the opt-in hardware runtime with GCC `-fstack-usage`, captures:

- `stemware.map`
- ELF section sizes
- per-function compiler stack estimates (`.su` files)
- a sorted top-frame summary

The report is uploaded as the `stemware-ram-preflight` GitHub Actions artifact. These compiler estimates are useful for identifying large individual frames, but are not a substitute for runtime stack-watermark measurements.

## Latest measured linker-map inventory

The diagnostic workflow completed on commit `8d4614b26a103eaa8d994697d8a861340e09a07b` (Zephyr run [#48456006035](https://github.com/Laacklusta/Stemware/actions/runs/48456006035)). It compile-checks the portable TE USB protocol and mandatory target-validation API in addition to the existing Marisko runtime. Both default and opt-in hardware builds passed; image-layout/no-format checks passed; the RAM report uploaded; and neither build produced BIN/HEX. The `stemware-ram-preflight` artifact was downloaded and inspected.

The hardware-runtime map reports `_image_ram_size = 0x37904` = **227,588 bytes**, leaving **34,556 bytes** (13.18%) of the 256 KiB RAM region. The map shows these additional large allocations that were not called out in the earlier summary:

| Allocation | Measured size | Notes |
|---|---:|---|
| CDC RX ring (`s_rx_ring`) | 65,536 B | Deliberately large receive buffer; sized to absorb a large coalesced USB/Rome batch. A 96-block payload alone is 49,152 B. Do not shrink until streaming/backpressure is tested at maximum batch size. |
| I2S TX slab | 49,152 B | 48 × 1,024-byte DMA blocks. |
| UDC endpoint net-buffer pool | 24,576 B | Zephyr USB device-controller buffers. |
| Shared audio cache union (`s_audio_buf`) | 57,344 B | 64 × 512-byte prefetch plus 24,576-byte baked-level cache, overlaid with the loop cache. |
| USB catalog response | 4,096 B | Static response buffer in the Rome USB server. |

The first four large pools total 196,608 bytes before thread stacks, other globals, Zephyr objects, and alignment. They explain why the nominal 256 KiB RAM budget is tight even though the application code itself is small.

The GCC `-fstack-usage` report's largest individual static frames are `disk_commit_song` (1,088 B), `sw_marisko_upload_multiblock_stream` (1,072 B), `sw_marisko_usb_zephyr_init` (616 B), `disk_begin_song` (584 B), `sw_marisko_emmc_init` (568 B), and `sw_marisko_usb_handle_one` (552 B). These are per-function frame estimates, **not** the maximum nested call-chain depth and not runtime high-water marks.

The same compiler report also lists host-oriented stock-TE functions that are not part of the live Zephyr call graph: `sw_te_encode_song` has an 8,320-byte static frame, and the portable TE upload core reports frames around 1,048/568 bytes. The linker map shows their function sections at address zero (discarded); they are compiled in preflight for portability/syntax checks but not retained in the runtime ELF. **Do not call the TE encoder on the MCU as-is**—its 8 KiB sector scratch frame would be inappropriate for the current thread-stack budget. The album packer uses it on the desktop, where that frame is safe.

Most promising future optimization is not trimming audio buffers blindly: it is redesigning USB receive to use a smaller bounded ring with incremental reads/backpressure while preserving the full 96-block Rome batch and overflow-abort guarantees. That change must be proven with host stream tests and hardware throughput/underrun tests before reducing the 64 KiB ring.

## Runtime validation still required

On a sacrificial/bench device, with diagnostics routed through a deliberate non-production interface:

1. Enable Zephyr thread stack initialization and stack information.
2. Capture stack high-water marks for main, UI, audio feed, USB/UDC, workqueue, idle, and ISR contexts.
3. Exercise cold boot, long playback, loop-cache preload, fader/button activity, USB catalog reads, large uploads, upload abort/retry, and headphone/speaker switching.
4. Record minimum unused stack bytes per thread and check for stack canary/overflow events.
5. Repeat with worst-case interrupt and concurrent USB/audio activity.
6. Only reduce stack sizes or audio queues after measured headroom and no-underrun tests support the change.

No buffer or stack has been reduced merely to make the RAM percentage look better. In particular, shrinking the 48-block I2S queue could reduce its current roughly 128 ms playback runway and reintroduce underruns.

## Release gate

A 34,556-byte link-time remainder is not automatically unsafe, but it is not enough evidence to approve a release. Require the linker section report, compiler frame report, and runtime stack high-water measurements before deciding whether RAM changes are needed.
