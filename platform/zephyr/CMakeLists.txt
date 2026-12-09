cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(stemware_sp1_zephyr_scaffold C)

# Compile Marisko's hardware runtime and Stemware's portable policy/core.
# main.c selects the inert scaffold by default; a separate Kconfig preflight
# compiles the real runtime without producing a flashable image.
target_sources(app PRIVATE
  src/main.c
  src/marisko_main_reference.c
  src/sp01_platform.c
  src/marisko_emmc.c
  src/marisko_usb_zephyr.c
  marisko/emmc.c
  marisko/disk.c
  marisko/audio.c
  marisko/codec.c
  marisko/leds.c
  marisko/pwm.c
  marisko/saadc.c
  marisko/battery.c
  ../../firmware/src/app.c
  ../../firmware/src/player.c
  ../../firmware/src/audio.c
  ../../firmware/src/bluetooth.c
  ../../firmware/src/transfer.c
  ../../firmware/src/marisko_upload.c
  ../../firmware/src/marisko_usb.c
  ../../firmware/src/sp1_disk.c
  ../../guardian/src/guardian.c
)

target_include_directories(app PRIVATE
  ../../firmware/include
  ../../guardian/include
  ../sp01/include
  src
  marisko
)
