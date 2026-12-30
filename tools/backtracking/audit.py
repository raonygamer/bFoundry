#!/usr/bin/env python3
"""List BLACK's streaming gates, prop commands and collision evidence from a local disc."""

import argparse
import json
import struct
from collections import defaultdict
from pathlib import Path


# Disc IDs in campaign order. The number beside each is the unit count on the USA disc.
MISSIONS = {0: 1, 1: 5, 5: 7, 3: 5, 4: 7, 6: 7, 7: 3, 8: 7}

# Vertical columns on either side of suspect steps. Keep all floors in each column.
# The two axes are X and Z. A lower surface may be a tunnel, a prop or a background.
COLUMNS = {
    (0, 1): [(-8.8, 64.5), (-6.5, 68.5), (-15, 68.5)],
    (1, 3): [(-312.32, 20.61), (-569.46, 238.78)],
    (1, 4): [(-649.2, 236.1), (-650.7, 238.2)],
    (5, 2): [(7, 12), (7, 14), (9, 12), (9, 14), (11.52, 13.15), (11.52, 13.95)],
    (5, 3): [(3.25, 150.6), (3.25, 153.1), (3.25, 154), (3.25, 155)],
    (5, 4): [(-4, 159), (-16, 171.8), (-17, 172.2), (-15.8, 172.65), (-16.6, 172.65)],
    (5, 5): [(-21, 204), (-21, 206)],
    (3, 1): [(60, 80), (58, 80)],
    (3, 2): [(-49, 204), (-51, 204)],
    (4, 1): [(-190, -92), (-190, -88)],
    (4, 4): [(-310.53, -8.82), (-312.53, -8.82)],
    (4, 6): [(-376.16, -8.82), (-378.1, -8.82)],
    (6, 2): [(67, 38), (67, 36), (76, 28), (79, 25.5), (79, 28)],
    (6, 4): [(71.45, -116.6), (71.45, -117.8)],
    (6, 5): [(81, -120), (88, -120)],
    (6, 6): [(185, -26.65), (183.92, -26.65)],
    (7, 1): [(-324, -116), (-319, -116)],
    (8, 1): [(-108, -214), (-104, -214)],
    (8, 2): [(-58, -127.4), (-56.4, -126.4), (-53, -125.5)],
    (8, 3): [(-30.75, -104.12), (-29.05, -102.26)],
    (8, 5): [(116, -98), (114.44, -97.02), (113.3, -95.3)],
}


class Disc:
    """Read only the requested files from the XDVDFS partition used by bRunner."""

    def __init__(self, image):
        self.image = image
        self.directories = {}
        image.seek(0x10000)
        magic, sector, size = struct.unpack("<20sII", image.read(28))
        if magic != b"MICROSOFT*XBOX*MEDIA":
            raise ValueError("expected an XDVDFS game partition")
        self.root = (sector, size, True)

    @staticmethod
    def directory(data):
        """Index the directory tree, rejecting repeated or invalid entries."""
        entries = {}
        pending = [0]
        visited = set()
        while pending:
            offset = pending.pop()
            if offset in visited:
                raise ValueError("cyclic XDVDFS directory")
            visited.add(offset)
            left, right, sector, size, flags, length = struct.unpack_from("<HHIIBB", data, offset)
            name = data[offset + 14:offset + 14 + length].decode("ascii").lower()
            if len(name) != length or name in entries:
                raise ValueError("invalid XDVDFS directory entry")
            entries[name] = (sector, size, bool(flags & 16))
            pending.extend(child * 4 for child in (left, right) if child)
        return entries

    def read(self, entry):
        """Bound each read to the largest supported unit file."""
        sector, size, _ = entry
        if not 0 < size <= 64 * 1024 * 1024:
            raise ValueError(f"unsupported disc entry size {size}")
        self.image.seek(sector * 2048)
        data = self.image.read(size)
        if len(data) != size:
            raise ValueError("truncated disc entry")
        return data

    def file(self, path):
        """Read a file in the game partition without extracting it."""
        entry = self.root
        for name in path.lower().split("/"):
            if not entry[2]:
                raise ValueError(f"expected a directory in {path}")
            if entry not in self.directories:
                self.directories[entry] = self.directory(self.read(entry))
            entry = self.directories[entry][name]
        if entry[2]:
            raise ValueError(f"expected a file at {path}")
        return self.read(entry)


def key(value):
    """Decode the base-40 script key used by black::ResourceKey."""
    alphabet = " -/0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ_"
    return "".join(alphabet[value // 40**i % 40] for i in reversed(range(12))).rstrip()


def positions(data, offset):
    """Keep authored coordinates in metres, rounded once for the report."""
    return [round(v, 4) for v in struct.unpack_from("<3f", data, offset)]


def script(data):
    """Inspect StageScript records before relocation, preserving zero-based indices."""
    version, header = struct.unpack_from("<II", data)
    if version != 3:
        raise ValueError(f"unsupported stage format {version}")
    count, table = struct.unpack_from("<II", data, header)
    gates, commands, areas = [], [], []
    for index in range(count):
        record = header + table + 16 * index
        kind, offset, identity = struct.unpack_from("<IiQ", data, record)
        if kind not in (11, 26):
            continue
        payload = record + offset
        if payload < 0:
            raise ValueError("invalid script payload")
        first, length = struct.unpack_from("<II", data, payload)
        if length > 255:
            raise ValueError("invalid script link count")
        links = [key(v) for v in struct.unpack_from(f"<{length}Q", data, payload + first)]
        row = dict(record=index, key=key(identity))
        if kind == 26:
            commands.append(dict(row, operation=data[payload + 8], targets=links))
            continue
        armed, mode, operation = struct.unpack_from("<BBB", data, payload + 32)
        base = positions(data, payload + 16)
        half = positions(data, payload + 48)
        yaw, = struct.unpack_from("<f", data, payload + 28)
        row.update(base=base, half=half, degrees=round(yaw, 4), armed=armed, mode=mode, links=links)
        areas.append(row)
        if operation:
            gates.append(dict(row, operation=operation))
    return dict(spawn=positions(data, header + 48), records=count, gates=gates, commands=commands,
                area_count=len(areas)), areas


def triangles(data):
    """Expand UnitCollision leaves in exact integer coordinates, 65.536 units per metre."""
    tree, = struct.unpack_from("<I", data, 8)
    first, length = struct.unpack_from("<IH", data, tree + 36)
    for i in range(length):
        leaf = tree + first + 16 * i
        faces, vertices, size, x, y, z, stride, count, points = struct.unpack_from("<IIH3b3B", data, leaf)
        if stride != 8 or stride * count + 6 * points > size:
            raise ValueError("unexpected collision leaf")
        xyz = []
        for j in range(points):
            a, b, c = struct.unpack_from("<3H", data, leaf + vertices + j * 6)
            xyz.append((a + x * 32768, b + y * 32768, c + z * 32768))
        for j in range(count):
            a, b, c, d, flags = struct.unpack_from("<4BI", data, leaf + faces + j * stride)
            yield (xyz[a], xyz[b], xyz[c]), flags
            if d != 255:
                yield (xyz[d], xyz[c], xyz[b]), flags


def floor_height(face, x, z):
    """Intersect a vertical line with an upward-facing triangle."""
    (ax, ay, az), (bx, by, bz), (cx, cy, cz) = face
    det = (bz - az) * (cx - ax) - (bx - ax) * (cz - az)
    if det <= 0:
        return None
    dx, dz = x * 65.536 - ax, z * 65.536 - az
    u = dz * (cx - ax) - dx * (cz - az)
    v = dx * (bz - az) - dz * (bx - ax)
    if min(u, v, det - u - v) < 0:
        return None
    return round((ay + (u * (by - ay) + v * (cy - ay)) / det) / 65.536, 3)


def mission(disc, level, count):
    """Join cross-unit area links and compare shared triangles within one mission."""
    units, placements, sources, geometry = {}, {}, defaultdict(list), {}
    shared = []
    folder = f"levels/level_{level:02d}"
    for unit in range(1, count + 1):
        row, areas = script(disc.file(f"{folder}/stg_0001/StUnit{unit:02d}.bin"))
        units[unit] = row
        for area in areas:
            for link in area["links"]:
                sources[link].append(dict(unit=unit, **area))

        data = disc.file(f"{folder}/Unit_{unit:02d}.bin")
        if struct.unpack_from("<I", data)[0] != 24:
            raise ValueError("unsupported geometry format")
        props, = struct.unpack_from("<I", data, 0x2C)
        length, = struct.unpack_from("<H", data, 0x92)
        for i in range(length):
            offset = props + 80 * i
            model, instance = struct.unpack_from("<QQ", data, offset + 64)
            placements[key(instance)] = dict(unit=unit, index=i, model=key(model), xyz=positions(data, offset + 48))

        columns = {xz: set() for xz in COLUMNS.get((level, unit), ())}
        row["triangles"] = 0
        surfaces = {}
        for face, flags in triangles(data):
            row["triangles"] += 1
            a, b, c = sorted(face)
            signature = struct.pack("<9i", *a, *b, *c)
            surfaces.setdefault(signature, flags)
            for point, heights in columns.items():
                y = floor_height(face, *point)
                if y is not None:
                    heights.add(y)
        row["columns"] = [dict(xz=xz, heights=sorted(heights)) for xz, heights in columns.items()]
        for prior, other in geometry.items():
            matches = surfaces.keys() & other.keys()
            if matches:
                changed = sum(surfaces[k] != other[k] for k in matches)
                shared.append(dict(units=[prior, unit], triangles=len(matches), different_flags=changed))
        geometry[unit] = surfaces

    for row in units.values():
        for command in row["commands"]:
            command["areas"] = sources[command["key"]]
            command["placements"] = [placements.get(target) for target in command["targets"]]
    return dict(units=units, shared=shared)


def main():
    """Write the evidence as JSON without exporting game assets."""
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("disc", type=Path)
    args.add_argument("--level", choices=MISSIONS, type=int, help="audit one disc level")
    options = args.parse_args()
    requested = MISSIONS if options.level is None else {options.level: MISSIONS[options.level]}
    try:
        with options.disc.open("rb") as image:
            disc = Disc(image)
            result = {level: mission(disc, level, count) for level, count in requested.items()}
    except (OSError, KeyError, IndexError, struct.error, ValueError) as error:
        args.error(str(error))
    print(json.dumps(result, indent=2, allow_nan=False))


if __name__ == "__main__":
    main()
