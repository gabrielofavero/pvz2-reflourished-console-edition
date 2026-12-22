"""Silent Phase 4 regressions: route provenance, strict evidence and planning."""
import copy
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

import compatibility_audit as audit
from mechanic_catalog import SOURCES, destinations, mechanic_plan, mechanic_coverage, claim_observed

ROOT = Path(__file__).resolve().parents[1]
CATALOG = json.loads((ROOT/'scripts/mechanic-audit.json').read_text(encoding='utf-8-sig'))
DOCUMENTS = {key:json.loads((ROOT/'scripts'/name).read_text(encoding='utf-8-sig')) for key,name in SOURCES.items()}


def inventory():
    def level(name, *features):
        return dict(level_id=name, case_id='level-load-'+name, object=name+'.rton#0', source={'tier':'obb'},
                    feature_candidates=list(features), reachability='unknown')
    levels = [level('tutorial2','TutorialLevel2Properties','PlantType:sunflower'),
              level('cowboy1','RailcartProperties','RailcartTutorialIntroProperties'),
              level('egypt8','ConveyorSeedBankProperties','WaveManagerProperties'),
              level('egypt6','WaveManagerProperties','UnknownModule'),
              level('pirate3','PirateCannonTutorialProperties')]
    names = {f for l in levels for f in l['feature_candidates']} | {'OrphanZombieType'}
    features = [dict(name=name,cases=[l['case_id'] for l in levels if name in l['feature_candidates']]) for name in sorted(names)]
    return dict(schema_version=2,levels=levels,features=features,unavailable_levels=[],
                coverage=dict(level_records=len(levels),feature_candidates=len(features)))


def planned(**kwargs):
    return mechanic_plan(CATALOG,DOCUMENTS,inventory(),ROOT/'out/tutorial-fixtures',**kwargs)


def result(case, outcome='passed', milestones=None, **extra):
    return dict(case_id=case['id'], attempt=1, outcome=outcome, milestones=destinations(case) if milestones is None else milestones,
                evidence='cases/'+case['id']+'/1', **extra)


class MechanicTests(unittest.TestCase):
    def test_full_plan_keeps_level_play_and_all_authored_obligations(self):
        full_catalog = copy.deepcopy(CATALOG)
        full_catalog['scenario_routes'] = [c['id'] for c in DOCUMENTS['scenario']['scenarios']]
        authored, _ = mechanic_plan(full_catalog, DOCUMENTS, inventory(), ROOT/'out/tutorial-fixtures')
        cases, plan = audit.combine_full_cases(inventory(), authored, ROOT/'out/tutorial-fixtures')
        self.assertEqual(plan['level_cases'], len(inventory()['levels']))
        self.assertEqual(plan['mechanic_cases'], len(authored))
        self.assertEqual(len({c['id'] for c in cases}), len(cases))
        level = next(c for c in cases if c['id']=='level-load-egypt6')
        self.assertIn('initialized/egypt6', level['steps'])
        self.assertIn('transition/egypt6', level['steps'])
        self.assertTrue(any(c['id']=='scenario-menu-board-entry' for c in cases))
        selected, subset = audit.combine_full_cases(inventory(), copy.deepcopy(authored), ROOT/'out/tutorial-fixtures', ['level-load-egypt6'])
        self.assertEqual(len(selected),1)
        self.assertEqual(subset['planned_cases'],len(cases))
        self.assertEqual(len(subset['unselected_cases']),len(cases)-1)

    def test_full_denominator_and_every_requirement_has_explicit_gap(self):
        cases, plan = planned()
        coverage = mechanic_coverage(plan,cases,[])
        self.assertEqual(len(coverage['features']),len(inventory()['features']))
        self.assertEqual(coverage['feature_counts'],{'gap':len(inventory()['features'])})
        self.assertTrue(all(entry['gap'] for entry in coverage['requirements'].values()))
        self.assertEqual(coverage['features']['OrphanZombieType']['candidate_count'],0)
        manual = next(c for c in cases if c['id']=='screen-zen-garden')
        self.assertIsNone(manual['steps'])
        self.assertIn('Manual route',manual['setup_dependency'])
        actual = next(c for c in cases if c['id']=='tutorial-sunflower-plant')
        self.assertEqual(actual['steps'],next(r['steps'] for r in DOCUMENTS['tutorial'] if r['id']=='sunflower-plant'))
        assisted = next(c for c in cases if c['id']=='direct-tutorial-railcart')
        self.assertEqual(assisted['levels'],['cowboy1'])
        self.assertIn('native-level-entry',assisted['assistance'])
        self.assertIn('initialized/cowboy1:wait:gameplay/cowboy1',assisted['steps'])
        self.assertEqual(assisted['claims'][0]['step'],len(destinations(assisted)))

    def test_evidence_only_for_matching_native_predicates(self):
        cases,plan=planned()
        sunflower=next(c for c in cases if c['id']=='tutorial-sunflower-plant')
        reached=destinations(sunflower)
        prefix=result(sunflower,'timed-out',reached[:-1])
        incomplete=mechanic_coverage(plan,cases,[prefix])
        self.assertEqual(incomplete['requirements']['plant-placement']['status'],'gap')
        fabricated=result(sunflower,'passed',[reached[-1]])
        self.assertEqual(mechanic_coverage(plan,cases,[fabricated])['requirements']['plant-placement']['status'],'gap')
        accepted=mechanic_coverage(plan,cases,[result(sunflower)])
        self.assertEqual(accepted['requirements']['plant-placement']['status'],'verified')
        self.assertEqual(accepted['features']['TutorialLevel2Properties']['status'],'verified-behavior')
        # Placement does not identify the individual plant type or its ability.
        self.assertEqual(accepted['features']['PlantType:sunflower']['status'],'gap')
        cannon=next(c for c in cases if c['id']=='tutorial-cannon-3')
        activated=mechanic_coverage(plan,cases,[result(cannon)])
        self.assertEqual(activated['features']['PirateCannonTutorialProperties']['status'],'observed-partial')
        self.assertEqual(activated['requirements']['board-launcher-hit']['status'],'gap')

    def test_generic_native_level_binding_and_natural_win(self):
        cases,plan=planned()
        conveyor=next(c for c in cases if c['id']=='tutorial-conveyor')
        wrong=mechanic_coverage(plan,cases,[result(conveyor,native_board_ids=['egypt6'])])
        self.assertEqual(wrong['features']['ConveyorSeedBankProperties']['status'],'gap')
        correct=mechanic_coverage(plan,cases,[result(conveyor,native_board_ids=['egypt8'])])
        self.assertEqual(correct['features']['ConveyorSeedBankProperties']['status'],'verified-behavior')
        ordinary=next(c for c in cases if c['id']=='scenario-ordinary-play')
        win_without_play=mechanic_coverage(plan,cases,[result(ordinary,won_levels=['egypt6'])])
        self.assertEqual(win_without_play['requirements']['mode-ordinary']['status'],'gap')
        win=mechanic_coverage(plan,cases,[result(ordinary,played_levels=['egypt6'],won_levels=['egypt6'])])
        self.assertEqual(win['requirements']['mode-ordinary']['status'],'verified')
        self.assertEqual(win['requirements']['life-win-exit']['status'],'verified')
        self.assertEqual(win['requirements']['life-reward']['status'],'gap')

    def test_confirmation_flakiness_and_selected_scope(self):
        cases,plan=planned(selected=['tutorial-sunflower-plant','tutorial-sunflower-plant-confirm'])
        first,repeat=cases
        coverage=mechanic_coverage(plan,cases,[result(first),result(repeat,'failed',[])])
        self.assertEqual(coverage['flaky_groups'],['tutorial-sunflower-plant'])
        self.assertEqual(coverage['requirements']['plant-placement']['status'],'observed-partial')
        self.assertIn('tutorial-cannon-3',coverage['unselected_cases'])
        self.assertEqual(coverage['requirements']['board-launcher']['candidate_status']['tutorial-cannon-3'],'not-selected')

    def test_seeded_reversible_paths_and_candidate_selection(self):
        a,pa=planned(seed=17,generated=2,exploration=3)
        b,pb=planned(seed=17,generated=2,exploration=3)
        self.assertEqual(a,b)
        self.assertEqual(pa,pb)
        explored=[c for c in a if c['id'].startswith('explore-')]
        self.assertEqual(len(explored),3)
        for case in explored:
            trace=case['exploration_trace']
            self.assertEqual(trace[0]['source'],'title')
            self.assertEqual(trace[-1]['destination'],'title')
            self.assertLessEqual(len(trace),12)
            self.assertTrue(all(left['destination']==right['source'] for left,right in zip(trace,trace[1:])))
        self.assertEqual(sum(c['id'].startswith('generated-') for c in a),2)
        self.assertTrue(all(c.get('inventory_candidates') for c in a if c['id'].startswith('generated-')))

    def test_unknown_and_changed_native_claim_rejected(self):
        catalog=copy.deepcopy(CATALOG)
        catalog['claims']['tutorial/sunflower-plant'][0]['milestone']='initialized/tutorial2'
        with self.assertRaises(ValueError):
            mechanic_plan(catalog,DOCUMENTS,inventory(),None)
        with self.assertRaises(ValueError):
            planned(selected=['nonexistent'])

    def test_prepare_pins_route_sources_and_feature_denominator(self):
        with tempfile.TemporaryDirectory(dir=ROOT/'out',prefix='mechanic-test-') as owned:
            root=Path(owned)
            for name in ('run','probe','guest','angle','fixtures/day2/No_Backup'):
                (root/name).mkdir(parents=True)
            for name in ('probe/aotprobe.exe','guest/pvz2_native.dll','guest/pvz2_guest.img','angle/libEGL.dll','angle/libGLESv2.dll','fixtures/day2/No_Backup/pp.dat','obb','startup'):
                (root/name).write_bytes(name.encode())
            report=inventory()
            report['inputs']=[dict(role=role,sha256=audit.digest(root/name)) for role,name in [('obb','obb'),('startup','startup')]]
            path=root/'inventory.json';path.write_text(json.dumps(report))
            cfg=dict(audit.DEFAULTS,Suite='mechanics',Root=str(ROOT),WorkRoot=str(root),Assets=str(root),ProfileRoot=str(root/'fixtures'),
                    Probe=str(root/'probe/aotprobe.exe'),GuestDir=str(root/'guest'),AngleDir=str(root/'angle'),Obb=str(root/'obb'),
                    StartupCdnArchive=str(root/'startup'),InventoryFile=str(path),Case=['tutorial-sunflower-plant','tutorial-cannon-3'])
            cases,inputs=audit.prepare(root/'run',cfg)
            self.assertEqual(len(cases),2)
            self.assertIsNone(cases[0]['setup_dependency'])
            self.assertIn('Missing checkpoint',cases[1]['setup_dependency'])
            self.assertEqual(len(cfg['MechanicPlan']['features']),len(report['features']))
            frozen={Path(item['path']).name for item in inputs}
            self.assertTrue(set(SOURCES.values()) | {'mechanic-audit.json','inventory.json'} <= frozen)
            self.assertEqual(cfg['ScenarioInputHashes'][str(path)],audit.digest(path))


    def test_queue_waits_for_terminal_process_exit_and_supports_cancel(self):
        with tempfile.TemporaryDirectory(dir=ROOT/'out',prefix='mechanic-queue-') as owned:
            parent=Path(owned)
            predecessor_id='20261221T000000Z-abcdef1234'
            predecessor=parent/predecessor_id;predecessor.mkdir()
            queue=parent/'queue';queue.mkdir()
            running=dict(state='running',supervisor={'pid':123,'created':1})
            completed=dict(state='completed',supervisor=running['supervisor'])
            statuses=[running,completed,completed]
            with patch('compatibility_audit.read',side_effect=statuses), patch('compatibility_audit.process.alive',side_effect=[True,True,False]), \
                    patch('compatibility_audit.snapshot') as snap, patch('compatibility_audit.publish'), patch('compatibility_audit.append') as events, patch('compatibility_audit.time.sleep') as sleep:
                audit.wait_for_predecessor(queue,{'AfterRunId':predecessor_id})
                self.assertEqual(sleep.call_count,2)
                self.assertEqual(snap.call_args_list[0].kwargs['stage'],'waiting-for-predecessor')
                self.assertEqual(events.call_args_list[-1].args[1],'predecessor-released')
            (queue/'cancel.json').touch()
            with patch('compatibility_audit.snapshot'),patch('compatibility_audit.publish'),patch('compatibility_audit.append'):
                with self.assertRaisesRegex(RuntimeError,'Cancelled'):
                    audit.wait_for_predecessor(queue,{'AfterRunId':predecessor_id})


    def test_queue_freezes_predecessor_identity_and_control(self):
        with tempfile.TemporaryDirectory(dir=ROOT/'out',prefix='mechanic-frozen-') as owned:
            parent=Path(owned)
            predecessor_id='20261221T000000Z-abcdef1234'
            predecessor=parent/predecessor_id
            (predecessor/'pinned/guest').mkdir(parents=True)
            guest=predecessor/'pinned/guest/pvz2_native.dll';guest.write_bytes(b'previous verified guest')
            original=parent/'guest/pvz2_native.dll';original.parent.mkdir();original.write_bytes(guest.read_bytes())
            prior=dict(config=dict(GuestDir=str(original.parent),Probe=str(parent/'probe/aotprobe.exe'),AngleDir=str(parent/'angle')),
                       inputs_frozen_utc='frozen',inputs=[dict(path=str(original),sha256=audit.digest(guest),size=guest.stat().st_size)])
            audit.atomic(predecessor/'run.json',prior)
            run=parent/'queue';(run/'pinned/control').mkdir(parents=True)
            control=run/'pinned/control/compatibility_audit.py';control.write_bytes(b'frozen control')
            catalog=ROOT/'scripts/mechanic-audit.json'
            manifest=dict(config=dict(Root=str(ROOT),Suite='mechanics',AfterRunId=predecessor_id),source={'fingerprint':'phase4'},cases=[],
                inputs=[dict(path=str(guest),sha256=None,size=guest.stat().st_size),dict(path=str(catalog),sha256=None,size=catalog.stat().st_size)])
            with patch('compatibility_audit.source',return_value=manifest['source']):
                audit.freeze_queued_mechanics(run,manifest)
            self.assertEqual(manifest['inputs'][0]['sha256'],audit.digest(guest))
            self.assertEqual(manifest['inputs'][1]['original_path'],str(catalog))
            self.assertTrue(Path(manifest['inputs'][1]['path']).is_file())
            with patch('compatibility_audit.source',return_value={'fingerprint':'phase5'}):
                audit.verify(manifest)
            control.write_bytes(b'changed control')
            with self.assertRaisesRegex(RuntimeError,'Frozen queued control changed'):
                audit.verify(manifest)


if __name__=='__main__':
    unittest.main()
