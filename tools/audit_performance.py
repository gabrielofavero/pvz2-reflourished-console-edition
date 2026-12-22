"""Compare matched normal-rate and experimental desktop audit attempts."""
import argparse
import json
from pathlib import Path


def read(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))


def inputs(manifest):
    return {str(i.get('original_path', i['path'])): i['sha256'] for i in manifest['inputs']}


def compare(reference, experiment):
    ref_status, exp_status = (read(run / 'status.json') for run in (reference, experiment))
    ref, exp = (read(run / 'run.json') for run in (reference, experiment))
    a, b = ref['config'], exp['config']
    if any(s['state'] != 'completed' for s in (ref_status, exp_status)):
        raise ValueError('Both runs must finish execution before comparing performance')
    if (ref['source'] != exp['source'] or inputs(ref) != inputs(exp) or ref['cases'] != exp['cases'] or
            any(a.get(key) != b.get(key) for key in ('Backend', 'Seed', 'Workers', 'CaseMemoryBudgetMB', 'Suite',
                                                    'CaseTimeoutSeconds', 'StageTimeoutSeconds', 'GameplayIdleTimeoutSeconds'))):
        raise ValueError('Runs must have identical source, case definitions, frozen inputs, backend, seed and worker/resource policies')
    if a.get('Pacing', 'normal') != 'normal':
        raise ValueError('Reference must use normal pacing')
    if b.get('Pacing', 'normal') == 'unpaced' and a['Surface'] != b['Surface']:
        raise ValueError('Compare unpaced execution at the same rendering surface')
    if b.get('Pacing', 'normal') == 'normal' and a['Surface'] == b['Surface']:
        raise ValueError('Experiment must change either rendering surface or explicit pacing')

    attempts = [{r['case_id']: r for r in read(run / 'results.json')['attempts']} for run in (reference, experiment)]
    cases = []
    for case in ref['cases']:
        case_id = case['id']
        first, second = (r.get(case_id, {}) for r in attempts)
        comparable = all(r.get('outcome') == 'passed' and r.get('resources', {}).get('final_sample') and
                         r.get('native_timing', {}).get('latest_frame_counters') for r in (first, second))
        keys = ('milestones', 'requested_levels', 'native_board_ids', 'played_levels', 'won_levels', 'lost_levels', 'profile_evidence')
        matching = comparable and all(first.get(k) == second.get(k) for k in keys)
        times = [r.get('resources', {}).get('elapsed_seconds') for r in (first, second)]
        cases.append(dict(case_id=case_id, normal_outcome=first.get('outcome'), experiment_outcome=second.get('outcome'),
                          native_milestones_match=bool(matching), normal_seconds=times[0], experiment_seconds=times[1],
                          speed_ratio=round(times[0] / times[1], 3) if matching and times[0] is not None and times[1] else None,
                          normal_timing=first.get('native_timing'), experiment_timing=second.get('native_timing')))
    return dict(schema=1, reference_run=reference.name, experiment_run=experiment.name,
                normal_surface=a['Surface'], experiment_surface=b['Surface'], experiment_pacing=b.get('Pacing', 'normal'),
                matched_cases=sum(c['native_milestones_match'] for c in cases), planned_cases=len(cases),
                representative_equivalence=bool(cases) and all(c['native_milestones_match'] for c in cases),
                cases=cases, limitations=['Native RNG is uncontrolled. Matching selected milestones does not establish identical simulation or controller timing.',
                                         'Sampled GPU counters and single-worker results do not establish concurrent guest isolation or resource fit.'])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('reference', type=Path)
    parser.add_argument('experiment', type=Path)
    parser.add_argument('--out', type=Path, required=True)
    args = parser.parse_args()
    try:
        value = compare(args.reference, args.experiment)
        args.out.write_text(json.dumps(value, indent=2) + '\n', encoding='utf-8')
        print(f"Matched native milestones: {value['matched_cases']}/{value['planned_cases']}")
        return 0 if value['representative_equivalence'] else 2
    except (OSError, ValueError, KeyError) as error:
        parser.exit(3, f'Performance comparison blocked: {error}\n')


if __name__ == '__main__':
    raise SystemExit(main())
