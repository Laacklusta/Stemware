#!/usr/bin/env python3
"""End-to-end test for combining four stereo stems into a stock TE image."""

import pathlib
import subprocess
import sys
import tempfile
import wave
import struct

SECTOR = 8192
MAGIC = b"ALBUM_PRESENT"


def write_stereo_pcm16(path: pathlib.Path, frames: int, left: int, right: int) -> None:
    # Stereo 16-bit PCM at the strict supported source rate; only frame zero
    # carries a distinct sample so the packed TE sector can prove channel order.
    raw = bytearray(frames * 4)
    if frames:
        struct.pack_into("<hh", raw, 0, left, right)
    with wave.open(str(path), "wb") as wav:
        wav.setnchannels(2)
        wav.setsampwidth(2)
        wav.setframerate(48000)
        wav.writeframes(raw)


def track_tuple(root: pathlib.Path, title: str, frames: int) -> list[str]:
    paths = []
    samples = ((1000, -1000), (2000, -2000), (3000, -3000), (4000, -4000))
    for stem, (left, right) in zip(("drums", "bass", "vocals", "other"), samples):
        path = root / f"{title}-{stem}.wav"
        write_stereo_pcm16(path, frames, left, right)
        paths.append(str(path))
    return [title, "Test Artist", "120", *paths]


def main() -> int:
    if len(sys.argv) != 2:
        raise SystemExit("usage: test_te_album_pack_stems.py <packer-executable>")
    packer = pathlib.Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory(prefix="stemware-te-stems-") as temp:
        root = pathlib.Path(temp)
        image = root / "album.tealbum"
        args = [
            str(packer), "--stems", str(image), "Integration Album",
            *track_tuple(root, "First Track", 1),
            *track_tuple(root, "Second Track", 341),
        ]
        subprocess.run(args, check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        raw = image.read_bytes()
        assert len(raw) == 5 * SECTOR, f"unexpected image size: {len(raw)}"
        metadata = raw[:SECTOR]
        assert metadata[:13] == MAGIC
        assert int.from_bytes(metadata[13:17], "little") == 5
        assert metadata[17] == 2
        assert int.from_bytes(metadata[82:86], "little") == 1
        assert int.from_bytes(metadata[86:90], "little") == 1
        second = 82 + 136
        assert int.from_bytes(metadata[second:second + 4], "little") == 2
        assert int.from_bytes(metadata[second + 4:second + 8], "little") == 2
        assert raw[-len(MAGIC):] == MAGIC
        # First TE audio frame begins at offset zero in the first audio sector.
        # The 4x stereo stems must appear in drums,bass,vocals,other L/R order,
        # with the 16-bit samples promoted to signed 24-bit (sample * 256).
        frame = raw[SECTOR:SECTOR + 24]
        expected = ((1000, -1000), (2000, -2000), (3000, -3000), (4000, -4000))
        def signed24(value: int) -> int:
            value &= 0xFFFFFF
            return value - 0x1000000 if value & 0x800000 else value
        for stem, (left, right) in enumerate(expected):
            off = stem * 6
            left_raw = (frame[off + 1] << 16) | (frame[off] << 8) | frame[off + 3]
            right_raw = (frame[off + 2] << 16) | (frame[off + 5] << 8) | frame[off + 4]
            assert signed24(left_raw) == left * 256
            assert signed24(right_raw) == right * 256
    print("PASS: four-stem packer combines ordered 48kHz stereo WAVs into a valid TE image")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
