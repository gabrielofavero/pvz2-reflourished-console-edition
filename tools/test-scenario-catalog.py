"""Silent regressions for versioned scenario and fixture preparation."""
import copy
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import compatibility_audit as audit
from scenario_catalog import compile_steps, generate_level_cases, load_catalog, profile_progress


ROOT = Path(__file__).resolve().parents[1]
CATALOG = json.loads((ROOT / 'scripts/scenario-audit.json').read_text(encoding='utf-8-sig'))


class ScenarioTests(unittest.TestCase):
    def test_catalog_preserves_native_assertions_and_dependencies(self):
        cases = {c['id']: c for c in load_catalog(CATALOG, None, ROOT)}
        self.assertEqual(cases['ordinary']['steps'], 'title:load=egypt6:initialized/egypt6')
        self.assertEqual(cases['tutorial']['steps'], 'title:load=tutorial1:initialized/tutorial1?ui=tutorial-choice/play-through,initialized/tutorial1?ui=tutorial-choice/play-through:a:gameplay/tutorial1?row=0')
        self.assertEqual(cases['menu-entry']['steps'], 'title:menu:settings,settings:b:title')
        self.assertEqual(cases['ordinary']['assistance'], ['native-level-entry'])
        self.assertEqual(cases['menu-entry']['assistance'], [])
        self.assertEqual(cases['fresh-first-play']['fixture_kind'], 'fresh')
        self.assertEqual(cases['fresh-first-play']['expected_created_level'], 'intro1')
        self.assertTrue(cases['fresh-first-play']['steps'].endswith('title:a:board/intro1?intro-board=1&sun=50&food=0'))
        self.assertEqual(cases['replay']['expected_saved_level'], 'tutorial2')
        self.assertFalse(cases['replay']['setup_dependency'])
        self.assertIn('unlocked-world progression', cases['unlocked']['setup_dependency'])
        self.assertFalse(cases['constrained']['setup_dependency'])
        self.assertEqual(cases['constrained']['setup']['resources']['require'], {'sun': 50, 'food': 0})
        self.assertIn('sun=50&food=0', cases['constrained']['steps'])

    def test_profile_progress_retains_only_progression_fields(self):
        with tempfile.TemporaryDirectory(dir=ROOT / 'out', prefix='scenario-profile-') as directory:
            path = Path(directory) / 'pp.dat'
            self.assertEqual(profile_progress(path), {'status': 'absent'})
            path.write_bytes(b'fixture')
            with patch('scenario_catalog.Rton') as decoder:
                decoder.return_value.decode.return_value = {'objects': [{'objclass': 'PlayerInfo', 'objdata':
                    {'l': 'tutorial2', 'ct': [22, 23], 'n': 'private player', 'i': 123}}]}
                self.assertEqual(profile_progress(path), {'status': 'decoded', 'saved_level': 'tutorial2', 'tutorial_flags': [22, 23]})

    def test_wrong_level_and_overlong_repeat_rejected(self):
        stage = copy.deepcopy(CATALOG['scenarios'][0]['stages'][0])
        stage['assert'] = 'initialized/egypt7'
        with self.assertRaises(ValueError):
            compile_steps([stage])
        stage['assert'] = 'initialized/egypt6?ui=unknown-modal'
        with self.assertRaises(ValueError):
            compile_steps([stage])
        stage = {'from': 'title', 'action': {'type': 'controller', 'value': 'ignore=x'}, 'assert': 'title', 'repeat': 32}
        self.assertEqual(len(compile_steps([stage]).split(',')), 32)
        stage['repeat'] = 33
        with self.assertRaises(ValueError):
            compile_steps([stage])
        with self.assertRaises(ValueError):
            compile_steps([dict(stage, repeat=1), dict(stage, repeat=32)])

    def test_setup_operations_block_until_verified(self):
        catalog = copy.deepcopy(CATALOG)
        catalog['scenarios'][0]['setup'] = {'seed': 42, 'resources': {'sun': 1000}}
        case = load_catalog(catalog, ['ordinary'], ROOT)[0]
        self.assertIn('resources, seed', case['setup_dependency'])
        self.assertEqual(case['setup']['seed'], 42)
        constrained = next(c for c in catalog['scenarios'] if c['id'] == 'constrained')
        constrained['setup']['resources']['require']['sun'] = 500
        case = load_catalog(catalog, ['constrained'], ROOT)[0]
        self.assertIn('resources', case['setup_dependency'])

    def test_inventory_rejects_missing_level_and_pins_asset_hashes(self):
        with tempfile.TemporaryDirectory(dir=ROOT / 'out', prefix='scenario-fixture-') as directory:
            root = Path(directory)
            for name in ('run', 'guest', 'angle', 'probe', 'fixture/No_Backup'):
                (root / name).mkdir(parents=True)
            for name in ('guest/pvz2_native.dll', 'guest/pvz2_guest.img', 'angle/libEGL.dll',
                         'angle/libGLESv2.dll', 'probe/aotprobe.exe', 'fixture/No_Backup/pp.dat', 'input.obb', 'startup.tar'):
                (root / name).write_bytes(name.encode())
            inventory = root / 'inventory.json'
            inventory.write_text(json.dumps({'schema_version': 2, 'inputs': [
                {'role': role, 'sha256': audit.digest(root / name)} for role, name in [('obb', 'input.obb'), ('startup', 'startup.tar')]],
                'levels': [{'level_id': 'egypt6'}]}))
            cfg = dict(audit.DEFAULTS, Suite='scenario', Root=str(ROOT), WorkRoot=str(root), Assets=str(root),
                ProfileRoot=str(root / 'fixture'), Probe=str(root / 'probe/aotprobe.exe'), GuestDir=str(root / 'guest'),
                AngleDir=str(root / 'angle'), Obb=str(root / 'input.obb'), StartupCdnArchive=str(root / 'startup.tar'),
                InventoryFile=str(inventory), Case=['ordinary', 'tutorial'])
            with patch('compatibility_audit.subprocess.run') as native:
                native.return_value.returncode = 0
                cases, inputs = audit.prepare(root / 'run', cfg)
            self.assertIsNone(cases[0]['setup_dependency'])
            self.assertIn('missing or ambiguous', cases[1]['setup_dependency'])
            self.assertEqual(cfg['ScenarioInputHashes'][str(inventory)], audit.digest(inventory))
            self.assertIn(str(inventory), [i['path'] for i in inputs])
            # A known level alone cannot qualify a mismatched replay checkpoint.
            report = json.loads(inventory.read_text())
            report['levels'].append({'level_id': 'tutorial1'})
            inventory.write_text(json.dumps(report))
            cfg['Case'] = ['replay']
            with patch('compatibility_audit.subprocess.run') as native:
                native.return_value.returncode = 0
                replay_cases, _ = audit.prepare(root / 'run', cfg)
            self.assertIn('saved level', replay_cases[0]['setup_dependency'])


    def test_sweep_preserves_every_definition_and_unavailable_file(self):
        def record(case_id, level_id, tags=()):
            return dict(case_id=case_id, level_id=level_id, object=case_id, source={'tier': 'obb'},
                        feature_candidates=list(tags), reachability='unknown')
        inventory = {'levels': [record('level-one', 'egypt6', ['WaveManagerProperties']),
                                record('level-two', 'egypt8', ['ConveyorSeedBankProperties']),
                                record('level-three', 'duplicate'), record('level-four', 'duplicate'),
                                record('level-five', 'unsafe&name'), record('level-six', 'boss')],
                     'unavailable_levels': [{'case_id': 'level-seven', 'path': 'bad.rton', 'reason': 'decode error'}]}
        cases = {c['id']: c for c in generate_level_cases(inventory, None, ROOT, exercise=True)}
        self.assertEqual(len(cases), 7)
        self.assertEqual(cases['level-one']['steps'], 'title:load=egypt6:initialized/egypt6,initialized/egypt6:exercise=ordinary:transition/egypt6')
        self.assertEqual(cases['level-two']['policy'], 'conveyor')
        self.assertEqual(cases['level-six']['policy'], 'special')
        for case_id in ('level-three', 'level-four', 'level-five', 'level-seven'):
            self.assertTrue(cases[case_id]['setup_dependency'])
        self.assertEqual(cases['level-seven']['stage_expectations']['load'], 'blocked: definition unavailable')
        subset = generate_level_cases(inventory, ['level-one'], ROOT)
        self.assertEqual(subset[0]['steps'], 'title:load=egypt6:initialized/egypt6')
        self.assertEqual(subset[0]['stage_expectations']['gameplay'], 'not-run')
        with self.assertRaises(ValueError):
            generate_level_cases(inventory, ['missing'], ROOT)

    def test_sweep_uses_directory_qualified_level_id(self):
        inventory = {'levels': [
            dict(case_id='level-arcade', level_id='example', object='packages/levels/arcade/example.rton#0', source={}),
            dict(case_id='level-root', level_id='example', object='packages/levels/example.rton#0', source={}),
        ]}
        cases = {c['id']: c for c in generate_level_cases(inventory, None, ROOT)}
        self.assertEqual(cases['level-arcade']['steps'], 'title:load=arcade/example:initialized/arcade/example')
        self.assertIsNone(cases['level-arcade']['setup_dependency'])
        self.assertIsNone(cases['level-root']['setup_dependency'])
        invalid = dict(cases['level-arcade']['stages'][0], action={'type': 'load-level', 'value': '../example'})
        with self.assertRaises(ValueError):
            compile_steps([invalid])

    def test_warm_chains_require_a_preceding_verified_level(self):
        catalog = json.loads((ROOT / 'scripts/warm-audit-routes.json').read_text(encoding='utf-8'))
        cases = {c['id']: c for c in load_catalog(catalog, None, ROOT)}
        self.assertEqual(cases['warm-load-chain']['levels'], ['egypt6', 'egypt8'])
        self.assertIn('initialized/egypt6:load=egypt8:initialized/egypt8', cases['warm-load-chain']['steps'])
        self.assertIn('transition/egypt6:load=egypt8:initialized/egypt8', cases['warm-play-chain']['steps'])
        with self.assertRaises(ValueError):
            compile_steps([catalog['scenarios'][0]['stages'][1]])
        with self.assertRaises(ValueError):
            compile_steps([catalog['scenarios'][1]['stages'][2]])

    def test_frame_or_input_activity_does_not_extend_gameplay_budget(self):
        with tempfile.TemporaryDirectory(dir=ROOT / 'out', prefix='scenario-progress-') as directory:
            path = Path(directory) / 'probe.stdout.log'
            start = ('audit reached: initialized/egypt6\n'
                     'audit stage: gameplay: waiting for native outcome\n'
                     'audit progress: active board phase=5 conveyor=0\n')
            path.write_text(start)
            before = audit.observed(path)
            path.write_text(start + 'audit input: screen=gameplay button=0x1000\nrender frame 100\n')
            after = audit.observed(path)
            self.assertEqual(audit.meaningful_observation(before, 'ordinary'), audit.meaningful_observation(after, 'ordinary'))
            path.write_text(start + 'audit progress: accepted plant cell=0,0\naudit played: egypt6\n')
            planted = audit.observed(path)
            self.assertNotEqual(audit.meaningful_observation(before, 'ordinary'), audit.meaningful_observation(planted, 'ordinary'))
            self.assertEqual(planted['played_levels'], ['egypt6'])
            self.assertEqual(planted['won_levels'], [])
            self.assertEqual(audit.stage_budget(audit.DEFAULTS, {'policy': 'ordinary'}, planted), audit.DEFAULTS['GameplayIdleTimeoutSeconds'])

    def test_bootstrap_frozen_inventory_expands_once(self):
        with tempfile.TemporaryDirectory(dir=ROOT / 'out', prefix='sweep-bootstrap-') as directory:
            root = Path(directory)
            for name in ('run/cases/inventory/1', 'guest', 'angle', 'probe', 'fixture/No_Backup', 'deps/zstandard'):
                (root / name).mkdir(parents=True)
            for name in ('guest/pvz2_native.dll', 'guest/pvz2_guest.img', 'angle/libEGL.dll',
                         'angle/libGLESv2.dll', 'probe/aotprobe.exe', 'fixture/No_Backup/pp.dat',
                         'input.obb', 'startup.tar', 'deps/zstandard/__init__.py'):
                (root / name).write_bytes(name.encode())
            cfg = dict(audit.DEFAULTS, Suite='all-level-load', Root=str(ROOT), WorkRoot=str(root), Assets=str(root),
                ProfileRoot=str(root / 'fixture'), Probe=str(root / 'probe/aotprobe.exe'), GuestDir=str(root / 'guest'),
                AngleDir=str(root / 'angle'), Obb=str(root / 'input.obb'), StartupCdnArchive=str(root / 'startup.tar'),
                InventoryDependencies=str(root / 'deps'))
            run = root / 'run'
            with patch('compatibility_audit.subprocess.run') as native:
                native.return_value.returncode = 0
                cases, inputs = audit.prepare(run, cfg)
                self.assertEqual([c['id'] for c in cases], ['inventory'])
                for item in inputs:
                    item['sha256'] = audit.digest(item['path'])
                inventory_path = run / 'cases/inventory/1/inventory.json'
                inventory_path.write_text(json.dumps({'schema_version': 2, 'inputs': [
                    {'role': role, 'sha256': audit.digest(root / name)} for role, name in [('obb', 'input.obb'), ('startup', 'startup.tar')]],
                    'levels': [{'level_id': 'egypt6', 'case_id': 'level-load-fixture', 'object': 'egypt6.rton#0', 'source': {'tier': 'obb'}}],
                    'unavailable_levels': [], 'coverage': {'level_records': 1, 'feature_candidates': 0}}))
                manifest = dict(config=cfg, cases=cases, inputs=inputs)
                audit.append(run, 'case-result', result=dict(case_id='inventory', outcome='passed', inventory={'coverage': {}}, evidence='cases/inventory/1'))
                pins = []
                try:
                    with patch('compatibility_audit.publish'):
                        audit.expand_sweep(run, manifest, pins)
                        audit.expand_sweep(run, manifest, pins)
                    self.assertEqual([c['id'] for c in manifest['cases']], ['inventory', 'level-load-fixture'])
                    self.assertEqual(manifest['inputs'][-1]['sha256'], audit.digest(inventory_path))
                    self.assertEqual(manifest['config']['InventoryCoverage']['level_records'], 1)
                finally:
                    for pin in pins:
                        audit.process.close(pin)


if __name__ == '__main__':
    unittest.main()
