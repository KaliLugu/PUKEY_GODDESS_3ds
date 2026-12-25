#!/usr/bin/env python3
"""Lists the files of the player's copy of the game whose path contains one of the given parts, such as PUKE,
to find everything the game has for one moment: videos, frames of animations, sounds...
A numbered series (..._0001 to ..._0024) takes one line.

Also names the game's archives: convert.py only reads PUKEY_GODDESS_SHOT_TRICK-Windows.
The game is only read.
"""
import argparse
import os
import re

from iostore import IoStore
from pak import Pak

BASE = 'PUKEY_GODDESS_SHOT_TRICK/Content/Paks/PUKEY_GODDESS_SHOT_TRICK-Windows'
CONTENT = 'PUKEY_GODDESS_SHOT_TRICK/Content/'


def collapse(paths):
    """The paths, with each numbered series of 3 files or more on one line."""
    series, lines = {}, []
    for path in paths:
        found = re.fullmatch(r'(.*?)(\d{2,})(\.[^/]+)', path)
        if found:
            series.setdefault((found[1], found[3]), []).append(found[2])
        else:
            lines.append(path)
    for (start, end), numbers in series.items():
        if len(numbers) < 3:
            lines += [start + number + end for number in numbers]
        else:
            lines.append(f'{start}{min(numbers)}{end} to {max(numbers)}{end} ({len(numbers)} files)')
    return sorted(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('game', help="the game's folder")
    parser.add_argument('parts', nargs='+', help='keeps the files whose path contains one of these, such as PUKE')
    args = parser.parse_args()
    base = os.path.join(args.game, BASE)
    print('Archives of the game:', ', '.join(sorted(os.listdir(os.path.dirname(base)))))
    for kind, files in (('IoStore', IoStore(base, None).files), ('pak', Pak(base + '.pak').files)):
        found = [p.replace(CONTENT, '', 1) for p in files if any(part.upper() in p.upper() for part in args.parts)]
        print(f'\n{len(found)} files in the {kind} archive:')
        for line in collapse(found):
            print('  ' + line)


if __name__ == '__main__':
    main()
