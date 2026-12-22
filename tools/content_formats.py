"""Bounded readers for the pinned RSB v4, pgsr and RTON v1 asset formats.

Layout follows the existing Darwin runtime's pvz2-cursor-images.c reader.
Unknown encodings raise an extraction finding rather than dropping a record.
"""
import json
import struct

LIMIT = 128 * 1024 * 1024


def u32(data, offset):
    return struct.unpack_from('<I', data, offset)[0]


class RtonConflictingValues(dict):
    """Ordered alternatives retained for inventory without choosing native precedence."""

    def __init__(self, first, second):
        super().__init__({'$rton_conflicting_values': [first, second]})


class Rton:
    def __init__(self, data, allow_equal_duplicates=False, preserve_conflicts=False):
        self.data, self.pos, self.tables = data, 0, [[], []]
        self.allow_equal_duplicates = allow_equal_duplicates
        self.preserve_conflicts = preserve_conflicts
        self.duplicate_keys = []

    def take(self, size):
        if size < 0 or self.pos + size > len(self.data):
            raise ValueError(f'Truncated RTON at {self.pos}')
        result = self.data[self.pos:self.pos + size]
        self.pos += size
        return result

    def byte(self):
        return self.take(1)[0]

    def varint(self):
        result = 0
        for shift in range(0, 70, 7):
            value = self.byte()
            result |= (value & 127) << shift
            if value < 128:
                if result >= 1 << 64:
                    raise ValueError('RTON varint overflow')
                return result
        raise ValueError('RTON varint overflow')

    def raw(self, utf=False):
        chars = self.varint() if utf else None
        value = self.take(self.varint()).decode('utf-8')
        if chars is not None and len(value) != chars:
            raise ValueError('RTON UTF-8 character count mismatch')
        return value

    def string(self, tag):
        if tag in (0x83, 0x84):
            # Resource-keyed maps use the same RTID encoding as values.
            return self.value(tag)
        if tag in (0x81, 0x82):
            return self.raw(tag == 0x82)
        if tag in (0x90, 0x92):
            table = int(tag == 0x92)
            value = self.raw(bool(table))
            self.tables[table].append(value)
            return value
        if tag in (0x91, 0x93):
            table, index = int(tag == 0x93), self.varint()
            if index >= len(self.tables[table]):
                raise ValueError('Invalid RTON string-table index')
            return self.tables[table][index]
        raise ValueError(f'Unknown RTON string tag {tag:#x}')

    def obj(self, depth):
        result = {}
        while True:
            tag = self.byte()
            if tag == 0xff:
                return result
            key = self.string(tag)
            offset = self.pos
            value = self.value(self.byte(), depth + 1)
            if key in result:
                # Identical values are safe for static discovery. Conflicting
                # values require evidence of the game's duplicate-key semantics.
                previous = result[key]
                alternatives = previous['$rton_conflicting_values'] if isinstance(previous, RtonConflictingValues) else None
                last = alternatives[-1] if alternatives else previous
                identical = json.dumps(last, sort_keys=True) == json.dumps(value, sort_keys=True)
                duplicate = dict(key=key, offset=offset, identical=identical)
                self.duplicate_keys.append(duplicate)
                if self.preserve_conflicts and (alternatives is not None or not identical):
                    duplicate.update(previous=last, value=value)
                    if alternatives is None:
                        result[key] = RtonConflictingValues(previous, value)
                    else:
                        alternatives.append(value)
                    continue
                if not self.allow_equal_duplicates or not identical:
                    raise ValueError(f'Duplicate RTON key: {key}')
            result[key] = value

    def value(self, tag, depth=0):
        if depth > 64:
            raise ValueError('RTON nesting exceeds 64')
        if tag in (0, 1):
            return bool(tag)
        if tag in (0x09, 0x0b, 0x11, 0x13, 0x21, 0x23, 0x27, 0x41, 0x43, 0x47):
            return 0
        formats = {0x08:'b', 0x0a:'B', 0x10:'h', 0x12:'H', 0x20:'i', 0x22:'f',
                   0x26:'I', 0x40:'q', 0x42:'d', 0x46:'Q'}
        if tag in formats:
            fmt = '<' + formats[tag]
            return struct.unpack(fmt, self.take(struct.calcsize(fmt)))[0]
        if tag in (0x24, 0x28, 0x44, 0x48):
            return self.varint()
        if tag in (0x25, 0x29, 0x45, 0x49):
            v = self.varint()
            return (v >> 1) ^ -(v & 1)
        if tag in (0x81, 0x82, 0x90, 0x91, 0x92, 0x93):
            return self.string(tag)
        if tag == 0x84:
            return 'RTID(0)'
        if tag == 0x83:
            kind = self.byte()
            if kind == 0:
                return 'RTID(0)'
            if kind == 3:
                namespace, name = self.raw(True), self.raw(True)
                return f'RTID({name}@{namespace})'
            if kind == 2:
                namespace = self.raw(True)
                first, second = self.varint(), self.varint()
                uid = u32(self.take(4), 0)
                return f'RTID({second}.{first}.{uid:08x}@{namespace})'
            raise ValueError(f'Unknown RTON RTID kind {kind}')
        if tag == 0x85:
            return self.obj(depth)
        if tag == 0x86:
            if self.byte() != 0xfd:
                raise ValueError('Missing RTON array count')
            count = self.varint()
            if count > 1000000:
                raise ValueError('RTON array too large')
            result = [self.value(self.byte(), depth + 1) for _ in range(count)]
            if self.byte() != 0xfe:
                raise ValueError('Missing RTON array terminator')
            return result
        raise ValueError(f'Unknown RTON tag {tag:#x} at {self.pos - 1}')

    def decode(self):
        if self.take(8) != b'RTON\x01\x00\x00\x00':
            raise ValueError('Expected RTON v1')
        result = self.obj(0)
        if self.take(4) != b'DONE' or self.pos != len(self.data):
            raise ValueError('Invalid RTON footer or trailing bytes')
        return result


def packet_files(data):
    """Decode the word-addressed prefix tree and retain texture metadata stride."""
    if len(data) % 4:
        raise ValueError('Unaligned pgsr file index')
    words = struct.unpack('<' + 'I' * (len(data) // 4), data)
    prefixes, index, result = {}, 0, []
    while index < len(words):
        name = prefixes.pop(index, '')
        while True:
            word = words[index]
            branch, char = word >> 8, word & 255
            if branch:
                if branch <= index or branch > len(words):
                    raise ValueError(f'Invalid pgsr prefix branch {branch} at {index}, words={len(words)}, name={name}')
                if branch < len(words):
                    prefixes.setdefault(branch, name)
            index += 1
            if not char:
                break
            name += chr(char)
        kind, offset, size = words[index:index + 3]
        index += 3
        if kind == 1:
            index += 5
        elif kind != 0:
            raise ValueError(f'Unknown pgsr file kind {kind}')
        if index > len(words):
            raise ValueError('Truncated pgsr file metadata')
        result.append(dict(path=name.replace('\\', '/').lower(), kind=kind, offset=offset, size=size))
    if prefixes:
        raise ValueError('Unvisited pgsr prefix branches')
    return result


class Rsb:
    def __init__(self, stream):
        self.stream = stream
        stream.seek(0, 2)
        self.size = stream.tell()

    def read(self, offset, size):
        if offset < 0 or size < 0 or size > LIMIT or offset + size > self.size:
            raise ValueError('RSB range exceeds input or memory bound')
        self.stream.seek(offset)
        data = self.stream.read(size)
        if len(data) != size:
            raise ValueError('Truncated RSB range')
        return data

    def groups(self):
        h = self.read(0, 0x70)
        if h[:8] != b'1bsr\x04\x00\x00\x00':
            raise ValueError('Expected RSB v4')
        count, offset, stride = struct.unpack_from('<III', h, 0x28)
        if count > 100000 or not 0xcc <= stride <= 4096:
            raise ValueError('Invalid RSB group table')
        for i in range(count):
            e = self.read(offset + i * stride, stride)
            name = e[:128].split(b'\0', 1)[0].decode('ascii')
            base, size = struct.unpack_from('<II', e, 0x80)
            yield name, base, size

    def index(self, base, size):
        h = self.read(base, 0x5c)
        if h[:8] != b'pgsr\x04\x00\x00\x00':
            raise ValueError('Expected pgsr v4')
        length, offset = struct.unpack_from('<II', h, 0x48)
        if offset + length > size:
            raise ValueError('pgsr index outside packet')
        return h, packet_files(self.read(base + offset, length))

    def data(self, base, size, header):
        offset, compressed, expanded = struct.unpack_from('<III', header, 0x18)
        if expanded > LIMIT or offset + compressed > size:
            raise ValueError('pgsr data exceeds packet or memory bound')
        data = self.read(base + offset, compressed)
        if data.startswith(b'\x28\xb5\x2f\xfd'):
            import zstandard
            data = zstandard.ZstdDecompressor().decompress(data, max_output_size=expanded)
        elif compressed != expanded:
            raise ValueError('Unsupported pgsr compression')
        if len(data) != expanded:
            raise ValueError('pgsr expanded size mismatch')
        return data
