"""Phase 0 durable, single-worker replay supervisor (Windows / Python 3.10+).

Only this process writes lifecycle events. Worker evidence is separate, and
results can be rebuilt from flushed events after an interrupted JSON update.
Exit codes: 0 pass, 2 test failure, 3 blocked, 4 cancelled, 5 interrupted,
6 supervisor failure. Management success does not imply suite success.
"""
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time
import uuid
from datetime import datetime, timezone

import audit_process as process

TERMINAL = {'completed', 'blocked', 'failed', 'cancelled', 'interrupted'}
DONE = {'passed', 'failed', 'timed-out'}
DEFAULTS = dict(Suite='smoke', Backend='aot', Seed=[0], Surface='1280x720', Workers=1,
                CaseTimeoutSeconds=120, StageTimeoutSeconds=60, TotalTimeoutSeconds=600,
                ArtifactBudgetMB=2048)

def utc():
    return datetime.now(timezone.utc).isoformat()

def read(path):
    # Windows replacement can briefly reject an open even though the old/new
    # snapshots themselves are complete; never treat that as a corrupt report.
    for attempt in range(20):
        try:
            return json.loads(Path(path).read_text(encoding='utf-8-sig'))
        except PermissionError:
            if attempt == 19:
                raise
            time.sleep(.025)

def atomic(path, value, text=False, durable=True):
    path = Path(path)
    tmp = path.with_name(path.name + '.' + uuid.uuid4().hex + '.tmp')
    try:
        with tmp.open('w', encoding='utf-8', newline='\n') as f:
            f.write(value if text else json.dumps(value, indent=2, ensure_ascii=True))
            f.flush()
            if durable:
                os.fsync(f.fileno())
        # Readers can briefly hold an old snapshot on Windows.
        for attempt in range(20):
            try:
                os.replace(tmp, path)
                break
            except PermissionError:
                if attempt == 19:
                    raise
                time.sleep(.025)
    finally:
        tmp.unlink(missing_ok=True)

def digest(path, progress=None):
    h = hashlib.sha256()
    with Path(path).open('rb') as f:
        for block in iter(lambda: f.read(4 * 1024 * 1024), b''):
            h.update(block)
            if progress:
                progress(f.tell())
    return h.hexdigest()

def source(root):
    def git(*args):
        return subprocess.check_output(['git', '-C', str(root), *args], stderr=subprocess.DEVNULL)
    revision = git('rev-parse', 'HEAD').decode().strip()
    # HEAD identifies clean tracked bytes. Hash only changed and untracked
    # working-tree files; do not reread megabytes of unchanged artwork.
    paths = sorted(set((git('diff', 'HEAD', '--name-only', '-z', '--no-renames') +
                        git('ls-files', '-z', '--others', '--exclude-standard')).split(b'\0')) - {b''})
    h = hashlib.sha256()
    h.update(revision.encode())
    for raw in paths:
        p = root / os.fsdecode(raw)
        h.update(raw + b'\0' + (digest(p).encode() if p.is_file() else b'deleted') + b'\0')
    return dict(revision=revision, fingerprint=h.hexdigest())

def safe_dir(path, parent):
    """Containment and every existing ancestor checked before recursive removal."""
    path, parent = Path(os.path.abspath(path)), Path(os.path.abspath(parent))
    if path == parent or parent not in path.parents:
        raise RuntimeError(f'Unsafe owned path: {path}')
    for p in [path, *path.parents]:
        if p.exists() and (p.is_symlink() or getattr(p.lstat(), 'st_file_attributes', 0) & 0x400):
            raise RuntimeError(f'Reparse point in owned path: {p}')
    # Also reject junctions inside a tree; never follow a redirected cleanup.
    if path.exists():
        for base, dirs, files in os.walk(path, followlinks=False):
            for name in dirs + files:
                p = Path(base) / name
                if p.is_symlink() or getattr(p.lstat(), 'st_file_attributes', 0) & 0x400:
                    raise RuntimeError(f'Reparse point in owned tree: {p}')
    return path

def clean(path, parent):
    path = safe_dir(path, parent)
    if path.exists():
        shutil.rmtree(path)

def commands(root, run_id):
    quote = lambda s: "'" + str(s).replace("'", "''") + "'"
    return dict(dot_source='. ' + quote(root / 'dev.ps1'),
                **{a.lower(): f'audit-game -Action {a} -RunId {quote(run_id)}' for a in ('Status', 'Report', 'Cancel', 'Resume')},
                standalone={a.lower(): f'& {quote(root / "scripts/compatibility-audit.ps1")} -Action {a} -RunId {quote(run_id)}'
                            for a in ('Status', 'Report', 'Cancel', 'Resume')})

def append(run, kind, **data):
    record = dict(utc=utc(), kind=kind, **data)
    with (run / 'events.ndjson').open('ab') as f:
        f.write(json.dumps(record, ensure_ascii=True).encode() + b'\n')
        f.flush()
        os.fsync(f.fileno())

def events(run, repair=False):
    path = run / 'events.ndjson'
    if not path.exists():
        return []
    data = path.read_bytes()
    records, valid = [], 0
    for line in data.splitlines(keepends=True):
        try:
            if not line.endswith(b'\n'):
                raise ValueError('truncated')
            records.append(json.loads(line))
            valid += len(line)
        except ValueError:
            if valid + len(line) != len(data):
                raise RuntimeError('Corrupt event before final record; recovery requires inspection')
            if repair:
                atomic(run / ('truncated-event-' + uuid.uuid4().hex + '.txt'), line.decode(errors='replace'), text=True)
                with path.open('r+b') as f:
                    f.truncate(valid)
                    f.flush()
                    os.fsync(f.fileno())
            break
    return records

def results(run):
    return [e['result'] for e in events(run) if e['kind'] == 'case-result']

def snapshot(run, state=None, **updates):
    status_path = run / 'status.json'
    s = read(status_path) if status_path.exists() else {}
    if state:
        s['state'] = state
    s.update(updates)
    s['heartbeat_utc'] = utc()
    s['last_persisted_event'] = len(events(run))
    atomic(status_path, s)
    return s

def publish(run, status=None):
    manifest, s, attempts = read(run / 'run.json'), status or read(run / 'status.json'), results(run)
    latest = {r['case_id']: r for r in attempts}
    cases = manifest['cases']
    counts = {k: 0 for k in ('passed', 'failed', 'blocked', 'timed-out', 'cancelled', 'interrupted', 'not-run')}
    for c in cases:
        counts[latest.get(c['id'], {}).get('outcome', 'not-run')] += 1
    verdict = 'incomplete'
    if s['state'] == 'completed' and cases and not any(counts[k] for k in ('blocked', 'not-run', 'cancelled', 'interrupted')):
        verdict = 'fail' if counts['failed'] or counts['timed-out'] else 'pass'
    s.update(counts=counts, planned=len(cases), attempted=len(latest), verdict=verdict)
    atomic(run / 'results.json', dict(schema=1, attempts=attempts))
    atomic(run / 'coverage.json', dict(schema=1, lane=manifest['config']['Backend'],
        execution_kind='failure-injection-worker' if manifest['config']['Suite'] == 'self-test' else 'controller-route',
        discovered_levels=None, discovered_features=None, planned_routes=len(cases),
        verified_routes=0 if manifest['config']['Suite'] == 'self-test' else counts['passed'], outcomes=counts,
        obligations=[dict(case_id=c['id'], expected=c.get('steps'),
                          outcome=latest.get(c['id'], {}).get('outcome', 'not-run'),
                          milestones=latest.get(c['id'], {}).get('milestones', [])) for c in cases],
        omissions=['Content inventory and level/feature denominators are not implemented (Phase 1).',
                   'Route destinations do not certify gameplay completion or packaged Xbox behavior.',
                   'Phase 0 runs at normal rate with one worker; no seed injection or JIT adapter.']), durable=False)
    cmd = read(run / 'receipt.json')['commands']
    failures = [r for r in latest.values() if r['outcome'] != 'passed']
    groups = {}
    for r in failures:
        groups.setdefault(r.get('finding', r['outcome']), []).append(r['case_id'])
    elapsed = round(time.time() - manifest['created_epoch'], 1)
    lines = ['# Compatibility audit ' + run.name, '',
        f"Execution: **{s['state']}**. Verdict: **{verdict}**. " + ('Partial report.' if s['state'] != 'completed' else 'Execution finished.'), '',
        f"Suite: {manifest['config']['Suite']}; backend: {manifest['config']['Backend']}; surface: {manifest['config']['Surface']}.",
        f"Stage: {s.get('stage', 'starting')}; input preparation bytes: {s.get('input_bytes_read')}; input: {s.get('input_path')}.",
        f"Routes attempted {len(latest)}/{len(cases)}, verified {counts['passed']}/{len(cases)}. Outcomes: `{json.dumps(counts)}`.",
        f"Elapsed wall time since creation: {elapsed}s (includes stopped time). Assistance: disposable profile only; normal rate.",
        'Resource peaks and full-game inventory are not measured in Phase 0; there is no full-game coverage denominator.', '',
        f"Source: `{manifest['source']['revision']}`, fingerprint `{manifest['source']['fingerprint']}`.",
        'Exact frozen binary, fixture and asset SHA256 identities: [run.json](run.json).',
        'Attempts and achieved destinations: [results.json](results.json). Coverage gaps: [coverage.json](coverage.json).', '',
        '## Findings', '', s.get('finding') or 'No supervisor finding.']
    for finding, ids in groups.items():
        lines.append(f'- {", ".join(ids)}: {finding}')
    for r in latest.values():
        lines.append(f"- [{r['case_id']} attempt {r['attempt']}]({r['evidence']}): {r['outcome']}; destinations {r.get('milestones', [])}")
    lines += ['', '## Gaps', '',
        '- No broad level, mechanic, completion, Xbox, visual, or lifecycle certification.',
        '- No automatic AI completion integration is available. Manual resumption is required.', '',
        '## Manage this run', '', '```powershell', cmd['dot_source'], cmd['status'], cmd['report'], cmd['cancel'], cmd['resume'], '```', '',
        'Standalone alternatives:', '', '```powershell', *cmd['standalone'].values(), '```']
    atomic(run / 'report.md', '\n'.join(lines) + '\n', text=True, durable=False)
    prompt = f'Analyze compatibility audit {run.name} at {run}. Read status.json, report.md, and ai-handoff.md first. If still active, report status and end the turn without waiting. If terminal, summarize failures and coverage gaps, then continue the previously authorized work.'
    atomic(run / 'ai-handoff.md', '\n'.join(['# AI handoff', '', f'Status: {run / "status.json"}',
        f'Report: {run / "report.md"}', f'Coverage: {run / "coverage.json"}', '',
        'Read the concise status/report first. Inspect only evidence linked to relevant failures. Unfinished runs are incomplete.',
        'Automatic AI resumption is unavailable; a detached process cannot inject an AI turn.', '', prompt, '',
        '```powershell', cmd['dot_source'], cmd['status'], cmd['report'], cmd['cancel'], cmd['resume'], '```', '',
        '```powershell', *cmd['standalone'].values(), '```']) + '\n', text=True, durable=False)
    # Publish terminal state only after its report/results are ready for readers.
    atomic(run / 'status.json', s)

def finish(run, state, **updates):
    s = read(run / 'status.json')
    s.update(state=state, heartbeat_utc=utc(), last_persisted_event=len(events(run)), **updates)
    publish(run, s)

def freeze_control(run):
    control = run / 'pinned/control'
    control.mkdir(parents=True, exist_ok=True)
    for name in ('compatibility_audit.py', 'audit_process.py'):
        shutil.copyfile(Path(__file__).parent / name, control / name)

def storage(config, extra=0):
    # Account cumulatively when repository, work and TEMP share a volume.
    budgets = {}
    for loc, needed in [(config['Root'], 1024**3 + config['ArtifactBudgetMB'] * 1024**2 + extra),
                        (config['WorkRoot'], 256 * 1024**2), (tempfile.gettempdir(), 256 * 1024**2)]:
        anchor = Path(loc).anchor
        budgets[anchor] = budgets.get(anchor, 0) + needed
    for anchor, needed in budgets.items():
        free = shutil.disk_usage(anchor).free
        if free < needed:
            raise RuntimeError(f'Disk {anchor}: requires {needed} bytes, has {free}; free space before retrying')

def file_list(path):
    path = Path(path)
    if path.is_file():
        return [path]
    if not path.is_dir():
        raise RuntimeError(f'Missing prerequisite: {path}; provide an existing input (no implicit build)')
    safe_dir(path / '__containment_check__', path)
    files = sorted(p for p in path.rglob('*') if p.is_file())
    for p in files:
        safe_dir(p, path)
    return files

def prepare(run, config):
    root, work = Path(config['Root']), Path(config['WorkRoot'])
    cases, inputs = [], []
    if config['Workers'] != 1:
        raise RuntimeError('Phase 0 supports Workers=1; resource isolation must be measured before concurrency')
    if config['Backend'] != 'aot':
        raise RuntimeError('JIT audit adapter is not implemented; use Backend=aot')
    if config['Seed'] != [0]:
        raise RuntimeError('Probe has no verified seed injection; only the default seed policy [0] is supported')
    if config['Suite'] == 'self-test':
        allowed = {'pass', 'fail', 'crash', 'hang', 'child', 'slow', 'flood', 'integration'}
        selected = config['Case'] if 'Case' in config else ['pass', 'fail', 'crash', 'hang']
        if not selected or any(c not in allowed for c in selected) or len(set(selected)) != len(selected):
            raise RuntimeError('Invalid/duplicate self-test case')
        return [dict(id=c, fake=c) for c in selected], inputs
    if config['Suite'] != 'smoke':
        raise RuntimeError(f"Suite {config['Suite']} requires later inventory/scenario phases; no broad coverage claimed")
    catalog = Path(config.get('RoutesFile') or root / 'scripts/screen-audit-routes.json').absolute()
    routes = read(catalog)
    ids = [c['id'] for c in routes]
    if len(ids) != len(set(ids)) or any(not re.fullmatch('[a-z0-9]+(-[a-z0-9]+)*', i) for i in ids):
        raise RuntimeError('Route IDs must be unique lowercase identifiers')
    selected = config['Case'] if 'Case' in config else ['settings', 'title-news', 'play']
    if not selected or len(set(selected)) != len(selected) or any(i not in ids for i in selected):
        raise RuntimeError('Empty, duplicate, or unknown route selection')
    for i in selected:
        c = next(c for c in routes if c['id'] == i)
        steps = c.get('steps', '').split(',')
        if not c.get('steps') or len(steps) > 32 or any(len(s.split(':')) != 3 for s in steps):
            raise RuntimeError(f'Route {i} is manual, malformed, or exceeds the native 32-step limit')
        cases.append(c)
    if not config.get('ProfileRoot'):
        raise RuntimeError('Supply -ProfileRoot <disposable checkpoint root>; original player data is never guessed')
    config['ProfileRoot'] = str(Path(config['ProfileRoot']).absolute())
    config['Probe'] = str(Path(config.get('Probe') or work / 'dev-xbox-probe/aotprobe.exe').absolute())
    config['GuestDir'] = str(Path(config.get('GuestDir') or work / 'dev-xbox-guest').absolute())
    config['AngleDir'] = str(Path(config.get('AngleDir') or work / 'rfl-x64-portable').absolute())
    obb_name = 'main.675.com.ea.game.pvz2_rfl.obb'
    canonical = Path(os.environ['LOCALAPPDATA']) / 'PvZ2 Reflourished/sdcard/Android/obb/com.ea.game.pvz2_rfl' / obb_name
    config['Obb'] = str(Path(config.get('Obb') or (canonical if canonical.is_file() else Path(config['Assets']) / obb_name)).absolute())
    startup = config.get('StartupCdnArchive')
    if not startup and (Path(config['Assets']) / '1.5.0.main.tar').is_file():
        startup = str(Path(config['Assets']) / '1.5.0.main.tar')
    if startup:
        config['StartupCdnArchive'] = str(Path(startup).absolute())
    required = [catalog, Path(config['Probe']), Path(config['Obb'])]
    if startup:
        required.append(Path(config['StartupCdnArchive']))
    guest, angle = Path(config['GuestDir']), Path(config['AngleDir'])
    required += [guest / n for n in ('pvz2_native.dll', 'pvz2_guest.img')]
    required += [angle / n for n in ('libEGL.dll', 'libGLESv2.dll')]
    # Include DLL dependencies beside the probe; pin binaries without changing normal caches.
    required += list(Path(config['Probe']).parent.glob('*.dll'))
    for c in cases:
        profile = Path(config['ProfileRoot'])
        if c.get('profile') and not (profile / 'No_Backup').is_dir():
            if not re.fullmatch('[a-z0-9]+(-[a-z0-9]+)*', c['profile']):
                raise RuntimeError('Invalid fixture ID')
            profile /= c['profile']
        if not (profile / 'No_Backup/pp.dat').is_file():
            raise RuntimeError(f'Missing checkpoint: {profile / "No_Backup/pp.dat"}')
        if not startup and not (profile / 'No_Backup/1.5.0.main.tar').is_file():
            raise RuntimeError('Supply -StartupCdnArchive <canonical archive> or a fixture containing No_Backup/1.5.0.main.tar')
        c['fixture'] = str(profile)
        required += file_list(profile / 'No_Backup')
        if (profile / 'Android/data').exists():
            required += file_list(profile / 'Android/data')
    for p in sorted(set(required)):
        if not p.is_file():
            raise RuntimeError(f'Missing prerequisite: {p}; build explicitly or override the input')
        inputs.append(dict(path=str(p), size=p.stat().st_size, sha256=None))
    atomic(run / 'routes.json', cases)
    return cases, inputs

def verify(manifest, hash_inputs=True, progress=None):
    if source(Path(manifest['config']['Root'])) != manifest['source']:
        raise RuntimeError('Repository revision/source fingerprint changed; start a new run')
    for item in manifest['inputs']:
        p = Path(item['path'])
        if not p.is_file() or p.stat().st_size != item['size'] or (hash_inputs and digest(p, progress) != item['sha256']):
            raise RuntimeError(f'Input hash changed or missing: {p}; start a new run')
    for fixture in {c['fixture'] for c in manifest['cases'] if c.get('fixture')}:
        actual = file_list(Path(fixture) / 'No_Backup')
        if (Path(fixture) / 'Android/data').exists():
            actual += file_list(Path(fixture) / 'Android/data')
        expected = {i['path'] for i in manifest['inputs'] if Path(fixture) in Path(i['path']).parents}
        if {str(p) for p in actual} != expected:
            raise RuntimeError(f'Fixture file set changed: {fixture}; start a new run')

def launch(run):
    cmd = [sys.executable, str(run / 'pinned/control/compatibility_audit.py'), '--supervisor', str(run)]
    # BREAKAWAY is needed under launchers that put their children in a job.
    # If denied, nested jobs still allow independent lifetime on modern Windows.
    flags = subprocess.DETACHED_PROCESS | subprocess.CREATE_NEW_PROCESS_GROUP
    with (run / 'supervisor.stdout.log').open('ab') as out, (run / 'supervisor.stderr.log').open('ab') as err:
        try:
            p = subprocess.Popen(cmd, cwd=read(run / 'run.json')['config']['Root'], stdin=subprocess.DEVNULL,
                                 stdout=out, stderr=err, creationflags=flags | subprocess.CREATE_BREAKAWAY_FROM_JOB,
                                 close_fds=True)
        except OSError:
            p = subprocess.Popen(cmd, cwd=read(run / 'run.json')['config']['Root'], stdin=subprocess.DEVNULL,
                                 stdout=out, stderr=err, creationflags=flags, close_fds=True)
    receipt = read(run / 'receipt.json')
    receipt.update(process=process.identity(p.pid), launch_utc=utc(), startup_confirmation='unconfirmed')
    atomic(run / 'receipt.json', receipt)
    deadline = time.monotonic() + 10  # Below the required 30-second handshake bound.
    while time.monotonic() < deadline:
        s = read(run / 'status.json')
        if s.get('supervisor') == receipt['process']:
            receipt['startup_confirmation'] = 'confirmed'
            break
        if p.poll() is not None:
            receipt['startup_confirmation'] = 'failed'
            break
        time.sleep(.05)
    atomic(run / 'receipt.json', receipt)
    # Detachment is intentional; release the launch handle without a misleading
    # ResourceWarning when Popen is collected while the supervisor is alive.
    if p.poll() is None:
        p._child_created = False
    return receipt

def start(config):
    root = Path(config['Root'])
    run = root / 'out/compatibility-audit' / (datetime.now(timezone.utc).strftime('%Y%m%dT%H%M%SZ-') + uuid.uuid4().hex[:10])
    safe_dir(run, root / 'out')
    run.mkdir(parents=True)
    cmd = commands(root, run.name)
    receipt = dict(schema=1, run_id=run.name, run_path=str(run), created_utc=utc(), process=process.identity(),
                   startup_confirmation='not-launched', commands=cmd,
                   automatic_ai_resumption=False, resume_prompt=f'Analyze compatibility audit {run.name} at {run}; read status.json, report.md, and ai-handoff.md first.')
    atomic(run / 'receipt.json', receipt)
    manifest = dict(schema=1, created_epoch=time.time(), config=config, source=source(root), cases=[], inputs=[],
                    scenario_schema=1, parent_run=config.get('ParentRunId'), package_version=None,
                    seed_policy='uncontrolled native RNG; [0] labels default policy, not deterministic injection')
    atomic(run / 'run.json', manifest)
    snapshot(run, 'starting', active_cases=[], final_exit_code=None)
    publish(run)
    try:
        storage(config)
        cases, inputs = prepare(run, config)
        manifest.update(cases=cases, inputs=inputs)
        atomic(run / 'run.json', manifest)
        if not cases:
            raise RuntimeError('Empty case selection grants no coverage')
    except Exception as e:
        append(run, 'blocked', finding=str(e))
        finish(run, 'blocked', finding=str(e), final_exit_code=3)
        return dict(receipt=receipt, status=read(run / 'status.json')), 3
    publish(run)
    try:
        freeze_control(run)
        receipt = launch(run)
    except Exception as e:
        append(run, 'launch-failed', finding=str(e))
        finish(run, 'failed', finding=str(e), final_exit_code=6)
        return dict(receipt=read(run / 'receipt.json'), status=read(run / 'status.json')), 6
    return dict(receipt=receipt, status=read(run / 'status.json')), (6 if receipt['startup_confirmation'] == 'failed' else 0)

def recover(run):
    s = read(run / 'status.json')
    if s['state'] in TERMINAL or process.alive(s.get('supervisor')):
        return s
    receipt = read(run / 'receipt.json')
    if s['state'] == 'starting' and process.alive(receipt.get('process')):
        return s
    with process.Lock(run / 'run.lock'):
        events(run, repair=True)
        for active in s.get('active_cases', []):
            process.stop_job(active['job'])
            # Closing the supervisor's job handle kills its descendants even on hard kill.
            if process.alive(active.get('process')):
                raise RuntimeError('Owned worker is still alive; recovery cleanup deferred')
            if not any(r['case_id'] == active['case_id'] and r['attempt'] == active['attempt'] for r in results(run)):
                record_interrupted(run, active, 'interrupted', 'Supervisor terminated')
        clean(run / 'scratch', run)
        append(run, 'interrupted', finding='Supervisor identity is no longer alive')
        finish(run, 'interrupted', active_cases=[], final_exit_code=5, finding='Supervisor terminated; completed results preserved')
    return read(run / 'status.json')

def record_interrupted(run, active, outcome, finding):
    attempt_dir = run / active['evidence']
    milestones = observed(attempt_dir / 'probe.stdout.log')['reached']
    append(run, 'case-result', result=dict(case_id=active['case_id'], attempt=active['attempt'], outcome=outcome,
           finding=finding, milestones=milestones, evidence=active['evidence'], finished_utc=utc()))

def manage(config):
    if not re.fullmatch(r'[0-9]{8}T[0-9]{6}Z-[0-9a-f]{10}', config.get('RunId', '')):
        raise RuntimeError('Supply a valid -RunId from a receipt')
    run = Path(config['Root']) / 'out/compatibility-audit' / config['RunId']
    safe_dir(run, Path(config['Root']) / 'out')
    action = config['Action']
    if action == 'Run':
        code = supervise(run)
        return dict(exit_code=code), code
    s = recover(run)
    if action == 'Status':
        return dict(run_id=run.name, run_path=str(run), status=s, supervisor_alive=process.alive(s.get('supervisor'))), 0
    if action == 'Report':
        return dict(run_id=run.name, status=s, report_path=str(run / 'report.md'), report=(run / 'report.md').read_text()), 0
    if action == 'Cancel':
        if s['state'] not in TERMINAL:
            atomic(run / 'cancel.json', dict(requested_utc=utc()))
        return dict(run_id=run.name, cancellation_requested=s['state'] not in TERMINAL, status=s), 0
    if action != 'Resume':
        raise RuntimeError('Unsupported action')
    with process.Lock(run / 'run.lock', wait_seconds=3):
        s = read(run / 'status.json')
        if s['state'] not in {'interrupted', 'cancelled', 'blocked', 'failed'}:
            raise RuntimeError(f"Cannot resume state {s['state']}; inspect status or start a new run")
        manifest = read(run / 'run.json')
        if not manifest['cases']:
            raise RuntimeError('Preflight never froze a case list; fix prerequisites and start a new run')
        if any(not i['sha256'] for i in manifest['inputs']):
            raise RuntimeError('Preparation did not finish freezing input hashes; start a new run')
        # Heavy hash verification belongs to the detached supervisor, before any
        # new worker can execute; same-size edits are rejected there.
        verify(manifest, hash_inputs=False)
        (run / 'cancel.json').unlink(missing_ok=True)
        append(run, 'resume-requested')
        snapshot(run, 'starting', supervisor=None, active_cases=[], final_exit_code=None, finding=None)
    receipt = launch(run)
    return dict(receipt=receipt, status=read(run / 'status.json')), (6 if receipt['startup_confirmation'] == 'failed' else 0)

def observed(log):
    # Bounded logs are capped by the supervisor; accept only complete lines.
    text = log.read_text(errors='replace') if log.exists() else ''
    lines = text.splitlines() if text.endswith('\n') else text.splitlines()[:-1]
    return dict(reached=[s[15:] for s in lines if s.startswith('audit reached: ')],
                actions=[s[14:] for s in lines if s.startswith('audit action: ')],
                screens=[s[14:] for s in lines if s.startswith('audit screen: ')],
                native=[s for s in lines if s.startswith(('game startup:', 'startup stops:', 'guest lifecycle:', 'startup service argument:'))])

def cooperative_wait(seconds, evidence):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        if (evidence / 'stop.json').exists():
            return True
        time.sleep(.05)
    return False

def worker(run, case_id, attempt, gate):
    deadline = time.monotonic() + 15
    while not gate.exists():
        if time.monotonic() > deadline:
            return 6
        time.sleep(.02)
    manifest = read(run / 'run.json')
    c = next(c for c in manifest['cases'] if c['id'] == case_id)
    cfg = manifest['config']
    evidence = run / 'cases' / case_id / str(attempt)
    scratch = run / 'scratch' / case_id / str(attempt)
    safe_dir(scratch, run)
    scratch.mkdir(parents=True)
    try:
        if c.get('fake'):
            fake = c['fake']
            if fake == 'integration':
                with (evidence / 'validation.stdout.log').open('wb') as out, (evidence / 'validation.stderr.log').open('wb') as err:
                    code = subprocess.call([sys.executable, str(Path(cfg['Root']) / 'tools/test-compatibility-audit.py'), '-v'],
                        cwd=cfg['Root'], stdout=out, stderr=err, stdin=subprocess.DEVNULL,
                        creationflags=subprocess.CREATE_NO_WINDOW)
                atomic(evidence / 'worker.json', dict(outcome='passed' if code == 0 else 'failed',
                    finding=f'Integration suite exit {code}; see validation.stderr.log', milestones=[], test_exit_code=code))
                return code
            if fake in {'hang', 'child'}:
                if fake == 'child':
                    child = subprocess.Popen([sys.executable, '-c', 'import time;time.sleep(600)'], creationflags=subprocess.CREATE_NO_WINDOW)
                    atomic(evidence / 'child.json', process.identity(child.pid))
                if cooperative_wait(600, evidence):
                    return 4
            if fake == 'slow':
                if cooperative_wait(8, evidence):
                    return 4
            if fake == 'crash':
                os._exit(37)
            if fake == 'flood':
                (evidence / 'probe.stdout.log').write_bytes(b'x' * (10 * 1024**2))
                time.sleep(10)
            outcome = 'failed' if fake == 'fail' else 'passed'
            atomic(evidence / 'worker.json', dict(outcome=outcome, finding='Failure injection' if outcome == 'failed' else None, milestones=[]))
            return 0
        fixture = Path(c['fixture'])
        shutil.copytree(fixture / 'No_Backup', scratch / 'No_Backup')
        if cfg.get('StartupCdnArchive'):
            shutil.copyfile(cfg['StartupCdnArchive'], scratch / 'No_Backup/1.5.0.main.tar')
        if (fixture / 'Android/data').exists():
            shutil.copytree(fixture / 'Android/data', scratch / 'Android/data')
        obb_rel = Path('Android/obb/com.ea.game.pvz2_rfl/main.675.com.ea.game.pvz2_rfl.obb')
        obb = Path(cfg['Obb'])
        package_root = None
        if str(obb).lower().endswith(str(obb_rel).lower()):
            package_root = obb.parents[3]
        else:
            target = scratch / obb_rel
            target.parent.mkdir(parents=True)
            shutil.copyfile(obb, target)
        env = dict(os.environ)
        env['PATH'] = str(run / 'pinned/angle') + os.pathsep + env['PATH']
        env['PVZ2_AUDIT_SURFACE'] = cfg['Surface']
        env['PVZ2_AUDIT_PACKAGE_ROOT'] = str(package_root) if package_root else ''
        with (evidence / 'probe.stdout.log').open('wb') as out, (evidence / 'probe.stderr.log').open('wb') as err:
            p = subprocess.Popen([str(run / 'pinned/probe' / Path(cfg['Probe']).name), 'audit',
                str(run / 'pinned/guest/pvz2_native.dll'), str(run / 'pinned/guest/pvz2_guest.img'), c['steps']],
                cwd=scratch, env=env, stdout=out, stderr=err, stdin=subprocess.DEVNULL,
                creationflags=subprocess.CREATE_NO_WINDOW)
            atomic(evidence / 'probe-process.json', process.identity(p.pid))
            while p.poll() is None:
                if (evidence / 'stop.json').exists():
                    p.terminate()
                    p.wait(timeout=2)
                    break
                time.sleep(.1)
            code = p.returncode
        obs = observed(evidence / 'probe.stdout.log')
        atomic(evidence / 'checkpoints.json', obs)
        fault = next((line for line in obs['native'] if
                      (line.startswith('game startup:') and re.search(r'fault=[1-9]', line)) or
                      (line.startswith('startup stops:') and any(int(n, 16) for n in re.findall('0x([0-9a-f]+)', line)))), None)
        expected = [s.split(':')[2] for s in c['steps'].split(',')]
        passed = code == 0 and not fault and obs['reached'] == expected
        atomic(evidence / 'worker.json', dict(outcome='passed' if passed else 'failed',
            finding=fault or (None if passed else f'Probe exit {code}; expected destinations {expected}, observed {obs["reached"]}'),
            milestones=obs['reached'], probe_exit_code=code))
        return 0
    except Exception as e:
        atomic(evidence / 'worker.json', dict(outcome='blocked', finding=str(e), milestones=[]))
        return 3
    finally:
        clean(scratch, run)

def pin_binaries(run, manifest):
    cfg = manifest['config']
    if cfg['Suite'] == 'self-test':
        return
    mapping = [(Path(cfg['Probe']), run / 'pinned/probe' / Path(cfg['Probe']).name)]
    mapping += [(p, run / 'pinned/probe' / p.name) for p in Path(cfg['Probe']).parent.glob('*.dll')]
    mapping += [(Path(cfg['GuestDir']) / n, run / 'pinned/guest' / n) for n in ('pvz2_native.dll', 'pvz2_guest.img')]
    mapping += [(Path(cfg['AngleDir']) / n, run / 'pinned/angle' / n) for n in ('libEGL.dll', 'libGLESv2.dll')]
    for src, dst in mapping:
        if dst.exists():
            if not os.path.samefile(src, dst) and digest(src) != digest(dst):
                raise RuntimeError(f'Pinned artifact changed: {dst}')
            continue
        dst.parent.mkdir(parents=True, exist_ok=True)
        try:
            os.link(src, dst)
        except OSError:
            shutil.copyfile(src, dst)
        if not os.path.samefile(src, dst) and digest(src) != digest(dst):
            raise RuntimeError(f'Pin copy mismatch: {src}')

def supervise(run):
    with process.Lock(run / 'run.lock'):
        manifest = read(run / 'run.json')
        cfg = manifest['config']
        pins = []
        job, child = None, None
        started = time.monotonic()
        snapshot(run, 'running', supervisor=process.identity(), active_cases=[], finding=None, final_exit_code=None)
        append(run, 'supervisor-started', process=process.identity())
        publish(run)
        try:
            # Hold read locks on canonical inputs across verification/copy/execution.
            for item in manifest['inputs']:
                pins.append(process.pin(item['path']))
            verify(manifest, hash_inputs=False)
            storage(cfg, sum(i['size'] for i in manifest['inputs']))
            heartbeat = [0, 0]
            def preparation_progress(offset):
                now = time.monotonic()
                if (run / 'cancel.json').exists():
                    raise RuntimeError('Cancelled during input preparation')
                if now - started > cfg['TotalTimeoutSeconds']:
                    raise RuntimeError('Total budget exhausted during input preparation')
                if now - heartbeat[0] > 1:
                    snapshot(run, stage='preparing-inputs', input_bytes_read=offset)
                    heartbeat[0] = now
                if now - heartbeat[1] > 10:
                    storage(cfg)
                    publish(run)
                    heartbeat[1] = now
            if any(not i['sha256'] for i in manifest['inputs']):
                append(run, 'preparation-start')
                for item in manifest['inputs']:
                    snapshot(run, stage='hashing-input', input_path=item['path'])
                    item['sha256'] = digest(item['path'], preparation_progress)
                manifest['inputs_frozen_utc'] = utc()
                atomic(run / 'run.json', manifest)
                append(run, 'inputs-frozen')
            else:
                verify(manifest, progress=preparation_progress)
            storage(cfg, sum(i['size'] for i in manifest['inputs']))
            clean(run / 'scratch', run)
            pin_binaries(run, manifest)
            for path in (run / 'pinned').rglob('*') if (run / 'pinned').exists() else []:
                if path.is_file():
                    pins.append(process.pin(path))
            prior = results(run)
            snapshot(run, stage='cases', input_path=None, input_bytes_read=None)
            completed = {r['case_id'] for r in prior if r['outcome'] in DONE}
            terminal, exit_code = 'completed', 0
            for c in manifest['cases']:
                if (run / 'cancel.json').exists():
                    terminal, exit_code = 'cancelled', 4
                    break
                if c['id'] in completed:
                    continue
                if time.monotonic() - started >= cfg['TotalTimeoutSeconds']:
                    terminal, exit_code = 'blocked', 3
                    snapshot(run, finding='Total run budget exhausted; resume to attempt unfinished cases')
                    break
                storage(cfg)
                if tree_size(run) > cfg['ArtifactBudgetMB'] * 1024**2:
                    raise RuntimeError('Artifact budget exhausted; no further cases started')
                attempt = 1 + max([r['attempt'] for r in prior if r['case_id'] == c['id']] or [0])
                evidence = Path('cases') / c['id'] / str(attempt)
                directory = run / evidence
                directory.mkdir(parents=True)
                gate = directory / 'start.gate'
                name = 'Local\\PvZ2Audit-' + uuid.uuid4().hex
                job = process.Job(name)
                child = subprocess.Popen([sys.executable, str(Path(__file__).absolute()), '--worker', str(run), c['id'], str(attempt), str(gate)],
                    cwd=cfg['Root'], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                    creationflags=subprocess.CREATE_NO_WINDOW)
                try:
                    job.assign(child)
                except BaseException:
                    child.kill()
                    child.wait()
                    raise
                active = dict(case_id=c['id'], attempt=attempt, process=process.identity(child.pid), job=name, evidence=evidence.as_posix())
                append(run, 'case-start', **active)
                snapshot(run, active_cases=[active])
                gate.touch()
                case_start = progress = heartbeat = time.monotonic()
                last_obs = None
                outcome, finding = None, None
                while child.poll() is None:
                    now = time.monotonic()
                    obs = observed(directory / 'probe.stdout.log')
                    if obs != last_obs:
                        progress, last_obs = now, obs
                        atomic(directory / 'checkpoints.json', obs, durable=False)
                        append(run, 'stage', case_id=c['id'], observed=obs)
                    if (run / 'cancel.json').exists():
                        snapshot(run, 'cancelling')
                        # Cooperate at the supervisor boundary, then close only this owned job.
                        outcome, finding = 'cancelled', 'Cancellation requested'
                    elif now - case_start > cfg['CaseTimeoutSeconds']:
                        outcome, finding = 'timed-out', 'Case timeout; last native checkpoint in checkpoints.json'
                    elif now - progress > cfg['StageTimeoutSeconds']:
                        outcome, finding = 'timed-out', 'No native route progress within stage budget'
                    elif now - started > cfg['TotalTimeoutSeconds']:
                        outcome, finding = 'interrupted', 'Total run time budget exhausted'
                    elif any(p.stat().st_size > 8 * 1024**2 for p in directory.glob('*.log')):
                        outcome, finding = 'blocked', 'Per-log 8 MiB evidence limit exceeded; log retained without truncation'
                    elif now - heartbeat > 1:
                        storage(cfg)
                        if tree_size(run) > cfg['ArtifactBudgetMB'] * 1024**2:
                            outcome, finding = 'blocked', 'Artifact budget exceeded'
                        snapshot(run, active_cases=[dict(active, stage=obs)])
                        publish(run)
                        heartbeat = now
                    if outcome == 'cancelled':
                        atomic(directory / 'stop.json', dict(requested_utc=utc()))
                        try:
                            child.wait(timeout=2)
                        except subprocess.TimeoutExpired:
                            pass
                    if outcome:
                        break
                    time.sleep(.1)
                job.close()  # Handles timeout, guest crash and lingering descendants.
                job = None
                child.wait(timeout=10)
                clean(run / 'scratch' / c['id'], run)
                if outcome:
                    record_interrupted(run, active, outcome, finding)
                elif (directory / 'worker.json').exists():
                    result = read(directory / 'worker.json')
                    append(run, 'case-result', result=dict(result, case_id=c['id'], attempt=attempt,
                        evidence=evidence.as_posix(), finished_utc=utc()))
                    outcome = result['outcome']
                else:
                    outcome = 'failed'
                    record_interrupted(run, active, outcome, f'Worker crashed, exit {child.returncode}')
                append(run, 'cleanup', case_id=c['id'], scratch_removed=True)
                snapshot(run, active_cases=[])
                publish(run)
                if outcome in {'cancelled', 'interrupted', 'blocked'}:
                    terminal, exit_code = ('cancelled', 4) if outcome == 'cancelled' else ('blocked', 3)
                    break
            if terminal == 'completed' and any(r['outcome'] in {'failed', 'timed-out'} for r in results(run)):
                exit_code = 2
            clean(run / 'scratch', run)
            append(run, 'terminal', state=terminal, exit_code=exit_code)
            finish(run, terminal, active_cases=[], final_exit_code=exit_code, finished_utc=utc())
        except Exception as e:
            if job:
                job.close()
                job = None
            if child:
                child.wait(timeout=10)
            s = read(run / 'status.json')
            for active in s.get('active_cases', []):
                record_interrupted(run, active, 'interrupted', str(e))
            finding = str(e)
            try:
                clean(run / 'scratch', run)
            except Exception as cleanup_error:
                finding += f'; cleanup failed and scratch retained: {cleanup_error}'
                append(run, 'cleanup-failed', finding=str(cleanup_error))
            append(run, 'supervisor-error', finding=finding)
            cancelled = (run / 'cancel.json').exists()
            exit_code = 4 if cancelled else 3
            finish(run, 'cancelled' if cancelled else 'blocked', active_cases=[], final_exit_code=exit_code,
                   finding=finding, finished_utc=utc())
        finally:
            if job:
                job.close()
            for handle in pins:
                process.close(handle)
            # finish() already published a terminal report while inputs were pinned.
        return exit_code

def tree_size(path):
    return sum(p.stat().st_size for p in path.rglob('*') if p.is_file())

def main():
    if sys.argv[1:2] == ['--supervisor']:
        return supervise(Path(sys.argv[2]))
    if sys.argv[1:2] == ['--worker']:
        return worker(Path(sys.argv[2]), sys.argv[3], int(sys.argv[4]), Path(sys.argv[5]))
    try:
        cfg = dict(DEFAULTS, **{})
        cfg.update(json.load(sys.stdin))
        if isinstance(cfg.get('Case'), str):
            cfg['Case'] = [cfg['Case']]
        if isinstance(cfg.get('Seed'), int):
            cfg['Seed'] = [cfg['Seed']]
        result, code = start(cfg) if cfg.get('Action', 'Start') == 'Start' else manage(cfg)
        print(json.dumps(result, ensure_ascii=True))
        return code
    except Exception as e:
        print(json.dumps(dict(error=str(e))))
        return 6

if __name__ == '__main__':
    sys.exit(main())
