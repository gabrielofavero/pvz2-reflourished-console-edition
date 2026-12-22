"""Read canonical assets without extraction; emit discovery, never runtime coverage."""
import argparse
from collections import defaultdict, Counter
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import tarfile
from datetime import datetime, timezone

from content_formats import LIMIT, Rsb, Rton


def canonical(name):
    name = name.replace('\\', '/').lower()
    if name.startswith('./'):
        name = name[2:]
    path = PurePosixPath(name)
    if path.is_absolute() or '..' in path.parts:
        raise ValueError(f'Unsafe archive path: {name}')
    return name if name.startswith('packages/') else 'packages/' + name


def references(value, path=''):
    if isinstance(value, dict):
        for key, item in value.items():
            if key.startswith('RTID(') and key != 'RTID(0)':
                yield dict(field=path + '/' + key + '/@key', target=key)
            yield from references(item, path + '/' + key)
    elif isinstance(value, list):
        for i, item in enumerate(value):
            yield from references(item, path + '/' + str(i))
    elif isinstance(value, str) and value.startswith('RTID(') and value != 'RTID(0)':
        yield dict(field=path, target=value)


def inventory(obb, startup, progress=None):
    documents, findings, overrides, sources = {}, [], [], []

    def add(name, data, source):
        name = canonical(name)
        source = dict(source, sha256=hashlib.sha256(data).hexdigest(), size=len(data))
        if name in documents:
            old = documents[name]['source']
            if old['tier'] == source['tier']:
                findings.append(dict(kind='duplicate-file', path=name, sources=[old, source]))
                return
            overrides.append(dict(path=name, replaced=old, effective=source))
        entry = dict(path=name, source=source, objects=[], extraction_error=None)
        documents[name] = entry
        if progress and len(documents) % 100 == 0:
            progress('decoding-records', dict(effective_files=len(documents)))
        decoder = Rton(data, allow_equal_duplicates=True, preserve_conflicts=True)
        try:
            decoded = decoder.decode()
            objects = decoded.get('objects', [])
            if not isinstance(objects, list):
                raise ValueError('objects is not an array')
            for index, obj in enumerate(objects):
                if not isinstance(obj, dict) or not isinstance(obj.get('objclass'), str):
                    findings.append(dict(kind='unclassified-object', path=name, index=index))
                    continue
                aliases = obj.get('aliases', [])
                if not isinstance(aliases, list) or any(not isinstance(a, str) for a in aliases):
                    raise ValueError(f'Invalid aliases on object {index}')
                entry['objects'].append(dict(index=index, objclass=obj['objclass'], aliases=aliases,
                    uid=obj.get('uid'),
                    data=obj.get('objdata', {})))
        except (ValueError, IndexError, KeyError, TypeError, RecursionError) as error:
            entry['extraction_error'] = str(error)
            entry['objects'] = []
        finally:
            for duplicate in decoder.duplicate_keys:
                findings.append(dict(kind='duplicate-key', path=name, **duplicate))

    with Path(obb).open('rb') as stream:
        reader = Rsb(stream)
        for group, base, size in reader.groups():
            if progress:
                progress('reading-obb', dict(group=group, effective_files=len(documents)))
            try:
                header, files = reader.index(base, size)
                selected = [f for f in files if f['kind'] == 0 and f['path'].endswith('.rton')]
                if not selected:
                    continue
                data = reader.data(base, size, header)
                sources.append(dict(group=group, files=len(selected)))
                for item in selected:
                    offset, length = item['offset'], item['size']
                    if offset + length > len(data):
                        findings.append(dict(kind='file-range-error', group=group, path=item['path']))
                        continue
                    add(item['path'], data[offset:offset + length], dict(tier='obb', group=group))
            except (ValueError, IndexError, UnicodeError) as error:
                findings.append(dict(kind='group-extraction-error', group=group, error=str(error)))
    with tarfile.open(startup, 'r:*') as archive:
        if progress:
            progress('reading-startup', dict(effective_files=len(documents)))
        for member in archive:
            if not member.isfile() or not member.name.lower().endswith('.rton'):
                continue
            try:
                if member.size > LIMIT:
                    raise ValueError('Startup record exceeds memory bound')
                with archive.extractfile(member) as stream:
                    add(member.name, stream.read(), dict(tier='startup', member=member.name))
            except (ValueError, UnicodeError) as error:
                findings.append(dict(kind='startup-extraction-error', path=member.name, error=str(error)))
    if progress:
        progress('resolving-references', dict(effective_files=len(documents)))
    result = summarize(documents, findings, progress)
    result.update(schema_version=2, generated_utc=datetime.now(timezone.utc).isoformat(),
        inputs=[dict(role=role, path=str(Path(path).resolve()), size=Path(path).stat().st_size, sha256=None)
                for role, path in [('obb', obb), ('startup', startup)]],
        overrides=overrides, groups=sources,
        time_policy='Static discovery; no clock, progression or event reachability inferred.',
        gaps=['Runtime level setup and reachability unverified.',
              'Archive-wide hashes are not computed by discovery; per-record SHA256 identities are recorded. Runtime audits must freeze the canonical inputs.',
              'All mechanic and module class tags are data candidates; behavior is unverified.',
              'Unknown and ambiguous references remain explicit findings; additional native string-reference semantics require verification.',
              'Conflicting RTON values are retained as ordered alternatives; their native precedence remains unverified.',
              'No gameplay, completion, Xbox or visual coverage is established.'])
    return result


def map_entry_evidence(records, levels, findings):
    """Connect explicit map nodes and event/quest records to level obligations."""
    by_path, by_name = defaultdict(list), defaultdict(list)
    for level in levels:
        path = level['object'].rsplit('#', 1)[0]
        by_path[path.removeprefix('packages/levels/').removesuffix('.rton')].append(level)
        by_name[level['level_id'].lower()].append(level)
    for name, matches in by_name.items():
        if len(matches) > 1:
            findings.append(dict(kind='duplicate-level-id', level_id=name, objects=[l['object'] for l in matches]))

    worlds, events, links = [], [], []
    map_flags, scheduled = defaultdict(list), defaultdict(list)
    for oid, record in records.items():
        data = record['data']
        if record['objclass'] == 'WorldMapList':
            for item in data.get('MapList', []):
                if isinstance(item, dict) and isinstance(item.get('MapName'), str):
                    map_flags[item['MapName'].lower()].append(dict(object=oid, **{key:item[key] for key in
                        ('Hidden', 'Disabled', 'ComingSoon', 'EntryPoint', 'UnlockedFrom') if key in item}))
        if record['objclass'] == 'EventScheduleProps':
            for item in data.get('EventScheduleEntries', []):
                if not isinstance(item, dict):
                    continue
                schedule = dict(object=oid, name=item.get('Name'), start=item.get('StartDateTime'), end=item.get('EndDateTime'))
                for key in ('QuestUniqueIDs', 'LodEventIDs'):
                    for name in item.get(key, []):
                        if isinstance(name, str):
                            scheduled[(key, name.lower())].append(schedule)

    def link(value, evidence):
        if not isinstance(value, str) or not value:
            return
        key = value.replace('\\', '/').lower().removeprefix('packages/levels/').removesuffix('.rton')
        matches = by_path.get(key, []) or (by_name.get(key, []) if '/' not in key else [])
        entry = dict(target=value, **evidence, resolved=[level['case_id'] for level in matches])
        links.append(entry)
        if len(matches) == 1:
            matches[0]['discovery_evidence'].append(evidence)
        else:
            findings.append({**entry, 'entry_kind': entry['kind'], 'kind': 'level-entry-reference',
                             'status': 'ambiguous' if matches else 'unresolved'})

    for oid, record in records.items():
        data, cls = record['data'], record['objclass']
        if cls == 'WorldData':
            name = data.get('m_worldName', '')
            flags = map_flags.get(name.lower(), []) if isinstance(name, str) else []
            nodes = []
            for node in data.get('m_eventList', []):
                if not isinstance(node, dict) or node.get('m_eventType') != 'level':
                    continue
                fields = {key:node[key] for key in ('m_name', 'm_dataString', 'm_levelNodeType', 'm_parentEvent',
                    'm_unlockedFrom', 'm_visibleFrom', 'm_autoVisible', 'm_isTimedEvent', 'm_isChallengeType',
                    'm_worldMapTutorial', 'm_completedNarrationID', 'm_unlockedNarrationID') if key in node}
                nodes.append(fields)
                link(node.get('m_dataString'), dict(kind='world-map', object=oid, world=name, node=fields))
            worlds.append(dict(name=name, object=oid, map_flags=flags, level_nodes=nodes,
                reachability='unknown', exclusions=[]))
        elif cls == 'LevelOfTheDayEvents':
            for item in data.get('Events', []):
                if not isinstance(item, dict) or not isinstance(item.get('Name'), str):
                    continue
                name = item['Name']
                schedules = scheduled.get(('LodEventIDs', name.lower()), [])
                evidence = dict(kind='scheduled-event' if schedules else 'event-definition', object=oid,
                                event=name, schedule=schedules)
                events.append(dict(**evidence, level=item.get('PrimaryLevelName'), reachability='unknown'))
                link(item.get('PrimaryLevelName'), evidence)
        elif cls == 'QuestMgr':
            for item in data.get('Quests', []):
                if not isinstance(item, dict):
                    continue
                for quest_type, quest in item.items():
                    if not isinstance(quest, dict) or not isinstance(quest.get('UniqueID'), str):
                        continue
                    name = quest['UniqueID']
                    schedules = scheduled.get(('QuestUniqueIDs', name.lower()), [])
                    evidence = dict(kind='scheduled-event' if schedules else 'quest-definition', object=oid,
                                    quest=name, quest_type=quest_type, disabled=quest.get('Disabled'), schedule=schedules)
                    link(quest.get('LevelName'), evidence)
                    names = quest.get('LevelNames', [])
                    if isinstance(names, list):
                        for level_name in names:
                            link(level_name, evidence)
        elif cls == 'LevelDefinition':
            link(data.get('ForceNextLevel'), dict(kind='level-transition', object=oid))
    return worlds, events, links


def summarize(documents, findings, progress=None):
    aliases, namespaces, records = defaultdict(list), defaultdict(set), {}
    unavailable_levels = []
    for name, doc in documents.items():
        if doc['extraction_error']:
            findings.append(dict(kind='parse-error', path=name, error=doc['extraction_error']))
        namespace = PurePosixPath(name).stem
        namespaces[namespace].add(name)
        for obj in doc['objects']:
            oid = name + '#' + str(obj['index'])
            records[oid] = dict(path=name, **obj)
            for alias in sorted(set(obj['aliases'] + ([obj['uid']] if isinstance(obj.get('uid'), str) else []))):
                aliases[(name, alias.lower())].append(oid)
    for (name, alias), matches in aliases.items():
        if len(matches) > 1:
            findings.append(dict(kind='duplicate-alias', path=name, alias=alias, objects=matches))
    edges, unresolved = defaultdict(list), []
    entity_fields = {'PlantType': 'PlantTypes', 'ZombieType': 'ZombieTypes',
                     'BasicZombieTypeName': 'ZombieTypes', 'FlagZombieTypeName': 'ZombieTypes',
                     'Armor1ZombieTypeName': 'ZombieTypes', 'Armor2ZombieTypeName': 'ZombieTypes',
                     'Armor3ZombieTypeName': 'ZombieTypes', 'RailcartDefaultTypeName': 'GridItemTypes',
                     'GravestoneDefaultTypeName': 'GridItemTypes'}

    def entity_references(value, path=''):
        if isinstance(value, dict):
            for key, item in value.items():
                field = path + '/' + key
                namespace = entity_fields.get(key)
                if key == 'TypeName' and 'InitialGridItemPlacements' in path:
                    namespace = 'GridItemTypes'
                if namespace and isinstance(item, str) and item and not item.startswith('RTID('):
                    yield dict(field=field, target=f'RTID({item}@{namespace})', encoding='typed-string')
                else:
                    yield from entity_references(item, field)
        elif isinstance(value, list):
            for index, item in enumerate(value):
                yield from entity_references(item, path + '/' + str(index))

    for oid, obj in records.items():
        for ref in (*references(obj['data']), *entity_references(obj['data'])):
            match = re.fullmatch(r'RTID\((.+)@([^@]+)\)', ref['target'])
            matches = []
            if match:
                alias, namespace = match.groups()
                paths = {obj['path']} if namespace.lower() in ('currentlevel', '.') else namespaces.get(namespace.lower(), set())
                matches = sorted({item for path in paths for item in aliases.get((path, alias.lower()), [])})
            edge = dict(**ref, resolved=matches)
            edges[oid].append(edge)
            if len(matches) != 1:
                unresolved.append(dict(object=oid, **edge, status='ambiguous' if matches else 'unresolved'))
    levels, features, shared_classes = [], defaultdict(list), {}
    module_types = defaultdict(set)
    entity_classes = {'PlantType', 'ZombieType', 'GridItemType', 'EffectObjectType'}

    def tags_for(record):
        tags = {record['objclass']}
        if record['objclass'] in entity_classes or record['path'] == 'packages/levelmodules.rton':
            tags.update(f'{record["objclass"]}:{alias}' for alias in record['aliases'])
        return tags

    # Definitions without a mapped level are still coverage obligations.
    for record in records.values():
        if record['objclass'] in entity_classes:
            for tag in tags_for(record):
                features[tag]

    def external_classes(root):
        if root not in shared_classes:
            seen, pending, classes = set(), [root], set()
            while pending:
                current = pending.pop()
                if current in seen:
                    continue
                seen.add(current)
                classes.update(tags_for(records[current]))
                pending.extend(target for edge in edges[current] for target in edge['resolved'])
            shared_classes[root] = classes
        return shared_classes[root]
    for oid, obj in records.items():
        if obj['objclass'] != 'LevelDefinition':
            continue
        name = obj['path']
        level_id = PurePosixPath(name).stem
        case_id = 'level-load-' + hashlib.sha256(oid.encode()).hexdigest()[:16]
        seen, pending, class_set, roots = set(), [oid], set(), set()
        while pending:
            current = pending.pop()
            if current in seen:
                continue
            seen.add(current)
            class_set.update(tags_for(records[current]))
            for edge in edges[current]:
                for target in edge['resolved']:
                    if records[target]['path'] == name:
                        pending.append(target)
                    else:
                        roots.add(target)
                        class_set.update(external_classes(target))
        classes = sorted(class_set)
        for feature in classes:
            features[feature].append(case_id)
        data = obj['data']
        metadata = {k:v for k,v in data.items() if any(term in k.lower() for term in
                    ('world', 'level', 'stage', 'name', 'objective', 'module', 'narrative', 'reward', 'next', 'mode', 'tile', 'tutorial', 'unlock', 'win', 'loss', 'challenge'))}
        modules = []
        for edge in edges[oid]:
            if edge['field'].split('/')[1] in ('Modules', 'StageModule'):
                classes_for_module = sorted({records[target]['objclass'] for target in edge['resolved']})
                modules.append(dict(target=edge['target'], classes=classes_for_module,
                                    resolution='resolved' if len(edge['resolved']) == 1 else 'unknown'))
                for module_class in classes_for_module:
                    module_types[module_class].add(case_id)
        levels.append(dict(level_id=level_id, case_id=case_id, object=oid, source=documents[name]['source'],
            metadata=metadata, reference_roots=sorted((seen - {oid}) | roots), feature_candidates=classes,
            modules=modules,
            reachability='unknown', initialization='not-run', gameplay='not-run', completion='not-run',
            entry_obligation='blocked-pending-scenario-setup', discovery_evidence=[]))
        if progress and len(levels) % 100 == 0:
            progress('mapping-features', dict(level_records=len(levels)))
    for name, doc in documents.items():
        # A named level file without a decoded definition is a visible obligation,
        # never silently counted as a successfully discovered level record.
        if '/levels/' in name and not any(o['objclass'] == 'LevelDefinition' for o in doc['objects']):
            reason = doc['extraction_error'] or 'No LevelDefinition object; classification unknown'
            findings.append(dict(kind='level-definition-unavailable', path=name, error=reason))
            unavailable_levels.append(dict(path=name, source=doc['source'], reason=reason,
                case_id='level-discovery-' + hashlib.sha256(name.encode()).hexdigest()[:16], obligation='blocked'))
    worlds, event_entries, entry_links = map_entry_evidence(records, levels, findings)
    for level in levels:
        evidence = level['discovery_evidence']
        level['reference_status'] = 'referenced' if evidence else 'no-known-entry-reference'
        level['entry_classification'] = ('event-dependent-candidate' if any(e['kind'] in ('scheduled-event', 'event-definition') for e in evidence)
                                         else 'map-referenced' if any(e['kind'] == 'world-map' for e in evidence)
                                         else 'other-reference' if evidence else 'unknown')
    def object_metadata(obj):
        data = obj['data']
        if not isinstance(data, dict):
            return {}
        return {key:value for key,value in data.items() if key in (
            'TypeName', 'HomeWorld', 'StagePrefix', 'SelectionMethod', 'Description', 'DescriptiveName',
            'WaveCount', 'FlagWaveInterval', 'StartingSun', 'StartingPlantfood', 'PlantGridType',
            'ZombieClass', 'PlantFramework', 'GridItemClass', 'ObjectiveType', 'ChallengeType')
            and isinstance(value, (str, int, float, bool))}

    exported = [dict(path=d['path'], source=d['source'], extraction_error=d['extraction_error'],
        objects=[dict(index=o['index'], objclass=o['objclass'], aliases=o['aliases'], uid=o.get('uid'),
                      metadata=object_metadata(o), references=edges[d['path'] + '#' + str(o['index'])]) for o in d['objects']])
        for d in documents.values()]
    return dict(documents=sorted(exported, key=lambda d:d['path']), levels=sorted(levels, key=lambda l:l['object']),
        unresolved_references=unresolved, findings=findings,
        worlds=worlds, event_entries=event_entries, entry_links=entry_links, unavailable_levels=unavailable_levels,
        module_types=[dict(name=name, native_support='unknown', cases=sorted(cases)) for name,cases in sorted(module_types.items())],
        exclusions=[], exclusion_policy='No level excluded without verified evidence of non-reachability. Disabled/hidden map and quest flags are retained as data evidence.',
        features=[dict(name=k, classification='candidate', runtime_verified=False, native_support='unknown',
                       cases=sorted(v), obligation='not-run' if v else 'unmapped-candidate') for k,v in sorted(features.items())],
        coverage=dict(effective_files=len(documents), decoded_files=sum(d['extraction_error'] is None for d in documents.values()),
            level_records=len(levels), reachable_levels=0, unknown_reachability=len(levels),
            attempted_levels=0, initialized_levels=0, played_levels=0, completed_levels=0,
            feature_candidates=len(features), verified_features=0,
            mapped_worlds=len(worlds), referenced_levels=sum(bool(l['discovery_evidence']) for l in levels),
            event_referenced_levels=sum(any(e['kind']=='scheduled-event' for e in l['discovery_evidence']) for l in levels),
            unavailable_level_files=len(unavailable_levels),
            unmapped_feature_candidates=sum(not v for v in features.values())))


def save_inventory(result, output):
    """Publish complete artifacts; a killed attempt leaves prior output intact."""
    output = Path(output)
    output.mkdir(parents=True, exist_ok=True)
    def write(name, text):
        temporary = output / (name + '.tmp')
        try:
            temporary.write_text(text, encoding='utf-8')
            os.replace(temporary, output / name)
        finally:
            temporary.unlink(missing_ok=True)
    write('inventory.json', json.dumps(result, ensure_ascii=True, separators=(',', ':')))
    coverage = result['coverage']
    summary = dict(coverage=coverage, overrides=len(result['overrides']), findings=len(result['findings']),
        findings_by_kind=dict(Counter(f['kind'] for f in result['findings'])),
        extraction_errors=sum(f['kind'] in ('parse-error', 'group-extraction-error', 'startup-extraction-error', 'file-range-error')
                              for f in result['findings']), unresolved=len(result['unresolved_references']))
    write('inventory-summary.json', json.dumps(summary, indent=2))
    report = ['# Content inventory', '', '**Static discovery only; runtime coverage is zero.**', '',
        *[f'- {key}: {value}' for key,value in coverage.items()], '',
        f'Overrides: {summary["overrides"]}. Findings: {summary["findings"]}. Unresolved/ambiguous references: {summary["unresolved"]}.', '',
        *['- ' + gap for gap in result['gaps']], '',
        'Metadata, effective sources, per-record SHA256, case IDs, feature matrix and findings: [inventory.json](inventory.json).']
    write('inventory-report.md', '\n'.join(report) + '\n')
    write('report.md', '\n'.join(report) + '\n')
    return summary


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--obb', required=True, type=Path)
    parser.add_argument('--startup', required=True, type=Path)
    parser.add_argument('--out', required=True, type=Path)
    args = parser.parse_args()
    result = inventory(args.obb, args.startup)
    summary = save_inventory(result, args.out)
    print(json.dumps(dict(output=str(args.out.resolve()), **summary)))


if __name__ == '__main__':
    main()
