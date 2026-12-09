# SP-01 hardware research checklist

This file deliberately separates known project leads from verified electrical facts. Confirm every item against the actual board revision before enabling a driver.

## Research leads

- Main application MCU: nRF52840 has been identified in public SP-01 development research.
- Bluetooth: public research identifies a CYBT-353027-02 module, with UART control and I2S audio connections.
- Audio: previous SP-01 diagnostics in the project history identified a CS42L42 codec and TAS2505 speaker amplifier. Reconfirm board revision, bus addresses, rails, and register sequences before implementation.
- Storage: the device is understood to use eMMC. Exact part, bus mode, partition map, filesystem, and boot/storage separation remain to be verified.

## Required before a hardware build

- Board revision and high-resolution front/back PCB references.
- nRF52840 package, bootloader, SoftDevice/stack (if any), clock source, and flash/RAM map.
- GPIO map for buttons, touch/gesture sensing, LEDs, power control, and audio routing.
- I2C addresses and reset/power sequencing for every audio IC.
- I2S sample format, slot width, clock master, MCLK/BCLK/LRCLK rates, and routing.
- Bluetooth module firmware version, UART baud/flow control, documented command protocol, pairing sequence, and I2S clock relationship.
- eMMC part number, capacity, bus wiring, partition map, filesystem, and safe-write behavior.
- USB device descriptors, endpoints, transfer protocol, and recovery behavior.
- Bootloader recovery method and whether an immutable/protected stage exists.

Do not turn a research lead into a hard-coded pin or register value without corroboration.
