#!/usr/bin/env python3
"""Lists the videos of the player's copy of the game and their length, to choose those that convert.py takes.

With --sheets, also draws 8 frames of each video, spread over its length, to see what it shows.
The game is only read. These images are for personal use: never commit or share them.
"""
import argparse
import os
import struct
import subprocess
import tempfile

from pak import Pak


def boxes(data, start, end):
    """(type, start of the content, end) of each MP4 box between start and end."""
    while start + 8 <= end:
        size, kind = struct.unpack_from('>I4s', data, start)
        header = 8
        if size == 1:  # 64-bit size
            size, header = struct.unpack_from('>Q', data, start + 8)[0], 16
        elif size == 0:  # up to the end
            size = end - start
        if size < header:
            return
        yield kind, start + header, start + size
        start += size


def length(mp4):
    """Length in seconds, read from the movie header (moov/mvhd), or None."""
    for kind, start, end in boxes(mp4, 0, len(mp4)):
        if kind != b'moov':
            continue
        for kind, at, _ in boxes(mp4, start, end):
            if kind == b'mvhd':
                wide = mp4[at] == 1  # version 1: 64-bit dates and duration
                scale, duration = struct.unpack_from('>IQ' if wide else '>II', mp4, at + (20 if wide else 12))
                return duration / scale if scale else None
    return None


def sheet(mp4, seconds, png, square):
    """8 frames spread over the video, in 2 rows of 4. square: only the middle, where Fam stands."""
    size = 'crop=ih:ih,scale=360:360' if square else 'scale=360:-2'
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', mp4, '-vf', f'fps={8 / seconds},{size},tile=4x2',
                    '-frames:v', '1', png], check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game', help="the game's folder")
    parser.add_argument('parts', nargs='*', help='keeps the videos whose name contains one of these, such as T_FAM_')
    parser.add_argument('--sheets', metavar='FOLDER', help='draws 8 frames of each video in FOLDER/<video>.png')
    parser.add_argument('--full', action='store_true', help='whole frames for Fam too, in FOLDER/<video>_full.png')
    args = parser.parse_intermixed_args()
    pak = Pak(os.path.join(args.game, 'PUKEY_GODDESS_SHOT_TRICK/Content/Paks/PUKEY_GODDESS_SHOT_TRICK-Windows.pak'))
    if args.sheets:
        os.makedirs(args.sheets, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        for name, path in sorted((os.path.basename(p)[:-4], p) for p in pak.files if p.lower().endswith('.mp4')):
            if args.parts and not any(part.upper() in name.upper() for part in args.parts):
                continue
            try:
                data = pak.read(path)
            except ValueError:  # compressed or encrypted
                data = b''
            seconds = length(data)
            print(f'{name:<48} {seconds:5.1f} s' if seconds else f'{name:<48}     ? s', flush=True)
            if args.sheets and seconds:
                mp4 = os.path.join(tmp, 'movie.mp4')
                with open(mp4, 'wb') as f:
                    f.write(data)
                square = name.upper().startswith('T_FAM_') and not args.full
                sheet(mp4, seconds, os.path.join(args.sheets, name + ('_full' if args.full else '') + '.png'), square)


if __name__ == '__main__':
    main()
