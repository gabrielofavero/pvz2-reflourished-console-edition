"""Durable, single-worker compatibility audit supervisor (Windows / Python 3.10+).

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
import stat
import subprocess
import sys
import tempfile
import time
import uuid
from datetime import datetime, timezone

import audit_process as process
from scenario_catalog import generate_level_cases, load_catalog, native_level_id, profile_progress
from content_smoke import content_plan, content_scope
from mechanic_catalog import SOURCES as MECHANIC_SOURCES, mechanic_plan, mechanic_coverage
from audit_triage import artifacts as triage_artifacts, attempt_events, baseline_snapshot, build_triage, stable_hash, identity_matches

SWEEP_SUITES = {'all-level-load', 'all-level-play', 'content-smoke'}
LOCAL_CASE_SUITES = SWEEP_SUITES | {'mechanics', 'full'}
SCENARIO_SUITES = LOCAL_CASE_SUITES | {'scenario'}
BROAD_SUITES = SWEEP_SUITES | {'full'}
SMOKE_CASES = ('menu-entry', 'menu-board-entry', 'pause-resume', 'ordinary-play')


def scenario_mode(config):
    return config['Suite'] in SCENARIO_SUITES or config.get('SmokeScenario', False)

def discovery_case(case):
    return case.get('execution_kind') == 'static-discovery'

TERMINAL = {'completed', 'blocked', 'failed', 'cancelled', 'interrupted'}
DONE = {'passed', 'failed', 'timed-out'}
DEFAULTS = dict(Suite='smoke', Backend='aot', Seed=[0], Surface='1280x720', Workers=1,
                CaseTimeoutSeconds=120, StageTimeoutSeconds=60, TotalTimeoutSeconds=600,
                ArtifactBudgetMB=2048, DiscoveryTimeoutSeconds=1800, GameplayIdleTimeoutSeconds=180,
                ExplorationSeed=0, GeneratedCases=8, ExplorationCases=4, Pacing='normal', GameplaySpeed='normal', CaseMemoryBudgetMB=0)

OBB_REL = Path('Android/obb/com.ea.game.pvz2_rfl/main.675.com.ea.game.pvz2_rfl.obb')

def utc():
    return datetime.now(timezone.utc).isoformat()

def read(path, text=False):
    # Windows replacement can briefly reject an open even though the old/new
    # snapshots themselves are complete; never treat that as a corrupt report.
    for attempt in range(40):
        try:
            with process.shared_open(path) as stream:
                value = stream.read().decode('utf-8-sig')
                return value if text else json.loads(value)
        except (PermissionError, FileNotFoundError):
            if attempt == 39:
                raise
            time.sleep(min(.01 * (attempt + 1), .1))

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
        for attempt in range(40):
            try:
                process.replace_snapshot(tmp, path)
                break
            except OSError as error:
                # ReplaceFile reports a transient sharing conflict as 1175 on
                # this filesystem, rather than Python's PermissionError.
                if getattr(error, 'winerror', None) not in (5, 32, 33, 1175) or attempt == 39:
                    raise
                time.sleep(min(.01 * (attempt + 1), .1))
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
        return subprocess.check_output(['git', '-C', str(root), *args], stderr=subprocess.DEVNULL,
                                       stdin=subprocess.DEVNULL, creationflags=subprocess.CREATE_NO_WINDOW)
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
    for attempt in range(20):
        try:
            if path.exists():
                shutil.rmtree(path)
            return
        except OSError as error:
            if (not isinstance(error, FileNotFoundError) and getattr(error, 'winerror', None) not in (5, 32, 33)) or attempt == 19:
                raise
            time.sleep(.1)

def commands(root, run_id):
    quote = lambda s: "'" + str(s).replace("'", "''") + "'"
    return dict(dot_source='. ' + quote(root / 'dev.ps1'),
                **{a.lower(): f'audit-game -Action {a} -RunId {quote(run_id)}' for a in ('Status', 'Report', 'Triage', 'Cancel', 'Resume')},
                standalone={a.lower(): f'& {quote(root / "scripts/compatibility-audit.ps1")} -Action {a} -RunId {quote(run_id)}'
                            for a in ('Status', 'Report', 'Triage', 'Cancel', 'Resume')})

def append(run, kind, **data):
    record = dict(utc=utc(), kind=kind, **data)
    with (run / 'events.ndjson').open('ab') as f:
        f.write(json.dumps(record, ensure_ascii=True).encode() + b'\n')
        f.flush()
        os.fsync(f.fileno())

_event_cache = {}


def events(run, repair=False):
    path = run / 'events.ndjson'
    if not path.exists():
        _event_cache.pop(path, None)
        return []
    info = path.stat()
    previous = _event_cache.get(path)
    # The supervisor is the only append writer. Recovery and detected
    # replacement/truncation revalidate the entire durable journal.
    reuse = (not repair and previous and previous['inode'] == info.st_ino and
             (info.st_size > previous['size'] or (info.st_size == previous['size'] and info.st_mtime_ns == previous['mtime'])))
    records, valid = (list(previous['records']), previous['valid']) if reuse else ([], 0)
    start = valid
    with path.open('rb') as stream:
        stream.seek(start)
        data = stream.read()
    for line in data.splitlines(keepends=True):
        try:
            if not line.endswith(b'\n'):
                raise ValueError('truncated')
            records.append(json.loads(line))
            valid += len(line)
        except ValueError:
            if valid + len(line) != start + len(data):
                raise RuntimeError('Corrupt event before final record; recovery requires inspection')
            if repair:
                atomic(run / ('truncated-event-' + uuid.uuid4().hex + '.txt'), line.decode(errors='replace'), text=True)
                with path.open('r+b') as f:
                    f.truncate(valid)
                    f.flush()
                    os.fsync(f.fileno())
            break
    if repair:
        _event_cache.pop(path, None)
    else:
        _event_cache[path] = dict(inode=info.st_ino, size=start + len(data), mtime=info.st_mtime_ns, valid=valid, records=records)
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

def performance_summary(attempts, config):
    resources = [r['resources'] for r in attempts if r.get('resources')]
    timings = [r['native_timing']['latest_frame_counters'] for r in attempts
               if r.get('native_timing') and r['native_timing'].get('latest_frame_counters')]
    elapsed = sum(r['elapsed_seconds'] for r in resources)
    gpu_peaks = {key: max((r.get('gpu_peaks', {}).get(key, 0) for r in resources if key in r.get('gpu_peaks', {})), default=None)
                 for key in ('engines_percent', 'dedicated_bytes', 'shared_bytes')}
    return dict(schema=1, workers=config.get('Workers', 1), pacing=config.get('Pacing', 'normal'),
                gameplay_speed=config.get('GameplaySpeed', 'normal'), surface=config['Surface'],
                speed_configured_attempts=sum(any(s.startswith('audit speed setting: maximum') for s in r.get('speed_events', [])) for r in attempts),
                fast_forward_active_attempts=sum(any(s.startswith('audit fast-forward: active') for s in r.get('speed_events', [])) for r in attempts),
                backend=config['Backend'], case_memory_budget_mb=config.get('CaseMemoryBudgetMB', 0),
                measured_attempts=len(resources), elapsed_case_seconds=round(elapsed, 3),
                attempts_per_execution_hour=round(3600 * len(resources) / elapsed, 2) if elapsed else None,
                peak_job_commit_bytes=max((r['peak_job_commit_bytes'] for r in resources), default=None),
                min_available_physical_bytes=min((r['min_available_physical_bytes'] for r in resources), default=None),
                min_available_commit_bytes=min((r['min_available_commit_bytes'] for r in resources), default=None),
                peak_sampled_artifact_bytes=max((r.get('peak_sampled_artifact_bytes', 0) for r in resources), default=None),
                cpu_seconds=round(sum(r['cpu_user_seconds'] + r['cpu_kernel_seconds'] for r in resources), 3),
                read_bytes=sum(r['read_bytes'] for r in resources), write_bytes=sum(r['write_bytes'] for r in resources),
                profile_copy_seconds=round(sum(r.get('preparation', {}).get('copy_seconds', 0) for r in attempts), 3),
                native_measured_attempts=len(timings), native_frame_counters={key: sum(t.get(key, 0) for t in timings)
                    for key in ('frames', 'input_us', 'queue_us', 'draw_us', 'capture_us', 'swap_us', 'pace_us', 'obb_bytes', 'obb_read_us', 'decompress_us')},
                gpu_measurement=dict(sampled_attempts=sum(bool(r.get('gpu_peaks')) for r in resources), peaks=gpu_peaks,
                                     semantics='sampled owned-PID WDDM counters; summed engine percentages may exceed 100'),
                concurrency_acceptance='one worker; cross-process isolation and measured resource budgets required for higher counts')


def report_identity(run, override=None):
    path = Path(override) if override else run / 'pinned/guest/aot-identity.json'
    if override and not path.is_file():
        raise RuntimeError(f'Missing requested guest identity: {path}')
    return read(path) if path.is_file() else None


def write_triage(run, manifest, attempts, terminal=False, baseline=None):
    if baseline is None and (run / 'baseline.json').is_file():
        baseline = read(run / 'baseline.json')
    report = build_triage(run.name, manifest, attempts, baseline)
    atomic(run / 'triage.json', report, durable=False)
    if terminal:
        for group in report['groups']:
            directory = run / 'triage' / group['id']
            safe_dir(directory, run)
            directory.mkdir(parents=True, exist_ok=True)
            atomic(directory / 'rerun.json', group['rerun'])
            hints = {}
            for hint in group['hints']:
                loc = hint['location']
                key = (loc['library'], loc['library_sha256'], loc['offset'])
                hints.setdefault(key, dict(hint, source_cases=[]))['source_cases'].append(hint['case_id'])
            atomic(directory / 'hint-candidates.json', dict(schema=1, provenance=report['artifacts'],
                   findings=[dict(value, id=index + 1) for index, value in enumerate(hints.values())]))
    return report


def coverage_detail(cases, latest, mechanic_report):
    fixtures, screens, tiers = {}, {}, {}
    controller_reachable = set()
    for case in cases:
        outcome = latest.get(case['id'], {}).get('outcome', 'not-run')
        fixture = case.get('fixture_kind')
        if fixture:
            counts = fixtures.setdefault(fixture, {})
            counts[outcome] = counts.get(outcome, 0) + 1
        observed = latest.get(case['id'], {})
        if 'native-level-entry' not in case.get('assistance', []) and observed.get('milestones'):
            controller_reachable.update(observed.get('native_board_ids', []))
        for index, step in enumerate((case.get('steps') or '').split(',')):
            if not step or len(step.split(':')) != 3:
                continue
            origin, _, destination = step.split(':')
            key = origin + ' -> ' + destination
            counts = screens.setdefault(key, dict(planned=0, observed=0, passed=0))
            counts['planned'] += 1
            milestones = observed.get('milestones', [])
            if index < len(milestones) and milestones[index] == destination:
                counts['observed'] += 1
                counts['passed'] += outcome == 'passed'
    if mechanic_report:
        for name, feature in mechanic_report['features'].items():
            for tier in {e['tier'] for e in feature['evidence']}:
                item = tiers.setdefault(tier, dict(observed_features=0, passed_features=0))
                item['observed_features'] += 1
                item['passed_features'] += any(e['tier'] == tier and e['outcome'] == 'passed' and not e['flaky'] for e in feature['evidence'])
    return dict(fixture_outcomes=fixtures, transitions=screens, controller_reachable_levels=sorted(controller_reachable), feature_tiers=tiers)


def publish(run, status=None, manifest=None):
    manifest, s, attempts = manifest or read(run / 'run.json'), status or read(run / 'status.json'), results(run)
    latest = {r['case_id']: r for r in attempts}
    cases = manifest['cases']
    counts = {k: 0 for k in ('passed', 'failed', 'blocked', 'timed-out', 'cancelled', 'interrupted', 'not-run')}
    for c in cases:
        counts[latest.get(c['id'], {}).get('outcome', 'not-run')] += 1
    verdict = 'incomplete'
    if s['state'] == 'completed' and cases and not any(counts[k] for k in ('blocked', 'not-run', 'cancelled', 'interrupted')):
        verdict = 'fail' if counts['failed'] or counts['timed-out'] else 'pass'
    s.update(counts=counts, planned=len(cases), attempted=len(latest), verdict=verdict)
    is_inventory = manifest['config']['Suite'] == 'inventory'
    is_scenario = scenario_mode(manifest['config'])
    is_sweep = manifest['config']['Suite'] in SWEEP_SUITES
    is_broad = manifest['config']['Suite'] in BROAD_SUITES
    is_mechanics = manifest['config']['Suite'] in ('mechanics', 'full')
    plan_only = bool(manifest['config'].get('PlanOnly'))
    mechanic_report = mechanic_coverage(manifest['config']['MechanicPlan'], cases, attempts) if is_mechanics and manifest['config'].get('MechanicPlan') else None
    denominator = manifest['config'].get('InventoryCoverage', {})
    direct = [c for c in cases if c.get('levels')]
    is_xbox = manifest['config']['Suite'] == 'xbox'
    routes = [c for c in cases if not c.get('levels') and not is_sweep and not is_inventory and manifest['config']['Suite'] not in ('self-test','xbox')]
    requested = {level for c in direct for level in latest.get(c['id'], {}).get('requested_levels', [])}
    initialized = {m[12:].split('?', 1)[0] for c in direct for m in latest.get(c['id'], {}).get('milestones', []) if m.startswith('initialized/')}
    played = {level for c in direct for level in latest.get(c['id'], {}).get('played_levels', [])}
    won = {level for c in direct for level in latest.get(c['id'], {}).get('won_levels', [])}
    lost = {level for c in direct for level in latest.get(c['id'], {}).get('lost_levels', [])}
    transitioned = {m[11:] for c in direct for m in latest.get(c['id'], {}).get('milestones', []) if m.startswith('transition/')}
    content_cases = [c for c in cases if c.get('content_smoke')]
    content_counts = {k: 0 for k in counts}
    content_categories = {}
    plants, food_counts = {}, {}
    settled = 0
    for case in content_cases:
        result = latest.get(case['id'], {})
        outcome = result.get('outcome', 'not-run')
        category = case['content_smoke']['category']
        categories = content_categories.setdefault(category, {})
        categories[outcome] = categories.get(outcome, 0) + 1
        content_counts[outcome] += 1
        settled += outcome in DONE or bool(result.get('case_local'))
        if category == 'plant':
            placement, food_state, _ = plant_observation(result.get('content_observations', ()), case['content_smoke']['target'])
            plants[case['id']] = dict(plant_placement='verified' if placement else 'not-observed', plant_food=food_state)
            food_counts[food_state] = food_counts.get(food_state, 0) + 1
    smoke_plan = manifest['config'].get('ContentSmokePlan')
    scope = smoke_plan.get('scope') if smoke_plan else None
    if scope:
        s['content_scope'] = dict(scope, selected=len(content_cases), outcomes=content_counts, settled=settled,
                                  planned_boots=smoke_plan['planned_boots'],
                                  observation_seconds=smoke_plan['selected_observation_seconds'])
    smoke_report = dict(smoke_plan, outcomes=content_counts, by_category=content_categories,
                        plant_placement_verified=sum(p['plant_placement'] == 'verified' for p in plants.values()),
                        plant_food=food_counts) if smoke_plan else None
    if content_cases:
        played.update(m[7:] for case in content_cases if latest.get(case['id'], {}).get('outcome') == 'passed'
                      for m in latest[case['id']].get('milestones', []) if m.startswith('soaked/'))
    verified_routes = sum(latest.get(c['id'], {}).get('outcome') == 'passed' for c in routes)
    inventory_summary = latest.get('inventory', {}).get('inventory') if is_inventory or is_sweep else None
    performance = performance_summary(attempts, manifest['config'])
    atomic(run / 'performance.json', performance, durable=False)
    s['performance'] = performance
    detail = coverage_detail(cases, latest, mechanic_report)
    if denominator.get('level_records') is not None:
        proven = set(detail['controller_reachable_levels']) & set(manifest['config'].get('InventoryUniqueLevelIds', []))
        detail['inventory_reachability'] = dict(controller_verified_ids=sorted(proven),
            controller_verified_definitions=len(proven), unknown_definitions=max(0, denominator['level_records'] - len(proven)))
    triage = write_triage(run, manifest, attempts, terminal=s['state'] in TERMINAL and not plan_only)
    atomic(run / 'results.json', dict(schema=1, attempts=attempts))
    atomic(run / 'coverage.json', dict(schema=1, lane=manifest['config']['Backend'], pacing=performance['pacing'],
        gameplay_speed=performance['gameplay_speed'], surface=performance['surface'],
        execution_kind='mechanic-plan' if plan_only else 'xbox-acceptance' if is_xbox else 'static-discovery' if is_inventory else ('failure-injection-worker' if manifest['config']['Suite'] == 'self-test' else ('scenario' if is_scenario else 'controller-route')),
        discovered_levels=inventory_summary['coverage']['level_records'] if inventory_summary else denominator.get('level_records'),
        discovered_features=inventory_summary['coverage']['feature_candidates'] if inventory_summary else denominator.get('feature_candidates'),
        planned_routes=len(routes), verified_routes=verified_routes, outcomes=counts,
        inventory=inventory_summary, mechanics=mechanic_report, full_plan=manifest['config'].get('FullPlan'),
        content_smoke=smoke_report, coverage_detail=detail,
        xbox_assessments=[r['xbox_assessment'] for r in attempts if r.get('xbox_assessment')],
        level_obligations_planned=sum(c.get('inventory_object') is not None and c.get('suite_origin') != 'mechanic' for c in cases),
        level_obligations_setup_blocked=sum(bool(c.get('setup_dependency')) and c.get('inventory_object') is not None and c.get('suite_origin') != 'mechanic' for c in cases),
        setup_blocked_cases=sum(bool(c.get('setup_dependency')) for c in cases),
        runtime_levels_attempted=len(requested), runtime_levels_initialized=len(initialized),
        runtime_levels_played=len(played), runtime_levels_won=len(won), runtime_levels_lost=len(lost),
        runtime_levels_completed=len(won), runtime_levels_transitioned=len(transitioned),
        inventory_denominator=denominator,
        planned_direct_levels=sorted({level for c in direct for level in c['levels']}),
        obligations=[dict(case_id=c['id'], expected=c.get('steps'),
                          execution_kind=c.get('execution_kind'), fixture_kind=c.get('fixture_kind'),
                          setup_dependency=c.get('setup_dependency'), inventory_object=c.get('inventory_object'),
                          stage_expectations=c.get('stage_expectations'), policy=c.get('policy'),
                          content_smoke=c.get('content_smoke'), batch_members=c.get('batch_members'),
                          content_batch=c.get('content_batch'), content_observations=latest.get(c['id'], {}).get('content_observations', []),
                          **plants.get(c['id'], {}),
                          source_route=c.get('source_route'), mechanic_claims=c.get('claims', []),
                          inventory_candidates=c.get('inventory_candidates', []), exploration_seed=c.get('exploration_seed'),
                          repetition_group=c.get('repetition_group'),
                          pending=latest.get(c['id'], {}).get('pending'),
                          observed_stages=latest.get(c['id'], {}).get('observed_stages', []),
                          last_meaningful=latest.get(c['id'], {}).get('last_meaningful'), assistance=c.get('assistance', []),
                          expected_saved_level=c.get('expected_saved_level'),
                          expected_created_level=c.get('expected_created_level'),
                          profile_evidence=latest.get(c['id'], {}).get('profile_evidence'),
                          played_levels=latest.get(c['id'], {}).get('played_levels', []),
                          won_levels=latest.get(c['id'], {}).get('won_levels', []),
                          lost_levels=latest.get(c['id'], {}).get('lost_levels', []),
                          outcome=latest.get(c['id'], {}).get('outcome', 'not-run'),
                          milestones=latest.get(c['id'], {}).get('milestones', [])) for c in cases],
        omissions=['Inventory-derived initialization and gameplay milestones are measured independently; entry was assisted.' if is_scenario else
                   'Static inventory is available only in Suite=inventory; no runtime level/feature coverage is established.',
                   'Native win/loss evidence is separate from reward/exit milestones. No forced outcomes are used. Wave/objective counters and entity effects beyond placement require verified native telemetry.',
                   'One worker; no verified seed injection. JIT exploration uses a lazy compiler with AOT seed entries and grants no AOT acceptance.',
                   'Unpaced runs are experimental and need matched normal-rate acceptance; modest surfaces do not certify visual layout.']), durable=False)
    cmd = read(run / 'receipt.json')['commands']
    host_counts = {}
    for result in attempts:
        for event in result.get('host_events', []):
            match = re.match(r'audit host: kind=([\w-]+) ', event)
            if match:
                kind = match.group(1)
                host_counts[kind] = host_counts.get(kind, 0) + 1
    elapsed = round(time.time() - manifest['created_epoch'], 1)
    lines = ['# Compatibility audit ' + run.name, '',
        f"Execution: **{s['state']}**. Verdict: **{verdict}**. " + ('Static planning only; no runtime case was launched.' if plan_only else 'Partial report.' if s['state'] != 'completed' else 'Execution finished.'), '',
        f"Suite: {manifest['config']['Suite']}; backend: {manifest['config']['Backend']}; surface: {manifest['config']['Surface']}.",
        f"Stage: {s.get('stage', 'starting')}; input preparation bytes: {s.get('input_bytes_read')}; input: {s.get('input_path')}.",
        f"Waiting for predecessor {s['waiting_for']} to terminate before preparing runtime inputs." if s.get('waiting_for') else '',
        (f"Discovery tasks attempted {len(latest)}/{len(cases)}; runtime routes verified 0. " if is_inventory else
         f"Content smoke: {len(played)} distinct levels observed in active gameplay. Runner outcomes including batch attempts: " if smoke_report else
         f"Scenarios attempted {len(latest)}/{len(cases)}; direct level IDs requested {len(requested)}, initialized {len(initialized)}; controller routes verified {verified_routes}/{len(routes)}; played {len(played)}, natural wins {len(won)}, losses {len(lost)}, outcome transitions {len(transitioned)}. " if is_scenario else
         f"Routes attempted {len(latest)}/{len(cases)}, verified {counts['passed']}/{len(cases)}. ") + f"Outcomes: `{json.dumps(counts)}`.",
        f"Inventory denominator: {denominator.get('level_records', 'pending discovery')}; selected level obligations: {sum(c.get('inventory_object') is not None and c.get('suite_origin') != 'mechanic' for c in cases)}; known setup dependencies: {sum(bool(c.get('setup_dependency')) for c in cases)}." if is_broad and not smoke_report else '',
        f"Full plan: {manifest['config']['FullPlan']['selected_cases']}/{manifest['config']['FullPlan']['planned_cases']} obligations selected; {manifest['config']['FullPlan']['level_cases']} level load/play and {manifest['config']['FullPlan']['mechanic_cases']} authored/generated mechanic routes." if manifest['config'].get('FullPlan') else '',
        f"Content smoke inventory: {smoke_report['counts']}; selected {len(content_cases)}. Obligation outcomes: {content_counts}. Planned cold boots before retries: {smoke_report['planned_boots']}. Evidence by obligation is in coverage.json." if smoke_report else '',
        f"Focus: {scope['focus']}, part {scope['part']} of {scope['parts']}. This part contains {scope['part_obligations']} of the focus's {scope['focus_obligations']} obligations. Selected cases budget {smoke_report['selected_observation_seconds']} seconds of observation." if scope else '',
        f"Plant placements verified: {smoke_report['plant_placement_verified']}/{len(plants)}. Plant Food outcomes: {food_counts}." if smoke_report and plants else '',
        f"Elapsed wall time since creation: {elapsed}s (includes stopped time). Disposable profiles; pacing {performance['pacing']}; gameplay speed {performance['gameplay_speed']}. " + ('Direct entry is assistance; see case obligations.' if is_scenario else ''),
        f"Active supervisor time excluding predecessor wait: {s['run_active_seconds']}s." if s.get('run_active_seconds') is not None else '',
        ('Static inventory denominators are linked below; all runtime coverage remains zero.' if is_inventory else
         f"Measured attempts {performance['measured_attempts']}; execution seconds {performance['elapsed_case_seconds']}; attempts/hour {performance['attempts_per_execution_hour']}; peak job commit bytes {performance['peak_job_commit_bytes']}; GPU-sampled attempts {performance['gpu_measurement']['sampled_attempts']}. [Performance and resource evidence](performance.json). One worker."), '',
        f"Maximum speed slider verified in {performance['speed_configured_attempts']} attempts; native fast-forward active in {performance['fast_forward_active_attempts']} attempts." if performance['gameplay_speed'] == 'maximum' else '',
        f"Source: `{manifest['source']['revision']}`, fingerprint `{manifest['source']['fingerprint']}`.",
        'Planned input paths and expected inventory/archive provenance: [run.json](run.json). Runtime input hashes are not frozen.' if plan_only else 'Exact frozen binary, fixture and asset SHA256 identities: [run.json](run.json).',
        'Attempts and achieved destinations: [results.json](results.json). Coverage gaps: [coverage.json](coverage.json).', '',
        f"Remaining {counts['not-run']} cases; controller-reached native levels {len(detail['controller_reachable_levels'])}; failure groups {len(triage['groups'])}. [Reproduction and triage](triage.json).",
        f"Frozen artifact hashes: `{json.dumps({Path(i['path']).name: i['sha256'] for i in triage['artifacts']['inputs'] if i.get('sha256')})}`." if triage['artifacts']['inputs'] else '',
        f'Host-service and dispatch findings (distinct events per attempt): `{json.dumps(host_counts)}`. See native evidence and tools/aot_audit.py collect for hash-bound locations.' if host_counts else '',
        '## Findings', '', s.get('finding') or 'No supervisor finding.']
    for group in triage['groups'][:15]:
        sample = ', '.join(f"[{c['case_id']}]({c['evidence']})" if c['evidence'] else c['case_id'] for c in group['cases'][:3])
        signature = group['signature']
        description = signature.get('assertion') or ' '.join(str(signature[k]) for k in ('kind', 'library', 'offset', 'unmapped_pc', 'service') if signature.get(k) is not None)
        lines.append(f"- {group['id']} ({len(group['cases'])} cases) — {description}; {sample}.")
    if len(triage['groups']) > 15:
        lines.append(f"- {len(triage['groups']) - 15} additional groups in triage.json.")
    if triage['baseline']:
        lines.append(f"- Baseline {triage['baseline']}; {len(triage['changes'])} freshly verified fixes. Matching context is required for classifications.")
    for r in (list(latest.values())[-20:] if is_broad else latest.values()):
        lines.append(f"- [{r['case_id']} attempt {r['attempt']}]({r['evidence']}): {r['outcome']}; destinations {r.get('milestones', [])}")
    if mechanic_report:
        lines += ['', '## Mechanic coverage', '',
                  f'Inventory schema {mechanic_report["inventory_schema"]}; feature outcomes: `{json.dumps(mechanic_report["feature_counts"])}`.',
                  f'Authored/generated cases selected {mechanic_report["selected_cases"]}/{mechanic_report["planned_cases"]}; exploration seed {mechanic_report["exploration_seed"]}. Native RNG is uncontrolled.',
                  f'Flaky confirmation groups: {mechanic_report["flaky_groups"]}.',
                  'Every feature and requirement has an explicit evidence or gap entry in [coverage.json](coverage.json).', '']
        for family, totals in sorted(mechanic_report['families'].items()):
            lines.append(f'- {family}: `{json.dumps(totals)}`')
    if inventory_summary:
        evidence = latest['inventory']['evidence']
        lines += ['', '## Static inventory', '', f'Coverage: `{json.dumps(inventory_summary["coverage"])}`.',
            f'Extraction errors: {inventory_summary["extraction_errors"]}; unresolved references: {inventory_summary["unresolved"]}.',
            f'[Inventory report]({evidence}/inventory-report.md); [full metadata]({evidence}/inventory.json).']
    if is_xbox and latest.get('console-telemetry', {}).get('xbox_assessment'):
        assessment = latest['console-telemetry']['xbox_assessment']
        lines += ['', '## Xbox acceptance', '', f"Family {assessment['family']}; package version {assessment['expected_version']}; installed {assessment['installed_version']}; package SHA256 {assessment['package_sha256']}.",
                  f"Checks: `{json.dumps(assessment['checks'])}`. [Console assessment]({latest['console-telemetry']['evidence']}/console-assessment.json)."]
    lines += ['', '## Gaps', '',
        '- Unobserved stages and unavailable definitions remain explicit gaps. No Xbox, exhaustive mechanic or lifecycle certification.',
        '- No automatic AI completion integration is available. Manual resumption is required.', '',
        '## Manage this run', '', '```powershell', cmd['dot_source'], cmd['status'], cmd['report'],
        cmd.get('triage', f"audit-game -Action Triage -RunId '{run.name}'"), cmd['cancel'], cmd['resume'], '```', '',
        'Standalone alternatives:', '', '```powershell', *cmd['standalone'].values(), '```']
    atomic(run / 'report.md', '\n'.join(lines) + '\n', text=True, durable=False)
    prompt = f'Analyze compatibility audit {run.name} at {run}. Read status.json, report.md, and ai-handoff.md first. If still active, report status and end the turn without waiting. If terminal, summarize failures and coverage gaps, then continue the previously authorized work.'
    atomic(run / 'ai-handoff.md', '\n'.join(['# AI handoff', '', f'Status: {run / "status.json"}',
        f'Report: {run / "report.md"}', f'Coverage: {run / "coverage.json"}', '',
        'Read the concise status/report first. Inspect only evidence linked to relevant failures. Unfinished runs are incomplete.',
        'Automatic AI resumption is unavailable; a detached process cannot inject an AI turn.', '', prompt, '',
        '```powershell', cmd['dot_source'], cmd['status'], cmd['report'], cmd.get('triage', f"audit-game -Action Triage -RunId '{run.name}'"), cmd['cancel'], cmd['resume'], '```', '',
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
    for name in ('compatibility_audit.py', 'audit_process.py', 'content_inventory.py', 'content_formats.py', 'scenario_catalog.py', 'content_smoke.py', 'mechanic_catalog.py', 'audit_triage.py', 'aot_audit.py'):
        shutil.copyfile(Path(__file__).parent / name, control / name)

def freeze_queued_mechanics(run, manifest, progress=None):
    """Preserve exact route inputs while a predecessor still owns its guest.

    Reuse already verified hashes for shared large inputs and predecessor-owned
    immutable binaries. Freeze authored route bytes and the control implementation
    now; verify all hashes again before starting runtime work.
    """
    cfg = manifest['config']
    if not cfg.get('AfterRunId'):
        return
    predecessor = predecessor_path(run.parent, cfg['AfterRunId'])
    prior = read(predecessor / 'run.json')
    prior_cfg = prior['config']
    if not prior.get('inputs_frozen_utc'):
        raise RuntimeError('Predecessor must finish freezing its inputs before a mechanic run can queue')
    expected = {}
    for item in prior['inputs']:
        path = Path(item['path'])
        if not item['sha256']:
            raise RuntimeError('Predecessor has an unfinished input hash')
        expected[path] = item['sha256']
        if path.parent == Path(prior_cfg.get('Probe', '')).parent:
            expected[predecessor / 'pinned/probe' / path.name] = item['sha256']
        if path.parent == Path(prior_cfg.get('GuestDir', '')) and path.name in ('pvz2_native.dll', 'pvz2_guest.img'):
            expected[predecessor / 'pinned/guest' / path.name] = item['sha256']
        if path.parent == Path(prior_cfg.get('AngleDir', '')):
            expected[predecessor / 'pinned/angle' / path.name] = item['sha256']
    catalog_names = {'mechanics': 'mechanic-audit.json', 'full': 'mechanic-audit.json', 'scenario': 'scenario-audit.json',
                     'smoke': 'scenario-audit.json' if cfg.get('SmokeScenario') else 'screen-audit-routes.json'}
    route_sources = set()
    if cfg['Suite'] in catalog_names:
        catalog = Path(cfg.get('RoutesFile') or Path(cfg['Root']) / 'scripts' / catalog_names[cfg['Suite']]).absolute()
        route_sources.add(catalog)
    if cfg['Suite'] in {'mechanics', 'full'}:
        route_sources.update(Path(cfg['Root']) / 'scripts' / name for name in MECHANIC_SOURCES.values())
    (run / 'pinned/catalogs').mkdir(parents=True, exist_ok=True)
    for item in manifest['inputs']:
        path = Path(item['path'])
        if path in route_sources:
            destination = run / 'pinned/catalogs' / (uuid.uuid4().hex[:8] + '-' + path.name)
            shutil.copyfile(path, destination)
            item.update(original_path=str(path), path=str(destination), sha256=digest(destination))
            if item['sha256'] != digest(path):
                raise RuntimeError(f'Authored route changed while being frozen: {path}')
        elif path in expected:
            item['sha256'] = expected[path]
        else:
            # An additional explicit fixture or alternate input is part of this
            # plan; freeze its own identity before returning the queue receipt.
            item['sha256'] = digest(path, (lambda offset: progress(path, offset)) if progress else None)
    for item in manifest['inputs']:
        required = cfg.get('ScenarioInputHashes', {}).get(item.get('original_path', item['path']))
        if required and required != item['sha256']:
            raise RuntimeError('Queued input provenance differs from inventory')
    if source(Path(cfg['Root'])) != manifest['source']:
        raise RuntimeError('Repository source changed while freezing queued controls')
    manifest['frozen_control'] = {str(path): digest(path) for path in sorted((run / 'pinned/control').glob('*.py'))}
    manifest['inputs_frozen_utc'] = utc()
    atomic(run / 'run.json', manifest)
    append(run, 'queued-input-identities-frozen', predecessor=cfg['AfterRunId'])


def storage(config, extra=0, run=None):
    # Account cumulatively when repository, work and TEMP share a volume.
    used = tree_size(run) if run else 0
    remaining = config['ArtifactBudgetMB'] * 1024**2 - used
    if remaining < 0 or extra > remaining:
        raise RuntimeError(f'Artifact budget insufficient: {used} retained bytes, {extra} additional required bytes')
    budgets = {}
    for loc, needed in [(config['Root'], 1024**3 + remaining),
                        (config['WorkRoot'], 256 * 1024**2), (tempfile.gettempdir(), 256 * 1024**2)]:
        anchor = os.path.normcase(Path(loc).anchor)
        budgets[anchor] = budgets.get(anchor, 0) + needed
    volumes = {}
    for anchor, needed in budgets.items():
        free = shutil.disk_usage(anchor).free
        volumes[anchor] = dict(free_bytes=free, required_free_bytes=needed)
        if free < needed:
            raise RuntimeError(f'Disk {anchor}: requires {needed} bytes, has {free}; free space before retrying')
    return dict(artifact_bytes=used, remaining_artifact_bytes=remaining, volumes=volumes)


def canonical_obb_root(path):
    path = Path(path)
    return path.parents[3] if tuple(part.lower() for part in path.parts[-4:]) == tuple(part.lower() for part in OBB_REL.parts) else None


def scratch_requirement(manifest, case):
    """Bytes copied into this case's private profile, excluding canonical reads."""
    cfg = manifest['config']
    if discovery_case(case) or case.get('fake') or case.get('setup_dependency'):
        return 0
    fixture = Path(case['fixture']) if case.get('fixture') else None
    sizes = {Path(item['path']): item['size'] for item in manifest['inputs']}
    required = set()
    if fixture:
        required.update(path for path in sizes if fixture / 'No_Backup' in path.parents or fixture / 'Android/data' in path.parents)
        if cfg.get('StartupCdnArchive'):
            required.discard(fixture / 'No_Backup/1.5.0.main.tar')
    if cfg.get('StartupCdnArchive'):
        required.add(Path(cfg['StartupCdnArchive']))
    if cfg.get('Obb') and canonical_obb_root(cfg['Obb']) is None:
        required.add(Path(cfg['Obb']))
    return sum(sizes[path] for path in required)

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

def combine_full_cases(inventory, authored, profile_root, selected=None):
    """One load-plus-play obligation per definition, plus every authored route."""
    levels = generate_level_cases(inventory, None, Path(profile_root) / 'day2' if profile_root else None, True)
    for case in levels:
        case['suite_origin'] = 'level'
    for case in authored:
        case['suite_origin'] = 'mechanic'
    priority = {'scenario-' + case for case in SMOKE_CASES}
    ordered = ([c for c in authored if c['id'] in priority] + levels[:5] +
               [c for c in authored if c['id'] not in priority] + levels[5:])
    ids = [c['id'] for c in ordered]
    if len(ids) != len(set(ids)):
        raise ValueError('Full suite has duplicate case IDs')
    if selected is not None:
        if not selected or len(selected) != len(set(selected)) or not set(selected) <= set(ids):
            raise ValueError('Empty, duplicate, or unknown full-suite case selection')
        by_id = {c['id']: c for c in ordered}
        cases = [by_id[c] for c in selected]
    else:
        cases = ordered
    return cases, dict(planned_cases=len(ordered), level_cases=len(levels), mechanic_cases=len(authored),
                       selected_cases=len(cases), unselected_cases=sorted(set(ids) - {c['id'] for c in cases}))


def prepare(run, config):
    root, work = Path(config['Root']), Path(config['WorkRoot'])
    cases, inputs = [], []
    if config['Workers'] != 1:
        raise RuntimeError('Workers=1 is the measured baseline lane; concurrent guest execution requires CPU, memory, GPU, storage and isolation acceptance')
    if config.get('Pacing', 'normal') not in ('normal', 'unpaced'):
        raise RuntimeError('Invalid pacing mode')
    if config.get('GameplaySpeed', 'normal') not in ('normal', 'maximum'):
        raise RuntimeError('Invalid gameplay speed mode')
    if config.get('GameplaySpeed') == 'maximum' and config['Suite'] not in {'scenario', 'smoke', 'all-level-play', 'mechanics', 'full'}:
        raise RuntimeError('Maximum in-game speed applies to gameplay route suites')
    if not isinstance(config.get('CaseMemoryBudgetMB', 0), int) or config.get('CaseMemoryBudgetMB', 0) < 0:
        raise RuntimeError('CaseMemoryBudgetMB must be a nonnegative integer')
    if config.get('Pacing') == 'unpaced' and (config['Suite'] not in {'scenario', 'smoke'} or config.get('PlanOnly')):
        raise RuntimeError('Unpaced execution is an explicit bounded scenario/smoke experiment')
    if config.get('AfterRunId'):
        predecessor = config['AfterRunId']
        queued_sweep = config['Suite'] in SWEEP_SUITES and config.get('InventoryFile')
        if (config['Suite'] not in {'mechanics', 'scenario', 'smoke', 'full', 'inventory'} and not queued_sweep) or config.get('PlanOnly') or not re.fullmatch(r'[0-9]{8}T[0-9]{6}Z-[0-9a-f]{10}', predecessor):
            raise RuntimeError('AfterRunId requires a supported executable audit suite and a valid predecessor ID')
        prior_run = predecessor_path(root / 'out/compatibility-audit', predecessor)
        if not (prior_run / 'status.json').is_file() or prior_run == run:
            raise RuntimeError('Predecessor run must exist in this workspace')
    if config.get('PlanOnly') and config['Suite'] not in ('mechanics', 'full', 'content-smoke'):
        raise RuntimeError('PlanOnly is supported for mechanics, full and content-smoke suites')
    if config['Backend'] == 'jit' and (config['Suite'] not in SCENARIO_SUITES | {'smoke'} or config.get('PlanOnly')):
        raise RuntimeError('JIT exploration requires an executable desktop route suite')
    if config['Seed'] != [0]:
        raise RuntimeError('Probe has no verified seed injection; only the default seed policy [0] is supported')
    if config['Suite'] == 'self-test':
        allowed = {'pass', 'fail', 'crash', 'hang', 'child', 'slow', 'flood', 'integration', 'isolation', 'isolation-second'}
        selected = config['Case'] if 'Case' in config else ['pass', 'fail', 'crash', 'hang']
        if not selected or any(c not in allowed for c in selected) or len(set(selected)) != len(selected):
            raise RuntimeError('Invalid/duplicate self-test case')
        return [dict(id=c, fake=c) for c in selected], inputs
    if config['Suite'] == 'xbox':
        if config.get('Case', ['console-telemetry']) != ['console-telemetry']:
            raise RuntimeError('Xbox acceptance supports Case=console-telemetry')
        package = config.get('XboxPackage')
        if not package:
            candidates = [p for p in (root / 'out/dev-xbox').glob('PvZ2Reflourished_*_x64.appx')
                          if re.fullmatch(r'PvZ2Reflourished_\d+\.\d+\.\d+\.\d+_x64\.appx', p.name)]
            if not candidates:
                raise RuntimeError('Supply XboxPackage or retain a signed Xbox APPX in out/dev-xbox')
            package = max(candidates, key=lambda p: tuple(map(int, p.name.split('_')[1].split('.'))))
        config['XboxPackage'] = str(Path(package).absolute())
        config['ConsoleIp'] = config.get('ConsoleIp') or 'xbox'
        if not re.fullmatch(r'[a-zA-Z0-9.-]+', config['ConsoleIp']):
            raise RuntimeError('ConsoleIp must name the configured Xbox host or IPv4 address')
        required = [Path(config['XboxPackage']), *(root / 'scripts' / name for name in
                    ('audit-xbox-acceptance.ps1', 'xbox-run.ps1', 'xbox-package-identity.ps1'))]
        if config.get('XboxObservations'):
            config['XboxObservations'] = str(Path(config['XboxObservations']).absolute())
            required.append(Path(config['XboxObservations']))
        for path in required:
            if not path.is_file():
                raise RuntimeError(f'Missing Xbox evidence prerequisite: {path}')
            inputs.append(dict(path=str(path), size=path.stat().st_size, sha256=None))
        return [dict(id='console-telemetry', execution_kind='xbox-acceptance')], inputs
    if config['Suite'] == 'inventory':
        if config.get('Case', ['inventory']) != ['inventory']:
            raise RuntimeError('Inventory suite supports only Case=inventory')
        obb_name = 'main.675.com.ea.game.pvz2_rfl.obb'
        canonical = Path(os.environ['LOCALAPPDATA']) / 'PvZ2 Reflourished/sdcard/Android/obb/com.ea.game.pvz2_rfl' / obb_name
        config['Obb'] = str(Path(config.get('Obb') or (canonical if canonical.is_file() else Path(config['Assets']) / obb_name)).absolute())
        config['StartupCdnArchive'] = str(Path(config.get('StartupCdnArchive') or Path(config['Assets']) / '1.5.0.main.tar').absolute())
        dependencies = Path(config.get('InventoryDependencies') or root / 'out/content-inventory-deps').absolute()
        config['InventoryDependencies'] = str(dependencies)
        check = subprocess.run([sys.executable, '-c',
            "import sys;sys.path.insert(0,sys.argv[1]);import zstandard;assert zstandard.__version__=='0.23.0'",
            str(dependencies)], capture_output=True, timeout=10)
        if check.returncode:
            raise RuntimeError('Inventory requires zstandard==0.23.0; install tools/content-inventory-requirements.txt into out/content-inventory-deps or supply InventoryDependencies; no implicit install')
        required = [Path(config['Obb']), Path(config['StartupCdnArchive'])]
        required += [p for p in (dependencies / 'zstandard').rglob('*') if p.suffix in ('.py', '.pyd', '.dll')]
        if not (dependencies / 'zstandard/__init__.py').is_file():
            raise RuntimeError('InventoryDependencies must contain the zstandard package')
        for path in required:
            if not path.is_file():
                raise RuntimeError(f'Missing inventory prerequisite: {path}; supply canonical inputs')
            inputs.append(dict(path=str(path), size=path.stat().st_size, sha256=None))
        return [dict(id='inventory', execution_kind='static-discovery')], inputs
    if config['Suite'] != 'smoke' and config['Suite'] not in SCENARIO_SUITES:
        raise RuntimeError(f"Suite {config['Suite']} requires later inventory/scenario phases; no broad coverage claimed")
    if config['Suite'] == 'smoke' and not config.get('RoutesFile'):
        legacy_ids = {c['id'] for c in read(root / 'scripts/screen-audit-routes.json')}
        config['SmokeScenario'] = not config.get('Case') or not set(config['Case']) <= legacy_ids
        if config['SmokeScenario'] and not config.get('Case'):
            config['Case'] = list(SMOKE_CASES)
    scenario = scenario_mode(config)
    sweep = config['Suite'] in SWEEP_SUITES
    content_smoke = config['Suite'] == 'content-smoke'
    if content_smoke:
        config['Focus'], config['Part'], config['Parts'] = content_scope(config.get('Focus', 'all'), config.get('Part'), config.get('Parts', 1))
    full = config['Suite'] == 'full'
    mechanics = config['Suite'] in ('mechanics', 'full')
    catalog_name = 'scripts/mechanic-audit.json' if mechanics else 'scripts/scenario-audit.json' if scenario else 'scripts/screen-audit-routes.json'
    catalog = Path(config.get('RoutesFile') or root / catalog_name).absolute()
    mechanic_source_paths = {}
    bootstrap = sweep and not config.get('InventoryFile')
    if sweep:
        if config.get('RoutesFile'):
            raise RuntimeError('Level sweeps generate cases from the inventory; RoutesFile is unsupported')
        if bootstrap:
            if content_smoke and config.get('PlanOnly'):
                raise RuntimeError('Content smoke -PlanOnly requires -InventoryFile from inventory discovery')
            discovery_config = dict(config, Suite='inventory', Backend='aot')
            discovery_config.pop('Case', None)
            cases, inputs = prepare(run, discovery_config)
            for key in ('Obb', 'StartupCdnArchive', 'InventoryDependencies'):
                config[key] = discovery_config[key]
    elif mechanics:
        if not config.get('InventoryFile'):
            raise RuntimeError('Mechanics and full suites require -InventoryFile from canonical discovery; preserve the complete feature denominator')
        mechanic_source_paths = {name: root / 'scripts' / filename for name, filename in MECHANIC_SOURCES.items()}
    elif scenario:
        routes = read(catalog)
        cases = load_catalog(routes, config.get('Case'), Path(config['ProfileRoot']).absolute() if config.get('ProfileRoot') else None)
    else:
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
    if not config.get('ProfileRoot') and not scenario:
        raise RuntimeError('Supply -ProfileRoot <disposable checkpoint root>; original player data is never guessed')
    if config.get('ProfileRoot'):
        config['ProfileRoot'] = str(Path(config['ProfileRoot']).absolute())
    default_probe = 'aotprobe-content-smoke.exe' if content_smoke else 'aotprobe.exe'
    config['Probe'] = str(Path(config.get('Probe') or work / 'dev-xbox-probe' / default_probe).absolute())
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
    required = [Path(config['Probe']), Path(config['Obb'])]
    if not sweep:
        required.append(catalog)
    required.extend(mechanic_source_paths.values())
    if startup:
        required.append(Path(config['StartupCdnArchive']))
    if mechanics or (sweep and not bootstrap) or (scenario and not sweep and any(c['levels'] for c in cases)):
        if config.get('InventoryFile'):
            inventory_path = Path(config['InventoryFile']).absolute()
            with process.shared_open(inventory_path) as stream:
                payload = stream.read()
            inventory = json.loads(payload.decode('utf-8-sig'))
            if inventory.get('schema_version') not in (1, 2):
                raise RuntimeError('Unsupported level inventory schema')
            config['InventoryCoverage'] = inventory.get('coverage', {})
            asset_hashes = {item['role']: item['sha256'] for item in inventory['inputs']}
            if not startup or not all(asset_hashes.get(role) for role in ('obb', 'startup')):
                raise RuntimeError('Direct entry requires inventory provenance for both canonical archives')
            config['InventoryFile'] = str(inventory_path)
            config['ScenarioInputHashes'] = {str(inventory_path): hashlib.sha256(payload).hexdigest(),
                config['Obb']: asset_hashes['obb'], config['StartupCdnArchive']: asset_hashes['startup']}
            required.append(inventory_path)
            if mechanics:
                config['InventoryCoverage'] = inventory['coverage']
                mechanic_documents = {name: read(path) for name, path in mechanic_source_paths.items()}
                mechanic_catalog = read(catalog)
                if full:
                    mechanic_catalog['scenario_routes'] = [c['id'] for c in mechanic_documents['scenario']['scenarios']]
                cases, config['MechanicPlan'] = mechanic_plan(mechanic_catalog, mechanic_documents, inventory,
                    Path(config['ProfileRoot']) if config.get('ProfileRoot') else None, None if full else config.get('Case'),
                    config['ExplorationSeed'], config['GeneratedCases'], config['ExplorationCases'])
                if full:
                    cases, config['FullPlan'] = combine_full_cases(inventory, cases, config.get('ProfileRoot'), config.get('Case'))
                    config['MechanicPlan']['selected'] = sorted(set(config['MechanicPlan']['case_ids']) & {c['id'] for c in cases})
            if sweep:
                config['InventoryCoverage'] = inventory['coverage']
                if content_smoke:
                    cases, config['ContentSmokePlan'] = content_plan(inventory, config.get('ProfileRoot'), config.get('Case'),
                        config['ZombieSeconds'], focus=config['Focus'], part=config['Part'], parts=config['Parts'])
                else:
                    cases = generate_level_cases(inventory, config.get('Case'), config.get('ProfileRoot'),
                                                 exercise=config['Suite'] == 'all-level-play')
            ids = {}
            for level in inventory['levels']:
                name = native_level_id(level)
                ids[name] = ids.get(name, 0) + 1
            folded = {}
            for name, count in ids.items():
                folded[name.lower()] = folded.get(name.lower(), 0) + count
            config['InventoryUniqueLevelIds'] = sorted(name for name in ids if ids[name] == 1 and folded[name.lower()] == 1)
            for c in cases:
                unknown = [level for level in c['levels'] if ids.get(level) != 1]
                if unknown:
                    c['setup_dependency'] = 'Level ID missing or ambiguous in frozen inventory: ' + ', '.join(unknown)
        else:
            for c in cases:
                if c['levels']:
                    c['setup_dependency'] = c['setup_dependency'] or 'Supply -InventoryFile from canonical discovery for level ID validation'
    guest, angle = Path(config['GuestDir']), Path(config['AngleDir'])
    required += [guest / n for n in ('pvz2_native.dll', 'pvz2_guest.img')]
    identity = Path(config.get('AotIdentity') or guest / 'aot-identity.json').absolute()
    if config.get('AotIdentity') and not identity.is_file():
        raise RuntimeError(f'Missing explicit guest identity: {identity}')
    if identity.is_file():
        config['AotIdentity'] = str(identity)
        required.append(identity)
    if config['Backend'] == 'jit':
        if not identity.is_file():
            raise RuntimeError('JIT requires a matching guest identity; use tools/aot_audit.py identity or rebuild explicitly')
        jit = Path(config.get('JitDir') or Path(config['WorkRoot']) / 'dev-audit-jit').absolute()
        config['JitDir'] = str(jit)
        required += [jit / 'pvz2_audit_jit.dll', *jit.glob('*.dll')]
    required += [angle / n for n in ('libEGL.dll', 'libGLESv2.dll')]
    required += list(angle.glob('*.dll'))
    # Include DLL dependencies beside the probe; pin binaries without changing normal caches.
    required += list(Path(config['Probe']).parent.glob('*.dll'))
    checked_profiles = {}
    if bootstrap and config.get('ProfileRoot'):
        profile = Path(config['ProfileRoot'])
        if (profile / 'No_Backup/pp.dat').is_file():
            required += file_list(profile / 'No_Backup')
            if (profile / 'Android/data').exists():
                required += file_list(profile / 'Android/data')
    for c in cases:
        if discovery_case(c):
            continue
        if scenario:
            if c['setup_dependency']:
                continue
            if c['fixture_kind'] == 'fresh':
                if not startup:
                    c['setup_dependency'] = 'Fresh fixtures require -StartupCdnArchive'
                continue
            profile = Path(c['fixture'])
        else:
            profile = Path(config['ProfileRoot'])
        if not scenario and c.get('profile') and not (profile / 'No_Backup').is_dir():
            if not re.fullmatch('[a-z0-9]+(-[a-z0-9]+)*', c['profile']):
                raise RuntimeError('Invalid fixture ID')
            profile /= c['profile']
        if not (profile / 'No_Backup/pp.dat').is_file():
            if scenario:
                c['setup_dependency'] = f'Missing checkpoint: {profile / "No_Backup/pp.dat"}'
                continue
            raise RuntimeError(f'Missing checkpoint: {profile / "No_Backup/pp.dat"}')
        if scenario and c.get('expected_saved_level') and profile_progress(profile / 'No_Backup/pp.dat').get('saved_level') != c['expected_saved_level']:
            c['setup_dependency'] = 'Checkpoint saved level does not match the declared progression precondition'
            continue
        if not startup and not (profile / 'No_Backup/1.5.0.main.tar').is_file():
            if scenario:
                c['setup_dependency'] = 'Supply -StartupCdnArchive or a checkpoint containing No_Backup/1.5.0.main.tar'
                continue
            raise RuntimeError('Supply -StartupCdnArchive <canonical archive> or a fixture containing No_Backup/1.5.0.main.tar')
        c['fixture'] = str(profile)
        if profile not in checked_profiles:
            checked_profiles[profile] = file_list(profile / 'No_Backup')
            if (profile / 'Android/data').exists():
                checked_profiles[profile] += file_list(profile / 'Android/data')
            required += checked_profiles[profile]
    existing_inputs = {item['path'] for item in inputs}
    for p in sorted(set(required)):
        if str(p) in existing_inputs:
            continue
        if not p.is_file():
            raise RuntimeError(f'Missing prerequisite: {p}; build explicitly or override the input')
        inputs.append(dict(path=str(p), size=p.stat().st_size, sha256=None))
    if content_smoke or config.get('Pacing') == 'unpaced' or config.get('GameplaySpeed') == 'maximum':
        check = subprocess.run([config['Probe'], 'audit-capabilities'], capture_output=True, timeout=10,
                               creationflags=subprocess.CREATE_NO_WINDOW)
        capabilities = check.stdout.splitlines()
        if content_smoke and (check.returncode or b'content-smoke-v1' not in capabilities):
            raise RuntimeError('Build the desktop content smoke probe with scripts/build-audit-probe.ps1 -OutputName aotprobe-content-smoke.exe')
        if config.get('Pacing') == 'unpaced' and (check.returncode or b'phase6-pacing-v1' not in capabilities):
            raise RuntimeError('Unpaced execution requires a Phase 6 audit probe; rebuild explicitly')
        if config.get('GameplaySpeed') == 'maximum' and (check.returncode or b'gameplay-speed-v1' not in capabilities):
            raise RuntimeError('Maximum in-game speed requires an updated audit probe; rebuild explicitly')
    if scenario and not mechanics:
        # Each generated route uses the same validated grammar; the runtime also
        # parses each actual route. Avoid thousands of launcher subprocesses.
        validation_cases = cases if not sweep else list({c.get('policy') or c.get('batch_group') or c.get('content_smoke', {}).get('category'): c
                                                       for c in cases if c.get('steps')}.values())
        for c in validation_cases:
            if not c.get('steps'):
                continue
            check = subprocess.run([config['Probe'], 'validate-scenario-v1', c['steps']],
                                   capture_output=True, timeout=10, creationflags=subprocess.CREATE_NO_WINDOW)
            if check.returncode:
                raise RuntimeError(f'Scenario {c["id"]} rejected by probe; rebuild the desktop probe for scenario-v1 or correct the definition')
    atomic(run / 'routes.json', cases)
    return cases, inputs

def verify(manifest, hash_inputs=True, progress=None):
    if manifest.get('frozen_control'):
        # Only a queued mechanic run has separately hashed frozen controls and
        # route sources. Later workspace edits cannot change those run inputs.
        for path, expected in manifest['frozen_control'].items():
            if not Path(path).is_file() or digest(path) != expected:
                raise RuntimeError(f'Frozen queued control changed: {path}')
    elif source(Path(manifest['config']['Root'])) != manifest['source']:
        raise RuntimeError('Repository revision/source fingerprint changed; start a new run')
    for item in manifest['inputs']:
        p = Path(item['path'])
        if not p.is_file() or p.stat().st_size != item['size'] or (hash_inputs and digest(p, progress) != item['sha256']):
            raise RuntimeError(f'Input hash changed or missing: {p}; start a new run')
    fixtures = {c['fixture'] for c in manifest['cases'] if c.get('fixture') and not c.get('setup_dependency')}
    if manifest['config']['Suite'] in SWEEP_SUITES and manifest['config'].get('ProfileRoot') and not manifest['config'].get('InventoryFile'):
        profile = Path(manifest['config']['ProfileRoot'])
        if (profile / 'No_Backup/pp.dat').is_file():
            fixtures.add(str(profile))
    for fixture in fixtures:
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
                   automatic_ai_resumption=False, after_run=config.get('AfterRunId'), resume_prompt=f'Analyze compatibility audit {run.name} at {run}; read status.json, report.md, and ai-handoff.md first.')
    atomic(run / 'receipt.json', receipt)
    manifest = dict(schema=1, created_epoch=time.time(), config=config, source=source(root), cases=[], inputs=[],
                    scenario_schema=1, parent_run=config.get('ParentRunId'), package_version=None,
                    seed_policy='uncontrolled native RNG; [0] labels default policy, not deterministic injection')
    atomic(run / 'run.json', manifest)
    snapshot(run, 'starting', active_cases=[], final_exit_code=None)
    publish(run)
    try:
        storage(config, run=run)
        cases, inputs = prepare(run, config)
        manifest.update(cases=cases, inputs=inputs)
        if config.get('BaselineRunId'):
            atomic(run / 'baseline.json', load_baseline(run, manifest, config['BaselineRunId']))
        atomic(run / 'run.json', manifest)
        if not cases:
            raise RuntimeError('Empty case selection grants no coverage')
    except Exception as e:
        append(run, 'blocked', finding=str(e))
        finish(run, 'blocked', finding=str(e), final_exit_code=3)
        return dict(receipt=receipt, status=read(run / 'status.json')), 3
    if config.get('PlanOnly'):
        receipt['startup_confirmation'] = 'plan-only'
        atomic(run / 'receipt.json', receipt)
        append(run, 'mechanic-plan-published', planned=len(cases))
        finish(run, 'completed', finding='Static plan prepared; no runtime coverage earned', final_exit_code=0)
        return dict(receipt=receipt, status=read(run / 'status.json')), 0
    publish(run)
    try:
        freeze_control(run)
        # New LLVM/bridge binaries may be large on the same busy volume as
        # the predecessor. Freeze those inputs in the detached supervisor.
        if config['Backend'] != 'jit' and config['Suite'] != 'full':
            freeze_queued_mechanics(run, manifest)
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
    # Process exit can become visible just before Windows releases its locks.
    # A concurrent management command may also complete recovery while we wait.
    with process.Lock(run / 'run.lock', wait_seconds=3):
        s = read(run / 'status.json')
        if s['state'] in TERMINAL or process.alive(s.get('supervisor')):
            return s
        receipt = read(run / 'receipt.json')
        if s['state'] == 'starting' and process.alive(receipt.get('process')):
            return s
        events(run, repair=True)
        for active in s.get('active_cases', []):
            process.stop_job(active['job'])
            # Closing the supervisor's job handle kills its descendants even on hard kill.
            if process.alive(active.get('process')):
                raise RuntimeError('Owned worker is still alive; recovery cleanup deferred')
            if not any(r['case_id'] == active['case_id'] and r['attempt'] == active['attempt'] for r in results(run)):
                if record_worker_result(run, active) is None:
                    record_interrupted(run, active, 'interrupted', 'Supervisor terminated')
            clean_inventory_temporary(run, active['evidence'])
        clean(run / 'scratch', run)
        append(run, 'interrupted', finding='Supervisor identity is no longer alive')
        finish(run, 'interrupted', active_cases=[], final_exit_code=5, finding='Supervisor terminated; completed results preserved')
    return read(run / 'status.json')

def record_interrupted(run, active, outcome, finding, manifest=None):
    manifest = manifest or read(run / 'run.json')
    attempt_dir = run / active['evidence']
    obs = observed(attempt_dir / 'probe.stdout.log')
    progression = attempt_dir / 'profile-progress.json'
    profile_evidence = read(progression) if progression.is_file() else None
    if profile_evidence is not None and 'after' not in profile_evidence:
        profile_evidence['after'] = profile_progress(run / 'scratch' / active['case_id'] / str(active['attempt']) / 'No_Backup/pp.dat')
        atomic(progression, profile_evidence)
    append(run, 'case-result', result=dict(case_id=active['case_id'], attempt=active['attempt'], outcome=outcome,
           finding=finding, milestones=obs['reached'], requested_levels=obs['requested_levels'], profile_evidence=profile_evidence,
           played_levels=obs['played_levels'], won_levels=obs['won_levels'], lost_levels=obs['lost_levels'], pending=obs['pending'],
           native_board_ids=obs['native_board_ids'], observed_stages=obs['stages'], host_events=obs['host_events'],
           content_observations=obs['progress'] if manifest['config']['Suite'] == 'content-smoke' else [],
           last_meaningful=(obs['progress'] or obs['native'] or [None])[-1],
           evidence=active['evidence'], finished_utc=utc(), native_findings=attempt_events(run, manifest, active, report_identity(run)),
           **attempt_measurements(attempt_dir)))


def record_worker_result(run, active, manifest=None):
    path = run / active['evidence'] / 'worker.json'
    if not path.is_file():
        return None
    result = read(path)
    result.update(attempt_measurements(path.parent))
    manifest = manifest or read(run / 'run.json')
    result['native_findings'] = attempt_events(run, manifest, active, report_identity(run))
    assessment = result.get('xbox_assessment')
    if assessment and assessment.get('expected_version') and assessment.get('installed_version') == assessment['expected_version'] and assessment.get('checks', {}).get('identity') == 'observed':
        manifest['package_version'] = assessment['expected_version']
        atomic(run / 'run.json', manifest)
    append(run, 'case-result', result=dict(result, case_id=active['case_id'], attempt=active['attempt'],
           evidence=active['evidence'], finished_utc=utc()))
    return result['outcome']


def plant_observation(lines, entity):
    placed = next((line for line in lines if line.startswith(f'audit progress: planted {entity} cell=')), None)
    for status, prefix in (('verified', f'audit progress: fed {entity}'),
                           ('not-applicable', f'audit progress: plant food not applicable {entity}'),
                           ('unverified', f'audit progress: plant food unverified {entity} reason=')):
        food = next((line for line in lines if line == prefix or
                     (status == 'unverified' and line.startswith(prefix))), None)
        if food:
            return placed, status, food
    return placed, 'not-observed', None


def record_content_batch_member(run, case, batch):
    target = case['stages'][-1]['assert']
    if target not in batch['milestones']:
        return False
    lines = batch.get('content_observations', [])
    pattern = re.compile(rf'audit progress: observed {re.escape(target)} active_ms=(\d+) frames=(\d+)')
    observation = next((match for line in lines if (match := pattern.fullmatch(line))), None)
    smoke = case['content_smoke']
    if not observation or int(observation[1]) < smoke['seconds'] * 1000 or int(observation[2]) < 2:
        return False
    entity, category = smoke['target'], smoke['category']
    actions = []
    plant_status, finding = {}, None
    if category == 'plant':
        placement, food_status, food = plant_observation(lines, entity)
        if not placement or not food:
            return False
        actions.extend((placement, food))
        plant_status = dict(plant_placement='verified', plant_food=food_status)
        if food_status == 'unverified':
            finding = food.removeprefix('audit progress: ')
    elif category == 'zombie':
        spawned = next((line for line in lines if line.startswith(f'audit progress: spawned {entity} row=')), None)
        if not spawned:
            return False
        actions.append(spawned)
    level = case['levels'][0]
    append(run, 'case-result', result=dict(case_id=case['id'], attempt=1, outcome='blocked' if finding else 'passed',
        finding=finding, case_local=bool(finding), **plant_status,
        milestones=['initialized/' + level, target], requested_levels=[level], native_board_ids=[level],
        evidence=batch['evidence'], content_observations=[*actions, observation[0]], finished_utc=utc(), shared_attempt=batch['case_id']))
    return True


def attempt_measurements(directory):
    measured = {}
    for name in ('resources', 'preparation'):
        path = directory / f'{name}.json'
        if path.is_file():
            measured[name] = read(path)
    log = directory / 'probe.stdout.log'
    if log.is_file():
        timings, phases, speed_events = None, [], []
        text = log.read_text(errors='replace')
        for line in text.splitlines() if text.endswith('\n') else text.splitlines()[:-1]:
            if line.startswith('audit perf: '):
                timings = {name: int(value) for name, value in re.findall(r'([a-z_]+)=(\d+)', line)}
            elif match := re.fullmatch(r'audit phase: elapsed_us=(\d+) stage=(.+)', line):
                phases.append(dict(elapsed_us=int(match.group(1)), stage=match.group(2)))
            elif line.startswith(('audit speed setting: ', 'audit fast-forward: ')):
                speed_events.append(line)
        if timings or phases:
            measured['native_timing'] = dict(latest_frame_counters=timings, phases=phases)
        if speed_events:
            measured['speed_events'] = speed_events
    return measured


def sample_resources(job, directory, started, final=False, storage_sample=None, gpu=None):
    path = directory / 'resources.json'
    previous = read(path) if path.is_file() else {}
    metrics = job.sample()
    memory = process.memory_status()
    try:
        gpu_sample = gpu.sample(job.process_ids()) if gpu else dict(status='not-applicable')
    except OSError as error:
        gpu_sample = dict(status='unavailable', reason=str(error))
    gpu_peaks = dict(previous.get('gpu_peaks', {}))
    for key in ('engines_percent', 'dedicated_bytes', 'shared_bytes'):
        if key in gpu_sample:
            gpu_peaks[key] = max(gpu_peaks.get(key, 0), gpu_sample[key])
    metrics.update(elapsed_seconds=round(time.monotonic() - started, 3), final_sample=final,
                   sampling_count=previous.get('sampling_count', 0) + 1, system_memory=memory,
                   min_available_physical_bytes=min(previous.get('min_available_physical_bytes', memory['available_physical_bytes']), memory['available_physical_bytes']),
                   min_available_commit_bytes=min(previous.get('min_available_commit_bytes', memory['available_commit_bytes']), memory['available_commit_bytes']),
                   gpu_measurement=gpu_sample, gpu_peaks=gpu_peaks, disk=storage_sample or previous.get('disk'),
                   peak_sampled_artifact_bytes=max(previous.get('peak_sampled_artifact_bytes', 0),
                                                   (storage_sample or {}).get('artifact_bytes', 0)))
    atomic(path, metrics, durable=False)
    return metrics


def clean_inventory_temporary(run, evidence):
    for name in ('inventory.json.tmp', 'inventory-summary.json.tmp', 'inventory-report.md.tmp', 'report.md.tmp'):
        path = safe_dir(run / evidence / name, run)
        path.unlink(missing_ok=True)

def load_baseline(run, manifest, baseline_id):
    if not re.fullmatch(r'[0-9]{8}T[0-9]{6}Z-[0-9a-f]{10}', baseline_id) or baseline_id == run.name:
        raise RuntimeError('Supply a different, valid baseline run ID')
    baseline_run = predecessor_path(run.parent, baseline_id)
    if read(baseline_run / 'status.json')['state'] not in TERMINAL:
        raise RuntimeError('Baseline run must be terminal; partial completed attempts are preserved')
    old = read(baseline_run / 'run.json')
    selected = {case['id'] for case in manifest['cases']}
    old_results = read(baseline_run / 'results.json')['attempts']
    identity = report_identity(baseline_run)
    relevant = [dict(r, native_findings=attempt_events(baseline_run, old, r, identity)) if r['outcome'] in {'failed', 'timed-out'} else r
                for r in old_results if r['case_id'] in selected]
    snapshot_value = baseline_snapshot(old, relevant, baseline_id, selected)
    # A prior explicit triage may have mapped a legacy log using a verified
    # reconstructed identity that was not pinned in that historical run.
    if (baseline_run / 'triage.json').is_file():
        previous_triage = read(baseline_run / 'triage.json')
        latest = {r['case_id']: r for r in relevant}
        grouped = {}
        for group in previous_triage.get('groups', []):
            for result in group['cases']:
                prior = latest.get(result['case_id'], {})
                if prior.get('outcome') in ('failed', 'timed-out') and prior.get('attempt') == result['attempt']:
                    grouped.setdefault(result['case_id'], []).append(stable_hash(group['signature']))
        for case_id, signatures in grouped.items():
            snapshot_value['cases'][case_id]['signatures'] = signatures
    return snapshot_value


def expand_rerun_request(request):
    if not request.get('RerunManifest'):
        return request
    if request.get('Action', 'Start') != 'Start':
        raise RuntimeError('RerunManifest is a new Start operation')
    rerun = read(Path(request['RerunManifest']).absolute())
    parent_id = rerun.get('parent_run_id', '')
    if rerun.get('schema') != 1 or not re.fullmatch(r'[0-9]{8}T[0-9]{6}Z-[0-9a-f]{10}', parent_id):
        raise RuntimeError('Invalid rerun manifest')
    parent = predecessor_path(Path(request['Root']) / 'out/compatibility-audit', parent_id)
    if read(parent / 'status.json')['state'] not in TERMINAL:
        raise RuntimeError('Rerun parent must be terminal')
    manifest = read(parent / 'run.json')
    report = read(parent / 'triage.json')
    group = next((g for g in report['groups'] if g['id'] == rerun.get('group_id')), None)
    discovery_rerun = rerun['suite'] == 'inventory' and all(any(c['id'] == case_id and discovery_case(c) for c in manifest['cases']) for case_id in rerun['case_ids'])
    if not group or group['rerun'] != rerun or (rerun['suite'] != manifest['config']['Suite'] and not discovery_rerun) or rerun['source'] != manifest['source']:
        raise RuntimeError('Rerun manifest does not match the recorded parent group')
    if request.get('Suite', rerun['suite']) != rerun['suite']:
        raise RuntimeError('Rerun must retain its original suite')
    selected = request.get('Case', rerun['case_ids'])
    if isinstance(selected, str):
        selected = [selected]
    if not selected or not set(selected) <= set(rerun['case_ids']) or len(selected) != len(set(selected)):
        raise RuntimeError('Rerun case selection must be within the exported group sample')
    keys = ('Backend', 'Surface', 'Pacing', 'GameplaySpeed', 'Seed', 'Workers', 'CaseTimeoutSeconds', 'StageTimeoutSeconds',
            'DiscoveryTimeoutSeconds', 'GameplayIdleTimeoutSeconds', 'TotalTimeoutSeconds', 'ArtifactBudgetMB',
            'CaseMemoryBudgetMB', 'ExplorationSeed', 'GeneratedCases', 'ExplorationCases', 'ZombieSeconds', 'RoutesFile', 'ProfileRoot',
            'Obb', 'StartupCdnArchive', 'Probe', 'GuestDir', 'AngleDir', 'JitDir', 'AotIdentity', 'InventoryFile', 'InventoryDependencies',
            'XboxPackage', 'ConsoleIp', 'XboxObservations')
    if rerun['suite'] == 'content-smoke':
        keys += ('Focus', 'Part', 'Parts')
    configuration = {key: manifest['config'][key] for key in keys if key in manifest['config']}
    if request.get('GuestDir') and not request.get('AotIdentity') and Path(request['GuestDir']).absolute() != Path(configuration.get('GuestDir') or '.').absolute():
        configuration.pop('AotIdentity', None)
    configuration.update(request)
    configuration.update(Suite=rerun['suite'], Case=selected, ParentRunId=parent_id,
                         BaselineRunId=request.get('BaselineRunId') or parent_id)
    if discovery_rerun:
        configuration.update(Backend='aot', Pacing='normal', GameplaySpeed='normal')
        configuration.pop('InventoryFile', None)
    return configuration


def smoke_gate(run, config):
    manifest, status = read(run / 'run.json'), read(run / 'status.json')
    cfg = manifest['config']
    evidence = dict(run_id=run.name, state=status['state'], verdict='incomplete', counts=status.get('counts'))
    if cfg['Suite'] != 'smoke' or not cfg.get('SmokeScenario') or cfg['Backend'] != 'aot' or cfg.get('Pacing', 'normal') != 'normal' or cfg.get('GameplaySpeed', 'normal') != 'normal':
        return dict(evidence, finding='Gate requires normal-rate AOT regression smoke cases'), 3
    if status['state'] != 'completed' or status['verdict'] == 'incomplete':
        return dict(evidence, finding='Smoke execution is incomplete'), 3
    if status['verdict'] == 'fail':
        return dict(evidence, verdict='fail', finding='Smoke execution contains failures'), 2
    latest = {r['case_id']: r for r in results(run)}
    if not all(latest.get(case, {}).get('outcome') == 'passed' and latest[case].get('resources', {}).get('final_sample') for case in SMOKE_CASES):
        return dict(evidence, finding='Required smoke behavior and measured attempts are incomplete'), 3
    gameplay = latest['ordinary-play']
    if not gameplay.get('played_levels') or not (gameplay.get('won_levels') or gameplay.get('lost_levels')):
        return dict(evidence, finding='Smoke requires accepted gameplay and a native natural outcome'), 3
    if status.get('run_active_seconds') is None or any(e['kind'] == 'resume-requested' for e in events(run)):
        return dict(evidence, finding='Smoke requires a measured uninterrupted active execution'), 3
    elapsed = status['run_active_seconds']
    limit = config.get('GateMaxSeconds')
    if not limit:
        return dict(evidence, finding='Supply the measured smoke time ceiling with GateMaxSeconds', elapsed_seconds=elapsed), 3
    if elapsed > limit:
        return dict(evidence, verdict='fail', finding='Measured smoke time exceeded ceiling', elapsed_seconds=elapsed), 2
    if source(Path(config['Root'])) != manifest['source']:
        return dict(evidence, finding='Repository source changed after the smoke run'), 3
    hashes = {Path(item['path']): item.get('sha256') for item in manifest['inputs']}
    expected_guest = Path(cfg['GuestDir'])
    candidate_guest = Path(config.get('GuestDir') or expected_guest).absolute()
    pairs = [(expected_guest / filename, candidate_guest / filename) for filename in ('pvz2_native.dll', 'pvz2_guest.img')]
    for key in ('Probe', 'Obb', 'StartupCdnArchive'):
        if cfg.get(key):
            pairs.append((Path(cfg[key]), Path(config.get(key) or cfg[key]).absolute()))
    for old, candidate in pairs:
        if not hashes.get(old) or not candidate.is_file() or digest(candidate) != hashes[old]:
            return dict(evidence, finding=f'Smoke evidence does not match candidate input {candidate}'), 3
    return dict(evidence, verdict='pass', elapsed_seconds=elapsed, ceiling_seconds=limit,
                artifacts=triage_artifacts(manifest)), 0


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
        report = read(run / 'report.md', text=True)
        return dict(run_id=run.name, status=s, report_path=str(run / 'report.md'), report=report), 0
    if action == 'Gate':
        return smoke_gate(run, config)
    if action == 'Triage':
        manifest = read(run / 'run.json')
        identity = report_identity(run, config.get('AotIdentity'))
        if config.get('AotIdentity') and not identity_matches(manifest, identity):
            raise RuntimeError('Requested identity does not match frozen guest image and native translation')
        attempts = read(run / 'results.json')['attempts']
        enriched = [dict(r, native_findings=attempt_events(run, manifest, r, identity)) if r['outcome'] != 'passed' else r for r in attempts]
        baseline = load_baseline(run, manifest, config['BaselineRunId']) if config.get('BaselineRunId') else None
        if s['state'] in TERMINAL and not process.alive(s.get('supervisor')):
            with process.Lock(run / 'run.lock', wait_seconds=3):
                report = write_triage(run, manifest, enriched, terminal=True, baseline=baseline)
            return dict(run_id=run.name, path=str(run / 'triage.json'), groups=len(report['groups']), fixes=len(report['changes']), state=s['state']), 0
        report = build_triage(run.name, manifest, enriched, baseline)
        return dict(run_id=run.name, state=s['state'], partial=True, triage=report), 0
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
        if any(not i['sha256'] for i in manifest['inputs']) and (
                manifest.get('inputs_frozen_utc') or any(e['kind'] == 'case-start' for e in events(run))):
            raise RuntimeError('Frozen input hashes are incomplete; start a new run')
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
    stages = [s[13:] for s in lines if s.startswith('audit stage: ')]
    return dict(pending=stages[-1] if stages else None, stages=stages,
                pacing=next((s[14:] for s in reversed(lines) if s.startswith('audit pacing: ')), None),
                gameplay_speed=next((s[22:] for s in reversed(lines) if s.startswith('audit gameplay speed: ')), None),
                speed_events=[s for s in lines if s.startswith(('audit speed setting: ', 'audit fast-forward: '))],
                played_levels=[s[14:] for s in lines if s.startswith('audit played: ')],
                won_levels=[s[11:] for s in lines if s.startswith('audit won: ')],
                lost_levels=[s[12:] for s in lines if s.startswith('audit lost: ')],
                progress=[s for s in lines if s.startswith('audit progress: ')],
                last_input=next((s for s in reversed(lines) if s.startswith('audit input: ')), None),
                reached=[s[15:] for s in lines if s.startswith('audit reached: ')],
                actions=[s[14:] for s in lines if s.startswith('audit action: ')],
                screens=[s[14:] for s in lines if s.startswith('audit screen: ')],
                requested_levels=[m.group(1) for s in lines if (m := re.fullmatch(r'audit scenario requested: ([a-z0-9_-]+(?:/[a-z0-9_-]+)*)', s))],
                native_board_ids=sorted({m.group(1) for s in lines if (m := re.match(r'audit board: ([a-z0-9_-]+(?:/[a-z0-9_-]+)*) phase=', s))}),
                host_events=list(dict.fromkeys(s for s in lines if s.startswith('audit host: '))),
                native=[s for s in lines if s.startswith(('game startup:', 'startup stops:', 'guest lifecycle:', 'startup service argument:', 'audit scenario rejected:', 'audit scenario blocked:', 'audit board:', 'audit policy blocked:'))])

def meaningful_observation(obs, policy):
    if not policy:
        # An emitted controller input alone is never evidence of progress.
        return {key: value for key, value in obs.items() if key not in ('last_input', 'host_events')}
    # Once the exercise starts, cursor motion, repeated input pulses and UI
    # repaints cannot extend its native-progress deadline.
    if len(obs.get('reached', [])) == 0:
        return {key: value for key, value in obs.items() if key not in ('last_input', 'host_events')}
    state = {key: obs.get(key) for key in ('reached', 'pending', 'progress', 'played_levels', 'won_levels', 'lost_levels')}
    state['board'] = [line for line in obs.get('native', []) if line.startswith('audit board:')]
    return state


def stage_budget(config, case, obs):
    if discovery_case(case):
        return min(config['DiscoveryTimeoutSeconds'], max(config['StageTimeoutSeconds'], 300))
    pending = obs.get('pending') or ''
    if case.get('policy') and pending.startswith('gameplay:'):
        return config['GameplayIdleTimeoutSeconds']
    return config['StageTimeoutSeconds']


def oversized_log(directory):
    for path in directory.glob('*.log'):
        try:
            if path.stat().st_size > 8 * 1024**2:
                return path.name
        except FileNotFoundError:
            continue
    return None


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
        for key, relative in [('TEMP', 'temp'), ('TMP', 'temp'), ('LOCALAPPDATA', 'local-app-data'), ('APPDATA', 'roaming-app-data')]:
            private = scratch / relative
            private.mkdir(exist_ok=True)
            os.environ[key] = str(private)
        tempfile.tempdir = None
        copy_started = time.monotonic()
        if c.get('execution_kind') == 'xbox-acceptance':
            package_hash = next(i['sha256'] for i in manifest['inputs'] if i['path'] == cfg['XboxPackage'])
            args = ['powershell.exe', '-NoProfile', '-File', str(Path(cfg['Root']) / 'scripts/audit-xbox-acceptance.ps1'),
                    '-Package', cfg['XboxPackage'], '-PackageSha256', package_hash, '-EvidenceDirectory', str(evidence), '-ConsoleIp', cfg['ConsoleIp']]
            if cfg.get('XboxObservations'):
                args.extend(['-Observations', cfg['XboxObservations']])
            with (evidence / 'console-capture.stdout.log').open('wb') as out, (evidence / 'console-capture.stderr.log').open('wb') as err:
                code = subprocess.call(args, cwd=scratch, stdout=out, stderr=err, stdin=subprocess.DEVNULL,
                                       creationflags=subprocess.CREATE_NO_WINDOW)
            assessment_path = evidence / 'console-assessment.json'
            if code or not assessment_path.is_file():
                atomic(evidence / 'worker.json', dict(outcome='blocked', finding=f'Xbox capture process exit {code}', milestones=[]))
                return 3
            assessment = read(assessment_path)
            atomic(evidence / 'worker.json', dict(outcome=assessment['outcome'], finding=assessment['finding'],
                   milestones=assessment['milestones'], xbox_assessment=assessment))
            return 0
        if discovery_case(c):
            sys.path.insert(0, cfg['InventoryDependencies'])
            from content_inventory import inventory, save_inventory
            last = [0, None]
            def inventory_progress(stage, counts):
                if (evidence / 'stop.json').exists():
                    raise RuntimeError('Inventory cancellation requested')
                now = time.monotonic()
                if now - last[0] >= 1 or stage != last[1]:
                    atomic(evidence / 'inventory-progress.json', dict(stage=stage, **counts), durable=False)
                    last[:] = [now, stage]
            result = inventory(cfg['Obb'], cfg['StartupCdnArchive'], inventory_progress)
            result['inputs'] = [dict(role=role, **next(i for i in manifest['inputs'] if i['path'] == cfg[key]))
                for role, key in [('obb', 'Obb'), ('startup', 'StartupCdnArchive')]]
            result['gaps'] = [g for g in result['gaps'] if not g.startswith('Archive-wide hashes')]
            inventory_progress('publishing-inventory', dict(level_records=result['coverage']['level_records']))
            summary = save_inventory(result, evidence)
            atomic(evidence / 'worker.json', dict(outcome='failed' if summary['extraction_errors'] else 'passed',
                finding=f"Static discovery only; {summary['extraction_errors']} extraction errors; runtime coverage is zero",
                milestones=['inventory-published'], inventory=summary))
            return 0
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
            if fake.startswith('isolation'):
                private = Path(tempfile.gettempdir()) / 'case-marker.txt'
                if private.exists():
                    raise RuntimeError('Previous case temporary marker leaked into this attempt')
                private.write_text(case_id, encoding='utf-8')
                if private.read_text() != case_id or scratch not in private.parents:
                    raise RuntimeError('Private temporary path is outside this attempt')
                atomic(evidence / 'isolation.json', dict(temp=str(private), appdata=os.environ['APPDATA'], local_appdata=os.environ['LOCALAPPDATA']))
            outcome = 'failed' if fake == 'fail' else 'passed'
            atomic(evidence / 'worker.json', dict(outcome=outcome, finding='Failure injection' if outcome == 'failed' else None, milestones=[]))
            return 0
        if c.get('setup_dependency'):
            atomic(evidence / 'worker.json', dict(outcome='blocked', finding=c['setup_dependency'], milestones=[]))
            return 3
        fixture = Path(c['fixture']) if c.get('fixture') else None
        if fixture:
            def skip_replaced_archive(directory, names):
                return ['1.5.0.main.tar'] if cfg.get('StartupCdnArchive') and Path(directory) == fixture / 'No_Backup' and '1.5.0.main.tar' in names else []
            shutil.copytree(fixture / 'No_Backup', scratch / 'No_Backup', ignore=skip_replaced_archive)
        else:
            (scratch / 'No_Backup').mkdir()
        progress_before = profile_progress(scratch / 'No_Backup/pp.dat') if scenario_mode(cfg) else None
        if progress_before is not None:
            atomic(evidence / 'profile-progress.json', dict(before=progress_before))
        if c.get('expected_saved_level') and progress_before.get('saved_level') != c['expected_saved_level']:
            atomic(evidence / 'worker.json', dict(outcome='blocked', finding='Checkpoint saved level does not match the declared progression precondition',
                milestones=[], profile_evidence=dict(before=progress_before)))
            return 3
        if cfg.get('StartupCdnArchive'):
            shutil.copyfile(cfg['StartupCdnArchive'], scratch / 'No_Backup/1.5.0.main.tar')
        if fixture and (fixture / 'Android/data').exists():
            shutil.copytree(fixture / 'Android/data', scratch / 'Android/data')
        obb = Path(cfg['Obb'])
        package_root = canonical_obb_root(obb)
        if package_root is None:
            target = scratch / OBB_REL
            target.parent.mkdir(parents=True)
            shutil.copyfile(obb, target)
        atomic(evidence / 'preparation.json', dict(copy_seconds=round(time.monotonic() - copy_started, 3),
                                                  scratch_bytes=tree_size(scratch), canonical_obb=package_root is not None))
        env = dict(os.environ)
        env['PATH'] = str(run / 'pinned/angle') + os.pathsep + env['PATH']
        env['PVZ2_AUDIT_SURFACE'] = cfg['Surface']
        env['PVZ2_AUDIT_PACING'] = cfg.get('Pacing', 'normal')
        env['PVZ2_AUDIT_GAMEPLAY_SPEED'] = cfg.get('GameplaySpeed', 'normal')
        env['PVZ2_AUDIT_PACKAGE_ROOT'] = str(package_root) if package_root else ''
        mode = 'scenario-v1' if scenario_mode(cfg) else 'audit'
        if cfg['Backend'] == 'jit':
            mode = 'jit-' + mode
            env['PATH'] = str(run / 'pinned/jit') + os.pathsep + env['PATH']
            env['PVZ2_AUDIT_JIT_DLL'] = str(run / 'pinned/jit/pvz2_audit_jit.dll')
            env['PVZ2_AUDIT_JIT_RANGES'] = str(run / 'pinned/guest/jit-ranges.txt')
        with (evidence / 'probe.stdout.log').open('wb') as out, (evidence / 'probe.stderr.log').open('wb') as err:
            p = subprocess.Popen([str(run / 'pinned/probe' / Path(cfg['Probe']).name), mode,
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
        fault = next((line for line in obs['host_events'] if re.match(
            r'audit host: kind=(unsupported|dispatch-miss|undefined|breakpoint|hook-failure) ', line)), fault)
        expected = [s.split(':')[2] for s in c['steps'].split(',')]
        passed = code == 0 and not fault and obs['reached'] == expected
        blocked = next((line for line in obs['native'] if line.startswith('audit scenario blocked:')), None)
        policy_block = next((line for line in obs['native'] if line.startswith('audit policy blocked:')), None)
        blocked = blocked or policy_block
        plant_status = {}
        if c.get('content_smoke', {}).get('category') == 'plant':
            placement, food_status, _ = plant_observation(obs['progress'], c['content_smoke']['target'])
            plant_status = dict(plant_placement='verified' if placement else 'not-observed', plant_food=food_status)
        food_unverified = None if c.get('batch_members') else next((line for line in obs['progress']
                           if line.startswith('audit progress: plant food unverified ')), None)
        if food_unverified:
            blocked = blocked or food_unverified.removeprefix('audit progress: ')
            passed = False
        if cfg.get('Pacing') == 'unpaced' and obs.get('pacing') != 'unpaced':
            blocked = 'Probe did not acknowledge requested unpaced execution'
            passed = False
        if cfg.get('GameplaySpeed') == 'maximum' and obs.get('gameplay_speed') != 'maximum':
            blocked = 'Probe did not acknowledge requested maximum gameplay speed'
            passed = False
        rejected = next((line for line in obs['native'] if line.startswith('audit scenario rejected:')), None)
        profile_evidence = dict(before=progress_before, after=profile_progress(scratch / 'No_Backup/pp.dat')) if scenario_mode(cfg) else None
        if profile_evidence is not None:
            atomic(evidence / 'profile-progress.json', profile_evidence)
        profile_finding = None
        if passed and c.get('expected_created_level'):
            after = profile_evidence['after']
            if (progress_before['status'] != 'absent' or after.get('saved_level') != c['expected_created_level'] or
                    after.get('tutorial_flags') != []):
                passed = False
                profile_finding = 'Fresh-profile progression does not match the declared created level and empty tutorial flags'
        atomic(evidence / 'worker.json', dict(outcome='passed' if passed else 'blocked' if blocked and not fault else 'failed',
            finding=fault or blocked or rejected or profile_finding or (None if passed else f'Probe exit {code}; expected destinations {expected}, observed {obs["reached"]}'),
            milestones=obs['reached'], requested_levels=obs['requested_levels'], probe_exit_code=code, profile_evidence=profile_evidence,
            case_local=bool(policy_block or (blocked and obs['requested_levels'])), pending=obs['pending'], **plant_status,
            played_levels=obs['played_levels'], won_levels=obs['won_levels'], lost_levels=obs['lost_levels'],
            native_board_ids=obs['native_board_ids'], observed_stages=obs['stages'], host_events=obs['host_events'],
            content_observations=obs['progress'] if c.get('content_smoke') or c.get('batch_members') else [],
            last_meaningful=(obs['progress'] or obs['native'] or [None])[-1]))
        return 0
    except Exception as e:
        atomic(evidence / 'worker.json', dict(outcome='blocked', finding=str(e), milestones=[]))
        return 3
    finally:
        clean(scratch, run)

def binary_mapping(run, manifest):
    cfg = manifest['config']
    if cfg['Suite'] in ('self-test', 'inventory', 'xbox'):
        return []
    mapping = [(Path(cfg['Probe']), run / 'pinned/probe' / Path(cfg['Probe']).name)]
    mapping += [(p, run / 'pinned/probe' / p.name) for p in Path(cfg['Probe']).parent.glob('*.dll')]
    mapping += [(Path(cfg['GuestDir']) / n, run / 'pinned/guest' / n) for n in ('pvz2_native.dll', 'pvz2_guest.img')]
    # Optional identity metadata is pinned only if it was part of this run's
    # frozen input list, including runs launched before this feature existed.
    identity = Path(cfg.get('AotIdentity') or Path(cfg['GuestDir']) / 'aot-identity.json')
    if any(Path(item['path']) == identity for item in manifest.get('inputs', [])):
        mapping.append((identity, run / 'pinned/guest/aot-identity.json'))
    if cfg['Backend'] == 'jit':
        mapping += [(Path(item['path']), run / 'pinned/jit' / Path(item['path']).name)
                    for item in manifest['inputs'] if Path(item['path']).parent == Path(cfg['JitDir'])]
    mapping += [(p, run / 'pinned/angle' / p.name) for p in Path(cfg['AngleDir']).glob('*.dll')]
    return mapping


def pin_binaries(run, manifest):
    mapping = binary_mapping(run, manifest)
    hashes = {Path(item['path']): item['sha256'] for item in manifest.get('inputs', [])}
    for src, dst in mapping:
        expected = hashes.get(src) or digest(src)
        if dst.exists():
            if digest(dst) != expected:
                raise RuntimeError(f'Pinned artifact changed: {dst}')
            if not os.path.samefile(src, dst):
                continue
        dst.parent.mkdir(parents=True, exist_ok=True)
        temporary = dst.with_name(dst.name + '.partial')
        try:
            # A build can overwrite an executable in place after the run releases
            # its input locks. Hard links would then corrupt historical evidence.
            shutil.copyfile(src, temporary)
            if digest(temporary) != expected:
                raise RuntimeError(f'Pin copy mismatch: {src}')
            os.replace(temporary, dst)
        finally:
            temporary.unlink(missing_ok=True)


def pending_pin_bytes(run, manifest):
    return sum(src.stat().st_size for src, dst in binary_mapping(run, manifest)
               if not dst.exists() or os.path.samefile(src, dst))


def expand_sweep(run, manifest, pins):
    """Freeze the generated denominator before the first runtime case starts."""
    cfg = manifest['config']
    if cfg['Suite'] not in SWEEP_SUITES or cfg.get('InventoryFile'):
        return
    discovery = next((r for r in reversed(results(run)) if r['case_id'] == 'inventory'), None)
    if not discovery or not discovery.get('inventory'):
        return
    inventory = run / discovery['evidence'] / 'inventory.json'
    if not inventory.is_file():
        raise RuntimeError('Discovery did not publish a complete inventory; resume discovery or supply a verified inventory')
    if (run / 'status.json').exists():
        snapshot(run, stage='planning-levels')
    new_config = dict(cfg, InventoryFile=str(inventory))
    cases, required = prepare(run, new_config)
    frozen = {item['path']: item for item in manifest['inputs']}
    added = [item for item in required if item['path'] not in frozen]
    if len(added) != 1 or added[0]['path'] != str(inventory):
        raise RuntimeError('Sweep prerequisites changed during discovery; start a new run')
    pins.append(process.pin(inventory))
    added[0]['sha256'] = digest(inventory)
    expected = new_config['ScenarioInputHashes']
    if any(expected.get(item['path'], item['sha256']) != item['sha256'] for item in [*manifest['inputs'], *added]):
        raise RuntimeError('Generated inventory provenance differs from pinned assets')
    # Update the list in place so the supervisor's case iterator includes the
    # newly frozen obligations. The persisted manifest survives interruption.
    manifest['cases'].extend(cases)
    manifest['inputs'].extend(added)
    cfg.update(new_config)
    atomic(run / 'run.json', manifest)
    append(run, 'sweep-plan-frozen', level_cases=len(cases), inventory_sha256=added[0]['sha256'])
    if (run / 'status.json').exists():
        snapshot(run, stage='cases')
    publish(run, manifest=manifest)


def guest_preflight(run, manifest):
    cfg = manifest['config']
    if cfg['Suite'] in ('self-test', 'inventory', 'xbox'):
        return
    snapshot(run, stage='guest-preflight', input_path=None, input_bytes_read=None)
    args = [str(run / 'pinned/probe' / Path(cfg['Probe']).name), 'guest',
            str(run / 'pinned/guest/pvz2_native.dll'), str(run / 'pinned/guest/pvz2_guest.img')]
    job = process.Job('Local\\PvZ2Audit-preflight-' + uuid.uuid4().hex)
    child = None
    try:
        with (run / 'probe-preflight.stdout.log').open('wb') as out, (run / 'probe-preflight.stderr.log').open('wb') as err:
            child = subprocess.Popen(args, cwd=run, stdout=out, stderr=err, stdin=subprocess.DEVNULL,
                                     creationflags=subprocess.CREATE_NO_WINDOW)
            try:
                job.assign(child)
            except BaseException:
                child.kill()
                raise
            deadline = time.monotonic() + (min(600, cfg['StageTimeoutSeconds']) if cfg['Suite'] in LOCAL_CASE_SUITES or cfg.get('SmokeScenario') else 20)
            while child.poll() is None:
                if (run / 'cancel.json').exists():
                    raise RuntimeError('Cancelled during shared guest preflight')
                if time.monotonic() >= deadline:
                    raise RuntimeError('Shared guest preflight timed out; see probe-preflight logs')
                time.sleep(.1)
            code = child.returncode
    finally:
        job.close()
        if child:
            child.wait(timeout=5)
    append(run, 'guest-preflight', exit_code=code)
    if code or 'GUEST PASS' not in (run / 'probe-preflight.stdout.log').read_text(errors='replace').splitlines():
        raise RuntimeError(f'Shared guest preflight rejected probe/guest pair (exit {code}); see probe-preflight.stdout.log and .stderr.log')
    identity_path = run / 'pinned/guest/aot-identity.json'
    if identity_path.is_file():
        identity = read(identity_path)
        hashes = {Path(item['path']).name: item['sha256'] for item in manifest['inputs']
                  if Path(item['path']).parent == Path(cfg['GuestDir'])}
        if (identity.get('schema') != 1 or identity.get('lane') != 'aot' or
                identity.get('image_sha256') != hashes.get('pvz2_guest.img') or
                identity.get('native_sha256') != hashes.get('pvz2_native.dll')):
            raise RuntimeError('Guest identity is for a different image or translation')
    if cfg['Backend'] == 'jit':
        if not identity_path.is_file():
            raise RuntimeError('Missing pinned JIT executable ranges')
        jit_hashes = {Path(item['path']).name.lower(): item['sha256'] for item in manifest['inputs']
                      if Path(item['path']).parent == Path(cfg['JitDir'])}
        for item in manifest['inputs']:
            path = Path(item['path'])
            if path.parent in (Path(cfg['Probe']).parent, Path(cfg['AngleDir'])):
                expected = jit_hashes.get(path.name.lower())
                if expected and expected != item['sha256']:
                    raise RuntimeError(f'Conflicting pinned DLL dependency for JIT: {path.name}')
        ranges = []
        for module in identity['modules']:
            for segment in module['segments']:
                if segment['executable'] and segment['filesz'] >= 4:
                    ranges.append((module['base'] + segment['offset'], segment['filesz'] & ~3))
        if not ranges or any(start & 3 for start, size in ranges):
            raise RuntimeError('Invalid JIT executable geometry')
        atomic(run / 'pinned/guest/jit-ranges.txt', ''.join(f'{start:x} {size:x}\n' for start, size in sorted(ranges)), text=True)
        env = dict(os.environ, PATH=str(run / 'pinned/jit') + os.pathsep + os.environ['PATH'])
        check = subprocess.run([args[0], 'jit-bridge-test', str(run / 'pinned/jit/pvz2_audit_jit.dll')],
                               capture_output=True, env=env, timeout=min(600, max(60, cfg['StageTimeoutSeconds'])),
                               creationflags=subprocess.CREATE_NO_WINDOW)
        (run / 'jit-preflight.stdout.log').write_bytes(check.stdout)
        (run / 'jit-preflight.stderr.log').write_bytes(check.stderr)
        if check.returncode or b'JIT BRIDGE PASS' not in check.stdout:
            raise RuntimeError('JIT bridge native self-test failed; see jit-preflight logs')
        append(run, 'jit-preflight', exit_code=check.returncode)
    if cfg['Suite'] in {'mechanics', 'full'}:
        snapshot(run, stage='validating-mechanic-routes')
        probe = str(run / 'pinned/probe' / Path(cfg['Probe']).name)
        checked_policies = set()
        for case in manifest['cases']:
            if not case.get('steps') or case.get('setup_dependency'):
                continue
            if case.get('suite_origin') == 'level':
                if case.get('policy') in checked_policies:
                    continue
                checked_policies.add(case.get('policy'))
            if (run / 'cancel.json').exists():
                raise RuntimeError('Cancelled during mechanic route validation')
            check = subprocess.run([probe, 'validate-scenario-v1', case['steps']], capture_output=True,
                                   timeout=30, creationflags=subprocess.CREATE_NO_WINDOW)
            if check.returncode:
                case['setup_dependency'] = 'Pinned native route parser rejected this mechanic case'
        atomic(run / 'run.json', manifest)
        atomic(run / 'routes.json', manifest['cases'])
        append(run, 'mechanic-route-validation', blocked=sum(bool(c.get('setup_dependency')) for c in manifest['cases']))

def predecessor_path(parent, run_id):
    if not re.fullmatch(r'[0-9]{8}T[0-9]{6}Z-[0-9a-f]{10}', run_id):
        raise RuntimeError('Invalid predecessor run ID')
    path = parent / run_id
    if (not path.is_dir() or path.resolve().parent != parent.resolve() or path.is_symlink() or
            getattr(path.lstat(), 'st_file_attributes', 0) & 0x400):
        raise RuntimeError('Predecessor must be a real run directory in this workspace')
    return path


def wait_for_predecessor(run, config):
    """Serialize a queued mechanic campaign behind an existing audit process.

    The wait happens in the detached supervisor and never consumes the runtime
    case budget or starts another guest while the predecessor owns its job.
    """
    predecessor_id = config.get('AfterRunId')
    if not predecessor_id:
        return
    predecessor = predecessor_path(run.parent, predecessor_id)
    snapshot(run, stage='waiting-for-predecessor', waiting_for=predecessor_id)
    append(run, 'predecessor-wait', predecessor=predecessor_id)
    publish(run)
    last_heartbeat = time.monotonic()
    while True:
        if (run / 'cancel.json').exists():
            raise RuntimeError('Cancelled while waiting for predecessor')
        status = read(predecessor / 'status.json')
        if status['state'] not in TERMINAL and not process.alive(status.get('supervisor')):
            status = recover(predecessor)
        if status['state'] in TERMINAL and not process.alive(status.get('supervisor')):
            break
        if time.monotonic() - last_heartbeat >= 30:
            snapshot(run, waiting_for=predecessor_id, predecessor_state=status['state'])
            last_heartbeat = time.monotonic()
        time.sleep(1)
    append(run, 'predecessor-released', predecessor=predecessor_id, state=status['state'])
    snapshot(run, stage='preparing-inputs', waiting_for=None, predecessor_state=status['state'])
    publish(run)


def supervise(run):
    with process.Lock(run / 'run.lock'):
        manifest = read(run / 'run.json')
        cfg = manifest['config']
        pins = []
        job, child, gpu = None, None, None
        started = time.monotonic()
        snapshot(run, 'running', supervisor=process.identity(), active_cases=[], finding=None, final_exit_code=None)
        append(run, 'supervisor-started', process=process.identity())
        publish(run, manifest=manifest)
        try:
            if cfg.get('AfterRunId') and not manifest.get('inputs_frozen_utc'):
                snapshot(run, stage='freezing-queued-inputs')
                last_update = [0]
                def queue_progress(path, offset):
                    if (run / 'cancel.json').exists():
                        raise RuntimeError('Cancelled while freezing queued inputs')
                    if time.monotonic() - last_update[0] >= 1:
                        snapshot(run, input_path=str(path), input_bytes_read=offset)
                        last_update[0] = time.monotonic()
                freeze_queued_mechanics(run, manifest, queue_progress)
            wait_for_predecessor(run, cfg)
            started = time.monotonic()
            # Hold read locks on canonical inputs across verification/copy/execution.
            for item in manifest['inputs']:
                pins.append(process.pin(item['path']))
            verify(manifest, hash_inputs=False)
            storage(cfg, run=run)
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
                    storage(cfg, run=run)
                    publish(run, manifest=manifest)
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
            for item in manifest['inputs']:
                expected = cfg.get('ScenarioInputHashes', {}).get(item['path'])
                if expected and item['sha256'] != expected:
                    raise RuntimeError(f'Scenario inventory provenance mismatch: {item["path"]}')
            storage(cfg, pending_pin_bytes(run, manifest), run=run)
            clean(run / 'scratch', run)
            snapshot(run, stage='pinning-binaries', input_path=None, input_bytes_read=None)
            pin_binaries(run, manifest)
            for path in (run / 'pinned').rglob('*') if (run / 'pinned').exists() else []:
                if path.is_file():
                    pins.append(process.pin(path))
            guest_preflight(run, manifest)
            expand_sweep(run, manifest, pins)
            if cfg['Suite'] not in ('self-test', 'inventory', 'xbox'):
                gpu = process.GpuSampler()
            prior = results(run)
            content_batches = {r['case_id']: r for r in prior if r['case_id'].startswith('content-batch-')}
            snapshot(run, stage='cases', input_path=None, input_bytes_read=None)
            completed = {r['case_id'] for r in prior if r['outcome'] in DONE or
                         (cfg['Suite'] in LOCAL_CASE_SUITES and r.get('case_local'))}
            if cfg['Suite'] in SWEEP_SUITES and not cfg.get('InventoryFile'):
                completed.discard('inventory')
            terminal, exit_code = 'completed', 0
            last_blocked_publish = time.monotonic()
            for c in manifest['cases']:
                if (run / 'cancel.json').exists():
                    terminal, exit_code = 'cancelled', 4
                    break
                if c['id'] in completed:
                    continue
                if c.get('content_batch') in content_batches and record_content_batch_member(run, c, content_batches[c['content_batch']]):
                    continue
                if time.monotonic() - started >= cfg['TotalTimeoutSeconds']:
                    terminal, exit_code = 'blocked', 3
                    snapshot(run, finding='Total run budget exhausted; resume to attempt unfinished cases')
                    break
                disk_sample = storage(cfg, scratch_requirement(manifest, c), run=run)
                attempt = 1 + max([r['attempt'] for r in prior if r['case_id'] == c['id']] or [0])
                evidence = Path('cases') / c['id'] / str(attempt)
                directory = run / evidence
                directory.mkdir(parents=True)
                if cfg['Suite'] in LOCAL_CASE_SUITES and c.get('setup_dependency'):
                    result = dict(case_id=c['id'], attempt=attempt, outcome='blocked', case_local=True,
                                  finding=c['setup_dependency'], milestones=[], evidence=evidence.as_posix(), finished_utc=utc())
                    atomic(directory / 'worker.json', result)
                    append(run, 'case-result', result=result)
                    # The frozen plan already records every setup dependency.
                    # Publish in batches without launching thousands of empty workers.
                    if time.monotonic() - last_blocked_publish > 5:
                        publish(run, manifest=manifest)
                        last_blocked_publish = time.monotonic()
                    continue
                gate = directory / 'start.gate'
                name = 'Local\\PvZ2Audit-' + uuid.uuid4().hex
                memory_limit = cfg.get('CaseMemoryBudgetMB', 0) * 1024**2
                if memory_limit and process.memory_status()['available_commit_bytes'] < memory_limit:
                    raise RuntimeError('Available system commit is below the configured case job memory budget')
                job = process.Job(name, memory_limit=memory_limit)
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
                last_obs = last_meaningful = None
                last_signature = None
                last_resource = case_start
                latest_resource = sample_resources(job, directory, case_start, storage_sample=disk_sample, gpu=gpu)
                outcome, finding = None, None
                while child.poll() is None:
                    now = time.monotonic()
                    source_path = directory / ('inventory-progress.json' if discovery_case(c) and (directory / 'inventory-progress.json').exists() else 'probe.stdout.log')
                    try:
                        info = source_path.stat()
                        signature = (source_path, info.st_size, info.st_mtime_ns)
                    except FileNotFoundError:
                        signature = (source_path, None, None)
                    if signature != last_signature or last_obs is None:
                        obs = read(source_path) if source_path.name == 'inventory-progress.json' else observed(source_path)
                        last_signature = signature
                    else:
                        obs = last_obs
                    meaningful = meaningful_observation(obs, c.get('policy'))
                    if meaningful != last_meaningful:
                        progress, last_meaningful = now, meaningful
                        atomic(directory / 'checkpoints.json', obs, durable=False)
                        # Full state is retained in the case checkpoint and log.
                        # Sweep events retain concise deltas to bound journal growth.
                        event_obs = obs if cfg['Suite'] not in BROAD_SUITES else {
                            'pending': obs.get('pending', obs.get('stage')), 'reached': obs.get('reached', []),
                            'last_progress': (obs.get('progress') or [None])[-1],
                            'last_native': (obs.get('native') or [None])[-1]}
                        append(run, 'stage', case_id=c['id'], observed=event_obs)
                    last_obs = obs
                    if (run / 'cancel.json').exists():
                        snapshot(run, 'cancelling')
                        # Cooperate at the supervisor boundary, then close only this owned job.
                        outcome, finding = 'cancelled', 'Cancellation requested'
                    elif now - case_start > (cfg['DiscoveryTimeoutSeconds'] if discovery_case(c) and cfg['Suite'] in SWEEP_SUITES else cfg['CaseTimeoutSeconds']):
                        outcome, finding = 'timed-out', 'Case timeout; last native checkpoint in checkpoints.json'
                    elif now - progress > (stage_budget(cfg, c, obs) if cfg['Suite'] in SWEEP_SUITES or c.get('policy') else cfg['StageTimeoutSeconds']):
                        outcome, finding = 'timed-out', 'No native route progress within stage budget; pending condition and last state in checkpoints.json'
                    elif now - started > cfg['TotalTimeoutSeconds']:
                        outcome, finding = 'interrupted', 'Total run time budget exhausted'
                    elif oversized_log(directory):
                        outcome, finding = 'blocked', 'Per-log 8 MiB evidence limit exceeded; log retained without truncation'
                    elif now - heartbeat > (10 if cfg['Suite'] in BROAD_SUITES else 1):
                        try:
                            disk_sample = storage(cfg, run=run)
                        except RuntimeError as error:
                            outcome, finding = 'blocked', str(error)
                        snapshot(run, active_cases=[dict(active, stage=obs, resources=latest_resource)])
                        if cfg['Suite'] not in BROAD_SUITES:
                            publish(run, manifest=manifest)
                        heartbeat = now
                    if now - last_resource >= 5:
                        latest_resource = sample_resources(job, directory, case_start, storage_sample=disk_sample, gpu=gpu)
                        last_resource = now
                    if outcome == 'cancelled':
                        atomic(directory / 'stop.json', dict(requested_utc=utc()))
                        try:
                            child.wait(timeout=2)
                        except subprocess.TimeoutExpired:
                            pass
                    if outcome:
                        break
                    time.sleep(.1)
                try:
                    disk_sample = storage(cfg, run=run)
                except RuntimeError as error:
                    disk_sample = dict(artifact_bytes=tree_size(run), finding=str(error))
                    if not outcome:
                        outcome, finding = 'blocked', str(error)
                sample_resources(job, directory, case_start, final=True, storage_sample=disk_sample, gpu=gpu)
                job.close()  # Handles timeout, guest crash and lingering descendants.
                job = None
                child.wait(timeout=10)
                if not outcome and oversized_log(directory):
                    outcome, finding = 'blocked', 'Per-log 8 MiB evidence limit exceeded; log retained without truncation'
                if outcome:
                    # Persist the final observed state even if input pulses were
                    # correctly ignored by the progress timer.
                    if last_obs is not None:
                        atomic(directory / 'checkpoints.json', last_obs, durable=False)
                    record_interrupted(run, active, outcome, finding, manifest)
                else:
                    outcome = record_worker_result(run, active, manifest)
                    if outcome is None:
                        outcome = 'failed'
                        record_interrupted(run, active, outcome, f'Worker crashed, exit {child.returncode}', manifest)
                if discovery_case(c):
                    clean_inventory_temporary(run, evidence)
                clean(run / 'scratch' / c['id'], run)
                append(run, 'cleanup', case_id=c['id'], scratch_removed=True)
                snapshot(run, active_cases=[])
                if c.get('batch_members'):
                    content_batches[c['id']] = results(run)[-1]
                publish(run, manifest=manifest)
                if discovery_case(c) and cfg['Suite'] in SWEEP_SUITES and outcome in DONE:
                    expand_sweep(run, manifest, pins)
                    if not cfg.get('InventoryFile'):
                        terminal, exit_code = 'blocked', 3
                        snapshot(run, finding='Discovery did not publish its inventory; resume to retry discovery')
                        break
                if outcome == 'blocked' and (c.get('setup_dependency') or (cfg['Suite'] in LOCAL_CASE_SUITES and
                        (directory / 'worker.json').exists() and read(directory / 'worker.json').get('case_local', False))):
                    # A fixture dependency is local to this scenario, so later independent cases still run.
                    continue
                if outcome in {'cancelled', 'interrupted', 'blocked'}:
                    terminal, exit_code = ('cancelled', 4) if outcome == 'cancelled' else ('blocked', 3)
                    break
            if terminal == 'completed' and any(r['outcome'] in {'failed', 'timed-out'} for r in results(run)):
                exit_code = 2
            if terminal == 'completed' and any(r['outcome'] == 'blocked' for r in results(run)):
                terminal, exit_code = 'blocked', 3
            clean(run / 'scratch', run)
            append(run, 'terminal', state=terminal, exit_code=exit_code)
            finish(run, terminal, active_cases=[], final_exit_code=exit_code, finished_utc=utc(), run_active_seconds=round(time.monotonic()-started, 3))
        except Exception as e:
            if job:
                job.close()
                job = None
            if child:
                child.wait(timeout=10)
            s = read(run / 'status.json')
            for active in s.get('active_cases', []):
                if not any(r['case_id'] == active['case_id'] and r['attempt'] == active['attempt'] for r in results(run)):
                    if record_worker_result(run, active, manifest) is None:
                        record_interrupted(run, active, 'interrupted', str(e), manifest)
                if cfg['Suite'] == 'inventory' or cfg['Suite'] in SWEEP_SUITES:
                    clean_inventory_temporary(run, active['evidence'])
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
            if gpu:
                gpu.close()
            for handle in pins:
                process.close(handle)
            # finish() already published a terminal report while inputs were pinned.
        return exit_code

def tree_size(path):
    # The worker creates and removes scratch entries while we sample its budget.
    # Count a file from one stat result; disappearing paths are already gone.
    def scan_error(error):
        if not isinstance(error, FileNotFoundError):
            raise error

    total = 0
    for directory, _, files in os.walk(path, onerror=scan_error, followlinks=False):
        for name in files:
            try:
                info = os.stat(os.path.join(directory, name), follow_symlinks=False)
            except FileNotFoundError:
                continue
            if stat.S_ISREG(info.st_mode):
                total += info.st_size
    return total

def configuration(request):
    request = expand_rerun_request(request)
    if request.get('Suite') != 'content-smoke' and {'Focus', 'Part', 'Parts'} & request.keys():
        raise ValueError('-Focus, -Part and -Parts apply only to -Suite content-smoke')
    cfg = dict(DEFAULTS)
    if request.get('Suite', 'smoke') == 'smoke' and not request.get('RoutesFile') and (not request.get('Case') or any(c in SMOKE_CASES for c in ([request['Case']] if isinstance(request['Case'], str) else request['Case']))):
        cfg.update(CaseTimeoutSeconds=600, StageTimeoutSeconds=240, TotalTimeoutSeconds=2400, ArtifactBudgetMB=4096)
    if request.get('Suite') == 'mechanics':
        cfg.update(CaseTimeoutSeconds=900, StageTimeoutSeconds=240, TotalTimeoutSeconds=604800, ArtifactBudgetMB=8192)
    if request.get('Suite') in BROAD_SUITES:
        cfg.update(CaseTimeoutSeconds=900 if request['Suite'] == 'all-level-play' else 300,
                   StageTimeoutSeconds=240, TotalTimeoutSeconds=604800, ArtifactBudgetMB=16384)
    if request.get('Suite') == 'content-smoke':
        cfg.update(Surface='640x360', ZombieSeconds=3, CaseTimeoutSeconds=240, StageTimeoutSeconds=65)
    if request.get('Suite') == 'xbox':
        cfg.update(CaseTimeoutSeconds=180, StageTimeoutSeconds=120, TotalTimeoutSeconds=1800)
    cfg.update(request)
    if isinstance(cfg.get('Case'), str):
        cfg['Case'] = [cfg['Case']]
    if isinstance(cfg.get('Seed'), int):
        cfg['Seed'] = [cfg['Seed']]
    return cfg


def start_request(config):
    if not config.get('SkipIfBusy'):
        return start(config)
    parent = Path(config['Root']) / 'out/compatibility-audit'
    parent.mkdir(parents=True, exist_ok=True)
    with process.Lock(parent / 'scheduled-start.lock', wait_seconds=3):
        active = []
        for path in parent.iterdir():
            if not (path / 'status.json').is_file():
                continue
            state = read(path / 'status.json')
            if state['state'] not in TERMINAL and (process.alive(state.get('supervisor')) or
                    process.alive(read(path / 'receipt.json').get('process'))):
                active.append(path.name)
        if active:
            return dict(state='skipped-busy', active_runs=active, verdict='incomplete'), 0
        return start(config)


def main():
    if sys.argv[1:2] == ['--supervisor']:
        return supervise(Path(sys.argv[2]))
    if sys.argv[1:2] == ['--worker']:
        return worker(Path(sys.argv[2]), sys.argv[3], int(sys.argv[4]), Path(sys.argv[5]))
    try:
        cfg = configuration(json.load(sys.stdin))
        result, code = start_request(cfg) if cfg.get('Action', 'Start') == 'Start' else manage(cfg)
        print(json.dumps(result, ensure_ascii=True))
        return code
    except Exception as e:
        print(json.dumps(dict(error=str(e))))
        return 6

if __name__ == '__main__':
    sys.exit(main())
