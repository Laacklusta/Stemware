#!/usr/bin/env python3
"""Static guardrails for default-safe and opt-in SP-1 Zephyr builds."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
CONF = (ROOT / "platform/zephyr/prj.conf").read_text(encoding="utf-8")
ADAPTER = (ROOT / "platform/zephyr/src/sp01_platform.c").read_text(encoding="utf-8")
MAIN = (ROOT / "platform/zephyr/src/main.c").read_text(encoding="utf-8")
BUILD = (ROOT / "platform/zephyr/CMakeLists.txt").read_text(encoding="utf-8")
CRASH = (ROOT / "firmware/src/crash_journal.c").read_text(encoding="utf-8")
CRASH_HEADER = (ROOT / "firmware/include/stemware/crash_journal.h").read_text(encoding="utf-8")
KCONFIG = (ROOT / "platform/zephyr/Kconfig").read_text(encoding="utf-8")
PREFLIGHT = (ROOT / "platform/zephyr/prj_hardware_preflight.conf").read_text(encoding="utf-8")
PARTITION_OVERLAY = (ROOT / "platform/zephyr/sp1-marisko-safe-partition.overlay").read_text(encoding="utf-8")
MARISKO_MAIN = (ROOT / "platform/zephyr/marisko/main.c").read_text(encoding="utf-8")
EMMC_ADAPTER = (ROOT / "platform/zephyr/src/marisko_emmc.c").read_text(encoding="utf-8")
EMMC_UTIL = (ROOT / "platform/zephyr/marisko/util.h").read_text(encoding="utf-8")
USB_ADAPTER = (ROOT / "platform/zephyr/src/marisko_usb_zephyr.c").read_text(encoding="utf-8")
USB_CORE = (ROOT / "firmware/src/marisko_usb.c").read_text(encoding="utf-8")
AUDIO = (ROOT / "platform/zephyr/marisko/audio.c").read_text(encoding="utf-8")
DISK_C = (ROOT / "platform/zephyr/marisko/disk.c").read_text(encoding="utf-8")
DISK_H = (ROOT / "platform/zephyr/marisko/disk.h").read_text(encoding="utf-8")

required = [
    'CONFIG_KERNEL_BIN_NAME="stemware"',
    "CONFIG_USE_DT_CODE_PARTITION=y",
    "CONFIG_FLASH_LOAD_OFFSET=0x20000",
    "CONFIG_WATCHDOG=n",
    "CONFIG_BUILD_OUTPUT_BIN=n",
    "CONFIG_BUILD_OUTPUT_HEX=n",
    "CONFIG_CONSOLE=n",
]
for setting in required:
    assert setting in CONF, f"missing compile-only safety setting: {setting}"

assert 'source "Kconfig.zephyr"' in KCONFIG
assert "default n" in KCONFIG
assert "CONFIG_STEMWARE_ENABLE_SP1_HARDWARE=y" not in CONF
assert "CONFIG_STEMWARE_ENABLE_SP1_HARDWARE=y" in PREFLIGHT
assert "CONFIG_BUILD_OUTPUT_BIN=n" in PREFLIGHT
assert "CONFIG_BUILD_OUTPUT_HEX=n" in PREFLIGHT
assert "&slot0_partition" in PARTITION_OVERLAY
assert "0x00020000 0x000BF000" in PARTITION_OVERLAY
assert "0xDF000" in PARTITION_OVERLAY
assert "#include \"../marisko/main.c\"" in MAIN
assert "sw_app_init(&app, &platform" in MAIN
assert ".controls_init = hardware_not_ready" in ADAPTER
assert ".audio_init = hardware_not_ready" in ADAPTER
assert ".storage_init = hardware_not_ready" in ADAPTER
assert "sw_app_init(&app, &platform" in MAIN
assert "k_sleep(K_FOREVER)" in MAIN
assert "guardian_start()" in MARISKO_MAIN
assert "SW_GUARDIAN_CONTROLS" in MARISKO_MAIN
assert "2000u, k_uptime_get_32()" in MARISKO_MAIN
assert "k_uptime_get() + 12000" in MARISKO_MAIN
assert "guardian_report_service(SW_GUARDIAN_CONTROLS)" in MARISKO_MAIN
assert "audio_shutdown(1000u)" in MARISKO_MAIN
assert "audio_shutdown(1000u)" in MARISKO_MAIN
assert "SW_GUARDIAN_AUDIO | SW_GUARDIAN_STORAGE | SW_GUARDIAN_APP" in MARISKO_MAIN
assert "guardian_report_service" in MARISKO_MAIN
assert "k_spin_lock(&s_guardian_lock)" in MARISKO_MAIN
assert "for (int ch = 0; ch < 8; ++ch)" in MARISKO_MAIN
assert "audio_set_heartbeat_hook(guardian_audio_heartbeat)" in MARISKO_MAIN
assert "guardian_storage_heartbeat" in MARISKO_MAIN
assert "sw_marisko_usb_zephyr_set_storage_heartbeat_hook(guardian_storage_heartbeat)" in MARISKO_MAIN
assert "sw_marisko_usb_zephyr_set_read_only(true)" in MARISKO_MAIN
assert "sw_marisko_usb_server_set_read_only" in USB_CORE
assert "if (s->read_only) return send_error(s);" in USB_CORE
assert "if (s->read_only)" in USB_CORE
assert "storage_progress" in USB_ADAPTER
assert "audio_set_storage_busy(true)" in USB_ADAPTER
assert "audio_set_storage_busy(active)" in USB_ADAPTER
assert ".upload_finished = cdc_upload_finished" in USB_ADAPTER
assert "audio_set_storage_busy(false)" in USB_ADAPTER
assert "finish_audio(s, false);" in USB_CORE
assert "finish_audio(s, true);" in USB_CORE
assert "if (!sw_marisko_upload_commit(&s->upload)) {\n            finish_audio(s, false);" in USB_CORE
assert "atomic_get(&s_upload_active)" in USB_ADAPTER
assert "atomic_get(&s_storage_busy)" in AUDIO
assert "bool audio_shutdown(uint32_t timeout_ms)" in AUDIO
assert "sw_marisko_emmc_set_watchdog_feed_hook(guardian_watchdog_service)" in MARISKO_MAIN
assert "firmware/src/app.c" in BUILD
assert "firmware/src/ima_adpcm.c" in BUILD
assert "firmware/src/crash_journal.c" in BUILD
assert "sw_crash_journal_boot" in CRASH
assert "sw_crash_journal_record_fault" in CRASH
assert "SW_CRASH_JOURNAL_SAFE_THRESHOLD" in CRASH_HEADER
assert "crash_journal_startup(reset_reason)" in MARISKO_MAIN
assert "crash_journal_store_fault" in MARISKO_MAIN
assert "crash_journal_store_fault((uint8_t)(s_guardian_fault_code & 0x0Fu))" in MARISKO_MAIN
assert "s_crash_clear_deadline_ms = k_uptime_get() + 30000" in MARISKO_MAIN
assert "__noinit volatile sw_crash_journal_retained_t" in MARISKO_MAIN
assert "SW_CRASH_RETAINED_MAGIC" in MARISKO_MAIN
assert "NRF_POWER->GPREGRET" not in MARISKO_MAIN
assert "NRF_POWER->GPREGRET2" not in MARISKO_MAIN
assert "audio_set_safe_mode(s_safe_mode)" in MARISKO_MAIN
assert MARISKO_MAIN.index("crash_journal_startup(reset_reason)") < MARISKO_MAIN.index("usb_cdc_init()")
assert MARISKO_MAIN.index("sw_marisko_usb_zephyr_set_read_only(true)") < MARISKO_MAIN.index("if (!usb_cdc_init())")
assert "audio_set_safe_mode" in AUDIO
assert "s_safe_mode" in AUDIO
assert "sw_ima_adpcm_unpack_nibble" in AUDIO
assert "firmware/src/crash_journal.c" in BUILD
assert "SW_CRASH_JOURNAL_PENDING_MARKER" in CRASH_HEADER
assert "SW_CRASH_JOURNAL_SAFE_THRESHOLD" in CRASH_HEADER
assert "sw_crash_journal_boot" in CRASH
assert "sw_crash_journal_record_fault" in CRASH
assert "guardian/src/guardian.c" in BUILD
assert "marisko/emmc.c" in BUILD
assert "marisko/disk.c" in BUILD
assert "marisko/codec.c" in BUILD
assert "marisko/audio.c" in BUILD
# I2S recovery must fail closed: never restart an empty queue or claim
# initialization succeeded when the feed thread failed to start.
AUDIO_SRC = (ROOT / "platform/zephyr/marisko/audio.c").read_text(encoding="utf-8")
assert "static bool audio_reprime(void)" in AUDIO_SRC
assert "if (primed < 2)" in AUDIO_SRC
assert "if (s_shutdown_requested || primed < 2)" in AUDIO_SRC, "initial I2S start must have a safe queue depth"
assert "if (i2s_trigger(s_i2s, I2S_DIR_TX, I2S_TRIGGER_START) != 0)" in AUDIO_SRC
assert "if (!audio_reprime())" in AUDIO_SRC
assert "codec_note_audio(s_running ? 0 : -1, 4);" in AUDIO_SRC
assert "return s_running;" in AUDIO_SRC

assert "marisko/leds.c" in BUILD
assert "marisko/pwm.c" in BUILD
assert "marisko/saadc.c" in BUILD
assert "marisko/battery.c" in BUILD
assert "src/marisko_main_reference.c" in BUILD
assert "if(NOT CONFIG_STEMWARE_ENABLE_SP1_HARDWARE)" in BUILD
assert "src/marisko_emmc.c" in BUILD
assert "src/marisko_usb_zephyr.c" in BUILD
assert "firmware/src/sp1_disk.c" in BUILD
assert "disk_format(" not in EMMC_ADAPTER
assert "disk_format(" not in DISK_C
assert "disk_format(" not in DISK_H
assert "sw_marisko_usb_zephyr_init(" not in MAIN
assert "sw_marisko_emmc_init(" not in MAIN
assert "NRF_WDT->RR" not in EMMC_UTIL, "Marisko driver must not bypass Guardian with direct WDT feeds"
assert "sw_marisko_emmc_watchdog_feed();" in EMMC_UTIL
assert "if (!connected ||" not in USB_ADAPTER, "raw Rome/libusb clients may not assert DTR"
assert "SW_USB_UPLOAD_IDLE_TIMEOUT_MS" in USB_ADAPTER, "raw libusb disconnects need a bounded orphan-session timeout"
assert "static atomic_t s_rx_overflow;" in USB_ADAPTER
assert "atomic_set(&s_rx_overflow, 1);" in USB_ADAPTER
assert "if (atomic_get(&s_rx_overflow) != 0) return false;" in USB_ADAPTER
assert "sw_marisko_usb_disconnect(&s_server);" in USB_ADAPTER
assert "atomic_set(&s_rx_overflow, 0);" in USB_ADAPTER

# Keep the native eMMC CMD25 data framing aligned with Wakes' hardware-verified
# sequence: Nwr idle byte, start token, payload/CRC, explicit end bit, CMD12.
EMMC_SRC = (ROOT / "platform/zephyr/marisko/emmc.c").read_text(encoding="utf-8")
assert "s_spim_tx[0]   = 0xFFu;" in EMMC_SRC
assert "s_spim_tx[1]   = 0xFEu;" in EMMC_SRC
assert "fast_clock_pulse();" in EMMC_SRC
assert "static bool cmd12_stop(bool after_write)" in EMMC_SRC
assert "send_command(12, 0x00000000u, resp, 48, after_write);" in EMMC_SRC
assert "bool stopped = cmd12_stop(true);" in EMMC_SRC
assert "num_blocks == 0u" in EMMC_SRC, "CMD25 must reject an empty session"
assert "g_mb_expected = num_blocks;" in EMMC_SRC, "CMD25 must retain its reserved block limit"
assert "if (g_mb_count >= g_mb_expected)" in EMMC_SRC, "CMD25 must reject writes beyond the reserved range"
assert "g_mb_fail = 4u" in EMMC_SRC, "CMD25 overrun must be reported distinctly"
assert "if (g_mb_count != g_mb_expected && g_mb_fail == 0u) g_mb_fail = 5u;" in EMMC_SRC, "short CMD25 sessions must be diagnosable without breaking readback recovery"
assert "return stopped && done;" in EMMC_SRC, "CMD25 close reports safe stop independently of upload completeness"
# The live Marisko disk adapter must use the same tested v3 audio+level
# extent validator as the portable host core.
DISK_ADAPTER = (ROOT / "platform/zephyr/marisko/disk.c").read_text(encoding="utf-8")
assert '#include "stemware/sp1_disk.h"' in DISK_ADAPTER
assert "sw_sp1_disk_v3_extent_valid(entry->block_start" in DISK_ADAPTER
assert "static union {" in DISK_ADAPTER and "disk_header_t header;" in DISK_ADAPTER and "uint8_t catalog[512];" in DISK_ADAPTER
assert "disk_header_t hdr;" not in DISK_ADAPTER, "live catalog reads must not allocate a 512-byte header on the main stack"
EMMC_ADAPTER = (ROOT / "platform/zephyr/src/marisko_emmc.c").read_text(encoding="utf-8")
USB_ADAPTER = (ROOT / "platform/zephyr/src/marisko_usb_zephyr.c").read_text(encoding="utf-8")
assert "sw_sp1_disk_header_t h;" not in EMMC_ADAPTER
assert "sw_sp1_disk_header_t header;" not in USB_ADAPTER
assert "static sw_sp1_disk_header_t s_callback_header;" in USB_ADAPTER
assert "sw_sp1_disk_header_t disk_header;" not in USB_ADAPTER
assert "level_blocks != sw_sp1_disk_v3_level_blocks(audio_blocks)" in (ROOT / "firmware/src/sp1_disk.c").read_text(encoding="utf-8"), "v3 upload must reserve the exact baked-level tail"
AUDIO_SOURCE = (ROOT / "platform/zephyr/marisko/audio.c").read_text(encoding="utf-8")
assert "#define LVL_DECIM     16u" in AUDIO_SOURCE
assert "#define LVL_STEMS     4u" in AUDIO_SOURCE
DISK_CORE = (ROOT / "firmware/src/sp1_disk.c").read_text(encoding="utf-8")
DISK_HEADER = (ROOT / "firmware/include/stemware/sp1_disk.h").read_text(encoding="utf-8")
assert "sw_sp1_disk_header_t header_scratch[2];" in DISK_HEADER
assert "uint8_t catalog_scratch[512];" in DISK_HEADER
assert "uint8_t catalog[512]" not in DISK_CORE, "catalog block buffers must not consume the caller stack"
assert "sw_sp1_disk_header_t old_header;" not in DISK_CORE, "commit headers must not consume the caller stack"
UPLOAD_HEADER = (ROOT / "firmware/include/stemware/marisko_upload.h").read_text(encoding="utf-8")
UPLOAD_CORE = (ROOT / "firmware/src/marisko_upload.c").read_text(encoding="utf-8")
assert "uint8_t block_scratch[SW_MARISKO_BLOCK_SIZE];" in UPLOAD_HEADER
assert "uint8_t verify_scratch[SW_MARISKO_BLOCK_SIZE];" in UPLOAD_HEADER
assert "uint8_t block[SW_MARISKO_BLOCK_SIZE];" not in UPLOAD_CORE
assert "uint8_t verify[SW_MARISKO_BLOCK_SIZE];" not in UPLOAD_CORE
assert "#define EMMC_WRITE_BUSY_TIMEOUT_US 5000000u" in EMMC_SRC
assert EMMC_SRC.count("k_cyc_to_us_floor32(k_cycle_get_32() - busy_start) < EMMC_WRITE_BUSY_TIMEOUT_US") == 1
assert "k_cyc_to_us_floor32(k_cycle_get_32() - stop_busy_start) < EMMC_WRITE_BUSY_TIMEOUT_US" in EMMC_SRC
assert "cmd12_stop(false);" in EMMC_SRC
assert "write_byte_dat0(0xFDu)" not in EMMC_SRC
assert """NRF_P0->OUTCLR = CLK_MASK;
		fast_clk_delay();
		if ((NRF_P0->IN >> PIN_DAT0) & 1u) done = true;""" in EMMC_SRC, "CMD12 R1b DAT0 must be sampled after the falling edge"
assert """NRF_P0->OUTCLR = CLK_MASK;
		fast_clk_delay();
		/* Native eMMC updates DAT0 after the falling edge; sample only
		 * after that edge, matching Wakes' hardware-verified busy timing. */
		uint32_t low = !((NRF_P0->IN >> PIN_DAT0) & 1u);""" in EMMC_SRC, "CMD25 block busy must be sampled after the falling edge"

for forbidden in ("gpio_pin_configure", "i2c_write", "i2s_configure", "wdt_install_timeout"):
    assert forbidden not in ADAPTER, f"unverified hardware access found: {forbidden}"


print("PASS: default target remains fail-closed; opt-in hardware runtime has a no-flash preflight configuration.")
