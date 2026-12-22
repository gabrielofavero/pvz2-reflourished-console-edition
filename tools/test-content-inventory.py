"""Silent inventory regressions using generated, non-game fixtures."""
import io
import json
from pathlib import Path
import struct
import tarfile
import tempfile
import unittest

from content_formats import Rton, packet_files
from content_inventory import inventory, summarize


def varint(n):
    result = bytearray()
    while n > 127:
        result.append((n & 127) | 128)
        n >>= 7
    result.append(n)
    return bytes(result)


def encode(value):
    if isinstance(value, str):
        data = value.encode()
        return b'\x81' + varint(len(data)) + data
    if isinstance(value, dict):
        return b'\x85' + b''.join(encode(k) + encode(v) for k,v in value.items()) + b'\xff'
    if isinstance(value, list):
        return b'\x86\xfd' + varint(len(value)) + b''.join(map(encode, value)) + b'\xfe'
    raise TypeError(value)


def rton(value):
    return b'RTON\x01\0\0\0' + encode(value)[1:] + b'DONE'


def rsb(files):
    index, data = bytearray(), bytearray()
    for name, content in files:
        index.extend(b''.join(struct.pack('<I', ord(c)) for c in name) + b'\0' * 4)
        index.extend(struct.pack('<III', 0, len(data), len(content)))
        data.extend(content)
    packet = bytearray(92)
    packet[:8] = b'pgsr\x04\0\0\0'
    struct.pack_into('<III', packet, 0x18, 92 + len(index), len(data), len(data))
    struct.pack_into('<II', packet, 0x48, len(index), 92)
    packet += index + data
    result = bytearray(112 + 204)
    result[:8] = b'1bsr\x04\0\0\0'
    struct.pack_into('<III', result, 0x28, 1, 112, 204)
    result[112:120] = b'Packages'
    struct.pack_into('<II', result, 112 + 128, len(result), len(packet))
    return result + packet


class InventoryTests(unittest.TestCase):
    def test_resource_references_as_object_keys(self):
        def utf(value):
            raw = value.encode('utf-8')
            return varint(len(value)) + varint(len(raw)) + raw
        key = b'\x83\x03' + utf('ZombieTypes') + utf('mummy')
        data = b'RTON\x01\0\0\0' + key + encode('weight') + b'\xffDONE'
        self.assertEqual(Rton(data).decode(), {'RTID(mummy@ZombieTypes)': 'weight'})
        zero = b'RTON\x01\0\0\0\x84' + encode('none') + b'\xffDONE'
        self.assertEqual(Rton(zero).decode(), {'RTID(0)': 'none'})
        numeric = b'\x83\x02' + utf('资源') + varint(2) + varint(3) + struct.pack('<I', 0x1234)
        data = b'RTON\x01\0\0\0' + numeric + encode('numeric') + b'\xffDONE'
        self.assertEqual(Rton(data).decode(), {'RTID(3.2.00001234@资源)': 'numeric'})

    def test_override_resolution_and_no_runtime_credit(self):
        old = dict(objects=[dict(objclass='LevelDefinition', objdata=dict(Name='old'))])
        new = dict(objects=[dict(objclass='LevelDefinition', objdata=dict(
            Name='override', Modules=['RTID(Waves@CurrentLevel)', 'RTID(Missing@LevelModules)'],
            Weights={'RTID(Waves@CurrentLevel)': 'weight'})),
            dict(objclass='WaveManagerProperties', aliases=['Waves'], objdata={})])
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            obb, startup = root / 'input.obb', root / 'startup.tar'
            obb.write_bytes(rsb([('PACKAGES\\LEVELS\\EGYPT1.RTON', rton(old)),
                                 ('PACKAGES\\LEVELS\\BAD.RTON', b'unknown')]))
            data = rton(new)
            with tarfile.open(startup, 'w') as archive:
                member = tarfile.TarInfo('levels/egypt1.rton')
                member.size = len(data)
                archive.addfile(member, io.BytesIO(data))
            result = inventory(obb, startup)
            self.assertEqual(result['coverage']['level_records'], 1)
            self.assertEqual(result['coverage']['attempted_levels'], 0)
            self.assertEqual(result['levels'][0]['source']['tier'], 'startup')
            self.assertEqual(result['levels'][0]['metadata']['Name'], 'override')
            self.assertEqual(len(result['overrides']), 1)
            self.assertEqual(len(result['unresolved_references']), 1)
            self.assertTrue(any(f['kind'] == 'parse-error' for f in result['findings']))
            self.assertTrue(any(f['name'] == 'WaveManagerProperties' for f in result['features']))
            self.assertTrue(all(not f['runtime_verified'] for f in result['features']))
            refs = next(d for d in result['documents'] if d['path'].endswith('/egypt1.rton'))['objects'][0]['references']
            key_reference = next(r for r in refs if r['field'].endswith('/@key'))
            self.assertEqual(key_reference['resolved'], ['packages/levels/egypt1.rton#1'])
            self.assertEqual(inventory(obb, startup)['levels'][0]['case_id'], result['levels'][0]['case_id'])

    def test_unknown_encoding_and_duplicate_keys_rejected(self):
        with self.assertRaisesRegex(ValueError, 'Unknown RTON tag'):
            Rton(b'RTON\x01\0\0\0' + encode('objects') + b'\x7f').decode()
        with self.assertRaisesRegex(ValueError, 'Duplicate RTON key'):
            Rton(b'RTON\x01\0\0\0' + (encode('x') + encode('y')) * 2 + b'\xffDONE').decode()
        value = b'RTON\x01\0\0\0' + encode('float') + b'\x42' + struct.pack('<d', .75) + b'\xffDONE'
        self.assertEqual(Rton(value).decode()['float'], .75)

    def test_equal_duplicate_keys_are_reported_and_conflicts_rejected(self):
        head, tail = b'RTON\x01\0\0\0', b'\xffDONE'
        pair = encode('x') + encode('same')
        decoder = Rton(head + pair * 2 + tail, allow_equal_duplicates=True)
        self.assertEqual(decoder.decode(), {'x': 'same'})
        self.assertTrue(decoder.duplicate_keys[0]['identical'])
        decoder = Rton(head + pair + encode('x') + encode('different') + tail, allow_equal_duplicates=True)
        with self.assertRaisesRegex(ValueError, 'Duplicate RTON key'):
            decoder.decode()
        self.assertFalse(decoder.duplicate_keys[0]['identical'])

    def test_inventory_retains_conflicting_fields_and_extracts_level(self):
        obj = b'\x85' + encode('objclass') + encode('LevelDefinition') + encode('objdata') + b'\x85'
        obj += encode('BaseDamage') + encode('first') + encode('BaseDamage') + encode('second') + b'\xff\xff'
        data = b'RTON\x01\0\0\0' + encode('objects') + b'\x86\xfd\x01' + obj + b'\xfe\xffDONE'
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            obb, startup = root / 'main.obb', root / 'startup.tar'
            obb.write_bytes(rsb([('packages/levels/arcade/example.rton', data)]))
            with tarfile.open(startup, 'w'):
                pass
            result = inventory(obb, startup)
            self.assertEqual(result['coverage']['decoded_files'], result['coverage']['effective_files'])
            self.assertEqual(result['levels'][0]['level_id'], 'example')
            conflict = next(f for f in result['findings'] if f['kind'] == 'duplicate-key' and not f['identical'])
            self.assertEqual((conflict['key'], conflict['previous'], conflict['value']), ('BaseDamage', 'first', 'second'))

    def test_map_event_and_entity_obligations(self):
        def document(path, cls, data, aliases=()):
            return dict(path=path, source={}, extraction_error=None,
                objects=[dict(index=0, objclass=cls, aliases=list(aliases), data=data)])
        docs = {}
        for path, cls, data, aliases in [
            ('packages/levels/ordinary.rton', 'LevelDefinition', {'PlantType':'sunflower', 'ForceNextLevel':'event'}, []),
            ('packages/levels/event.rton', 'LevelDefinition', {}, []),
            ('packages/levels/unknown.rton', 'LevelDefinition', {}, []),
            ('packages/planttypes.rton', 'PlantType', {}, ['sunflower']),
            ('packages/zombietypes.rton', 'ZombieType', {}, ['unmapped']),
            ('packages/worldmaplist.rton', 'WorldMapList', {'MapList':[{'MapName':'test','Disabled':True}]}, []),
            ('packages/worlds/test/worldmap.rton', 'WorldData', {'m_worldName':'test','m_eventList':[
                {'m_eventType':'level','m_dataString':'ordinary','m_name':'node'},
                {'m_eventType':'level','m_dataString':'missing','m_name':'missing-node'}]}, []),
            ('packages/lod_events.rton', 'LevelOfTheDayEvents', {'Events':[{'Name':'daily','PrimaryLevelName':'event'}]}, []),
            ('packages/event_schedule.rton', 'EventScheduleProps', {'EventScheduleEntries':[
                {'LodEventIDs':['daily'],'StartDateTime':1,'EndDateTime':2}]}, [])]:
            docs[path] = document(path, cls, data, aliases)
        result = summarize(docs, [])
        levels = {l['level_id']:l for l in result['levels']}
        self.assertEqual(levels['ordinary']['entry_classification'], 'map-referenced')
        self.assertEqual(levels['event']['entry_classification'], 'event-dependent-candidate')
        self.assertEqual(levels['unknown']['reference_status'], 'no-known-entry-reference')
        self.assertTrue(result['worlds'][0]['map_flags'][0]['Disabled'])
        self.assertEqual(result['coverage']['referenced_levels'], 2)
        self.assertEqual(result['coverage']['reachable_levels'], 0)
        self.assertEqual(result['exclusions'], [])
        finding = next(f for f in result['findings'] if f['kind'] == 'level-entry-reference')
        self.assertEqual((finding['entry_kind'], finding['target'], finding['status']), ('world-map', 'missing', 'unresolved'))
        features = {f['name']:f for f in result['features']}
        self.assertEqual(features['PlantType:sunflower']['cases'], [levels['ordinary']['case_id']])
        self.assertEqual(features['ZombieType:unmapped']['obligation'], 'unmapped-candidate')

    def test_duplicate_aliases_remain_ambiguous(self):
        docs = {'packages/levels/x.rton': dict(path='packages/levels/x.rton', source={}, extraction_error=None,
            objects=[dict(index=i, aliases=['same'], objclass='LevelDefinition' if i == 0 else 'UnknownModule',
                          data=dict(Modules=['RTID(same@CurrentLevel)']) if i == 0 else {}) for i in range(2)])}
        result = summarize(docs, [])
        self.assertEqual(result['unresolved_references'][0]['status'], 'ambiguous')
        self.assertTrue(any(f['kind'] == 'duplicate-alias' for f in result['findings']))

    def test_prefix_branch_keeps_outer_prefix(self):
        # AB, AC and D share an outer branch; repeated outer pointers must
        # preserve the shorter prefix rather than incorrectly produce AD.
        words = [ord('A') | (11 << 8), ord('B') | (6 << 8), 0, 0, 0, 1,
                 ord('C') | (11 << 8), 0, 0, 1, 1, ord('D'), 0, 0, 2, 1]
        files = packet_files(struct.pack('<' + 'I' * len(words), *words))
        self.assertEqual([f['path'] for f in files], ['ab', 'ac', 'd'])


if __name__ == '__main__':
    unittest.main()
