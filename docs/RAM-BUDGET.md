# SP-1 RAM budget and measurement plan

## Current compile-time baseline

The latest Marisko-only opt-in Zephyr candidate/preflight (source `8cb8333f7745c185fbd2c4bd49ab4ddaf94bd5d0`, candidate run [#48469577722](https://github.com/Laacklusta/Stemware/actions/runs/48469577722), preflight run [#48469577469](https://github.com/Laacklusta/Stemware/actions/runs/48469577469)) reports:

- RAM region: 256 KiB (262,144 bytes)
- Linker-reported RAM use: 230,660 bytes (87.99%)
- Remaining linker-reported RAM: 31,484 bytes (12.01%)
- Experimental BIN: 79,036 bytes; link span and BIN length match

This is a link-time allocation figure, not a runtime peak measurement. It does not establish stack high-water marks or prove sufficient margin under worst-case USB, audio, and storage concurrency. The baked-level RAM cap is 24 KiB; at 4 bytes per 16 audio blocks and 128 frames/block at 48 kHz, the cached VU timeline covers about 262 seconds (4 min 22 s). Longer songs retain valid on-disk level extents, but the current playback meter clamps to the cached range.

## Largest intentional allocations

| Allocation | Configured size | Purpose |
|---|---:|---|
| CDC RX ring (`s_rx_ring`) | 65,536 B | Absorbs a coalesced USB/Rome batch; a 96-block payload is 49,152 B. Do not shrink before streaming/backpressure is tested. |
| I2S TX memory slab | 48 × 1,024 = 49,152 B | 128-frame stereo 32-bit DMA blocks; about 128 ms queued audio |
| Shared audio cache | 64 × 512 + 24,576 = 57,344 B | 32 KiB eMMC prefetch plus baked-level cache, overlaid with the loop cache |
| UDC endpoint net-buffer pool | 24,576 B | Zephyr USB device-controller buffers |
| USB catalog response | 4,096 B | Static Rome-compatible catalog response |
| Disk transaction scratch | 1,536 B | Two 512-byte header buffers and one catalog block in the disk context |
| Upload/retry scratch | 1,024 B | Incoming and readback blocks; keeps the USB/main stack clear of two 512-byte arrays |
| USB header scratch | 512 B | Serialized startup/commit callback header |
| Main thread stack | 4,096 B | Zephyr main thread |
| Audio feed thread stack | 2,048 B | I2S feed and decode thread |
| UI thread stack | 1,024 B | Controls and LED UI |
| System workqueue stack | 2,048 B | Zephyr system workqueue |
| ISR stack | 2,048 B | Interrupt handling |
| Idle stack | 256 B | Idle thread |

The shared audio cache is a union: prefetch and baked-level arrays overlap the loop-cache view. The disk and upload scratch buffers are context-owned and protected by the existing serialized ownership/lock rules; they are not added to the caller's stack.

## Compiler stack report

The candidate build uses GCC `-fstack-usage` and packages `stack-usage.txt`, the ELF, map, and Zephyr configuration. The latest candidate's largest individual static frames are:

| Function | Frame |
|---|---:|
| `sw_marisko_usb_handle_one` | 552 B |
| `sw_marisko_usb_zephyr_poll` | 280 B |
| `ui_main` | 216 B |
| `z_cbvprintf_impl` | 160 B |
| `z_arm_fault` | 136 B |
| `main` | 128 B |
| `sw_marisko_usb_zephyr_init` | 104 B |
| `disk_begin_song` | 72 B |
| `decode_block` / `fill_block` | 72 B each |

Previously, disk commit and upload retry functions each carried roughly 1 KiB of local buffers, and several live disk/USB paths carried 512-byte headers. These were moved into serialized context/static scratch buffers. The latest report no longer lists those functions among the largest frames. This reduces individual frames, but the table is not a nested call-chain calculation or a runtime high-water measurement.

## Runtime validation still required

On a sacrificial/bench device, with diagnostics routed through a deliberate non-production interface:

1. Enable Zephyr thread stack initialization and stack information.
2. Capture stack high-water marks for main, UI, audio feed, USB/UDC, workqueue, idle, and ISR contexts.
3. Exercise cold boot, long playback, loop-cache preload, fader/button activity, USB catalog reads, large uploads, upload abort/retry, and headphone/speaker switching.
4. Record minimum unused stack bytes per thread and check for stack canary/overflow events.
5. Repeat with worst-case interrupt and concurrent USB/audio activity.
6. Only reduce stack sizes or audio queues after measured headroom and no-underrun tests support the change.

No buffer or stack has been reduced merely to make the RAM percentage look better. In particular, shrinking the 48-block I2S queue could reduce its roughly 128 ms playback runway and reintroduce underruns.

## Release gate

A 31,484-byte link-time remainder is not automatically unsafe, but it is not enough evidence to approve a release. Require the linker section report, compiler frame report, runtime stack high-water measurements, and physical audio/USB concurrency tests before deciding whether RAM changes are needed.
