cmake_minimum_required(VERSION 3.20.0)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(stemware_sp1_zephyr_scaffold C)

# Compile Marisko's hardware runtime and Stemware's portable policy/core.
# main.c selects the inert scaffold by default; a separate Kconfig preflight
# compiles the real runtime without producing a flashable image.
target_sources(app PRIVATE
  src/main.c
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
  ../../firmware/src/ima_adpcm.c
  ../../firmware/src/crash_journal.c
  ../../firmware/src/bluetooth.c
  ../../firmware/src/transfer.c
  ../../firmware/src/te_album.c
  ../../firmware/src/te_player.c
  ../../firmware/src/te_mix.c
  ../../firmware/src/te_render.c
  ../../firmware/src/te_library.c
  src/te_emmc_zephyr.c
  src/te_usb_zephyr.c
  ../../firmware/src/te_upload.c
  ../../firmware/src/te_usb.c
  ../../firmware/src/marisko_upload.c
  ../../firmware/src/marisko_usb.c
  ../../firmware/src/sp1_disk.c
  ../../firmware/src/storage_mode.c
  ../../guardian/src/guardian.c
)

target_include_directories(app PRIVATE
  ../../firmware/include
  ../../guardian/include
  ../sp01/include
  src
  marisko
)

# Compile the inactive Marisko reference loop only in the default inert build.
# The opt-in build includes the same source as the real main(), so compiling
# the reference wrapper as well would duplicate global UI stack symbols.
if(NOT CONFIG_STEMWARE_ENABLE_SP1_HARDWARE)
  target_sources(app PRIVATE src/marisko_main_reference.c)
endif()
