# SP-1 RAM budget and measurement plan

## Current compile-time baseline

The opt-in Zephyr hardware preflight (commit `2808e6a`) reported:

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
