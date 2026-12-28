"""Silent audit runner integration checks; no assets, audio, or external packages.

Each run is short and bounded. Keep durable reports; remove owned test scratch.
"""
import json
import ctypes
from contextlib import ExitStack, redirect_stdout
import importlib.util
import io
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import tarfile
import time
import unittest
from unittest.mock import patch

import compatibility_audit as audit
import audit_process as process
import run_audit as terminal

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

    def test_detached_triage_exports_reproducible_group(self):
        run = self.start(['pass', 'fail'], CaseTimeoutSeconds=30, StageTimeoutSeconds=30)
        state = wait_for(run, lambda s: s['state'] in audit.TERMINAL)
        self.assertEqual(state['verdict'], 'fail')
        triage = audit.read(run / 'triage.json')
        self.assertEqual(len(triage['groups']), 1)
        group = triage['groups'][0]
        self.assertEqual(group['rerun']['case_ids'], ['fail'])
        path = run / 'triage' / group['id'] / 'rerun.json'
        request = audit.expand_rerun_request(dict(Root=str(ROOT), RerunManifest=str(path)))
        self.assertEqual(request['Suite'], 'self-test')
        self.assertEqual(request['Case'], ['fail'])
        self.assertEqual(request['BaselineRunId'], run.name)
        self.assertTrue((path.parent / 'hint-candidates.json').is_file())

    def test_resource_sampling_and_private_attempt_environment(self):
        run = self.start(['isolation', 'isolation-second'], CaseTimeoutSeconds=30, StageTimeoutSeconds=30,
                         CaseMemoryBudgetMB=256)
        status = wait_for(run, lambda s: s['state'] in audit.TERMINAL)
        self.assertEqual(status['verdict'], 'pass')
        attempts = audit.results(run)
        self.assertEqual(len(attempts), 2)
        for attempt in attempts:
            resource = attempt['resources']
            self.assertTrue(resource['final_sample'])
            self.assertGreater(resource['peak_job_commit_bytes'], 0)
            self.assertGreater(resource['write_bytes'], 0)
            private = audit.read(run / attempt['evidence'] / 'isolation.json')
            self.assertIn(run / 'scratch' / attempt['case_id'] / '1', Path(private['temp']).parents)
            self.assertFalse(Path(private['temp']).exists())
        performance = audit.read(run / 'performance.json')
        self.assertEqual(performance['measured_attempts'], 2)
        self.assertEqual(performance['case_memory_budget_mb'], 256)
        self.assertGreater(performance['peak_job_commit_bytes'], 0)
        self.assertFalse((run / 'scratch').exists())

    def test_scratch_budget_counts_only_private_copies(self):
        root = ROOT / 'out' / 'fixture-budget'
        fixture = root / 'checkpoint'
        canonical = root / audit.OBB_REL
        startup = root / 'startup.tar'
        paths = {fixture / 'No_Backup/pp.dat': 10, fixture / 'No_Backup/1.5.0.main.tar': 100,
                 fixture / 'Android/data/save': 20, canonical: 1000, startup: 40}
        cfg = dict(audit.DEFAULTS, Obb=str(canonical), StartupCdnArchive=str(startup))
        manifest = dict(config=cfg, inputs=[dict(path=str(p), size=n) for p, n in paths.items()])
        self.assertEqual(audit.scratch_requirement(manifest, dict(fixture=str(fixture))), 70)
        cfg['Obb'] = str(root / 'renamed.obb')
        manifest['inputs'].append(dict(path=cfg['Obb'], size=1000))
        self.assertEqual(audit.scratch_requirement(manifest, dict(fixture=str(fixture))), 1070)

    def test_disk_budget_aggregates_same_volume_and_remaining_headroom(self):
        config = dict(audit.DEFAULTS, Root=str(ROOT), WorkRoot=str(ROOT / 'work'), ArtifactBudgetMB=16)
        with patch.object(audit, 'tree_size', return_value=1024), \
                patch.object(audit.tempfile, 'gettempdir', return_value=str(ROOT / 'tmp')), \
                patch.object(audit.shutil, 'disk_usage', return_value=type('Disk', (), {'free': 10 * 1024**3})()):
            value = audit.storage(config, extra=2048, run=ROOT / 'out')
            self.assertEqual(len(value['volumes']), 1)
            self.assertEqual(value['remaining_artifact_bytes'], 16 * 1024**2 - 1024)
            self.assertEqual(next(iter(value['volumes'].values()))['required_free_bytes'],
                             1024**3 + 512 * 1024**2 + 16 * 1024**2 - 1024)
            with self.assertRaisesRegex(RuntimeError, 'Artifact budget insufficient'):
                audit.storage(config, extra=16 * 1024**2, run=ROOT / 'out')


    def test_detached_inventory_publishes_discovery_without_runtime_credit(self):
        spec = importlib.util.spec_from_file_location('inventory_fixtures', ROOT / 'tools/test-content-inventory.py')
        fixtures = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(fixtures)
        with tempfile.TemporaryDirectory(prefix='audit-inventory-', dir=ROOT / 'out') as directory, ExitStack() as cleanup:
            owned = Path(directory)
            obb, startup = owned / 'input.obb', owned / 'startup.tar'
            data = fixtures.rton(dict(objects=[dict(objclass='LevelDefinition', objdata=dict(Name='fixture'))]))
            obb.write_bytes(fixtures.rsb([('PACKAGES\\LEVELS\\FIXTURE.RTON', data)]))
            with tarfile.open(startup, 'w') as archive:
                member = tarfile.TarInfo('levels/fixture.rton')
                member.size = len(data)
                archive.addfile(member, io.BytesIO(data))
            run = self.start(['inventory'], Suite='inventory', Obb=str(obb), StartupCdnArchive=str(startup),
                CaseTimeoutSeconds=30, StageTimeoutSeconds=30)
            def release_pins():
                status = audit.read(run / 'status.json')
                if status['state'] not in audit.TERMINAL:
                    audit.atomic(run / 'cancel.json', dict(requested_utc=audit.utc()))
                wait_for(run, lambda s: not process.alive(s.get('supervisor')), seconds=15)
            cleanup.callback(release_pins)
            status = wait_for(run, lambda s: s['state'] in audit.TERMINAL)
            self.assertEqual(status['verdict'], 'pass', status)
            coverage = audit.read(run / 'coverage.json')
            self.assertEqual(coverage['execution_kind'], 'static-discovery')
            self.assertEqual(coverage['discovered_levels'], 1)
            self.assertEqual(coverage['verified_routes'], 0)
            self.assertEqual(coverage['runtime_levels_attempted'], 0)
            generated = audit.read(run / 'cases/inventory/1/inventory.json')
            self.assertEqual(generated['coverage']['initialized_levels'], 0)
            self.assertTrue(all(i['sha256'] for i in generated['inputs']))
            self.assertIn('Static inventory', (run / 'report.md').read_text())
            # Terminal publication precedes releasing the supervisor's input pins.
            wait_for(run, lambda s: not process.alive(s.get('supervisor')))

    def test_snapshot_retries_remove_conflict_and_preserves_old_reader(self):
        with tempfile.TemporaryDirectory(prefix='audit-retry-', dir=ROOT / 'out') as directory:
            path = Path(directory) / 'status.json'
            audit.atomic(path, dict(state='running'))
            replace = process.replace_snapshot
            attempts = []
            def conflict_then_replace(temporary, destination):
                attempts.append(1)
                if len(attempts) == 1:
                    raise ctypes.WinError(1175)
                return replace(temporary, destination)
            with process.shared_open(path) as old, patch.object(process, 'replace_snapshot', side_effect=conflict_then_replace):
                audit.atomic(path, dict(state='completed'))
                self.assertEqual(json.loads(old.read())['state'], 'running')
            self.assertEqual(audit.read(path)['state'], 'completed')
            self.assertEqual(len(attempts), 2)
            self.assertFalse(list(Path(directory).glob('*.tmp')))

    def test_snapshot_reader_allows_atomic_replacement(self):
        with tempfile.TemporaryDirectory(prefix='audit-snapshot-', dir=ROOT / 'out') as directory:
            path = Path(directory) / 'status.json'
            audit.atomic(path, dict(state='running'))
            with process.shared_open(path) as old:
                audit.atomic(path, dict(state='completed'))
                self.assertEqual(json.loads(old.read())['state'], 'running')
                self.assertEqual(audit.read(path)['state'], 'completed')

    def test_artifact_budget_ignores_files_removed_during_sampling(self):
        with tempfile.TemporaryDirectory(prefix='audit-sampling-', dir=ROOT / 'out') as directory:
            root = Path(directory)
            (root / 'retained').write_bytes(b'evidence')
            (root / 'removed').write_bytes(b'scratch')
            original = os.stat
            def disappearing_file(path, *args, **kwargs):
                if Path(path).name == 'removed':
                    raise FileNotFoundError(path)
                return original(path, *args, **kwargs)
            with patch.object(audit.os, 'stat', side_effect=disappearing_file):
                self.assertEqual(audit.tree_size(root), len(b'evidence'))

    def test_published_worker_result_survives_supervisor_recovery(self):
        run = self.start(['child'], CaseTimeoutSeconds=30, StageTimeoutSeconds=30)
        status = wait_for(run, lambda s: (run / 'cases/child/1/child.json').exists())
        # Simulate a result published just before the worker's finally cleanup.
        audit.atomic(run / 'cases/child/1/worker.json', dict(outcome='passed', finding=None,
            milestones=['verified-destination'], requested_levels=[]))
        subprocess.run(['taskkill', '/PID', str(status['supervisor']['pid']), '/F'], stdout=subprocess.DEVNULL, check=True)
        wait_for(run, lambda _: not process.alive(status['supervisor']))
        recovered = audit.recover(run)
        self.assertEqual(recovered['state'], 'interrupted')
        self.assertEqual([r['outcome'] for r in audit.results(run)], ['passed'])
        self.assertEqual(audit.results(run)[0]['milestones'], ['verified-destination'])
        self.assertFalse((run / 'scratch').exists())

    def test_angle_dependencies_are_frozen_and_pinned(self):
        with tempfile.TemporaryDirectory(prefix='audit-angle-', dir=ROOT / 'out') as directory:
            root = Path(directory)
            for name in ('run', 'guest', 'angle', 'probe', 'fixture/No_Backup'):
                (root / name).mkdir(parents=True)
            for name in ('guest/pvz2_native.dll', 'guest/pvz2_guest.img', 'angle/libEGL.dll',
                         'angle/libGLESv2.dll', 'angle/libc++.dll', 'probe/aotprobe.exe',
                         'fixture/No_Backup/pp.dat', 'startup.tar', 'input.obb'):
                (root / name).write_bytes(b'fixture')
            catalog = root / 'routes.json'
            audit.atomic(catalog, [dict(id='settings', steps='title:menu:settings')])
            cfg = dict(audit.DEFAULTS, Root=str(ROOT), WorkRoot=str(root), Assets=str(root),
                ProfileRoot=str(root / 'fixture'), Probe=str(root / 'probe/aotprobe.exe'),
                GuestDir=str(root / 'guest'), AngleDir=str(root / 'angle'), RoutesFile=str(catalog),
                Obb=str(root / 'input.obb'), StartupCdnArchive=str(root / 'startup.tar'), Case=['settings'])
            cases, inputs = audit.prepare(root / 'run', cfg)
            dependency = root / 'angle/libc++.dll'
            self.assertIn(str(dependency), [item['path'] for item in inputs])
            audit.pin_binaries(root / 'run', dict(config=cfg))
            self.assertEqual((root / 'run/pinned/angle/libc++.dll').read_bytes(), dependency.read_bytes())
            dependency.write_bytes(b'new-build')
            self.assertEqual((root / 'run/pinned/angle/libc++.dll').read_bytes(), b'fixture')
            with self.assertRaisesRegex(RuntimeError, 'Pinned artifact changed'):
                audit.pin_binaries(root / 'run', dict(config=cfg))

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

    def test_terminal_interrupt_and_resume_keep_finished_cases(self):
        run = self.start(['pass', 'slow'], CaseTimeoutSeconds=30, StageTimeoutSeconds=30)
        wait_for(run, lambda s: s.get('active_cases') and s['active_cases'][0]['case_id'] == 'slow')
        manifest = audit.read(run / 'run.json')
        watch = terminal.watch

        def interrupt(run, stop):
            signal.raise_signal(signal.SIGINT)
            return watch(run, stop)

        with (patch.object(terminal, 'latest_campaign', side_effect=lambda _: (run, manifest, audit.recover(run))),
              patch('builtins.input', return_value=''), redirect_stdout(io.StringIO()) as output):
            with patch.object(terminal, 'watch', side_effect=interrupt):
                self.assertEqual(terminal.run_campaign(manifest['config']), 130)
            wait_for(run, lambda s: s['state'] == 'cancelled')
            self.assertIn('Stop requested', output.getvalue())
            self.assertEqual(terminal.run_campaign(manifest['config']), 0)
        self.assertEqual([r['attempt'] for r in audit.results(run) if r['case_id'] == 'pass'], [1])
        self.assertEqual([r['outcome'] for r in audit.results(run) if r['case_id'] == 'slow'], ['cancelled', 'passed'])

    def test_resume_can_finish_input_preparation_after_an_early_stop(self):
        config = audit.configuration(dict(Root=str(ROOT), WorkRoot=str(ROOT), Suite='self-test'))
        source = ROOT / 'tools/run_audit.py'
        case = dict(id='pass', fake='pass')
        item = dict(path=str(source), size=source.stat().st_size, sha256=None)
        with (patch.object(audit, 'prepare', return_value=([case], [item])),
              patch.object(audit, 'launch', side_effect=lambda run: audit.read(run / 'receipt.json'))):
            result, code = audit.start(config)
        self.assertEqual(code, 0, result)
        run = Path(result['receipt']['run_path'])
        self.runs.append(run)
        audit.finish(run, 'cancelled', final_exit_code=4)
        resumed, code = audit.manage(dict(Root=str(ROOT), Action='Resume', RunId=run.name))
        self.assertEqual(code, 0, resumed)
        status = wait_for(run, lambda s: s['state'] in audit.TERMINAL)
        self.assertEqual(status['verdict'], 'pass')
        self.assertEqual(audit.read(run / 'run.json')['inputs'][0]['sha256'], audit.digest(source))

    def test_terminal_progress_counts_only_content_obligations(self):
        scope = dict(selected=200, settled=100, planned_boots=30, observation_seconds=500,
                     outcomes={'passed': 93, 'failed': 2, 'timed-out': 1, 'blocked': 4})
        line = terminal.progress_line({'performance': {'elapsed_case_seconds': 3600}}, scope)
        self.assertIn('50.0% 100/200', line)
        self.assertIn('Pass 93  Fail 3  Blocked 4  ETA ~1h 00m', line)

    def test_terminal_restart_starts_a_new_campaign(self):
        original = ROOT / 'out/compatibility-audit/20261227T000000Z-0000000000'
        replacement = original.with_name('20261227T000001Z-0000000001')
        cfg = {'Root': str(ROOT)}
        with (patch.object(terminal, 'latest_campaign', return_value=(original, {'cases': ['case']}, {'state': 'cancelled'})),
              patch('builtins.input', return_value='restart'), patch.object(terminal, 'manage') as manage,
              patch.object(audit, 'start_request', return_value=({'receipt': {'run_path': str(replacement)}}, 0)) as start,
              patch.object(terminal, 'watch', return_value=0) as watch, redirect_stdout(io.StringIO())):
            self.assertEqual(terminal.run_campaign(cfg), 0)
        start.assert_called_once_with(cfg)
        manage.assert_not_called()
        self.assertEqual(watch.call_args.args[0], replacement)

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

    def test_recovery_rechecks_state_after_lock_contention(self):
        # A competing recovery finishes after our initial read. Waiting for its
        # real Windows lock must not overwrite the now-terminal state or events.
        with tempfile.TemporaryDirectory(prefix='audit-recovery-', dir=ROOT / 'out') as directory:
            run = Path(directory)
            audit.atomic(run / 'status.json', dict(state='running', supervisor=None))
            audit.atomic(run / 'receipt.json', dict(process=None))
            script = """
import sys, time
from pathlib import Path
import compatibility_audit as audit
import audit_process as process
run = Path(sys.argv[1])
with process.Lock(run / 'run.lock'):
    (run / 'locked').touch()
    deadline = time.monotonic() + 10
    while not (run / 'recovering').exists():
        if time.monotonic() > deadline:
            raise RuntimeError('Recovery did not reach lock acquisition')
        time.sleep(.02)
    audit.atomic(run / 'status.json', dict(state='completed', supervisor=None))
"""
            child = subprocess.Popen([sys.executable, '-c', script, str(run)],
                cwd=ROOT / 'tools', stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                stderr=subprocess.PIPE, creationflags=subprocess.CREATE_NO_WINDOW)
            try:
                wait_for(run, lambda _: (run / 'locked').exists(), seconds=10)
                real_lock = process.Lock
                def acquire(*args, **kwargs):
                    (run / 'recovering').touch()
                    return real_lock(*args, **kwargs)
                with patch.object(process, 'Lock', side_effect=acquire), patch.object(audit, 'append') as append:
                    self.assertEqual(audit.recover(run)['state'], 'completed')
                    append.assert_not_called()
                self.assertEqual(child.wait(timeout=5), 0)
            finally:
                if child.poll() is None:
                    child.kill()
                child.communicate(timeout=5)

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
        manifest = dict(source=audit.source(ROOT), config=dict(Root=str(ROOT), Suite='scenario'), cases=[],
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
