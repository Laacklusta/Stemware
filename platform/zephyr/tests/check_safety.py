#!/usr/bin/env python3
"""Static guardrails for the compile-only SP-1 Zephyr scaffold."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[3]
CONF = (ROOT / "platform/zephyr/prj.conf").read_text(encoding="utf-8")
ADAPTER = (ROOT / "platform/zephyr/src/sp01_platform.c").read_text(encoding="utf-8")
MAIN = (ROOT / "platform/zephyr/src/main.c").read_text(encoding="utf-8")
BUILD = (ROOT / "platform/zephyr/CMakeLists.txt").read_text(encoding="utf-8")
EMMC_ADAPTER = (ROOT / "platform/zephyr/src/marisko_emmc.c").read_text(encoding="utf-8")
EMMC_UTIL = (ROOT / "platform/zephyr/marisko/util.h").read_text(encoding="utf-8")
USB_ADAPTER = (ROOT / "platform/zephyr/src/marisko_usb_zephyr.c").read_text(encoding="utf-8")

required = [
    "CONFIG_WATCHDOG=n",
    "CONFIG_BUILD_OUTPUT_BIN=n",
    "CONFIG_BUILD_OUTPUT_HEX=n",
    "CONFIG_CONSOLE=n",
]
for setting in required:
    assert setting in CONF, f"missing compile-only safety setting: {setting}"

assert "Stemware SP-1 hardware activation is not implemented" in ADAPTER
assert ".controls_init = hardware_not_ready" in ADAPTER
assert ".audio_init = hardware_not_ready" in ADAPTER
assert ".storage_init = hardware_not_ready" in ADAPTER
assert "sw_app_init(&app, &platform" in MAIN
assert "k_sleep(K_FOREVER)" in MAIN
assert "firmware/src/app.c" in BUILD
assert "guardian/src/guardian.c" in BUILD
assert "marisko/emmc.c" in BUILD
assert "marisko/disk.c" in BUILD
assert "marisko/codec.c" in BUILD
assert "marisko/audio.c" in BUILD
assert "marisko/leds.c" in BUILD
assert "marisko/pwm.c" in BUILD
assert "src/marisko_emmc.c" in BUILD
assert "src/marisko_usb_zephyr.c" in BUILD
assert "firmware/src/sp1_disk.c" in BUILD
assert "disk_format(" not in EMMC_ADAPTER
assert "sw_marisko_usb_zephyr_init(" not in MAIN
assert "sw_marisko_emmc_init(" not in MAIN
assert "NRF_WDT->RR" not in EMMC_UTIL, "Marisko driver must not bypass Guardian with direct WDT feeds"
assert "sw_marisko_emmc_watchdog_feed();" in EMMC_UTIL
assert "if (!connected ||" not in USB_ADAPTER, "raw Rome/libusb clients may not assert DTR"
assert "SW_USB_UPLOAD_IDLE_TIMEOUT_MS" in USB_ADAPTER, "raw libusb disconnects need a bounded orphan-session timeout"

for forbidden in ("gpio_pin_configure", "i2c_write", "i2s_configure", "wdt_install_timeout"):
    assert forbidden not in ADAPTER, f"unverified hardware access found: {forbidden}"

print("PASS: Marisko upload adapters compile while hardware startup remains fail-closed and no flash image is generated.")
