"""Versioned, bounded desktop audit scenarios and fixture declarations."""
import re
from pathlib import Path
from content_formats import Rton


IDENTIFIER = re.compile(r'[a-z0-9]+(?:-[a-z0-9]+)*\Z')
LEVEL = re.compile(r'[a-z0-9_-]{1,64}\Z')
LEVEL_PATH = re.compile(r'(?=.{1,83}\Z)[a-z0-9_-]+(?:/[a-z0-9_-]+)*\Z')
ENTITY = re.compile(r'[a-zA-Z0-9_-]{1,75}\Z')
FIXTURE_KINDS = {'checkpoint', 'fresh', 'first-play', 'replay', 'unlocked', 'constrained'}


def native_level_id(level):
    """Native level entry takes a path relative to packages/levels, without .rton."""
    path = level.get('object', '').split('#', 1)[0]
    if path.startswith('packages/levels/') and path.endswith('.rton'):
        return path.removeprefix('packages/levels/').removesuffix('.rton')
    return level['level_id']


def profile_progress(path):
    """Read only native-save progression evidence; never retain profile names or IDs."""
    try:
        with Path(path).open('rb') as stream:
            payload = stream.read(16 * 1024**2 + 1)
        if len(payload) > 16 * 1024**2:
            return dict(status='unavailable', finding='Player save exceeds the bounded reader limit')
        objects = [obj['objdata'] for obj in Rton(payload).decode()['objects'] if obj.get('objclass') == 'PlayerInfo']
        if len(objects) != 1:
            return dict(status='unavailable', finding='Expected one PlayerInfo record')
        data = objects[0]
        level = data.get('l')
        flags = data.get('ct')
        return dict(status='decoded', saved_level=level if isinstance(level, str) and LEVEL.fullmatch(level) else None,
                    tutorial_flags=flags if isinstance(flags, list) and all(type(flag) is int for flag in flags) else None)
    except FileNotFoundError:
        return dict(status='absent')
    except (OSError, ValueError, KeyError, TypeError, AttributeError):
        return dict(status='unavailable', finding='PlayerInfo progression could not be decoded')


def fields(value, required, optional=()):
    if not isinstance(value, dict) or not set(required) <= value.keys() or value.keys() - set(required) - set(optional):
        raise ValueError(f'Invalid scenario object; required {required}, optional {optional}')


def token(value):
    if not isinstance(value, str) or not value or len(value) >= 96 or not value.isascii() or any(c in value for c in ',:\r\n'):
        raise ValueError('Invalid scenario route token')
    return value


def compile_steps(stages):
    if not isinstance(stages, list) or not stages:
        raise ValueError('A scenario needs at least one stage')
    steps = []
    for stage in stages:
        fields(stage, ('from', 'action', 'assert'), ('repeat',))
        source, dest = token(stage['from']), token(stage['assert'])
        action = stage['action']
        fields(action, ('type', 'value'))
        if action['type'] == 'load-level':
            level = action['value']
            previous = steps[-1].split(':') if steps else None
            warm_source = previous and source == previous[2] and (
                (source.startswith('transition/') and previous[1].startswith('exercise=')) or
                (source.startswith('soaked/') and previous[1].startswith('observe=l/') and source[7:] != level) or
                (source.startswith('initialized/') and '?' not in source and
                 previous[1].startswith('load=') and previous[1] != 'load=' + str(level)))
            if not isinstance(level, str) or not LEVEL_PATH.fullmatch(level) or (source not in ('title', 'world-map') and not warm_source) or dest not in (
                    'initialized/' + level, 'initialized/' + level + '?ui=tutorial-choice/play-through'):
                raise ValueError('Level loading requires a title/world-map or preceding verified level milestone and the exact initialized level ID')
            command = 'load=' + level
        elif action['type'] == 'observe':
            value = token(action['value'])
            match = re.fullmatch(r'([lpz])/([1-9]|[1-5][0-9]|60)(?:/([a-zA-Z0-9_-]{1,75}))?', value)
            level = source.removeprefix('initialized/')
            if not match or not steps or stage.get('repeat', 1) != 1:
                raise ValueError('Invalid content observation')
            kind, _, entity = match.groups()
            previous = steps[-1].split(':')[1]
            from_load = source.startswith('initialized/') and previous == 'load=' + level
            from_entity = kind in ('p', 'z') and previous.startswith('observe=' + kind + '/')
            if not (from_load or from_entity):
                raise ValueError('Content observation requires a preceding native load or matching entity observation')
            if kind == 'l':
                valid = entity is None and dest == 'soaked/' + level
            else:
                valid = entity is not None and dest == ('plant/' if kind == 'p' else 'zombie/') + entity
            if not valid:
                raise ValueError('Content observation requires an exact level or entity assertion')
            command = 'observe=' + value
        elif action['type'] == 'exercise':
            policy = action['value']
            if (policy not in ('ordinary', 'conveyor', 'special') or not steps or
                    not source.startswith('initialized/') or dest != 'transition/' + source[12:] or
                    steps[-1].split(':')[1] != 'load=' + source[12:] or stage.get('repeat', 1) != 1):
                raise ValueError('Exercise requires the preceding native load and a matching transition target')
            command = 'exercise=' + policy
        elif action['type'] == 'controller':
            command = token(action['value'])
            if command.startswith(('load=', 'exercise=', 'observe=')) or dest.startswith('initialized/'):
                raise ValueError('Native operations require an explicit scenario action')
        else:
            raise ValueError(f'Unsupported scenario action {action["type"]}')
        repeat = stage.get('repeat', 1)
        if type(repeat) is not int or not 1 <= repeat <= 32 or len(steps) + repeat > 32:
            raise ValueError('Scenario exceeds the native 32-step limit')
        for _ in range(repeat):
            if steps and steps[-1].split(':')[2] != source:
                raise ValueError('Scenario stages must form a continuous route')
            steps.append(f'{source}:{command}:{dest}')
    compiled = ','.join(steps)
    if len(compiled) >= 4096:
        raise ValueError('Scenario exceeds the native route byte limit')
    return compiled


def load_catalog(document, selected, profile_root):
    fields(document, ('schema', 'fixture_schema', 'fixtures', 'scenarios'))
    if type(document['schema']) is not int or type(document['fixture_schema']) is not int or document['schema'] != 1 or document['fixture_schema'] != 1:
        raise ValueError('Unsupported scenario/fixture schema')
    fixtures = document['fixtures']
    if not isinstance(fixtures, dict) or not fixtures:
        raise ValueError('Scenario fixture declarations are required')
    for key, fixture in fixtures.items():
        fields(fixture, ('kind',), ('checkpoint', 'dependency', 'expected_saved_level', 'expected_created_level'))
        if not IDENTIFIER.fullmatch(key) or fixture['kind'] not in FIXTURE_KINDS:
            raise ValueError('Invalid fixture ID or kind')
        path = fixture.get('checkpoint')
        if path is not None and (not isinstance(path, str) or (path != '.' and not IDENTIFIER.fullmatch(path))):
            raise ValueError('Checkpoint must be a fixture directory name or dot')
        if fixture['kind'] == 'fresh' and path is not None:
            raise ValueError('Fresh fixtures must start without a checkpoint')
        if 'dependency' in fixture and (not isinstance(fixture['dependency'], str) or not fixture['dependency']):
            raise ValueError('Fixture dependency must be a nonempty description')
        expected_saved_level = fixture.get('expected_saved_level')
        if expected_saved_level is not None and (path is None or not isinstance(expected_saved_level, str) or not LEVEL.fullmatch(expected_saved_level)):
            raise ValueError('A saved-level assertion requires a checkpoint and a valid level ID')
        created = fixture.get('expected_created_level')
        if created is not None and (fixture['kind'] != 'fresh' or not isinstance(created, str) or not LEVEL.fullmatch(created)):
            raise ValueError('A created-level assertion requires a fresh fixture and a valid level ID')
        if fixture['kind'] not in ('fresh', 'checkpoint') and not fixture.get('dependency') and not (
                fixture['kind'] in ('replay', 'constrained') and expected_saved_level):
            raise ValueError('Profile variants require a verified setup dependency')
    cases = []
    for case in document['scenarios']:
        fields(case, ('id', 'fixture'), ('description', 'setup', 'stages', 'legacy_route'))
        if not IDENTIFIER.fullmatch(case['id']) or case['fixture'] not in fixtures:
            raise ValueError('Invalid scenario ID or unknown fixture')
        fixture = fixtures[case['fixture']]
        setup = case.get('setup', {})
        fields(setup, (), ('seed', 'loadout', 'progression', 'tutorial', 'resources', 'environment'))
        if ('stages' in case) == ('legacy_route' in case):
            raise ValueError('Supply stages or a legacy controller route')
        stages = case.get('stages')
        if stages is None:
            if not isinstance(case['legacy_route'], str):
                raise ValueError('Legacy route must be a string')
            stages = []
            for step in case['legacy_route'].split(','):
                parts = step.split(':')
                if len(parts) != 3:
                    raise ValueError('Malformed legacy controller step')
                source, action, dest = parts
                stages.append({'from': source, 'action': {'type': 'controller', 'value': action}, 'assert': dest})
        steps = compile_steps(stages)
        levels = [s['action']['value'] for s in stages if s['action']['type'] == 'load-level']
        dependency = fixture.get('dependency')
        unsupported = set(setup)
        resources = setup.get('resources')
        valid_resources = False
        if isinstance(resources, dict) and set(resources) == {'require'}:
            required = resources['require']
            if isinstance(required, dict) and required and set(required) <= {'sun', 'food'} and all(
                    type(value) is int and 0 <= value <= 2**31 - 1 for value in required.values()):
                predicates = {f'{name}={value}' for name, value in required.items()}
                valid_resources = any(predicates <= set(stage['assert'].partition('?')[2].split('&')) for stage in stages)
        if valid_resources:
            unsupported.remove('resources')
        if unsupported:
            dependency = 'Unverified native setup operations: ' + ', '.join(sorted(unsupported))
        elif fixture['kind'] == 'constrained' and not valid_resources:
            dependency = dependency or 'Constrained checkpoint requires verified native resource preconditions'
        checkpoint = fixture.get('checkpoint')
        if fixture['kind'] != 'fresh' and checkpoint is None:
            dependency = dependency or 'Checkpoint generation is not yet supported'
        if checkpoint is not None and profile_root is None:
            dependency = dependency or 'Supply -ProfileRoot for the declared checkpoint'
        cases.append(dict(id=case['id'], steps=steps, stages=stages, setup=setup,
                          fixture_kind=fixture['kind'], fixture_id=case['fixture'],
                          fixture=str(Path(profile_root) / checkpoint) if checkpoint is not None and profile_root else None,
                          expected_saved_level=fixture.get('expected_saved_level'),
                          expected_created_level=fixture.get('expected_created_level'),
                          setup_dependency=dependency, levels=levels,
                          policy=next((s['action']['value'] for s in stages if s['action']['type'] == 'exercise'), None),
                          execution_kind='direct-level-entry' if levels else 'controller-route',
                          assistance=['native-level-entry'] if levels else []))
    ids = [c['id'] for c in cases]
    if not ids or len(ids) != len(set(ids)):
        raise ValueError('Empty or duplicate scenario IDs')
    selected = ids if selected is None else selected
    if not selected or len(selected) != len(set(selected)) or any(i not in ids for i in selected):
        raise ValueError('Empty, duplicate, or unknown scenario selection')
    return [next(c for c in cases if c['id'] == i) for i in selected]


def generate_level_cases(inventory, selected, profile_root, exercise=False):
    """Keep one obligation per effective definition, including unavailable files."""
    levels = inventory['levels']
    counts = {}
    for level in levels:
        name = native_level_id(level).lower()
        counts[name] = counts.get(name, 0) + 1
    cases = []
    # Run already verified representative boards first to expose shared
    # infrastructure regressions early, followed by every remaining record.
    representative = {name: i for i, name in enumerate(('egypt6', 'tutorial1', 'egypt8', 'egypt25', 'egypt18'))}
    ordered = sorted(levels, key=lambda level: (representative.get(level['level_id'], len(representative)), level['object']))
    for level in ordered:
        name = native_level_id(level)
        dependency = None
        if not LEVEL_PATH.fullmatch(name) or counts[name.lower()] != 1:
            dependency = 'Unsafe or ambiguous native level ID in inventory: ' + name
        elif profile_root is None:
            dependency = 'Supply -ProfileRoot for a disposable checkpoint'
        # Tutorial Choice also qualifies as initialization in the generic sweep.
        stages = [{'from': 'title', 'action': {'type': 'load-level', 'value': name}, 'assert': 'initialized/' + name}]
        tags = level.get('feature_candidates', [])
        policy = 'conveyor' if any('conveyor' in t.lower() for t in tags) else 'ordinary'
        if not any('WaveManager' in t for t in tags) and policy == 'ordinary':
            policy = 'special'
        if any(any(k in t.lower() for k in ('boss', 'vasebreaker', 'laststand', 'izombie', 'minigame')) for t in tags):
            policy = 'special'
        if exercise:
            stages.append({'from': 'initialized/' + name, 'action': {'type': 'exercise', 'value': policy}, 'assert': 'transition/' + name})
        steps = compile_steps(stages) if LEVEL_PATH.fullmatch(name) else None
        cases.append(dict(id=level['case_id'], levels=[name], steps=steps, stages=stages,
                          fixture_kind='checkpoint', fixture=str(profile_root) if profile_root else None,
                          setup_dependency=dependency, execution_kind='direct-level-entry', assistance=['native-level-entry'],
                          inventory_object=level['object'], inventory_source=level['source'],
                          reachability=level.get('reachability', 'unknown'), policy=policy if exercise else None,
                          stage_expectations=dict(load='required', intro='observe' if exercise else 'not-run',
                              chooser='if-present' if exercise else 'not-run', active_board=('blocked: special policy required' if policy == 'special' else 'if-supported') if exercise else 'not-run',
                              gameplay=('blocked: special policy required' if policy == 'special' else 'if-supported') if exercise else 'not-run', outcome='natural' if exercise else 'not-run',
                              reward='if-win' if exercise else 'not-run', exit='if-outcome' if exercise else 'not-run',
                              subsequent_entry='requires authored transition expectation')))
    unavailable = inventory.get('unavailable_levels')
    if unavailable is None:
        # V1 inventories retain the same gaps as findings rather than case records.
        import hashlib
        unavailable = [dict(path=f['path'], reason=f.get('error') or 'Definition unavailable',
                            case_id='level-discovery-' + hashlib.sha256(f['path'].encode()).hexdigest()[:16])
                       for f in inventory.get('findings', []) if f['kind'] == 'level-definition-unavailable']
    for gap in unavailable:
        cases.append(dict(id=gap['case_id'], levels=[], steps=None, fixture_kind='checkpoint',
                          execution_kind='unavailable-level', inventory_object=gap['path'],
                          inventory_source=gap.get('source'), setup_dependency=gap['reason'], assistance=[],
                          stage_expectations={'load': 'blocked: definition unavailable'}))
    ids = [c['id'] for c in cases]
    if not ids or len(ids) != len(set(ids)) or any(not IDENTIFIER.fullmatch(i) for i in ids):
        raise ValueError('Inventory case IDs must be nonempty, unique, safe identifiers')
    if selected is None:
        return cases
    if not selected or len(selected) != len(set(selected)) or not set(selected) <= set(ids):
        raise ValueError('Empty, duplicate, or unknown inventory case selection')
    by_id = {c['id']: c for c in cases}
    return [by_id[i] for i in selected]
