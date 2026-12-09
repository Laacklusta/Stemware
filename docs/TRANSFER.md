# Reliable transfer staging

The portable transfer layer accepts a byte stream into a caller-owned staging buffer. It enforces strictly ordered chunk sequence numbers and offsets, checks each chunk with CRC-32 before copying it, and checks the complete payload CRC-32 before marking the transfer complete.

This is a transport-independent primitive, not a claim that Stemware already speaks the SP-1/Marisko host protocol. It does not write eMMC, update metadata, resume after power loss, or write firmware flash. Those operations require the actual on-device filesystem, transfer protocol, and power-failure behavior to be verified first.

The current API deliberately fails a transfer on a bad sequence, offset, bounds check, or chunk checksum. A caller must discard the staging area and start a new transfer; it must never treat a partially received payload as a valid library item. Atomic library insertion and persistent resume journals remain future storage-layer work.


## SP-1 song upload is a separate layer

The ordered CRC-32 staging API above is still useful for generic transfers, but
it is not the Marisko/Rome song-upload protocol. That protocol now has its own
portable implementation in `firmware/src/marisko_upload.c`, with the wire
commands, CMD25 batch semantics, readback/retry recovery, and commit/abort
rules documented in [MARISKO-UPLOAD.md](MARISKO-UPLOAD.md). It is not yet
connected to USB CDC or a physical eMMC driver.
