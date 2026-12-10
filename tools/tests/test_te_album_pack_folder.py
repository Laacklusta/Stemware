#!/usr/bin/env python3
"""End-to-end test of folder discovery and file-backed TE image packing."""

import pathlib
import struct
import subprocess
import sys
import tempfile
import wave

SECTOR = 8192
MAGIC = b"ALBUM_PRESENT"
STEMS = ("drums.wav", "bass.wav", "vocals.wav", "other.wav")
SAMPLES = ((1000, -1000), (2000, -2000), (3000, -3000), (4000, -4000))


def write_stem(path: pathlib.Path, frames: int, left: int, right: int) -> None:
    data = bytearray(frames * 4)
    if frames:
        struct.pack_into("<hh", data, 0, left, right)
    with wave.open(str(path), "wb") as wav:
        wav.setnchannels(2)
        wav.setsampwidth(2)
        wav.setframerate(48000)
        wav.writeframes(data)


def text_field(metadata: bytes, offset: int, length: int) -> str:
    return metadata[offset:offset + length].split(b"\0", 1)[0].decode("utf-8")


def main() -> int:
    if len(sys.argv) != 3:
        raise SystemExit("usage: test_te_album_pack_folder.py <packer> <folder-wrapper>")
    packer = pathlib.Path(sys.argv[1]).resolve()
    wrapper = pathlib.Path(sys.argv[2]).resolve()
    with tempfile.TemporaryDirectory(prefix="stemware-te-folder-") as temp:
        root = pathlib.Path(temp)
        album = root / "Album Folder"
        album.mkdir()
        for title, frames in (("Track 01", 1), ("Track 02", 341)):
            track = album / title
            track.mkdir()
            for stem, (left, right) in zip(STEMS, SAMPLES):
                write_stem(track / stem, frames, left, right)
            (track / "bpm.txt").write_text("80" if title == "Track 01" else "120", encoding="utf-8")
        (album / "Track 01" / "artist.txt").write_text("Track Artist", encoding="utf-8")

        image = root / "folder.tealbum"
        subprocess.run(
            [
                sys.executable, str(wrapper), str(packer), str(album), str(image),
                "--album-title", "Folder Album", "--artist", "Album Artist", "--bpm", "90",
            ],
            check=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )

        raw = image.read_bytes()
        assert len(raw) == 5 * SECTOR
        metadata = raw[:SECTOR]
        assert metadata[:13] == MAGIC
        assert int.from_bytes(metadata[13:17], "little") == 5
        assert metadata[17] == 2
        assert text_field(metadata, 18, 64) == "Folder Album"
        first = 82
        second = 82 + 136
        assert text_field(metadata, first + 8, 64) == "Track Artist"
        assert text_field(metadata, first + 72, 64) == "Track 01"
        assert text_field(metadata, second + 8, 64) == "Album Artist"
        assert text_field(metadata, second + 72, 64) == "Track 02"
        assert int.from_bytes(metadata[first:first + 4], "little") == 1
        assert int.from_bytes(metadata[first + 4:first + 8], "little") == 1
        assert int.from_bytes(metadata[second:second + 4], "little") == 2
        assert int.from_bytes(metadata[second + 4:second + 8], "little") == 2
        assert raw[-len(MAGIC):] == MAGIC

        frame = raw[SECTOR:SECTOR + 24]
        def signed24(value: int) -> int:
            value &= 0xFFFFFF
            return value - 0x1000000 if value & 0x800000 else value
        for stem, (left, right) in enumerate(SAMPLES):
            off = stem * 6
            left_raw = (frame[off + 1] << 16) | (frame[off] << 8) | frame[off + 3]
            right_raw = (frame[off + 2] << 16) | (frame[off + 5] << 8) | frame[off + 4]
            assert signed24(left_raw) == left * 256
            assert signed24(right_raw) == right * 256
    print("PASS: folder wrapper orders tracks, reads local metadata, and builds valid TE image")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
