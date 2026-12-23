"""Compatibility findings, case-context comparisons and reproducible rerun manifests."""
from collections import Counter
import hashlib
import json
from pathlib import Path

from aot_audit import locate, native_events


FAILURES = {'failed', 'timed-out'}
ACTIONABLE = {'dispatch-miss', 'undefined', 'breakpoint', 'hook-failure', 'unsupported', 'guest-fault'}


def stable_hash(value):
    return hashlib.sha256(json.dumps(value, sort_keys=True, separators=(',', ':')).encode()).hexdigest()


def identity_matches(manifest, identity):
    if not identity or identity.get('lane') != 'aot' or identity.get('schema') != 1:
        return False
    guest = Path(manifest['config'].get('GuestDir') or '.')
    hashes = {Path(i['path']).name: i.get('sha256') for i in manifest['inputs'] if Path(i['path']).parent == guest}
    return bool(hashes.get('pvz2_guest.img')) and (hashes.get('pvz2_guest.img') == identity.get('image_sha256') and
            hashes.get('pvz2_native.dll') == identity.get('native_sha256'))


def enrich_events(lines, manifest, identity=None):
    mapped = identity_matches(manifest, identity)
    seen = set()
    for event in native_events(lines):
        key = tuple(event.get(k) for k in ('kind', 'pc', 'lr', 'service', 'name', 'stage', 'entry_pc', 'exception_code', 'host_rva'))
        if key in seen:
            continue
        seen.add(key)
        yield dict(event, native_sha256=identity['native_sha256'] if mapped and event.get('host_rva') is not None else None,
                   location=locate(identity['modules'], event['pc']) if mapped and event['pc'] else None,
                   caller=locate(identity['modules'], event['lr']) if mapped and event.get('lr') else None,
                   entry_location=locate(identity['modules'], event['entry_pc']) if mapped and event.get('entry_pc') else None)


def attempt_events(run, manifest, result, identity=None):
    if 'native_findings' in result:
        return result['native_findings']
    evidence = result.get('evidence')
    if not evidence:
        return []
    log = (run / evidence / 'probe.stdout.log').resolve()
    if run.resolve() not in log.parents or not log.is_file():
        return []
    text = log.read_text(errors='replace')
    lines = text.splitlines() if text.endswith('\n') else text.splitlines()[:-1]
    return list(enrich_events(lines, manifest, identity))


def case_context(manifest, case):
    cfg = manifest['config']
    fixture = Path(case['fixture']) if case.get('fixture') else None
    assets = {Path(cfg[key]) for key in ('Obb', 'StartupCdnArchive', 'InventoryFile', 'RoutesFile') if cfg.get(key)}
    inputs = {}
    for item in manifest['inputs']:
        path = Path(item.get('original_path', item['path']))
        if path in assets or (fixture and fixture in path.parents) or path.name in {
                'scenario-audit.json', 'mechanic-audit.json', 'screen-audit-routes.json', 'tutorial-audit-routes.json', 'confirmation-audit-routes.json'}:
            inputs[str(path)] = item.get('sha256')
    if any(not value for value in inputs.values()):
        return None
    policy = {key: cfg.get(key) for key in ('Backend', 'Surface', 'Seed', 'CaseTimeoutSeconds', 'StageTimeoutSeconds', 'GameplayIdleTimeoutSeconds')}
    policy.update(Pacing=cfg.get('Pacing', 'normal'), Workers=cfg.get('Workers', 1), CaseMemoryBudgetMB=cfg.get('CaseMemoryBudgetMB', 0))
    if cfg.get('GameplaySpeed', 'normal') != 'normal':
        policy['GameplaySpeed'] = cfg['GameplaySpeed']
    return stable_hash(dict(case=case, inputs=inputs, policy=policy))


def artifacts(manifest):
    cfg = manifest['config']
    guest, probe = Path(cfg.get('GuestDir') or '.'), Path(cfg.get('Probe') or '.')
    return dict(source=manifest.get('source'), backend=cfg['Backend'], inputs=[dict(path=i.get('original_path', i['path']), sha256=i.get('sha256'))
        for i in manifest['inputs'] if Path(i['path']).parent == guest or Path(i['path']) == probe or
        i['path'] in (cfg.get('Obb'), cfg.get('StartupCdnArchive'), cfg.get('AotIdentity'), cfg.get('XboxPackage'), cfg.get('XboxObservations'))])


def signatures(result, backend):
    native = [e for e in result.get('native_findings', []) if e['kind'] in ACTIONABLE]
    if any(e['kind'] != 'guest-fault' for e in native):
        native = [e for e in native if e['kind'] != 'guest-fault']
    if not native:
        finding = result.get('finding') or result['outcome']
        return [(dict(backend=backend, kind=result['outcome'], assertion=finding), None)]
    values = []
    for event in native:
        location = event.get('location') or event.get('caller') or event.get('entry_location') or {}
        signature = dict(backend=backend, kind=event['kind'], library=location.get('library'),
                         library_sha256=location.get('library_sha256'), offset=location.get('offset'),
                         location_kind='stop' if event.get('location') else 'caller' if event.get('caller') else 'entry-context' if event.get('entry_location') else 'unmapped',
                         unmapped_pc=(event.get('pc') or event.get('entry_pc')) if not location else None,
                         service=event.get('name'), service_id=event.get('service'))
        if event.get('exception_code') is not None:
            signature['exception_code'] = event['exception_code']
            if event.get('native_sha256') and event.get('host_rva') is not None:
                signature.update(native_sha256=event['native_sha256'], host_rva=event['host_rva'])
        values.append((signature, event))
    return values


def latest_attempts(attempts):
    return {r['case_id']: r for r in attempts}


def baseline_snapshot(manifest, attempts, run_id, selected):
    by_case = {case['id']: case for case in manifest['cases'] if case['id'] in selected}
    outcomes = latest_attempts(attempts)
    return dict(run_id=run_id, artifacts=artifacts(manifest), cases={case_id: dict(context=case_context(manifest, case),
        outcome=outcomes.get(case_id, {}).get('outcome', 'not-run'), signatures=[stable_hash(signature) for signature, _
        in signatures(outcomes[case_id], manifest['config']['Backend'])] if outcomes.get(case_id, {}).get('outcome') in FAILURES else [])
        for case_id, case in by_case.items()})


def build_triage(run_id, manifest, attempts, baseline=None):
    latest = latest_attempts(attempts)
    cases = {case['id']: case for case in manifest['cases']}
    groups, changes = {}, []
    backend = manifest['config']['Backend']
    for case_id, result in latest.items():
        case = cases.get(case_id)
        if not case:
            continue
        old = baseline['cases'].get(case_id) if baseline else None
        comparable = bool(old and old['context'] and old['context'] == case_context(manifest, case))
        if result['outcome'] == 'passed' and comparable and old['outcome'] in FAILURES:
            changes.append(dict(case_id=case_id, classification='fixed', previous=old['outcome'], current='passed', evidence=result.get('evidence')))
        if result['outcome'] == 'passed':
            continue
        # Setup, infrastructure and interrupted attempts remain visible but
        # do not become new or fixed compatibility failures.
        for signature, event in signatures(result, backend):
            key = stable_hash(signature)
            group = groups.setdefault(key, dict(id='finding-' + key[:16], signature=signature, cases=[], hints=[]))
            if comparable and result['outcome'] in FAILURES and old['outcome'] in FAILURES | {'passed'}:
                classification = 'known' if key in old['signatures'] else 'new'
            else:
                classification = 'inconclusive' if baseline else 'unbaselined'
            group['cases'].append(dict(case_id=case_id, attempt=result['attempt'], outcome=result['outcome'],
                                       classification=classification, finding=result.get('finding'), pending=result.get('pending'),
                                       evidence=result.get('evidence'), expected=case.get('steps'), milestones=result.get('milestones', [])))
            if event and event['kind'] == 'dispatch-miss' and event.get('location'):
                group['hints'].append(dict(case_id=case_id, attempt=result['attempt'], location=event['location'],
                                           kind=event['kind'], lane=backend, run_id=run_id))
    for group in groups.values():
        ids = list(dict.fromkeys(c['case_id'] for c in group['cases']))
        group['classifications'] = dict(Counter(c['classification'] for c in group['cases']))
        suite = 'inventory' if all(cases[case_id].get('execution_kind') == 'static-discovery' for case_id in ids) else manifest['config']['Suite']
        group['rerun'] = dict(schema=1, parent_run_id=run_id, group_id=group['id'], suite=suite,
                              case_ids=ids[:5], total_cases=len(ids), source=manifest.get('source'))
    ordered = sorted(groups.values(), key=lambda g: (-len(g['cases']), g['id']))
    return dict(schema=1, run_id=run_id, artifacts=artifacts(manifest), baseline=baseline['run_id'] if baseline else None,
                baseline_artifacts=baseline['artifacts'] if baseline else None, groups=ordered, changes=changes,
                caution='Groups identify shared signatures for triage. Distinct assertions and context remain in each case.')
