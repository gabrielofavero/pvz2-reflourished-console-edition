"""Silent Phase 0 integration checks; no assets, audio, or external packages.

Each run is short and bounded. Keep durable reports; remove owned test scratch.
"""
import json
import os
from pathlib import Path
import subprocess
import sys
import time
import unittest
from unittest.mock import patch

import compatibility_audit as audit
import audit_process as process

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / 'scripts/compatibility-audit.ps1'

def wait_for(run, predicate, seconds=60):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        status = audit.read(run / 'status.json')
        if predicate(status):
            return status
        time.sleep(.05)
    raise AssertionError(f'Bounded test deadline: {run}; {status}')

class AuditTests(unittest.TestCase):
    runs = []

    def start(self, cases, **overrides):
        cfg = dict(audit.DEFAULTS, Root=str(ROOT), WorkRoot=str(ROOT.anchor + 'audit-test-work'),
                   Assets=str(ROOT / 'out/nonexistent-assets'), Suite='self-test', Case=cases,
                   CaseTimeoutSeconds=2, StageTimeoutSeconds=2)
        cfg.update(overrides)
        result, code = audit.start(cfg)
        run = Path(result['receipt']['run_path'])
        self.runs.append(run)
        self.assertEqual(code, 0, result)
        self.assertEqual(result['receipt']['startup_confirmation'], 'confirmed')
        return run

    def test_crash_timeout_and_continuation(self):
        run = self.start(['pass', 'crash', 'hang', 'fail'])
        s = wait_for(run, lambda s: s['state'] in audit.TERMINAL)
        self.assertEqual(s['state'], 'completed')
        self.assertEqual(s['verdict'], 'fail')
        self.assertEqual(s['final_exit_code'], 2)
        self.assertEqual([r['outcome'] for r in audit.results(run)], ['passed', 'failed', 'timed-out', 'failed'])
        self.assertFalse(any((run / 'scratch').rglob('pp.dat')))

    def test_cancel_and_resume_preserves_completed_attempt(self):
        run = self.start(['pass', 'slow'], CaseTimeoutSeconds=20, StageTimeoutSeconds=20)
        wait_for(run, lambda s: s.get('active_cases') and s['active_cases'][0]['case_id'] == 'slow')
        result, code = audit.manage(dict(Root=str(ROOT), Action='Cancel', RunId=run.name))
        self.assertEqual(code, 0)
        self.assertTrue(result['cancellation_requested'])
        wait_for(run, lambda s: s['state'] == 'cancelled')
        result, code = audit.manage(dict(Root=str(ROOT), Action='Resume', RunId=run.name))
        self.assertEqual(code, 0, result)
        s = wait_for(run, lambda s: s['state'] in audit.TERMINAL)
        self.assertEqual(s['verdict'], 'pass')
        self.assertEqual([r['attempt'] for r in audit.results(run) if r['case_id'] == 'pass'], [1])
        self.assertEqual([r['attempt'] for r in audit.results(run) if r['case_id'] == 'slow'], [1, 2])

    def test_hard_kill_job_descendants_and_event_recovery(self):
        run = self.start(['pass', 'child'], CaseTimeoutSeconds=4, StageTimeoutSeconds=30)
        s = wait_for(run, lambda s: (run / 'cases/child/1/child.json').exists())
        active = s['active_cases'][0]
        child = audit.read(run / 'cases/child/1/child.json')
        subprocess.run(['taskkill', '/PID', str(s['supervisor']['pid']), '/F'], stdout=subprocess.DEVNULL, check=True)
        wait_for(run, lambda _: not process.alive(s['supervisor']))
        with (run / 'events.ndjson').open('ab') as f:
            f.write(b'{"partial":')
        recovered = audit.recover(run)
        self.assertEqual(recovered['state'], 'interrupted')
        self.assertFalse(process.alive(active['process']))
        self.assertFalse(process.alive(child))
        self.assertEqual(audit.results(run)[0]['outcome'], 'passed')
        self.assertEqual(audit.results(run)[1]['outcome'], 'interrupted')
        self.assertFalse((run / 'scratch').exists())
        # Deliberately mutate a frozen input identity; resume must reject it.
        manifest = audit.read(run / 'run.json')
        original_fingerprint = manifest['source']['fingerprint']
        manifest['source']['fingerprint'] = 'changed'
        audit.atomic(run / 'run.json', manifest)
        with self.assertRaisesRegex(RuntimeError, 'fingerprint changed'):
            audit.manage(dict(Root=str(ROOT), Action='Resume', RunId=run.name))
        manifest['source']['fingerprint'] = original_fingerprint
        audit.atomic(run / 'run.json', manifest)
        result, code = audit.manage(dict(Root=str(ROOT), Action='Resume', RunId=run.name))
        self.assertEqual(code, 0, result)
        wait_for(run, lambda s: s['state'] == 'completed')
        self.assertEqual([r['attempt'] for r in audit.results(run) if r['case_id'] == 'pass'], [1])
        self.assertEqual([r['attempt'] for r in audit.results(run) if r['case_id'] == 'child'], [1, 2])

    def test_blocked_preflight_never_passes(self):
        cfg = dict(audit.DEFAULTS, Root=str(ROOT), WorkRoot=ROOT.anchor + 'audit-test-work',
                   Assets=str(ROOT / 'out/missing'), Suite='all-level-load')
        result, code = audit.start(cfg)
        self.runs.append(Path(result['receipt']['run_path']))
        self.assertEqual(code, 3)
        self.assertEqual(result['status']['verdict'], 'incomplete')
        self.assertEqual(result['status']['planned'], 0)
        with self.assertRaisesRegex(RuntimeError, 'Invalid/duplicate'):
            audit.prepare(self.runs[-1], dict(cfg, Suite='self-test', Case=[]))

    def test_evidence_limit_is_explicit(self):
        run = self.start(['flood'], CaseTimeoutSeconds=20, StageTimeoutSeconds=20)
        s = wait_for(run, lambda s: s['state'] in audit.TERMINAL)
        self.assertEqual(s['state'], 'blocked')
        self.assertIn('limit exceeded', audit.results(run)[0]['finding'])
        self.assertEqual((run / 'cases/flood/1/probe.stdout.log').stat().st_size, 10 * 1024**2)

    def test_input_hashes_read_pins_and_reused_pid(self):
        owned = ROOT / 'out/compatibility-audit-test-inputs'
        owned.mkdir(exist_ok=True)
        path = owned / 'input.txt'
        path.write_text('before')
        manifest = dict(source=audit.source(ROOT), config=dict(Root=str(ROOT)), cases=[],
                        inputs=[dict(path=str(path), size=6, sha256=audit.digest(path))])
        audit.verify(manifest)
        handle = process.pin(path)
        try:
            with self.assertRaises(PermissionError):
                path.write_text('after!')
        finally:
            process.close(handle)
        path.write_text('after!')
        with self.assertRaisesRegex(RuntimeError, 'Input hash changed'):
            audit.verify(manifest)
        wrong = dict(process.identity())
        wrong['created'] += 1
        self.assertFalse(process.alive(wrong))
        audit.clean(owned, ROOT / 'out')

    def test_detached_input_preparation(self):
        owned = ROOT / 'out/compatibility-audit-preparation-test'
        owned.mkdir(exist_ok=True)
        path = owned / 'fixture.txt'
        path.write_text('frozen fixture')
        try:
            inputs = [dict(path=str(path), size=path.stat().st_size, sha256=None)]
            with patch.object(audit, 'prepare', return_value=([dict(id='pass', fake='pass')], inputs)):
                run = self.start(['pass'])
            s = wait_for(run, lambda s: s['state'] in audit.TERMINAL)
            self.assertEqual(s['verdict'], 'pass', s)
            manifest = audit.read(run / 'run.json')
            self.assertEqual(manifest['inputs'][0]['sha256'], audit.digest(path))
            self.assertIn('inputs_frozen_utc', manifest)
        finally:
            audit.clean(owned, ROOT / 'out')

    def test_fresh_powershell_wrapper_outside_repository(self):
        # The PowerShell launcher exits before the worker completes.
        command = f". '{ROOT / 'dev.ps1'}' -WorkRoot '{ROOT.anchor}audit-test-work'; $before=(Get-Location).Path; $r=audit-game -Suite self-test -Case @('pass','slow') -CaseTimeoutSeconds 20 -StageTimeoutSeconds 20; if ((Get-Location).Path -ne $before) {{ throw 'cwd changed' }}; $r | ConvertTo-Json -Depth 20 -Compress"
        completed = subprocess.run(['powershell.exe', '-NoProfile', '-Command', command], cwd=os.environ['TEMP'], capture_output=True, text=True, timeout=15)
        self.assertEqual(completed.returncode, 0, completed.stderr)
        value = json.loads(completed.stdout)
        run = Path(value['receipt']['run_path'])
        self.runs.append(run)
        self.assertEqual(audit.read(run / 'run.json')['config']['WorkRoot'], ROOT.anchor + 'audit-test-work')
        self.assertTrue(process.alive(value['receipt']['process']))
        query = subprocess.run(['powershell.exe', '-NoProfile', '-File', str(SCRIPT), '-Action', 'Report', '-RunId', run.name], cwd=os.environ['TEMP'], capture_output=True, text=True, timeout=20)
        self.assertEqual(query.returncode, 0, query.stderr)
        s = wait_for(run, lambda s: s['state'] in audit.TERMINAL)
        self.assertEqual(s['verdict'], 'pass')

    @classmethod
    def tearDownClass(cls):
        for run in cls.runs:
            try:
                s = audit.read(run / 'status.json')
                if s['state'] not in audit.TERMINAL:
                    audit.atomic(run / 'cancel.json', dict(requested_utc=audit.utc()))
                    wait_for(run, lambda s: s['state'] in audit.TERMINAL, seconds=5)
                audit.clean(run / 'scratch', run)
                # Flood bytes are regenerable failure injection, retain only the finding.
                for p in run.glob('cases/flood/*/probe.stdout.log'):
                    p.unlink()
            except Exception:
                pass

if __name__ == '__main__':
    unittest.main()
