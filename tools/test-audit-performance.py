"""Silent resource comparison regression fixtures."""
import json
from pathlib import Path
import tempfile
import unittest

from audit_performance import compare
from compatibility_audit import attempt_measurements, observed, performance_summary


class PerformanceTests(unittest.TestCase):
    def setUp(self):
        self.owned = tempfile.TemporaryDirectory()
        self.addCleanup(self.owned.cleanup)
        self.root = Path(self.owned.name)

    def run_fixture(self, name, pacing='normal', surface='640x360', outcome='passed', milestone='initialized/egypt6'):
        path = self.root / name
        path.mkdir()
        manifest = dict(source=dict(fingerprint='same'), config=dict(Backend='aot', Seed=[0], Workers=1,
                        CaseMemoryBudgetMB=0, Suite='scenario', Surface=surface, Pacing=pacing),
                        inputs=[dict(path=name + '/pinned/catalog.json', original_path='catalog.json', sha256='same')],
                        cases=[dict(id='ordinary', steps='title:load:initialized/egypt6')])
        result = dict(case_id='ordinary', outcome=outcome, milestones=[milestone], resources=dict(final_sample=True,
                      elapsed_seconds=20 if pacing == 'normal' else 10), native_timing=dict(latest_frame_counters=dict(frames=60)))
        for file, content in [('run.json', manifest), ('status.json', dict(state='completed')), ('results.json', dict(attempts=[result]))]:
            (path / file).write_text(json.dumps(content), encoding='utf-8')
        return path

    def test_maximum_speed_records_verified_native_state(self):
        log = self.root / 'probe.stdout.log'
        log.write_text('audit gameplay speed: maximum\n'
                       'audit speed setting: maximum value=1.0 multiplier=4.0x divisions=5\n'
                       'audit fast-forward: active multiplier=4.0x\n', encoding='ascii')
        self.assertEqual(observed(log)['gameplay_speed'], 'maximum')
        measured = attempt_measurements(self.root)
        self.assertEqual(len(measured['speed_events']), 2)
        summary = performance_summary([measured], {'Suite': 'scenario', 'Backend': 'aot', 'Surface': '1280x720',
                                                   'GameplaySpeed': 'maximum'})
        self.assertEqual(summary['speed_configured_attempts'], 1)
        self.assertEqual(summary['fast_forward_active_attempts'], 1)

    def test_matched_pacing_and_surface_comparison(self):
        normal = self.run_fixture('normal')
        unpaced = self.run_fixture('unpaced', pacing='unpaced')
        report = compare(normal, unpaced)
        self.assertTrue(report['representative_equivalence'])
        self.assertEqual(report['cases'][0]['speed_ratio'], 2)
        smaller = self.run_fixture('large', surface='1280x720')
        self.assertTrue(compare(smaller, normal)['representative_equivalence'])
        with self.assertRaisesRegex(ValueError, 'same rendering surface'):
            compare(smaller, unpaced)

    def test_failure_or_changed_milestone_grants_no_equivalence(self):
        normal = self.run_fixture('normal')
        failed = self.run_fixture('failed', pacing='unpaced', outcome='failed')
        changed = self.run_fixture('changed', pacing='unpaced', milestone='initialized/wrong')
        for experiment in (failed, changed):
            result = compare(normal, experiment)
            self.assertFalse(result['representative_equivalence'])
            self.assertIsNone(result['cases'][0]['speed_ratio'])

    def test_unfinished_or_wrong_provenance_is_blocked(self):
        normal = self.run_fixture('normal')
        variant = self.run_fixture('variant', pacing='unpaced')
        manifest = json.loads((variant / 'run.json').read_text())
        manifest['inputs'][0]['sha256'] = 'changed'
        (variant / 'run.json').write_text(json.dumps(manifest))
        with self.assertRaisesRegex(ValueError, 'identical source'):
            compare(normal, variant)
        (variant / 'status.json').write_text('{"state":"running"}')
        with self.assertRaisesRegex(ValueError, 'finish execution'):
            compare(normal, variant)


if __name__ == '__main__':
    unittest.main()
