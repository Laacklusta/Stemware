#!/usr/bin/env python3
"""Small end-to-end test for the desktop stock-TE album image packer."""

import pathlib
import subprocess
import sys
import tempfile
import wave

SECTOR = 8192
MAGIC = b"ALBUM_PRESENT"


def write_8ch_pcm24(path: pathlib.Path, frames: int) -> None:
    # Silent 8-channel signed 24-bit PCM; sufficient to exercise the full encoder.
    raw = bytes(frames * 8 * 3)
    with wave.open(str(path), "wb") as wav:
        wav.setnchannels(8)
        wav.setsampwidth(3)
        wav.setframerate(48000)
        wav.writeframes(raw)


def main() -> int:
    if len(sys.argv) != 2:
        raise SystemExit("usage: test_te_album_pack.py <packer-executable>")
    packer = pathlib.Path(sys.argv[1]).resolve()
    with tempfile.TemporaryDirectory(prefix="stemware-te-pack-") as temp:
        root = pathlib.Path(temp)
        first = root / "first.wav"
        second = root / "second.wav"
        image = root / "album.tealbum"
        write_8ch_pcm24(first, 1)
        write_8ch_pcm24(second, 341)

        subprocess.run(
            [
                str(packer), str(image), "Integration Album",
                "First Track", "Test Artist", "80", str(first),
                "Second Track", "Test Artist", "120", str(second),
            ],
            check=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        )

        raw = image.read_bytes()
        assert len(raw) == 5 * SECTOR, f"unexpected image length {len(raw)}"
        metadata = raw[:SECTOR]
        assert metadata[:13] == MAGIC
        assert int.from_bytes(metadata[13:17], "little") == 5
        assert metadata[17] == 2
        assert int.from_bytes(metadata[82:86], "little") == 1
        assert int.from_bytes(metadata[86:90], "little") == 1
        entry2 = 82 + 136
        assert int.from_bytes(metadata[entry2:entry2 + 4], "little") == 2
        assert int.from_bytes(metadata[entry2 + 4:entry2 + 8], "little") == 2
        assert raw[-len(MAGIC):] == MAGIC
    print("PASS: te_album_pack creates a valid 2-track stock TE image")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
