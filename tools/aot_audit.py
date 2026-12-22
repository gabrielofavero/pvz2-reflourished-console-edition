"""Hash-bound AOT failure evidence and desktop JIT destination review.

The exporter never changes a translation or treats a discovered destination as
executed AOT coverage. Reviewed offsets are ordinary snxtl hint files.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import struct


def digest(path):
    with Path(path).open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest() if hasattr(hashlib, 'file_digest') else hash_stream(stream)


def hash_stream(stream):
    result = hashlib.sha256()
    for block in iter(lambda: stream.read(4 * 1024 * 1024), b''):
        result.update(block)
    return result.hexdigest()


def read(path):
    return json.loads(Path(path).read_text(encoding='utf-8-sig'))


def write(path, value):
    Path(path).write_text(json.dumps(value, indent=2) + '\n', encoding='utf-8')


def library(path, base=None):
    data = Path(path).read_bytes()
    if len(data) < 64 or data[:6] != b'\x7fELF\x02\x01' or struct.unpack_from('<H', data, 18)[0] != 183:
        raise ValueError(f'Expected AArch64 ELF: {path}')
    phoff = struct.unpack_from('<Q', data, 32)[0]
    size, count = struct.unpack_from('<HH', data, 54)
    if size < 56 or phoff + size * count > len(data):
        raise ValueError(f'Invalid ELF program headers: {path}')
    segments = []
    for i in range(count):
        kind, flags, offset, address, _, filesz, memsz, _ = struct.unpack_from('<IIQQQQQQ', data, phoff + i * size)
        if kind != 1:
            continue
        if filesz > memsz or offset + filesz > len(data):
            raise ValueError(f'Invalid ELF load segment: {path}')
        segments.append(dict(offset=address, file_offset=offset, filesz=filesz, memsz=memsz, executable=bool(flags & 1)))
    if not any(s['executable'] and s['filesz'] for s in segments):
        raise ValueError(f'No executable ELF bytes: {path}')
    return dict(name=Path(path).name, sha256=hashlib.sha256(data).hexdigest(), base=base, segments=segments), data


def identity(guest):
    report = read(guest / 'image-report.json')
    image = (guest / 'pvz2_guest.img').read_bytes()
    if len(image) != report['span']:
        raise ValueError('Guest image span differs from image report')
    image_hash = hashlib.sha256(image).hexdigest()
    if report.get('image_sha256') and report['image_sha256'] != image_hash:
        raise ValueError('Guest image hash differs from image report')
    built = bool(report.get('image_sha256')) and all(m.get('sha256') for m in report['libraries'])
    modules = []
    for item in report['libraries']:
        module, data = library(item['path'], item['base'])
        if item.get('sha256') and item['sha256'] != module['sha256']:
            raise ValueError(f'Library changed since image generation: {module["name"]}')
        for seg in module['segments']:
            if built or not seg['executable']:
                continue
            at = item['base'] + seg['offset'] - report['base']
            length, start = seg['filesz'], seg['file_offset']
            if at < 0 or at + length > len(image) or image[at:at+length] != data[start:start+length]:
                raise ValueError(f'Executable bytes differ from guest image: {module["name"]}')
        modules.append(module)
    if len({m['name'] for m in modules}) != len(modules):
        raise ValueError('Ambiguous library names')
    return dict(schema=1, lane='aot', provenance='build-library-hashes' if built else 'reconstructed-executable-bytes',
                image_sha256=image_hash, native_sha256=digest(guest / 'pvz2_native.dll'), modules=modules)


def locate(modules, pc):
    if pc % 4:
        return None
    matches = []
    for module in modules:
        offset = pc - module['base']
        if executable(module, offset):
            matches.append(dict(library=module['name'], library_sha256=module['sha256'], offset=f'{offset:x}'))
    return matches[0] if len(matches) == 1 else None


def executable(module, offset):
    return offset % 4 == 0 and any(s['executable'] and s['offset'] <= offset and offset + 4 <= s['offset'] + s['filesz'] for s in module['segments'])


HOST_EVENT = re.compile(r'audit host: kind=([\w-]+) pc=0x([0-9a-f]+) lr=0x([0-9a-f]+) svc=(\d+) name=(.+)')
GUEST_EXCEPTION = re.compile(r'audit guest exception: code=0x([0-9a-f]+) entry=0x([0-9a-f]+) cpu_pc=0x([0-9a-f]+) lr=0x([0-9a-f]+) native=([01]) host_rva=0x([0-9a-f]+) access=0x([0-9a-f]+)')
STOPS = re.compile(r'startup stops: miss=0x([0-9a-f]+) undef=0x([0-9a-f]+) brk=0x([0-9a-f]+)')


def native_events(lines):
    stage = action = hooks = None
    events = []
    emitted = set()
    for line in lines:
        if line.startswith('audit stage: '):
            stage = line[13:]
        elif line.startswith('guest lifecycle: ') and (stage is None or stage.startswith('lifecycle: ')):
            stage = 'lifecycle: ' + line[len('guest lifecycle: '):]
        elif line.startswith(('audit input: ', 'audit action: ')):
            action = line
        elif line.startswith('game startup:'):
            match = re.search(r'hooks=(\d+/\d+)', line)
            hooks = match.group(1) if match else None
            match = re.search(r'entry=0x([0-9a-f]+) fault=(\d+) svc=(-?\d+) \((.*?)\)', line)
            if match:
                entry, fault, service, name = match.groups()
                if int(service) >= 0 and not any(e['kind'] in ('unsupported', 'hook-failure') for e in events):
                    events.append(dict(kind='unsupported', pc=0, entry_pc=int(entry, 16), service=int(service),
                                       name=name, stage=stage, last_action=action))
                elif int(fault) and not any(e['kind'] in ('dispatch-miss', 'undefined', 'breakpoint', 'hook-failure', 'unsupported', 'guest-fault') for e in events):
                    events.append(dict(kind='guest-fault', pc=0, entry_pc=int(entry, 16), stage=stage, last_action=action))
        elif match := GUEST_EXCEPTION.fullmatch(line):
            code, entry, cpu_pc, lr, native, rva, access = match.groups()
            events.append(dict(kind='guest-fault', pc=0, entry_pc=int(entry, 16), observed_cpu_pc=int(cpu_pc, 16),
                               lr=int(lr, 16), exception_code=int(code, 16), host_rva=int(rva, 16) if native == '1' else None,
                               access=int(access, 16), stage=stage, last_action=action))
        elif match := HOST_EVENT.fullmatch(line):
            kind, pc, lr, service, name = match.groups()
            key = kind, int(pc, 16)
            emitted.add(key)
            events.append(dict(kind=kind, pc=key[1], lr=int(lr, 16), service=int(service), name=name, stage=stage, last_action=action))
        elif match := re.fullmatch(r'audit jit lookup: 0x([0-9a-f]+)', line):
            events.append(dict(kind='jit-lookup', pc=int(match.group(1), 16), stage=stage, last_action=action))
        elif match := STOPS.fullmatch(line):
            for kind, value in zip(('dispatch-miss', 'undefined', 'breakpoint'), match.groups()):
                pc = int(value, 16)
                if pc and (kind, pc) not in emitted:
                    events.append(dict(kind=kind, pc=pc, stage=stage, last_action=action))
    for event in events:
        event['final_hook_count'] = hooks
    return events


def aot_findings(run, provenance):
    manifest = read(run / 'run.json')
    backend = manifest['config']['Backend']
    if backend not in ('aot', 'jit') or provenance['lane'] != 'aot':
        raise ValueError('Expected a desktop run and its baked guest identity')
    inputs = {Path(i['path']).name: i['sha256'] for i in manifest['inputs'] if Path(i['path']).parent == Path(manifest['config']['GuestDir'])}
    for filename, key in [('pvz2_guest.img', 'image_sha256'), ('pvz2_native.dll', 'native_sha256')]:
        if inputs.get(filename) != provenance[key]:
            raise ValueError(f'Audit run has a different {filename}')
    # Read only persisted attempts. Active workers can still be writing logs.
    aggregate = read(run / 'results.json')
    attempts = aggregate['attempts'] if isinstance(aggregate, dict) else aggregate
    findings = []
    for result in attempts:
        if not result.get('evidence'):
            continue
        log = run / result['evidence'] / 'probe.stdout.log'
        if not log.is_file():
            continue
        if run.resolve() not in log.resolve().parents:
            raise ValueError('Evidence path escapes run directory')
        raw = log.read_text(errors='replace')
        lines = raw.splitlines() if raw.endswith('\n') else raw.splitlines()[:-1]
        for event in native_events(lines):
            findings.append(dict(event, lane=backend, run_id=run.name, case_id=result['case_id'], attempt=result['attempt'],
                                 location=locate(provenance['modules'], event['pc']),
                                 caller=locate(provenance['modules'], event['lr']) if event.get('lr') else None))
    return findings


def jit_snapshot(libdir):
    modules = [library(path)[0] for path in sorted(libdir.glob('*.so'))]
    if not modules:
        raise ValueError('No guest ELF libraries found')
    return dict(schema=1, lane='jit', modules=modules)


def jit_findings(snapshot, libdir, runtime, misses, case):
    if snapshot != jit_snapshot(libdir):
        raise ValueError('JIT library identities changed since capture setup')
    logged = {}
    for match in re.finditer(r'x64: code of (\S+): 0x([0-9a-fA-F]+), (\d+) KiB', runtime.read_text(errors='replace')):
        name, address, kib = match.groups()
        logged.setdefault(name, set()).add((int(address, 16), int(kib)))
    if not logged:
        raise ValueError('Missing JIT load ranges')
    modules = []
    for module in snapshot['modules']:
        ranges = logged.get(module['name'], set())
        if not ranges:
            continue
        expected = [s for s in module['segments'] if s['executable'] or module['name'] == 'libRFLib.so']
        biases = {address - (s['offset'] & ~3) for address, kib in ranges for s in expected
                  if ((s['memsz'] + 3) & ~3) >> 10 == kib}
        matches = [bias for bias in biases if {(bias + (s['offset'] & ~3), ((s['memsz'] + 3) & ~3) >> 10) for s in expected} == ranges]
        if len(matches) != 1:
            raise ValueError(f'Unmatched/ambiguous JIT load geometry: {module["name"]}')
        modules.append(dict(module, base=matches[0]))
    if set(logged) - {m['name'] for m in modules}:
        raise ValueError('Runtime log includes libraries absent from the capture snapshot')
    findings = []
    for pc in sorted({int(line.strip(), 16) for line in misses.read_text().splitlines() if line.strip()}):
        findings.append(dict(lane='jit', kind='jit-discovery', case_id=case, pc=pc, location=locate(modules, pc)))
    return findings


def evidence(findings, provenance):
    groups = {}
    numbered = [dict(f, id=i+1) for i, f in enumerate(findings)]
    for finding in numbered:
        location = finding.get('location') or finding.get('caller') or {}
        key = (finding['lane'], finding['kind'], location.get('library_sha256'),
               location.get('offset'), finding.get('name'), finding.get('stage'))
        groups.setdefault(key, []).append(finding['id'])
    return dict(schema=1, provenance=provenance, findings=numbered,
                groups=[dict(lane=key[0], kind=key[1], library_sha256=key[2], offset=key[3],
                             service=key[4], stage=key[5], finding_ids=ids) for key, ids in groups.items()])


def review(report, selected, out):
    chosen = [f for f in report['findings'] if f['id'] in selected]
    if len(chosen) != len(selected) or not chosen:
        raise ValueError('Select existing finding IDs for review')
    modules = {}
    for finding in chosen:
        loc = finding.get('location')
        if finding['kind'] not in ('dispatch-miss', 'jit-discovery', 'jit-lookup') or not loc:
            raise ValueError('Only mapped destination findings can become hints')
        name = loc['library']
        if not re.fullmatch(r'[\w.+-]+\.so', name):
            raise ValueError('Unsafe library name')
        entry = modules.setdefault(name, dict(sha256=loc['library_sha256'], offsets=[]))
        if entry['sha256'] != loc['library_sha256']:
            raise ValueError('Cannot merge different library identities')
        entry['offsets'].append(loc['offset'])
    out.mkdir(parents=True, exist_ok=False)
    for name, entry in modules.items():
        entry['offsets'] = sorted(set(entry['offsets']), key=lambda value: int(value, 16))
        (out / f'hints-{name}.txt').write_text('\n'.join(entry['offsets']) + '\n', encoding='ascii')
    write(out / 'reviewed-hints.json', dict(schema=1, modules=modules, source_findings=chosen))


def validate_review(directory, image_report):
    reviewed = read(directory / 'reviewed-hints.json')
    if reviewed['schema'] != 1:
        raise ValueError('Unsupported reviewed hint schema')
    modules = {Path(m['path']).name: m for m in read(image_report)['libraries']}
    expected = set()
    for name, entry in reviewed['modules'].items():
        if not re.fullmatch(r'[\w.+-]+\.so', name) or name not in modules:
            raise ValueError(f'Unknown/unsafe reviewed library: {name}')
        module, _ = library(modules[name]['path'])
        if module['sha256'] != entry['sha256'] or module['sha256'] != modules[name].get('sha256'):
            raise ValueError(f'Wrong library hash for reviewed hints: {name}')
        path = directory / f'hints-{name}.txt'
        expected.add(path.name)
        offsets = path.read_text().splitlines()
        if offsets != entry['offsets'] or not offsets or any(not executable(module, int(value, 16)) for value in offsets):
            raise ValueError(f'Changed or invalid executable offsets: {name}')
    if not expected or expected != {p.name for p in directory.glob('hints-*.txt')}:
        raise ValueError('Unreviewed hint file or empty manifest')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest='action', required=True)
    for action, args in {'identity': ['guest', 'out'], 'collect': ['run', 'identity', 'out'],
                         'jit-snapshot': ['libdir', 'out'], 'jit-collect': ['snapshot', 'libdir', 'runtime', 'misses', 'case', 'out'],
                         'review': ['report', 'out'], 'validate': ['directory', 'image_report']}.items():
        command = commands.add_parser(action)
        for arg in args:
            command.add_argument(arg, type=str if arg == 'case' else Path)
        if action == 'review':
            command.add_argument('--select', type=int, nargs='+', required=True)
    merge = commands.add_parser('merge')
    merge.add_argument('out', type=Path)
    merge.add_argument('reports', type=Path, nargs='+')
    args = parser.parse_args()
    if args.action == 'identity':
        write(args.out, identity(args.guest))
    elif args.action == 'collect':
        provenance = read(args.identity)
        write(args.out, evidence(aot_findings(args.run, provenance), provenance))
    elif args.action == 'jit-snapshot':
        write(args.out, jit_snapshot(args.libdir))
    elif args.action == 'jit-collect':
        provenance = read(args.snapshot)
        findings = jit_findings(provenance, args.libdir, args.runtime, args.misses, args.case)
        provenance = dict(provenance, runtime_sha256=digest(args.runtime), misses_sha256=digest(args.misses))
        write(args.out, evidence(findings, provenance))
    elif args.action == 'review':
        review(read(args.report), set(args.select), args.out)
    elif args.action == 'validate':
        validate_review(args.directory, args.image_report)
    elif args.action == 'merge':
        reports = [read(path) for path in args.reports]
        findings = [dict(finding, source_report=str(path), source_finding_id=finding['id'])
                    for path, report in zip(args.reports, reports) for finding in report['findings']]
        write(args.out, evidence(findings, [dict(path=str(path), sha256=digest(path), capture=report['provenance'])
                                            for path, report in zip(args.reports, reports)]))


if __name__ == '__main__':
    main()
