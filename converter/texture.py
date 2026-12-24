"""Decodes an Unreal texture (.uasset + .ubulk) to a .dds file that ffmpeg can read."""
import re
import struct

# Unreal format -> (DXGI code, bytes per block, block side)
FORMATS = {'PF_DXT1': (71, 8, 4), 'PF_DXT5': (77, 16, 4), 'PF_BC5': (83, 16, 4),
           'PF_BC7': (98, 16, 4), 'PF_B8G8R8A8': (87, 4, 1)}


def to_dds(uasset, read_ubulk):
    header, = struct.unpack_from('<I', uasset, 4)
    end, = struct.unpack_from('<I', uasset, 0x18)  # end of the bulk data table
    entries = []
    for count in range(1, 20):
        start = end - 32 * count
        if start < 8:
            break
        if struct.unpack_from('<Q', uasset, start - 8)[0] == 32 * count:
            entries = [struct.unpack_from('<qqqI', uasset, start + 32 * i) for i in range(count)]
            break
    found = re.search(rb'(.{4})(.{4}).{4}.\0\0\0(PF_[A-Za-z0-9]+)\0', uasset[header:], re.S)
    if not entries or not found:
        raise ValueError('texture non reconnue')
    width, height = (struct.unpack('<I', found[i])[0] for i in (1, 2))
    name = found[3].decode()
    if name not in FORMATS:
        raise ValueError('format de texture inconnu : ' + name)
    code, block, side = FORMATS[name]
    size = ((width + side - 1) // side) * ((height + side - 1) // side) * block
    for offset, _, length, flags in entries:
        if length == size:
            break
    else:
        raise ValueError('full-size image not found')
    if flags & 0x40:  # data inside the .uasset
        data = uasset[header + offset:header + offset + size]
    else:
        data = read_ubulk()[offset:offset + size]
    if len(data) != size:
        raise ValueError('truncated texture')
    pixel_format = struct.pack('<II4s5I', 32, 4, b'DX10', 0, 0, 0, 0, 0)
    dds = struct.pack('<4s7I44x', b'DDS ', 124, 0x1007 | 0x80000, height, width, size, 0, 1)
    dds += pixel_format + struct.pack('<5I', 0x1000, 0, 0, 0, 0) + struct.pack('<5I', code, 3, 0, 1, 0)
    return dds + data
