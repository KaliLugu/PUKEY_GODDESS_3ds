"""Read-only access to the IoStore .utoc/.ucas archives of the player's copy of the game."""
import struct
import subprocess

NONE = 0xFFFFFFFF


class IoStore:
    def __init__(self, base, decoder):
        self.decoder = decoder
        with open(base + '.utoc', 'rb') as f:
            self.toc = d = f.read()
        self.cas = open(base + '.ucas', 'rb')
        if d[:16] != b'-==--==--==--==-':
            raise ValueError('unrecognized .utoc file')
        header, count, blocks, _, methods, method_len, self.block_size, dir_size, _ = \
            struct.unpack_from('<9I', d, 20)
        if d[80] & 2:
            raise ValueError('encrypted archive: not supported')
        seeds, = struct.unpack_from('<I', d, 84)
        unhashed, = struct.unpack_from('<I', d, 96)
        self.offsets = header + 12 * count
        self.blocks = self.offsets + 10 * count + 4 * (seeds + unhashed)
        names = self.blocks + 12 * blocks
        self.methods = ['None'] + [
            d[names + i * method_len:names + (i + 1) * method_len].split(b'\0')[0].decode()
            for i in range(methods)]
        start = names + methods * method_len
        self.files = self._directory(d[start:start + dir_size])

    @staticmethod
    def _directory(b):
        pos = 0

        def u32():
            nonlocal pos
            pos += 4
            return struct.unpack_from('<I', b, pos - 4)[0]

        def string():
            nonlocal pos
            n, = struct.unpack_from('<i', b, pos)
            size = n if n >= 0 else -2 * n
            raw = b[pos + 4:pos + 4 + size]
            pos += 4 + size
            return raw.decode('latin1' if n >= 0 else 'utf-16le').rstrip('\0')

        string()  # mount point
        dirs = [(u32(), u32(), u32(), u32()) for _ in range(u32())]
        files = [(u32(), u32(), u32()) for _ in range(u32())]
        names = [string() for _ in range(u32())]
        out, todo = {}, [(0, '')]
        while todo:
            index, prefix = todo.pop()
            name, child, sibling, file = dirs[index]
            path = prefix + (names[name] + '/' if name != NONE else '')
            if child != NONE:
                todo.append((child, path))
            if sibling != NONE:
                todo.append((sibling, prefix))
            while file != NONE:
                name, following, entry = files[file]
                out[path + names[name]] = entry
                file = following
        return out

    def read(self, path, limit=None):
        """The bytes of a file; with limit, only its first bytes."""
        d, size = self.toc, self.block_size
        at = self.offsets + 10 * self.files[path]
        offset = int.from_bytes(d[at:at + 5], 'big')
        length = int.from_bytes(d[at + 5:at + 10], 'big')
        if limit is not None:
            length = min(length, limit)
        parts, packed = [], []
        for i in range(offset // size, (offset + length + size - 1) // size):
            e = d[self.blocks + 12 * i:self.blocks + 12 * i + 12]
            self.cas.seek(int.from_bytes(e[:5], 'little'))
            csize, usize = int.from_bytes(e[5:8], 'little'), int.from_bytes(e[8:11], 'little')
            raw = self.cas.read(csize)
            method = self.methods[e[11]]
            if method == 'None':
                parts.append(raw[:usize])
            elif method == 'Oodle':
                parts.append(usize)
                packed.append(struct.pack('<II', csize, usize) + raw)
            else:
                raise ValueError('compression inconnue : ' + method)
        if packed:
            data = subprocess.run([self.decoder, 'oodle'], input=b''.join(packed), stdout=subprocess.PIPE, check=True).stdout
            pos = 0
            for i, part in enumerate(parts):
                if isinstance(part, int):
                    parts[i] = data[pos:pos + part]
                    pos += part
        whole = b''.join(parts)
        return whole[offset % size:offset % size + length]
