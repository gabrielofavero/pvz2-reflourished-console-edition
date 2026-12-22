"""Silent regressions for hash binding, lazy-destination review and stop evidence."""
import struct
import tempfile
import unittest
from pathlib import Path
from aot_audit import (aot_findings, digest, evidence, identity, jit_findings,
                       jit_snapshot, native_events, review, validate_review, write)


class AuditEvidenceTests(unittest.TestCase):
    def setUp(self):
        self.scratch = tempfile.TemporaryDirectory()
        self.addCleanup(self.scratch.cleanup)
        self.root = Path(self.scratch.name)
        self.elf = self.root / 'libFixture.so'
        data = bytearray(0x108)
        data[:6] = b'\x7fELF\x02\x01'
        struct.pack_into('<H', data, 18, 183)
        struct.pack_into('<Q', data, 32, 64)
        struct.pack_into('<HH', data, 54, 56, 1)
        struct.pack_into('<IIQQQQQQ', data, 64, 1, 5, 0x100, 0x1000, 0, 8, 16, 4)
        data[0x100:] = b'\x40\x05\x80\xd2\xc0\x03\x5f\xd6'
        self.elf.write_bytes(data)
        self.guest = self.root / 'guest'
        self.guest.mkdir()
        image = b'\0' * 0x1000 + data[0x100:]
        (self.guest / 'pvz2_guest.img').write_bytes(image)
        (self.guest / 'pvz2_native.dll').write_bytes(b'translation')
        self.report = self.guest / 'image-report.json'
        write(self.report, dict(base=0x5000, span=len(image), image_sha256=digest(self.guest / 'pvz2_guest.img'),
                                libraries=[dict(path=str(self.elf), base=0x5000, sha256=digest(self.elf))]))

    def test_aot_case_and_incomplete_native_evidence(self):
        provenance = identity(self.guest)
        run = self.root / 'run'
        attempt = run / 'cases/ordinary/1'
        attempt.mkdir(parents=True)
        write(run / 'run.json', dict(config=dict(Backend='aot', GuestDir=str(self.guest)), inputs=[
            dict(path=str(self.guest / name), sha256=digest(self.guest / name)) for name in ('pvz2_guest.img', 'pvz2_native.dll')]))
        write(run / 'results.json', dict(attempts=[dict(case_id='ordinary', attempt=1, evidence='cases/ordinary/1')]))
        (attempt / 'probe.stdout.log').write_text('audit stage: gameplay\naudit input: A\n'
            'audit host: kind=dispatch-miss pc=0x6004 lr=0x6000 svc=0 name=dispatch\n'
            'startup stops: miss=0x6004 undef=0x0 brk=0x0\n'
            'audit host: incomplete', encoding='ascii')
        findings = aot_findings(run, provenance)
        self.assertEqual(len(findings), 1)
        self.assertEqual(findings[0]['location']['offset'], '1004')
        self.assertEqual(findings[0]['stage'], 'gameplay')
        self.assertEqual(findings[0]['case_id'], 'ordinary')
        with self.assertRaisesRegex(ValueError, 'different'):
            aot_findings(run, dict(provenance, native_sha256='wrong'))
        bundle = self.root / 'reviewed'
        review(evidence(findings, provenance), {1}, bundle)
        validate_review(bundle, self.report)
        self.elf.write_bytes(self.elf.read_bytes() + b'changed')
        with self.assertRaisesRegex(ValueError, 'Wrong library hash'):
            validate_review(bundle, self.report)
        with self.assertRaisesRegex(ValueError, 'Library changed'):
            identity(self.guest)

    def test_jit_geometry_excludes_non_file_backed_bytes(self):
        snapshot = jit_snapshot(self.root)
        runtime, misses = self.root / 'runtime.log', self.root / 'miss.log'
        runtime.write_text('x64: code of libFixture.so: 0x9000, 0 KiB\n')
        misses.write_text('9004\n9008\n9005\n')
        findings = jit_findings(snapshot, self.root, runtime, misses, 'manual-fixture')
        self.assertEqual([f['location'] and f['location']['offset'] for f in findings], ['1004', None, None])
        runtime.write_text('x64: code of libFixture.so: 0x9000, 1 KiB\n')
        with self.assertRaisesRegex(ValueError, 'geometry'):
            jit_findings(snapshot, self.root, runtime, misses, 'manual-fixture')

    def test_host_classification_and_lookups(self):
        findings = native_events(['audit stage: title',
            'audit host: kind=offline pc=0x1 lr=0x6004 svc=5 name=Play_login',
            'audit host: kind=unsupported pc=0x2 lr=0x6004 svc=6 name=syscall.ENOSYS',
            'audit jit lookup: 0x6000', 'game startup: hooks=2/3'])
        self.assertEqual([f['kind'] for f in findings], ['offline', 'unsupported', 'jit-lookup'])
        self.assertTrue(all(f['final_hook_count'] == '2/3' for f in findings))
        with self.assertRaisesRegex(ValueError, 'Only mapped'):
            review(evidence([dict(f, lane='jit') for f in findings], {}), {1}, self.root / 'invalid')

    def test_native_exception_keeps_context_and_ignores_repeat_summaries(self):
        findings = native_events([
            'audit stage: gameplay',
            'audit host: kind=partial pc=0x1 lr=0x6004 svc=7 name=Android.log.formatting',
            'audit log repeat: count=1024 audit host: kind=partial pc=0x1 lr=0x6004 svc=7 name=Android.log.formatting',
            'audit guest exception: code=0xc0000005 entry=0x6000 cpu_pc=0x6004 lr=0x6008 native=1 host_rva=0x1234 access=0x0',
            'game startup: hooks=2/3 entry=0x6000 fault=1 svc=-1 (none)',
        ])
        self.assertEqual([f['kind'] for f in findings], ['partial', 'guest-fault'])
        fault = findings[1]
        self.assertEqual(fault['pc'], 0)
        self.assertEqual(fault['entry_pc'], 0x6000)
        self.assertEqual(fault['observed_cpu_pc'], 0x6004)
        self.assertEqual(fault['exception_code'], 0xc0000005)
        self.assertEqual(fault['host_rva'], 0x1234)


if __name__ == '__main__':
    unittest.main()
