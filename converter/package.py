"""Reads the structure of a cooked Unreal package (Zen format, UE 5.8): names, imports, exports."""
import struct


def name_batch(data, p):
    """Name batch: count, bytes, version, hashes, sizes (big-endian), texts."""
    count, _ = struct.unpack_from('<II', data, p)
    if count == 0:
        return [], p + 4
    p += 16 + 8 * count
    lengths = struct.unpack_from(f'>{count}H', data, p)
    p += 2 * count
    names = []
    for n in lengths:
        if n & 0x8000:
            size = 2 * (n & 0x7FFF)
            names.append(data[p:p + size].decode('utf-16le'))
        else:
            size = n
            names.append(data[p:p + size].decode('latin1'))
        p += size
    return names, p


class Package:
    def __init__(self, data):
        self.data = data
        versioned, self.header = struct.unpack_from('<II', data, 0)
        if versioned:
            raise ValueError('versioned package: not supported')
        hashes, imports, exports, bundles, _, _, packages = struct.unpack_from('<7I', data, 0x18)
        self.names, _ = name_batch(data, 0x3C)
        self.hashes = struct.unpack_from(f'<{(imports - hashes) // 8}Q', data, hashes)
        self.imports = struct.unpack_from(f'<{(exports - imports) // 8}Q', data, imports)
        self.packages = []
        if packages < self.header:
            names, p = name_batch(data, packages)
            for name in names:
                number, = struct.unpack_from('<I', data, p)
                p += 4
                self.packages.append(name + (f'_{number - 1}' if number else ''))
        self.exports = []
        for at in range(exports, bundles - 71, 72):
            offset, size, n, number, outer, klass, _, template, public = struct.unpack_from('<QQIIQQQQQ', data, at)
            self.exports.append({'name': self.names[n] + (f'_{number - 1}' if number else ''), 'offset': offset,
                                 'size': size, 'outer': outer, 'class': klass, 'template': template, 'hash': public})

    def body(self, export):
        at = self.header + export['offset']
        return self.data[at:at + export['size']]

    def package_of(self, index):
        """Path of the package behind a negative object reference (import)."""
        value = self.imports[-index - 1]
        if value >> 62 != 2:
            return None
        return self.packages[(value & 0x3FFFFFFFFFFFFFFF) >> 32]
