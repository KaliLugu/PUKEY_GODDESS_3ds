#!/usr/bin/env python3
"""Lists the sounds of the player's copy of the game, with their format and length, to choose those that
convert.py takes.

With --wav, also writes each sound that ffmpeg can read to FOLDER/<sound>.wav, to listen to them.
The game is only read. These files are for personal use: never commit or share them.
"""
import argparse
import os
import shutil
import struct
import subprocess
import tempfile

import sound
from iostore import IoStore
from movies import boxes
from package import Package
from pak import Pak

BASE = 'PUKEY_GODDESS_SHOT_TRICK/Content/Paks/PUKEY_GODDESS_SHOT_TRICK-Windows'
CONTENT = 'PUKEY_GODDESS_SHOT_TRICK/Content/'
LOOSE = ('.wem', '.bnk', '.acb', '.awb', '.bank', '.ogg', '.wav', '.mp3', '.opus', '.flac', '.binka', '.hca')
# Audio assets of other kinds, recognized by one of their names.
OTHERS = {'sound cues': ('FirstNode',), 'MetaSounds': ('MetaSound',), 'Wwise': ('Wwise', 'AkAudio'),
          'CRIWARE': ('SoundAtom', 'CriAtom')}
HINTS = ('sound', 'audio', 'bgm', '/se', 'se_', 'sfx', 'voice', 'music')


def folder(path):
    return os.path.dirname(path).replace(CONTENT, '', 1)


def wav_info(path):
    """(channels, frequency, seconds) of a 16-bit .wav file made by ffmpeg."""
    with open(path, 'rb') as f:
        data = f.read()
    p, info = 12, None
    while p + 8 <= len(data):
        kind, size = struct.unpack_from('<4sI', data, p)
        if kind == b'fmt ':
            info = struct.unpack_from('<HI', data, p + 10)
        elif kind == b'data' and info:
            channels, rate = info
            return channels, rate, min(size, len(data) - p - 8) / (2 * channels * rate)
        p += 8 + size + (size & 1)
    return None


def decode(data, extension, tmp):
    """(16-bit .wav file or None, first complaint of ffmpeg)."""
    source, out = os.path.join(tmp, 'sound' + extension), os.path.join(tmp, 'sound.wav')
    with open(source, 'wb') as f:
        f.write(data)
    if os.path.exists(out):
        os.remove(out)
    done = subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', source, '-vn', '-c:a', 'pcm_s16le', out],
                          stderr=subprocess.PIPE, text=True, errors='replace')
    complaints = done.stderr.strip().splitlines()
    return (out if done.returncode == 0 and os.path.exists(out) else None), complaints[0] if complaints else ''


def has_sound(mp4):
    """True if the video has a sound track (moov/trak/mdia/hdlr of type soun)."""
    for kind, start, end in boxes(mp4, 0, len(mp4)):
        for kind2, start2, end2 in boxes(mp4, start, end) if kind == b'moov' else ():
            for kind3, start3, end3 in boxes(mp4, start2, end2) if kind2 == b'trak' else ():
                for kind4, at, _ in boxes(mp4, start3, end3) if kind3 == b'mdia' else ():
                    if kind4 == b'hdlr' and mp4[at + 8:at + 12] == b'soun':
                        return True
    return False


class Output:
    """Prints a line per sound, and writes the .wav files asked for."""

    def __init__(self, folder):
        self.folder, self.used = folder, set()

    def sound(self, name, kind, wav, complaint, where, note=''):
        info = wav_info(wav) if wav else None
        if not info:
            print(f'{name:<44} {kind:<5} ?  {where}{note}', flush=True)
            return
        channels, rate, seconds = info
        print(f'{name:<44} {kind:<5} {channels} ch {rate:>5} Hz {seconds:6.1f} s  {where}{note}', flush=True)
        if complaint:
            print(f'    ffmpeg: {complaint}')
        if self.folder:
            unique, number = name, 2
            while unique in self.used:
                unique, number = f'{name}_{number}', number + 1
            self.used.add(unique)
            shutil.copy(wav, os.path.join(self.folder, unique + '.wav'))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game', help="the game's folder")
    parser.add_argument('decoder', help='the decode tool (build/decode/release/decode)')
    parser.add_argument('parts', nargs='*', help='keeps the sounds whose name or folder contains one of these, such as BGM')
    parser.add_argument('--wav', metavar='FOLDER', help='writes each sound to FOLDER/<sound>.wav')
    args = parser.parse_intermixed_args()
    base = os.path.join(args.game, BASE)
    store, pak = IoStore(base, os.path.abspath(args.decoder)), Pak(base + '.pak')
    if args.wav:
        os.makedirs(args.wav, exist_ok=True)
    output = Output(args.wav)

    def wanted(path):
        return not args.parts or any(part.upper() in path.upper() for part in args.parts)

    packages = sorted(p for p in store.files if p.endswith('.uasset'))
    print(f'Reading the names of {len(packages)} packages...', flush=True)
    sounds, others, hinted, failed = [], {kind: [] for kind in OTHERS}, [], []
    for path in packages:
        try:
            head = store.read(path, 16384)
            header, = struct.unpack_from('<I', head, 4)
            if header > len(head):
                head = store.read(path, header)
            names = sound.names(head)
        except Exception as e:  # not a package that this tool understands
            failed.append(f'{path}: {e!r}')
            continue
        found = sound.codec(names)
        if found:
            sounds.append((path, found))
            continue
        kind = next((k for k, marks in OTHERS.items() if any(m in n for n in names for m in marks)), None)
        if kind:
            others[kind].append((path, names))
        elif any(hint in path.lower() for hint in HINTS):
            hinted.append((path, names))
    if failed:
        print(f'{len(failed)} packages could not be read, for example {failed[0]}')

    sound_names = {os.path.basename(p)[:-7] for p, _ in sounds}
    with tempfile.TemporaryDirectory() as tmp:
        print(f'\n{len(sounds)} sounds (Unreal SoundWave): name, format, channels, frequency, length, folder')
        for path, kind in sounds:
            if not wanted(path):
                continue
            name = os.path.basename(path)[:-7]
            try:
                parts = list(sound.pieces(store.read(path), lambda extension: store.read(path[:-7] + extension)))
            except (KeyError, ValueError, struct.error) as e:
                print(f'{name:<44} {kind:<5} unreadable: {e!r}  {folder(path)}', flush=True)
                continue
            data = sound.readable(b''.join(d for d, _, _ in parts))
            padding = sum(size - len(d) for d, _, size in parts)
            note = f'  [{len(parts)} pieces in {", ".join(sorted({w for _, w, _ in parts}))}'
            note += f', {padding} bytes of padding]' if padding else ']'
            extension = sound.extension(data)
            wav, complaint = decode(data, extension, tmp) if extension else (None, '')
            if not wav:
                note += f'  starts with {data[:16].hex(" ")}'
            output.sound(name, kind, wav, complaint, folder(path), note if len(parts) > 1 or padding or not wav else '')

        if others['sound cues']:
            print(f'\n{len(others["sound cues"])} sound cues, and the sounds they use')
            for path, names in others['sound cues']:
                if not wanted(path):
                    continue
                try:
                    imported = Package(store.read(path)).packages
                except Exception:
                    imported = []
                used = sorted({n.rsplit('/', 1)[-1] for n in list(names) + imported} & sound_names)
                print(f'{os.path.basename(path)[:-7]:<44} {", ".join(used) or "?"}  {folder(path)}')
        for kind, found in others.items():
            if kind != 'sound cues' and found:
                print(f'\n{len(found)} packages that look like {kind}, for example:')
                for path, _ in found[:20]:
                    print('  ' + path)
        if not sounds and hinted:  # names unknown to this tool: to adapt it
            print(f'\nNo sound recognized. {len(hinted)} packages have a name that suggests one, for example:')
            for path, names in hinted[:30]:
                print(f'  {path}: {" ".join(names[:25])}')

        loose = sorted(p for p in list(store.files) + list(pak.files) if p.lower().endswith(LOOSE) and wanted(p))
        if loose:
            print(f'\n{len(loose)} audio files:')
            for path in loose:
                print('  ' + path)

        print('\nVideos with a sound track:')
        count = 0
        for path in sorted(p for p in pak.files if p.lower().endswith('.mp4') and wanted(p)):
            try:
                mp4 = pak.read(path)
            except ValueError:  # compressed or encrypted
                continue
            if has_sound(mp4):
                count += 1
                output.sound(os.path.basename(path)[:-4], 'video', *decode(mp4, '.mp4', tmp), folder(path))
        if not count:
            print('none')


if __name__ == '__main__':
    main()
