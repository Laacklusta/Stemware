#!/usr/bin/env python3
"""Pack an SP-1 album folder into a stock-TE .tealbum image using the C encoder."""

import argparse
import pathlib
import subprocess
import sys

STEMS = ("drums.wav", "bass.wav", "vocals.wav", "other.wav")


def read_track_value(track_dir: pathlib.Path, filename: str, fallback: str) -> str:
    path = track_dir / filename
    if not path.is_file():
        return fallback
    value = path.read_text(encoding="utf-8").strip()
    if not value:
        raise ValueError(f"{path} is empty")
    return value


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("packer", type=pathlib.Path, help="te_album_pack_stems executable")
    parser.add_argument("album_folder", type=pathlib.Path, help="album folder containing one subfolder per track")
    parser.add_argument("output", type=pathlib.Path, help="output raw stock-TE image (.tealbum)")
    parser.add_argument("--album-title", help="metadata title (defaults to album folder name)")
    parser.add_argument("--artist", default="", help="default artist; track-local artist.txt overrides")
    parser.add_argument("--bpm", default="80", help="default BPM; track-local bpm.txt overrides")
    args = parser.parse_args()

    album = args.album_folder
    if not album.is_dir():
        parser.error(f"album path is not a directory: {album}")
    packer = args.packer.resolve()
    if not packer.is_file():
        parser.error(f"packer executable not found: {packer}")

    tracks = sorted(
        (entry for entry in album.iterdir() if entry.is_dir()),
        key=lambda path: path.name.casefold(),
    )
    if not tracks:
        parser.error("album folder contains no track subfolders")
    if len(tracks) > 59:
        parser.error("stock TE metadata supports at most 59 tracks")

    command = [str(packer), "--stems", str(args.output), args.album_title or album.name]
    for track in tracks:
        missing = [name for name in STEMS if not (track / name).is_file()]
        if missing:
            parser.error(f"track folder {track} is missing: {', '.join(missing)}")
        try:
            artist = read_track_value(track, "artist.txt", args.artist)
            bpm = read_track_value(track, "bpm.txt", args.bpm)
            float(bpm)
        except ValueError as exc:
            parser.error(f"track folder {track}: {exc}")
        command.extend([track.name, artist, bpm, *(str(track / stem) for stem in STEMS)])

    print(f"Packing {len(tracks)} tracks from {album} in case-insensitive alphabetical order.")
    subprocess.run(command, check=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
