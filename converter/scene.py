"""Reads the bar's 3D scene: objects placed in the levels and model geometry (UE 5.8, cooked)."""
import struct

STATIC_MESH_COMPONENT = 0x57DEFC7857C66B65
MESH, MATERIALS, LOCATION, ROTATION, SCALE = 4, 46, 171, 172, 173


def properties(body):
    """Header of unversioned properties: [(index, is_zero)], position of the values."""
    p, index, found, zeros = 0, 0, [], 0
    while True:
        fragment, = struct.unpack_from('<H', body, p)
        p += 2
        index += fragment & 0x7F
        has_zero, count = bool(fragment & 0x80), fragment >> 9
        found += [[index + i, has_zero] for i in range(count)]
        zeros += count if has_zero else 0
        index += count
        if fragment & 0x100:
            break
    if zeros:
        size = 1 if zeros <= 8 else 2 if zeros <= 16 else 4 * ((zeros + 31) // 32)
        mask = int.from_bytes(body[p:p + size], 'little')
        p += size
        bit = 0
        for item in found:
            if item[1]:
                item[1] = bool(mask >> bit & 1)
                bit += 1
    return [tuple(f) for f in found], p


def is_reference(package, value):
    return value == 0 or -len(package.imports) <= value < 0 or 0 < value <= len(package.exports)


def components(package):
    """Placed models: dictionaries with mesh, materials, location, rotation, scale, export."""
    out = []
    for export in package.exports:
        if export['class'] != STATIC_MESH_COMPONENT:
            continue
        body = package.body(export)
        found, p = properties(body)
        present = {i for i, zero in found if not zero}
        item = {'export': export, 'mesh': 0, 'materials': [], 'location': (0.0, 0.0, 0.0),
                'rotation': (0.0, 0.0, 0.0), 'scale': (1.0, 1.0, 1.0)}
        if MESH in present:
            for q in range(p, min(p + 17, len(body) - 3)):
                value, = struct.unpack_from('<i', body, q)
                if -len(package.imports) <= value < 0:
                    item['mesh'] = value
                    p = q + 4
                    break
        if MATERIALS in present:
            for q in range(p, min(p + 24, len(body) - 8)):
                count, = struct.unpack_from('<i', body, q)
                if 1 <= count <= 8 and q + 4 + 4 * count <= len(body):
                    refs = struct.unpack_from(f'<{count}i', body, q + 4)
                    if all(is_reference(package, r) for r in refs) and any(refs):
                        item['materials'] = list(refs)
                        break
        # The transforms end the data; 20 or 8 fixed bytes follow them.
        names = [n for n, i in (('location', LOCATION), ('rotation', ROTATION), ('scale', SCALE)) if i in present]
        for tail in (20, 8):
            at = len(body) - tail - 24 * len(names)
            if at < 0:
                continue
            values = [struct.unpack_from('<3d', body, at + 24 * i) for i in range(len(names))]
            if all(x == 0 or 1e-22 < abs(x) < 1e5 for v in values for x in v):
                item.update(zip(names, values))
                break
        else:
            item['suspect'] = True
        out.append(item)
    return out


class Lod:
    def __init__(self, positions, uvs, colors, indices, sections):
        self.positions, self.uvs, self.colors, self.indices, self.sections = positions, uvs, colors, indices, sections


def lods(data):
    """Vertex buffers found in a model, from the most detailed to the simplest."""
    out, at = [], 0
    while True:
        at = data.find(b'\x0c\0\0\0', at)
        if at < 0 or at + 16 > len(data):
            return out
        stride, n, size, count = struct.unpack_from('<4I', data, at)
        if not (stride == size == 12 and n == count and 3 <= n < 2000000 and at + 16 + 12 * n + 18 < len(data)):
            at += 1
            continue
        start = at
        p = at + 16
        flat = struct.unpack_from(f'<{3 * n}f', data, p)
        p += 12 * n
        channels, n2, full, high = struct.unpack_from('<4I', data, p + 2)
        if n2 != n or not 1 <= channels <= 8:
            at += 1
            continue
        p += 18
        size, count = struct.unpack_from('<2I', data, p)
        p += 8 + size * count
        size, count = struct.unpack_from('<2I', data, p)
        p += 8
        fmt = '<2f' if full else '<2e'
        step = size * channels if size * channels * n == size * count else size
        uvs = [struct.unpack_from(fmt, data, p + i * step) for i in range(n)]
        p += size * count
        p += 2
        stride, n3 = struct.unpack_from('<2I', data, p)
        p += 8
        colors = None
        if n3:
            size, count = struct.unpack_from('<2I', data, p)
            colors = data[p + 8:p + 8 + size * count]
            p += 8 + size * count
        # Index buffer: 32 bits?, size 1, bytes, data.
        wide, size, count = struct.unpack_from('<3I', data, p)
        if size != 1 or wide > 1:
            raise ValueError(f'unexpected indices at {p:#x}')
        p += 12
        indices = struct.unpack_from(f'<{count // (4 if wide else 2)}{"I" if wide else "H"}', data, p)
        p += count
        out.append(Lod([flat[i:i + 3] for i in range(0, 3 * n, 3)], uvs, colors, indices,
                       sections(data, start, len(indices) // 3, n)))
        at = p


def sections(data, end, triangles, vertices):
    """Sections (material, first index, triangles), just before the vertex buffers."""
    for p in range(end - 24, max(0, end - 8192), -1):
        count, = struct.unpack_from('<I', data, p)
        if not 1 <= count <= 32 or struct.unpack_from('<I', data, p + 8)[0] != 0:
            continue
        for size in (40, 44, 48):
            found, total = [], 0
            for i in range(count):
                q = p + 4 + i * size
                if q + 20 > end:
                    break
                material, first, tris, low, high = struct.unpack_from('<5I', data, q)
                if first != 3 * total or not tris or material > 31 or not low <= high < vertices:
                    break
                found.append((material, first, tris))
                total += tris
            if len(found) == count and total == triangles:
                return found
    return [(0, 0, triangles)]


def rotation_matrix(pitch, yaw, roll):
    """X, Y, Z axes of an Unreal rotator (degrees)."""
    from math import cos, radians, sin
    sp, cp = sin(radians(pitch)), cos(radians(pitch))
    sy, cy = sin(radians(yaw)), cos(radians(yaw))
    sr, cr = sin(radians(roll)), cos(radians(roll))
    return ((cp * cy, cp * sy, sp),
            (sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp),
            (-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp))


def transform(item):
    """3x4 matrix (rows x, y, z) of a component."""
    axes = rotation_matrix(*item['rotation'])
    return [value for row in range(3) for value in
            (*(axes[k][row] * item['scale'][k] for k in range(3)), item['location'][row])]


class Scene:
    """Assembles the bar. `read(package)` gives the bytes of a package, or None."""

    # Outlines and ice: no useful equivalent on the console.
    SKIPPED = ('M_Outline', 'MI_Ice')
    PANEL = 'bottlelight_Inst'  # light panels behind the bottles
    PANEL_COLOR = (1.0, 0.42, 0.78)  # (68, 17, 44) in the game, brought down to what a screen can show

    def __init__(self, read):
        self.read = read
        self.meshes, self.textures, self.instances = {}, {}, []  # textures: (package, tint) -> number
        self.mesh_data = []
        self.flames = []  # x, y, z, x scale, z scale, start offset

    def mesh(self, path):
        if path not in self.meshes:
            from package import Package
            data = self.read(path)
            found = lods(data) if data else []
            if not found:
                self.meshes[path] = None
                return None
            package = Package(data)
            body = package.body(package.exports[-1])
            materials = []
            for at in range(len(body) - 6):
                if body[at] == 0x0B and body[at + 1] == 0x10:
                    ref, = struct.unpack_from('<i', body, at + 2)
                    if -len(package.imports) <= ref < 0 and package.package_of(ref):
                        materials.append(package.package_of(ref))
            if not materials:
                materials = [p for p in package.packages if '/M' in p]
            self.meshes[path] = (len(self.mesh_data), found[0].sections, materials)
            self.mesh_data.append(found[0])
        return self.meshes[path]

    def texture(self, material):
        """(package of the color texture, tint) of a material; None as a name = plain black."""
        from package import Package
        data = self.read(material)
        if data is None or 'Black' in material:
            return None, (0.0, 0.0, 0.0)
        package = Package(data)
        def short(path):
            return path.split('/')[-1]
        images = [p for p in package.packages if not short(p).startswith(('M_', 'MI_')) and 'Normal' not in p
                  and not short(p).endswith(('_N', '_Mask', '_R', '_M'))]
        colors = [p for p in images if short(p).endswith(('_C', '_BC', '_D')) or 'color' in short(p).lower()]
        return (colors or images or [None])[0], (1.0, 1.0, 1.0)

    def add(self, package):
        for item in components(package):
            if not item['mesh'] or 'suspect' in item or not package.package_of(item['mesh']):
                continue
            mesh = self.mesh(package.package_of(item['mesh']))
            if mesh is None:
                continue
            number, parts, own = mesh
            owner = package.exports[item['export']['outer']]
            for slot, first, triangles in parts:
                ref = item['materials'][slot] if slot < len(item['materials']) else 0
                if ref > 0:  # material created by BP_CommonProp: the texture is on the object itself
                    body = package.body(owner)
                    found, p = properties(body)
                    texture = package.package_of(struct.unpack_from('<i', body, p)[0]) if found[0][0] <= 4 else None
                    key = (texture, (1.0, 1.0, 1.0))
                    flags = 1  # cutout texture, unlit
                else:
                    material = package.package_of(ref) if ref else own[slot] if slot < len(own) else None
                    if material and material.split('/')[-1] in self.SKIPPED:
                        continue
                    if material and material.split('/')[-1] == self.PANEL:
                        if number != self.panel_mesh(package):
                            continue  # lamp beams, above the field of view
                        key, flags = (None, self.PANEL_COLOR), 2
                    else:
                        key, flags = self.texture(material) if material else (None, (0.3, 0.3, 0.3)), 0
                index = self.textures.setdefault(key, len(self.textures))
                self.instances.append((number, first, 3 * triangles, index, flags, transform(item)))

    def panel_mesh(self, package):
        found = [p for p in package.packages if p.endswith('/Plane')]
        return self.mesh(found[0])[0] if found else -1

    def add_flames(self, package):
        """Candle flames: PaperFlipbookActor objects."""
        for export in package.exports:
            if export['name'] != 'RenderComponent' or export['size'] != 100:
                continue
            body = package.body(export)
            offset, = struct.unpack_from('<f', body, 100 - 8 - 72 - 8)
            x, y, z, _, _, _, sx, _, sz = struct.unpack_from('<9d', body, 100 - 8 - 72)
            self.flames.append((x, y, z, sx, sz, offset))

    def write(self, path, pictures, size):
        """Intermediate file read by build/decor. pictures: RGBA bytes (size x size) per texture."""
        from array import array
        with open(path, 'wb') as f:
            f.write(struct.pack('<4sIIIII', b'BAR2', size, len(pictures), len(self.mesh_data), len(self.instances),
                                len(self.flames)))
            for (_, tint), rgba in zip(self.textures, pictures):
                f.write(struct.pack('<3f', *tint) + rgba)
            for lod in self.mesh_data:
                f.write(struct.pack('<II', len(lod.positions), len(lod.indices)))
                array('f', [x for v in lod.positions for x in v]).tofile(f)
                array('f', [x for v in lod.uvs for x in v]).tofile(f)
                array('I', lod.indices).tofile(f)
            for number, first, count, texture, flags, matrix in self.instances:
                f.write(struct.pack('<5I12f', number, first, count, texture, flags, *matrix))
            for flame in self.flames:
                f.write(struct.pack('<6f', *flame))
