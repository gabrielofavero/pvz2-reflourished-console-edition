"""Interactive console for the detached content-smoke campaign."""
import base64
import json
from pathlib import Path
import shutil
import signal
import sys
import time

import compatibility_audit as audit


def latest_campaign(config):
    root = Path(config['Root'])
    work = Path(config['WorkRoot'])
    for path in sorted((root / 'out/compatibility-audit').glob('*/run.json'), reverse=True):
        run = path.parent
        if not (run / 'status.json').is_file() or not (run / 'receipt.json').is_file():
            continue
        manifest = audit.read(path)
        previous = manifest['config']
        if (previous.get('Suite') == 'content-smoke' and previous.get('Focus', 'all') == 'all'
                and not previous.get('Case') and not previous.get('PlanOnly')
                and Path(previous['WorkRoot']) == work):
            audit.safe_dir(run, root / 'out')
            return run, manifest, audit.recover(run)
    return None, None, None


def settled(scope):
    counts = scope.get('outcomes', {})
    return scope.get('settled', sum(counts.get(key, 0) for key in (*audit.DONE, 'blocked')))


def choose_previous(run, manifest, status):
    resumable = bool(manifest['cases']) or status['state'] not in audit.TERMINAL
    print(f"Campaign {run.name} is {status['state']}.")
    if not resumable:
        print(status.get('finding') or 'This campaign stopped during preflight.')
    prompt = '[R]esume, [N]ew run (restart), [Q]uit (R) ' if resumable else '[N]ew run (restart), [Q]uit (Q) '
    while True:
        try:
            answer = input(prompt).strip().lower()
        except (EOFError, KeyboardInterrupt):
            return 'quit'
        if answer in ('r', 'resume', '') and resumable:
            return 'resume'
        if answer in ('n', 'restart'):
            return 'restart'
        if answer in ('q', 'quit', ''):
            return 'quit'


def manage(run, action):
    return audit.manage(dict(Root=str(run.parents[2]), RunId=run.name, Action=action))


def wait_for_stop(run, stopped):
    print('Waiting for the previous supervisor to release its worker...')
    while not stopped():
        status = audit.recover(run)
        if status['state'] in audit.TERMINAL and not audit.process.alive(status.get('supervisor')):
            return True
        time.sleep(0.5)
    return False


def activity(status):
    active = status.get('active_cases') or []
    if active:
        case = active[0]
        stage = case.get('stage') or {}
        progress = stage.get('progress') or []
        detail = (progress[-1].removeprefix('audit progress: ') if progress else
                  stage.get('pending') or stage.get('stage'))
        return f"{case['case_id']} | {detail}" if detail else case['case_id']
    stage = (status.get('stage') or status['state']).replace('-', ' ')
    input_path = status.get('input_path')
    return f'{stage} | {Path(input_path).name}' if input_path else stage


def eta_label(seconds):
    minutes = max(1, round(seconds / 60))
    hours, minutes = divmod(minutes, 60)
    return f'~{hours}h {minutes:02d}m' if hours else f'~{minutes}m'


def progress_line(status, scope):
    total = scope.get('selected', 0)
    if not total:
        return 'Preparing the content inventory and audit plan. ETA pending.'
    counts = scope.get('outcomes', {})
    done = settled(scope)
    setup_gaps = scope.get('setup_blocked', 0)
    runnable = scope.get('runnable', total)
    runnable_done = done - setup_gaps
    remaining = max(0, runnable - runnable_done)
    filled = min(16, int(16 * done / total))
    bar = '#' * filled + '-' * (16 - filled)
    if not remaining:
        eta = '0m'
    else:
        measured = status.get('performance', {}).get('elapsed_case_seconds', 0)
        budget = 60 * scope.get('planned_boots', 0) + scope.get('observation_seconds', 0)
        if runnable_done >= 20 and measured:
            eta = eta_label(measured / runnable_done * remaining)
        elif budget:
            eta = eta_label(budget * remaining / runnable)
        else:
            eta = 'pending'
    blocked = counts.get('blocked', 0) - setup_gaps
    gaps = f' Gaps {setup_gaps}' if 'setup_blocked' in scope else ''
    return (f"[{bar}] {100 * done / total:5.1f}% {done}/{total}  "
            f"Pass {counts.get('passed', 0)} Fail {counts.get('failed', 0)} Timeout {counts.get('timed-out', 0)} "
            f"Blocked {blocked}{gaps} ETA {eta}")


def watch(run, stopped):
    print(f'Run {run.name}\nReport {run / "report.md"}\nCtrl+C requests a stop and keeps completed work.')
    terminal = sys.stdout.isatty()
    previous_activity, previous_line, width = None, None, 0
    legacy_scope, legacy_mtime = {}, None
    while True:
        status = audit.recover(run)
        scope = status.get('content_scope')
        if scope is None and status.get('planned', 0) > 1:
            # Older frozen supervisors publish the content counters in coverage.json.
            path = run / 'coverage.json'
            try:
                mtime = path.stat().st_mtime_ns
            except FileNotFoundError:
                mtime = legacy_mtime
            if legacy_mtime != mtime:
                legacy_scope = audit.read(path).get('content_smoke') or {}
                legacy_mtime = mtime
            scope = legacy_scope
        current = activity(status)
        if current != previous_activity and status['state'] not in audit.TERMINAL:
            if width:
                print('\r' + ' ' * width + '\r', end='')
            print(f'Now: {current}')
            previous_activity, previous_line, width = current, None, 0
        line = progress_line(status, scope or {})
        if line != previous_line:
            if terminal:
                visible = line[:max(1, shutil.get_terminal_size().columns - 1)]
                print('\r' + visible.ljust(width), end='', flush=True)
                width = len(visible)
            else:
                print(line, flush=True)
            previous_line = line
        if status['state'] in audit.TERMINAL:
            if width:
                print()
            print(f"Audit {status['state']}. Report {run / 'report.md'}")
            if status.get('finding'):
                print(status['finding'])
            return status.get('final_exit_code') or 0
        if stopped():
            if width:
                print()
            manage(run, 'Cancel')
            print('Stop requested. Run run-audit again to resume.')
            return 130
        time.sleep(1)


def run_campaign(config):
    run, manifest, status = latest_campaign(config)
    scope = status.get('content_scope', {}) if status else {}
    finished = status and (status['state'] == 'completed' or (
        status['state'] == 'blocked' and scope.get('selected', 0) > 0 and settled(scope) >= scope['selected']))
    choice = choose_previous(run, manifest, status) if run and not finished else 'start'
    if choice == 'quit':
        return 0

    stop_requested = False

    def request_stop(*_):
        nonlocal stop_requested
        stop_requested = True

    def stopped():
        return stop_requested

    signals = (signal.SIGINT, signal.SIGBREAK)
    handlers = {sig: signal.signal(sig, request_stop) for sig in signals}
    try:
        if choice == 'restart' and status['state'] not in audit.TERMINAL:
            manage(run, 'Cancel')
            if not wait_for_stop(run, stopped):
                return 130
        if choice == 'resume':
            if status['state'] not in audit.TERMINAL and (run / 'cancel.json').exists():
                if not wait_for_stop(run, stopped):
                    return 130
                status = audit.recover(run)
            if status['state'] not in audit.TERMINAL:
                return watch(run, stopped)
            result, code = manage(run, 'Resume')
        else:
            if stopped():
                return 130
            print('Preparing the full content audit...', flush=True)
            result, code = audit.start_request(config)
        if result.get('state') == 'skipped-busy':
            raise RuntimeError('Another audit is active: ' + ', '.join(result['active_runs']))
        run = Path(result['receipt']['run_path'])
        if code and result['status']['state'] not in audit.TERMINAL:
            print(f"Launch failed. Report {run / 'report.md'}")
            return code
        return watch(run, stopped)
    finally:
        for sig, handler in handlers.items():
            signal.signal(sig, handler)


def main():
    try:
        request = json.loads(base64.b64decode(sys.argv[1], validate=True))
        request.update(Action='Start', Suite='content-smoke', SkipIfBusy=True)
        request.setdefault('ProfileRoot', str(Path(request['Root']) / 'out/tutorial-fixtures/day2'))
        return run_campaign(audit.configuration(request))
    except KeyboardInterrupt:
        return 130
    except (OSError, RuntimeError, ValueError) as error:
        print(f'run-audit: {error}', file=sys.stderr)
        return 6


if __name__ == '__main__':
    sys.exit(main())
