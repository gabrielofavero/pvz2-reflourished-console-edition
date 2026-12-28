"""Create the functional smoke obligations from a frozen v2 inventory."""
from collections import Counter, defaultdict
import hashlib
import re

from scenario_catalog import ENTITY, LEVEL_PATH, compile_steps, native_level_id


# A map's minigame icon alone is not a mode identifier. Only these native
# module classes establish equivalence across different levels.
MINIGAME_MODULES = {
    'BeghouledArcadeModuleProperties': 'beghouled',
    'BowlingMinigameProperties': 'bowling',
    'CamelMinigameProperties': 'camel-matching',
    'CannonMinigameProperties': 'cannon',
    'CarnieMinigameProperties': 'carnival',
    'CowboyMinigameProperties': 'cowboy',
    'LastStandMinigameProperties': 'last-stand',
    'RomanMinigameModuleProps': 'roman',
    'SkyCityMinigameModuleProperties': 'sky-city',
}
ARCADE_FAMILIES = {'izombie': 'i-zombie', 'vasebreaker': 'vasebreaker'}
ENTITY_BOARD = 'egypt10'
CALIBRATION = ('world-egypt10', 'plant-peashooter', 'zombie-tutorial', 'mode-vasebreaker')
FOCUS_CATEGORIES = {'worlds': {'world', 'world-gap'}, 'minigames': {'mode'},
                    'plants': {'plant'}, 'zombies': {'zombie'}}


def content_scope(focus, part, parts):
    focus = focus.lower()
    if focus != 'all' and focus not in FOCUS_CATEGORIES:
        raise ValueError('Unknown content smoke focus')
    if type(parts) is not int or parts < 1:
        raise ValueError('Parts must be a positive integer')
    if parts > 1 and (focus == 'all' or part is None):
        raise ValueError('A split run requires -Focus, -Part and -Parts')
    part = 1 if part is None else part
    if type(part) is not int or not 1 <= part <= parts:
        raise ValueError('Part must be between 1 and Parts')
    return focus, part, parts


def case_id(category, target):
    slug = re.sub(r'[^a-z0-9]+', '-', target.lower()).strip('-')
    if slug == target and slug:
        return f'{category}-{slug}'
    key = hashlib.sha256(target.encode()).hexdigest()[:12]
    return f'{category}-{slug[:48].rstrip("-") or "record"}-{key}'


def make_case(category, target, level, seconds, profile, evidence, dependency=None):
    kind = {'plant': 'p', 'zombie': 'z'}.get(category, 'l')
    if not dependency and (not level or not LEVEL_PATH.fullmatch(level)):
        dependency = 'Native level ID unavailable or outside the probe grammar'
    if not dependency and kind != 'l' and not ENTITY.fullmatch(target):
        dependency = 'Entity TypeName outside the probe grammar'
    stages = []
    if not dependency:
        initialized = 'initialized/' + level
        destination = f'{category}/{target}' if kind != 'l' else 'soaked/' + level
        value = f'{kind}/{seconds}/{target}' if kind != 'l' else f'l/{seconds}'
        stages = [dict(action=dict(type='load-level', value=level), **{'from': 'title', 'assert': initialized}),
                  dict(action=dict(type='observe', value=value), **{'from': initialized, 'assert': destination})]
    return dict(id=case_id(category, target), steps=compile_steps(stages) if stages else None,
                stages=stages, setup_dependency=dependency or (None if profile else 'Supply -ProfileRoot for a disposable checkpoint'),
                fixture_kind='checkpoint', fixture=str(profile) if profile else None, levels=[level] if level else [],
                execution_kind='content-smoke', assistance=['native-level-entry', 'native-board-setup'],
                content_smoke=dict(category=category, target=target, seconds=seconds, **evidence))


def level_obligations(inventory, profile):
    levels = {level['case_id']: level for level in inventory['levels']}
    worlds = {world['name'] for world in inventory['worlds'] if not world['name'].startswith('travellog_')}
    ordinary = defaultdict(list)
    modes = defaultdict(lambda: defaultdict(list))
    blocked = defaultdict(list)
    for node in inventory['entry_links']:
        if node['kind'] != 'world-map' or node['world'] not in worlds:
            continue
        if len(node['resolved']) != 1:
            blocked[node['target']].append(node)
            continue
        level = levels[node['resolved'][0]]
        mode = ()
        if node['node'].get('m_levelNodeType') == 'minigame':
            mode = tuple(sorted({MINIGAME_MODULES[c] for module in level['modules']
                                 for c in module['classes'] if c in MINIGAME_MODULES}))
        if mode:
            modes['-and-'.join(mode)][native_level_id(level)].append(node)
        else:
            ordinary[native_level_id(level)].append(node)

    for level in levels.values():
        name = native_level_id(level)
        if not name.startswith('arcade/'):
            continue
        family = ARCADE_FAMILIES.get(name.split('/')[1].split('_')[0])
        if family is None:
            family = name
        elif name.endswith('_endless'):
            family += '-endless'
        modes[family][name].append(dict(object=level['object'], kind='arcade-level'))

    cases = [make_case('world', name, name, 10, profile, dict(sources=nodes)) for name, nodes in ordinary.items()]
    cases.extend(make_case('world-gap', target, None, 10, profile, dict(sources=nodes),
                           'World map level reference is unresolved or ambiguous') for target, nodes in blocked.items())
    for mode, members in modes.items():
        # Prefer known working launch candidates, then non-tutorial entries, then stable ID.
        name = min(members, key=lambda name: (name != 'arcade/vasebreaker_egypt1', 'tutorial' in name, name))
        cases.append(make_case('mode', mode, name, 10, profile,
                               dict(members=sorted(members), sources=members[name])))
    # If a mode's representative is independently required as a world level,
    # run it once and retain both obligations in the inventory row.
    representatives = {case['levels'][0]: case for case in cases if case['content_smoke']['category'] == 'mode'}
    for case in cases[:]:
        if case['content_smoke']['category'] == 'world' and case['levels'][0] in representatives:
            representative = representatives[case['levels'][0]]
            representative['content_smoke']['world_sources'] = case['content_smoke']['sources']
            cases.remove(case)
    return cases, sorted(worlds)


def entity_obligations(inventory, profile, zombie_seconds):
    records = {'plant': defaultdict(list), 'zombie': defaultdict(list)}
    for document in inventory['documents']:
        path = document['path']
        for obj in document['objects']:
            cls = obj['objclass']
            if cls.startswith('PlantType') and cls != 'PlantTypeCollection':
                category = 'plant'
            elif cls == 'ZombieType':
                category = 'zombie'
            else:
                continue
            name = obj['metadata'].get('TypeName')
            ref = f'{path}#{obj["index"]}'
            key = name if isinstance(name, str) and name else ref
            records[category][key].append(dict(object=ref, aliases=obj['aliases'], type_name=name,
                                               home_world=obj['metadata'].get('HomeWorld'),
                                               entity_class=obj['metadata'].get('ZombieClass') or obj['metadata'].get('PlantFramework')))

    cases = []
    for category, by_name in records.items():
        primary = f'packages/{category}types.rton#'
        for name, definitions in by_name.items():
            registered = [record for record in definitions if record['object'].startswith(primary)]
            dependency = None
            if not registered:
                dependency = 'Type is defined outside the global registry; requires an owning-level fixture'
            elif len(registered) != 1:
                dependency = 'Multiple global records use the same native TypeName'
            cases.append(make_case(category, name, ENTITY_BOARD, 2 if category == 'plant' else zombie_seconds,
                                   profile, dict(sources=definitions, global_records=len(registered)), dependency))
    return cases


def execution_plan(cases, zombie_seconds):
    """Put each fallback after its warm attempt so an interruption is resumable."""
    groups = defaultdict(list)
    plan = []
    for case in cases:
        category = case['content_smoke']['category']
        if case['setup_dependency'] or case['id'] in CALIBRATION:
            plan.append(case)
        else:
            groups['level' if category in ('world', 'mode') else category].append(case)
    for group, members in groups.items():
        size = {'level': 4, 'plant': 10, 'zombie': max(1, min(10, 30 // zombie_seconds))}[group]
        for start in range(0, len(members), size):
            chunk = members[start:start + size]
            if len(chunk) == 1:
                plan.extend(chunk)
                continue
            stages = []
            for member in chunk:
                load, observation = member['stages']
                previous = stages[-1]['assert'] if stages else 'title'
                if group == 'level' or not stages:
                    stages.append({**load, 'from': previous})
                    stages.append(observation)
                else:
                    stages.append({**observation, 'from': previous})
            batch = 'content-batch-' + group + '-' + hashlib.sha256(','.join(c['id'] for c in chunk).encode()).hexdigest()[:12]
            plan.append(dict(id=batch, steps=compile_steps(stages), stages=stages, setup_dependency=None,
                             fixture_kind='checkpoint', fixture=chunk[0]['fixture'],
                             levels=sorted({c['levels'][0] for c in chunk}),
                             execution_kind='content-smoke-batch', assistance=chunk[0]['assistance'],
                             batch_group=group, batch_members=[c['id'] for c in chunk]))
            plan.extend(dict(member, content_batch=batch) for member in chunk)
    return plan


def content_plan(inventory, profile, selected, zombie_seconds, *, focus='all', part=None, parts=1):
    focus, part, parts = content_scope(focus, part, parts)
    if inventory.get('schema_version') != 2 or not all(k in inventory for k in ('worlds', 'entry_links')):
        raise ValueError('Content smoke requires a canonical v2 inventory with world entry evidence')
    cases, worlds = level_obligations(inventory, profile)
    cases.extend(entity_obligations(inventory, profile, zombie_seconds))
    by_id = {case['id']: case for case in cases}
    if len(by_id) != len(cases):
        raise ValueError('Ambiguous content smoke case IDs')
    order = {name: index for index, name in enumerate(CALIBRATION)}
    cases.sort(key=lambda case: (order.get(case['id'], len(order)), case['id']))
    focused = cases if focus == 'all' else [case for case in cases
                                          if case['content_smoke']['category'] in FOCUS_CATEGORIES[focus]]
    if not focused or parts > len(focused):
        raise ValueError(f'Content smoke focus {focus} has {len(focused)} obligations for {parts} parts')
    if parts > 1:
        def by_world(case):
            sources = case['content_smoke']['sources']
            worlds = [str(source.get('world') or source.get('home_world')) for source in sources
                      if source.get('world') or source.get('home_world')]
            return min(worlds, default=''), case['id']

        focused = sorted(focused, key=by_world)
    start, end = len(focused) * (part - 1) // parts, len(focused) * part // parts
    partition = focused[start:end]
    partition_ids = {case['id'] for case in partition}
    partition_plan = execution_plan(partition, zombie_seconds)
    batches_by_id = {case['id']: case for case in partition_plan if case.get('batch_members')}
    if selected == ['calibration']:
        selected = [case for case in CALIBRATION if case in partition_ids]
    if selected is None:
        plan = partition_plan
    else:
        if not selected or len(set(selected)) != len(selected) or not set(selected) <= partition_ids | batches_by_id.keys():
            raise ValueError('Case selection is empty, duplicated or outside this content smoke focus/part; list IDs with -PlanOnly')
        selected_batches = [batches_by_id[case] for case in selected if case in batches_by_id]
        covered = {member: batch['id'] for batch in selected_batches for member in batch['batch_members']}
        plan = []
        for case in selected:
            if case in batches_by_id:
                batch = batches_by_id[case]
                plan.append(batch)
                plan.extend(dict(by_id[member], content_batch=case) for member in batch['batch_members'])
            elif case not in covered:
                plan.append(by_id[case])
    counts = Counter(case['content_smoke']['category'] for case in cases)
    eligible = [case for case in cases if not case['setup_dependency']]
    selected_cases = [case for case in plan if case.get('content_smoke')]
    batches = [case for case in plan if case.get('batch_members')]
    shared = sum(len(case['batch_members']) for case in batches)
    return plan, dict(worlds=worlds, counts=dict(counts), runnable=len(eligible),
        observation_seconds=sum(case['content_smoke']['seconds'] for case in eligible),
        scope=dict(focus=focus, part=part, parts=parts, focus_obligations=len(focused), part_obligations=len(partition)),
        selected=len(selected_cases), selected_runnable=sum(not case['setup_dependency'] for case in selected_cases),
        selected_observation_seconds=sum(case['content_smoke']['seconds'] for case in selected_cases if not case['setup_dependency']),
        batches=len(batches), batched_obligations=shared,
        planned_boots=sum(not case['setup_dependency'] for case in selected_cases) - shared + len(batches),
        zombie_seconds=zombie_seconds,
        excluded_worlds=sorted(world['name'] for world in inventory['worlds'] if world['name'] not in worlds))
