"""Read-only access to the uncompressed files of a .pak archive, such as the videos."""
import struct


class Pak:
    def __init__(self, path):
        self.f = open(path, 'rb')
        self.f.seek(0, 2)
        size = self.f.tell()
        self.f.seek(size - 300)
        tail = self.f.read()
        at = tail.find(b'\xe1\x12\x6f\x5a')
        if at < 1 or tail[at - 1]:
            raise ValueError('unrecognized or encrypted .pak archive')
        _, offset, length = struct.unpack_from('<IQQ', tail, at + 4)
        b = self._at(offset, length)
        n, = struct.unpack_from('<i', b, 0)
        p = 4 + n + 4 + 8                       # mount point, number of files, seed
        if struct.unpack_from('<I', b, p)[0]:   # index by hash, not needed here
            p += 36
        p += 4
        p += 4
        directory = struct.unpack_from('<QQ', b, p)
        p += 36
        encoded_size, = struct.unpack_from('<I', b, p)
        self.encoded = b[p + 4:p + 4 + encoded_size]
        self.files = self._directory(self._at(*directory))

    def _at(self, offset, length):
        self.f.seek(offset)
        return self.f.read(length)

    @staticmethod
    def _directory(b):
        p = 0

        def u32():
            nonlocal p
            p += 4
            return struct.unpack_from('<i', b, p - 4)[0]

        def string():
            nonlocal p
            n = u32()
            size = n if n >= 0 else -2 * n
            p += size
            return b[p - size:p].decode('latin1' if n >= 0 else 'utf-16le').rstrip('\0')

        out = {}
        for _ in range(u32()):
            folder = string()
            for _ in range(u32()):
                name = string()
                out[folder.lstrip('/') + name] = u32()
        return out

    def read(self, path):
        at = self.files[path]
        flags, = struct.unpack_from('<I', self.encoded, at)
        if at < 0 or (flags >> 23) & 0x3F or flags & (1 << 22):
            raise ValueError('compressed or encrypted file: ' + path)
        p = at + 4
        values = []
        for bit in (31, 30):  # position, then size: 32 or 64 bits
            small = flags >> bit & 1
            values.append(struct.unpack_from('<I' if small else '<Q', self.encoded, p)[0])
            p += 4 if small else 8
        offset, size = values
        # The header repeated before the data takes 53 bytes without compression.
        return self._at(offset + 53, size)
