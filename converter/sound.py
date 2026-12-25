"""Reads the sounds of the player's copy of the game: the encoded audio of an Unreal SoundWave package.

Used by convert.py, and by sounds.py to list them.
"""
import re
import struct

from package import name_batch

CODECS = re.compile(r'(OGG|BINKA|ADPCM|PCM|OPUS|RADA)\d*')  # names of the audio formats, in the packages
# Start of the data -> extension that ffmpeg recognizes
EXTENSIONS = {b'OggS': '.ogg', b'RIFF': '.wav', b'1FCB': '.binka', b'fLaC': '.flac', b'ID3': '.mp3'}


def names(head):
    """The names of a package, read from its first bytes (at least its header)."""
    return name_batch(head, 0x3C)[0]


def codec(names):
    """Audio format of a package (OGG, BINKA...), None if it is not a sound."""
    return next((n.upper() for n in names if CODECS.fullmatch(n.upper())), None)


def bulk(uasset):
    """(offset, size, flags) of each payload stored apart from the package's objects, in order."""
    end, = struct.unpack_from('<I', uasset, 0x18)  # end of the table
    for count in range(1, 4096):
        start = end - 32 * count
        if start < 8:
            break
        if struct.unpack_from('<Q', uasset, start - 8)[0] == 32 * count:
            entries = (struct.unpack_from('<qqqI', uasset, start + 32 * i) for i in range(count))
            return [(offset, size, flags) for offset, _, size, flags in entries]
    return []


def real_size(body, index, size):
    """With stream caching, a piece of audio may end with padding. Its real size follows its number and
    its size in the package's objects."""
    key = struct.pack('<ii', index, size)
    at = body.find(key)
    while 0 <= at <= len(body) - 12:
        real, = struct.unpack_from('<i', body, at + 8)
        if 0 < real <= size:
            return real
        at = body.find(key, at + 1)
    return size


def pieces(uasset, read):
    """The pieces of encoded audio, in order: (bytes, where, stored size).

    read(extension) gives the package's other files: .ubulk, .uptnl or .m.ubulk."""
    header, = struct.unpack_from('<I', uasset, 4)
    body, files = uasset[header:], {}
    for index, (offset, size, flags) in enumerate(bulk(uasset)):
        if flags & 0x40:  # inside the package
            where, data = 'package', body[offset:offset + size]
        else:
            where = '.uptnl' if flags & 0x800 else '.m.ubulk' if flags & 0x1000 else '.ubulk'
            if where not in files:
                files[where] = read(where)
            data = files[where][offset:offset + size]
        yield data[:real_size(body, index, size)], where, size


def payload(uasset, read):
    """The encoded sound, whole."""
    return b''.join(data for data, _, _ in pieces(uasset, read))


def readable(data):
    """The sound in a form that ffmpeg reads. Unreal stores Bink Audio as UEBA: its own header and seek table,
    then the same blocks as a .binka file (0x9999, size, frames). These blocks go under a .binka header."""
    if not data.startswith(b'ABEU'):
        return data
    channels, rate, samples = data[5], *struct.unpack_from('<II', data, 8)
    seek_entries, = struct.unpack_from('<H', data, 24)
    start = 28 + 2 * seek_entries
    if data[start:start + 2] != b'\x99\x99':  # another version of the header: the first block
        start = data.find(b'\x99\x99', 20)
    blocks, p = [], start
    while 0 <= p and p + 4 <= len(data):
        while p < len(data) and data[p] == 0:  # padding at the end of a piece of a long sound
            p += 1
        if data[p:p + 2] != b'\x99\x99' or p + 4 > len(data):
            break
        size, = struct.unpack_from('<H', data, p + 2)
        if not size or p + 4 + size > len(data):
            break
        blocks.append(data[p:p + 4 + size])
        p += 4 + size
    if not blocks or channels not in (1, 2) or rate > 0xFFFF:
        return data
    return struct.pack('<4sBBHI8xHH', b'1FCB', 2, channels, rate, samples, 0, 0) + b''.join(blocks)


def extension(data):
    """Extension under which ffmpeg reads this sound, None if it cannot."""
    return next((e for magic, e in EXTENSIONS.items() if data.startswith(magic)), None)
