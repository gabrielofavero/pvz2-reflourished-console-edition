"""Phase 7 failure groups, context matching, and measured gate regressions."""
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import compatibility_audit as audit
from audit_triage import build_triage, baseline_snapshot, enrich_events


class TriageTests(unittest.TestCase):
    def test_incremental_journal_append_and_recovery(self):
        with tempfile.TemporaryDirectory() as owned:
            run = Path(owned)
            audit.append(run, 'first')
            self.assertEqual(len(audit.events(run)), 1)
            audit.append(run, 'second')
            self.assertEqual(len(audit.events(run)), 2)
            with (run / 'events.ndjson').open('ab') as stream:
                stream.write(b'{"partial":')
            self.assertEqual(len(audit.events(run)), 2)
            self.assertEqual(len(audit.events(run, repair=True)), 2)
            audit.append(run, 'third')
            self.assertEqual([e['kind'] for e in audit.events(run)], ['first','second','third'])

    def test_grouped_native_stops_preserve_assertions_and_case_provenance(self):
        cfg = dict(audit.DEFAULTS, Suite='scenario', GuestDir='C:/guest')
        cases = [dict(id='one', steps='title:a:map'), dict(id='two', steps='title:b:settings')]
        manifest = dict(config=cfg, source=dict(fingerprint='a'), cases=cases, inputs=[
            dict(path=str(Path('C:/guest/pvz2_native.dll')), sha256='dll'), dict(path=str(Path('C:/guest/pvz2_guest.img')), sha256='img')])
        identity = dict(schema=1, lane='aot', native_sha256='dll', image_sha256='img', modules=[
            dict(name='lib.so', sha256='library', base=0x1000, segments=[dict(executable=True, offset=0, filesz=32)])])
        events = list(enrich_events(['audit stage: play', 'audit host: kind=dispatch-miss pc=0x1004 lr=0x1008 svc=0 name=dispatch'], manifest, identity))
        attempts = [dict(case_id=c['id'], attempt=1, outcome='failed', finding='stop', milestones=[], evidence='cases/'+c['id']+'/1', native_findings=events) for c in cases]
        triage = build_triage('run', manifest, attempts)
        self.assertEqual(len(triage['groups']), 1)
        group = triage['groups'][0]
        self.assertEqual(group['signature']['library_sha256'], 'library')
        self.assertEqual(group['signature']['offset'], '4')
        self.assertEqual(group['rerun']['case_ids'], ['one', 'two'])
        self.assertEqual(len(group['hints']), 2)
        self.assertNotEqual(group['cases'][0]['expected'], group['cases'][1]['expected'])

    def test_baseline_requires_fresh_passes_and_matching_context(self):
        cfg = dict(audit.DEFAULTS, Suite='scenario')
        cases = [dict(id=x, steps='title:a:map') for x in ('fixed','known','new','changed')]
        manifest = dict(config=cfg, source=dict(fingerprint='a'), cases=cases, inputs=[])
        previous = [dict(case_id=c['id'], attempt=1, outcome='failed' if c['id'] != 'new' else 'passed', finding='first failure') for c in cases]
        baseline = baseline_snapshot(manifest, previous, 'old', {c['id'] for c in cases})
        current = dict(manifest, source=dict(fingerprint='b'), cases=[dict(c, steps='title:b:map') if c['id']=='changed' else c for c in cases])
        results = [dict(case_id=c['id'], attempt=1, outcome='passed' if c['id']=='fixed' else 'failed', finding='first failure') for c in cases]
        report = build_triage('new', current, results, baseline)
        self.assertEqual([c['case_id'] for c in report['changes']], ['fixed'])
        classifications = {c['case_id']: c['classification'] for g in report['groups'] for c in g['cases']}
        self.assertEqual(classifications, dict(known='known', new='new', changed='inconclusive'))
        report = build_triage('new', current, results[:-1], baseline)
        self.assertFalse(any(c['case_id'] == 'changed' for g in report['groups'] for c in g['cases']))

    def test_smoke_gate_requires_gameplay_and_current_artifact_identity(self):
        with tempfile.TemporaryDirectory() as owned:
            run = Path(owned)
            guest = run / 'guest'; guest.mkdir()
            for name in ('pvz2_native.dll','pvz2_guest.img'):
                (guest / name).write_bytes(name.encode())
            probe = run / 'probe.exe'; probe.write_bytes(b'probe')
            manifest = dict(config=dict(audit.DEFAULTS, Suite='smoke', SmokeScenario=True, GuestDir=str(guest), Probe=str(probe)),
                            source=dict(revision='r',fingerprint='f'), cases=[dict(id=c) for c in audit.SMOKE_CASES],
                            inputs=[dict(path=str(p),sha256=audit.digest(p)) for p in [*guest.iterdir(), probe]])
            audit.atomic(run / 'run.json', manifest)
            audit.atomic(run / 'status.json', dict(state='completed', verdict='pass', run_active_seconds=40))
            for case in audit.SMOKE_CASES:
                audit.append(run, 'case-result', result=dict(case_id=case, attempt=1, outcome='passed', resources=dict(final_sample=True, elapsed_seconds=10),
                             played_levels=['egypt6'] if case=='ordinary-play' else [], won_levels=['egypt6'] if case=='ordinary-play' else []))
            config = dict(Root=str(run), GateMaxSeconds=60)
            with patch.object(audit, 'source', return_value=manifest['source']):
                self.assertEqual(audit.smoke_gate(run, config)[1], 0)
                self.assertEqual(audit.smoke_gate(run, dict(config, GateMaxSeconds=30))[1], 2)
                (guest / 'pvz2_native.dll').write_bytes(b'changed')
                self.assertEqual(audit.smoke_gate(run, config)[1], 3)

    def test_coverage_counts_only_ordered_observed_transitions(self):
        cases = [dict(id='case', fixture_kind='replay', steps='title:a:map,map:b:title,title:a:map')]
        result = dict(case_id='case', outcome='failed', milestones=['map'], native_board_ids=['egypt6'])
        detail = audit.coverage_detail(cases, {'case': result}, None)
        self.assertEqual(detail['transitions']['title -> map'], dict(planned=2, observed=1, passed=0))
        self.assertEqual(detail['fixture_outcomes']['replay'], {'failed':1})


if __name__ == '__main__':
    unittest.main()
