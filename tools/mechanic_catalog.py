"""Phase 4 mechanic plans and evidence aggregation.

The authored catalog references existing controller routes by ID. Inventory data
selects candidates; only explicit native assertions can establish observations.
"""
import copy
import random
import re
from collections import Counter, defaultdict
from pathlib import Path

from scenario_catalog import IDENTIFIER, LEVEL, fields, generate_level_cases, load_catalog

SOURCES = {'tutorial': 'tutorial-audit-routes.json', 'confirmation': 'confirmation-audit-routes.json',
           'screen': 'screen-audit-routes.json', 'scenario': 'scenario-audit.json'}
TIERS = {'construction', 'activation', 'behavior', 'transition'}


def route_case(source, raw, profile_root, unlocked):
    profile = raw.get('profile', 'unlocked' if unlocked else 'day2')
    fixture = {'checkpoint': {'kind': 'checkpoint', 'checkpoint': profile}}
    case_id = source + '-' + raw['id']
    if not raw.get('steps'):
        return dict(id=case_id, steps=None, levels=[], fixture_kind='checkpoint', fixture=None,
                    setup_dependency='Manual route requires native controller assertions: ' + raw.get('manual', raw['id']),
                    execution_kind='manual-route', assistance=[], source_route=source + '/' + raw['id'])
    document = dict(schema=1, fixture_schema=1, fixtures=fixture,
                    scenarios=[dict(id=case_id, fixture='checkpoint', legacy_route=raw['steps'])])
    case = load_catalog(document, None, profile_root)[0]
    case['source_route'] = source + '/' + raw['id']
    return case


def destinations(case):
    return [step.split(':')[2] for step in (case.get('steps') or '').split(',') if step]


def context_level(case, step):
    # Identify the most recent actual native board assertion in the route prefix.
    for destination in reversed(destinations(case)[:step]):
        match = re.match(r'(?:gameplay|narration|board|initialized|transition)/([a-z0-9_-]+)(?:\?|$)', destination)
        if match:
            return match.group(1)
    return None


def attach_claim(case, declaration, requirements, feature_levels):
    fields(declaration, ('requirement', 'tier', 'milestone', 'description', 'features'))
    if declaration['requirement'] not in requirements or declaration['tier'] not in TIERS:
        raise ValueError('Unknown mechanic requirement or evidence tier')
    if not isinstance(declaration['features'], list) or any(not isinstance(name, str) for name in declaration['features']):
        raise ValueError('Mechanic feature bindings must be exact names')
    expected = destinations(case)
    matching = [i + 1 for i, dest in enumerate(expected) if dest == declaration['milestone']]
    if declaration['milestone'].startswith('initialized/') and declaration['tier'] != 'transition':
        raise ValueError('Initialization cannot establish entity or mechanic behavior')
    if declaration['tier'] in ('behavior', 'activation', 'construction') and '?' not in declaration['milestone'] and not declaration['milestone'].startswith('narration/'):
        raise ValueError('Behavior evidence requires a native predicate or action-gated narrative acknowledgment')
    if not matching:
        raise ValueError(f"Native assertion changed for {case['id']}: {declaration['milestone']}")
    step = matching[-1]  # Repeated unchanged assertions require the whole prefix.
    level = context_level(case, step)
    bindings = {}
    unbound = []
    for feature in declaration['features']:
        candidates = feature_levels.get(feature, set())
        if level is not None and level in candidates:
            bindings[feature] = [level]
        elif level is None and candidates:
            # Generic board routes require a unique observed native board ID.
            bindings[feature] = sorted(candidates)
        else:
            unbound.append(feature)
    case.setdefault('claims', []).append(dict(**declaration, step=step, level=level,
                                               bindings=bindings, unbound_features=unbound))


def tier_satisfies(observed, required):
    return observed == required or (observed == 'behavior' and required in ('activation', 'construction'))


def event_claim(case, requirement, tier, event, description, features=()):
    level = case['levels'][0]
    case.setdefault('claims', []).append(dict(requirement=requirement, tier=tier, event=event,
        description=description, level=level, bindings={feature: [level] for feature in features},
        unbound_features=[]))


def explore_routes(available, seed, budget, profile_root):
    """Explore validated reversible state paths; join only at stable title."""
    # News can return to Settings or Title depending on its parent screen.
    # Preserve that history by walking whole verified title-to-title paths.
    loops = [tuple(tuple(step.split(':')) for step in case['steps'].split(',')) for case in available]
    if any(not path or path[0][0] != 'title' or path[-1][2] != 'title' or len(path) > 12 for path in loops):
        raise ValueError('Exploration requires bounded reversible title-to-title routes')
    rng = random.Random(seed)
    used_edges, used_states = Counter(), Counter()
    cases = []
    for index in range(budget):
        trace = []
        while len(trace) < 10:
            choices = [path for path in loops if len(trace) + len(path) <= 12]
            if not choices:
                break
            path = min(choices, key=lambda edges: (sum(used_edges[e] for e in edges) / len(edges),
                         sum(used_states[e[2]] for e in edges) / len(edges), rng.random()))
            trace.extend(path)
            used_edges.update(path)
            used_states.update(edge[2] for edge in path)
        if not trace:
            break
        route = ','.join(':'.join(edge) for edge in trace)
        case = route_case('explore', dict(id=f'{seed}-{index+1}', profile='day2', steps=route), profile_root, False)
        case.update(exploration_seed=seed, execution_kind='state-aware-controller-route',
                    exploration_trace=[dict(source=a, action=b, destination=c) for a,b,c in trace],
                    claims=[dict(requirement='ui-state-exploration', tier='transition', step=len(trace),
                                 milestone=trace[-1][2], description='Seeded route reaches every asserted controller state',
                                 level=None, bindings={}, unbound_features=[])])
        cases.append(case)
    return cases


def assisted_tutorial(base, profile_root, level):
    """Try an explicit native level entry while preserving all lesson assertions."""
    steps = base['steps'].split(',')
    source, action, destination = steps[0].split(':')
    if source != 'title' or action != 'a' or not LEVEL.fullmatch(level) or context_level(base, 1) not in (None, level):
        raise ValueError('Assisted lesson requires a known native title-to-level route')
    def qualify(value):
        if value == 'gameplay' or value.startswith('gameplay?'):
            return 'gameplay/' + level + value[len('gameplay'):]
        return value

    destination = qualify(destination)
    initialized = 'initialized/' + level
    stages = [{'from':'title','action':{'type':'load-level','value':level},'assert':initialized},
              {'from':initialized,'action':{'type':'controller','value':'wait'},'assert':destination}]
    for step in steps[1:]:
        source, action, dest = step.split(':')
        stages.append({'from':qualify(source),'action':{'type':'controller','value':action},'assert':qualify(dest)})
    document = dict(schema=1, fixture_schema=1, fixtures={'day2':{'kind':'checkpoint','checkpoint':'day2'}},
                    scenarios=[dict(id='direct-'+base['id'],fixture='day2',stages=stages)])
    case = load_catalog(document, None, profile_root)[0]
    case['source_route'] = base['source_route']
    case['claims'] = copy.deepcopy(base.get('claims', []))
    for claim in case['claims']:
        claim['step'] += 1
        claim['milestone'] = qualify(claim['milestone'])
        if claim['level'] is None:
            claim['level'] = level
            for feature in list(claim['bindings']):
                if level not in claim['bindings'][feature]:
                    claim['unbound_features'].append(feature)
                    del claim['bindings'][feature]
                else:
                    claim['bindings'][feature] = [level]
    case['stage_expectations'] = {'load':'native level entry','lesson':'original native checkpoint preconditions must be observed'}
    return case


def mechanic_plan(catalog, documents, inventory, profile_root, selected=None, seed=0, generated=8, exploration=4):
    fields(catalog, ('schema', 'requirements', 'claims', 'scenario_routes', 'unlocked_screen_routes',
                     'exploration_routes', 'confirmation_routes', 'combinations', 'direct_tutorial_routes',
                     'direct_level_overrides', 'manual_requirements'))
    if catalog['schema'] != 1 or type(seed) is not int or not 0 <= seed <= 2**31 - 1 or not 0 <= generated <= 64 or not 0 <= exploration <= 16:
        raise ValueError('Unsupported mechanic schema or exploration budget')
    requirements = catalog['requirements']
    for name, requirement in requirements.items():
        fields(requirement, ('family', 'behavior', 'tier', 'gap'))
        if not IDENTIFIER.fullmatch(name) or requirement['tier'] not in TIERS or not all(requirement.values()):
            raise ValueError('Invalid mechanic requirement')
    levels = inventory['levels']
    id_counts = Counter(l['level_id'].lower() for l in levels)
    unique = {l['case_id']: l['level_id'] for l in levels if id_counts[l['level_id'].lower()] == 1 and LEVEL.fullmatch(l['level_id'])}
    features = {f['name']: f for f in inventory['features']}
    if len(features) != len(inventory['features']) or len(features) != inventory['coverage']['feature_candidates']:
        raise ValueError('Inventory feature denominator is inconsistent')
    feature_levels = {name: {unique[case] for case in feature['cases'] if case in unique} for name,feature in features.items()}
    cases = []
    for source in ('tutorial', 'confirmation', 'screen'):
        for raw in documents[source]:
            cases.append(route_case(source, raw, profile_root, source == 'screen' and raw['id'] in catalog['unlocked_screen_routes']))
    scenario = copy.deepcopy(documents['scenario'])
    for fixture in scenario['fixtures'].values():
        if fixture.get('checkpoint') == '.':
            fixture['checkpoint'] = 'day2'
    for case in load_catalog(scenario, catalog['scenario_routes'], profile_root):
        case['source_route'] = 'scenario/' + case['id']
        case['id'] = 'scenario-' + case['id']
        cases.append(case)
    by_source = {case['source_route']: case for case in cases}
    if len(by_source) != len(cases) or not set(catalog['claims']) <= set(by_source):
        raise ValueError('Duplicate or unknown referenced mechanic route')
    for source, obligation_ids in catalog['manual_requirements'].items():
        case = by_source[source]
        if case.get('steps') or not set(obligation_ids) <= requirements.keys():
            raise ValueError('Invalid manual-route mechanic requirement')
        case['manual_requirements'] = obligation_ids
    for source, declarations in catalog['claims'].items():
        for declaration in declarations:
            attach_claim(by_source[source], declaration, requirements, feature_levels)
    for case in cases:
        if case.get('policy') == 'ordinary':
            event_claim(case, 'mode-ordinary', 'behavior', 'played-win', 'Accepted planting and native natural win')
        if case.get('policy') == 'conveyor':
            feature = 'ConveyorSeedBankProperties'
            event_claim(case, 'board-conveyor', 'behavior', 'played', 'Native conveyor policy accepted placement',
                        [feature] if case['levels'][0] in feature_levels.get(feature, set()) else [])
        if case.get('policy') in ('ordinary', 'conveyor'):
            event_claim(case, 'life-win-exit', 'transition', 'win-transition', 'Native win followed by verified exit transition')
            event_claim(case, 'life-retry', 'transition', 'loss-transition', 'Native loss followed by verified retry transition')
    for route in catalog['direct_tutorial_routes']:
        base = by_source['tutorial/'+route]
        level = catalog['direct_level_overrides'].get(route) or context_level(base, 1)
        if not level:
            raise ValueError('Assisted tutorial route must identify its native level')
        case = assisted_tutorial(base, profile_root, level)
        if id_counts[level] != 1:
            case['setup_dependency'] = 'Assisted tutorial level missing or ambiguous in inventory: ' + level
        cases.append(case)
    for combination in catalog['combinations']:
        fields(combination, ('id','source','suffix','requirement','tier','description'))
        base = by_source[combination['source']]
        if not IDENTIFIER.fullmatch(combination['id']) or not base.get('steps'):
            raise ValueError('Invalid mechanic combination')
        raw = dict(id=combination['id'], steps=base['steps'] + ',' + combination['suffix'], profile=Path(base['fixture']).name if base.get('fixture') else 'day2')
        case = route_case('combo', raw, profile_root, False)
        case['claims'] = copy.deepcopy(base.get('claims', []))
        case['assistance'] = base['assistance'][:]
        attach_claim(case, dict(requirement=combination['requirement'],tier=combination['tier'],
                    milestone=destinations(case)[-1],description=combination['description'],features=[]), requirements, feature_levels)
        cases.append(case)
    for source in catalog['confirmation_routes']:
        base = by_source[source]
        base['repetition_group'] = base['id']
        case = copy.deepcopy(base)
        case.update(id=base['id']+'-confirm', confirmation=True)
        cases.append(case)
    explored = explore_routes([by_source['screen/'+name] for name in catalog['exploration_routes']], seed, exploration, profile_root)
    cases.extend(explored)
    # Select a bounded set of ordinary/conveyor candidates which expose many
    # features that lack authored behavior predicates. Loading never grants them.
    claimed = {name for case in cases for claim in case.get('claims', []) if claim['tier'] == 'behavior' for name in claim['bindings']}
    candidates = generate_level_cases(inventory, None, Path(profile_root) / 'day2' if profile_root else None, True)
    candidate_tags = {l['case_id']: set(l.get('feature_candidates', [])) for l in levels}
    pool = [c for c in candidates if c.get('policy') in ('ordinary', 'conveyor') and not c.get('setup_dependency')]
    rng = random.Random(seed)
    priority = {c['id']: rng.random() for c in pool}
    for _ in range(min(generated, len(pool))):
        case = min(pool, key=lambda c: (-len(candidate_tags[c['id']] - claimed), priority[c['id']], c['id']))
        pool.remove(case)
        tags = candidate_tags[case['id']]
        claimed.update(tags)  # Candidate prioritization only, never coverage.
        case['inventory_candidates'] = sorted(tags)
        case['id'] = 'generated-' + case['id']
        event_claim(case, 'plant-placement', 'behavior', 'played', 'Native policy confirms previously empty cell became occupied')
        if case['policy'] == 'conveyor':
            event_claim(case, 'board-conveyor', 'behavior', 'played', 'Native conveyor policy accepted placement',
                        ['ConveyorSeedBankProperties'] if 'ConveyorSeedBankProperties' in tags else [])
        else:
            event_claim(case, 'mode-ordinary', 'behavior', 'played-win', 'Accepted planting and native natural win')
        event_claim(case, 'life-win-exit', 'transition', 'win-transition', 'Native win followed by verified exit transition')
        event_claim(case, 'life-retry', 'transition', 'loss-transition', 'Native loss followed by verified retry transition')
        cases.append(case)
    ids = [case['id'] for case in cases]
    if not ids or len(ids) != len(set(ids)) or any(not IDENTIFIER.fullmatch(i) for i in ids):
        raise ValueError('Invalid/duplicate mechanic case IDs')
    if selected is not None and (not selected or len(selected) != len(set(selected)) or not set(selected) <= set(ids)):
        raise ValueError('Empty, duplicate or unknown mechanic case selection')
    chosen = set(ids if selected is None else selected)
    feature_plan = {name: dict(candidate_count=len(feature['cases']), candidate_examples=feature['cases'][:5],
                              addressable_levels=len(feature_levels[name]), planned_cases=[], authored_cases=[])
                    for name, feature in features.items()}
    requirement_plan = {name: dict(**requirement, cases=[]) for name, requirement in requirements.items()}
    for case in cases:
        for obligation in case.get('manual_requirements', []):
            requirement_plan[obligation]['cases'].append(case['id'])
        for claim in case.get('claims', []):
            requirement_plan[claim['requirement']]['cases'].append(case['id'])
            for name in claim['bindings']:
                feature_plan[name]['authored_cases'].append(case['id'])
        for name in case.get('inventory_candidates', []):
            if name in feature_plan:
                feature_plan[name]['planned_cases'].append(case['id'])
    plan = dict(schema=1, inventory_schema=inventory['schema_version'], requirements=requirement_plan,
                features=feature_plan, case_ids=ids, selected=sorted(chosen), exploration_seed=seed,
                generated_budget=generated, exploration_budget=exploration, native_rng='uncontrolled')
    by_id = {case['id']:case for case in cases}
    # Run available authored cases first; report fixed dependencies without
    # starving independent cases. Preserve explicit targeting order.
    if selected is not None:
        return [by_id[i] for i in selected], plan
    return sorted(cases, key=lambda case: bool(case.get('setup_dependency'))), plan


def claim_observed(case, claim, result):
    expected = destinations(case)
    reached = result.get('milestones', [])
    if reached != expected[:len(reached)]:
        return False
    event = claim.get('event')
    level = claim.get('level')
    if event and 'initialized/' + level not in reached:
        return False
    if event == 'played':
        return level in result.get('played_levels', [])
    if event == 'played-win':
        return level in result.get('played_levels', []) and level in result.get('won_levels', [])
    if event in ('win-transition', 'loss-transition'):
        outcomes = 'won_levels' if event == 'win-transition' else 'lost_levels'
        return level in result.get(outcomes, []) and 'transition/' + level in reached
    return len(reached) >= claim['step'] and reached[claim['step']-1] == claim['milestone']


def mechanic_coverage(plan, cases, attempts):
    by_case = {case['id']:case for case in cases}
    attempted = defaultdict(list)
    repetitions = defaultdict(set)
    for result in attempts:
        case = by_case.get(result['case_id'])
        if not case:
            continue
        attempted[case['id']].append(result)
        group = case.get('repetition_group', case['id'])
        if result['outcome'] in ('passed','failed','timed-out'):
            repetitions[group].add(result['outcome'])
    flaky = sorted(group for group, outcomes in repetitions.items() if 'passed' in outcomes and outcomes & {'failed','timed-out'})
    requirements = {name: dict(**value, evidence=[]) for name,value in plan['requirements'].items()}
    features = {name: dict(**value, evidence=[]) for name,value in plan['features'].items()}
    for case_id, results in attempted.items():
        case = by_case[case_id]
        for result in results:
            if result['outcome'] in ('blocked','not-run') and not result.get('milestones'):
                continue
            for claim in case.get('claims', []):
                if not claim_observed(case, claim, result):
                    continue
                record = dict(case_id=case_id, attempt=result['attempt'], outcome=result['outcome'],
                              tier=claim['tier'], description=claim['description'], evidence=result['evidence'],
                              assertion=claim.get('milestone', claim.get('event')), assistance=case.get('assistance', []),
                              execution_kind=case.get('execution_kind'), flaky=case.get('repetition_group',case_id) in flaky)
                requirements[claim['requirement']]['evidence'].append(record)
                for name, candidate_levels in claim['bindings'].items():
                    actual = {claim['level']} if claim.get('level') else set(result.get('native_board_ids', []))
                    if len(actual) == 1 and actual <= set(candidate_levels):
                        features[name]['evidence'].append(dict(record, level_id=next(iter(actual))))
    def candidate_status(case_id):
        if case_id not in by_case:
            return 'not-selected'
        if attempted[case_id]:
            return attempted[case_id][-1]['outcome']
        return 'setup-blocked' if by_case[case_id].get('setup_dependency') else 'not-run'

    for requirement in requirements.values():
        requirement['candidate_status'] = {case_id:candidate_status(case_id) for case_id in requirement['cases']}
        evidence = requirement['evidence']
        verified = any(e['outcome'] == 'passed' and not e['flaky'] and tier_satisfies(e['tier'],requirement['tier']) for e in evidence)
        requirement['status'] = 'verified' if verified else 'observed-partial' if evidence else 'gap'
        if verified:
            requirement['gap'] = None
    for feature in features.values():
        feature['candidate_status'] = {case_id:candidate_status(case_id) for case_id in feature['authored_cases'] + feature['planned_cases']}
        evidence = feature['evidence']
        verified = any(e['tier'] == 'behavior' and e['outcome'] == 'passed' and not e['flaky'] for e in evidence)
        feature['status'] = 'verified-behavior' if verified else 'observed-partial' if evidence else 'gap'
        feature['gap'] = None if verified else ('Observed activation/construction/transition or an incomplete attempt; specific behavior still requires evidence' if evidence else
            'Mapped native behavior assertion has no qualifying result' if feature['authored_cases'] else
            'Candidate levels exist; feature-specific native consequence is unverified' if feature['candidate_count'] else
            'No mapped compatible level; native fixture and behavior predicate required')
    by_family = defaultdict(Counter)
    for requirement in requirements.values():
        by_family[requirement['family']][requirement['status']] += 1
    return dict(schema=1, inventory_schema=plan['inventory_schema'], requirements=requirements, features=features,
                families={family:dict(counts) for family,counts in by_family.items()},
                feature_counts=dict(Counter(f['status'] for f in features.values())),
                flaky_groups=flaky, planned_cases=len(plan['case_ids']), selected_cases=len(plan['selected']),
                unselected_cases=sorted(set(plan['case_ids'])-set(plan['selected'])), exploration_seed=plan['exploration_seed'])
