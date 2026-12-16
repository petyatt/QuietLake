"""Check the saved vegetation and casting lanes without generating or saving plants.

UnrealEditor-Cmd QuietLake.uproject -run=pythonscript -script=C:/Fish/Tools/CheckLakeBanks.py -NullRHI
"""
from collections import Counter
from pathlib import Path
import runpy

import unreal as u

assert u.EditorLoadingAndSavingUtils.load_map('/Game/Maps/Lake'), 'Cannot load Lake'
# Import fresh planting helpers without calling the editor bake in __main__.
bank = runpy.run_path(str(Path(u.Paths.project_dir(), 'Tools/DressLakeBanks.py').resolve()))
height, lane, water = bank['height'], bank['lane'], bank['WATER']
biomes = u.LakeBiomeLibrary
counts, errors = Counter(), Counter()
assert len(bank['old']) == 1, 'Expected one set of shore plants'
obstacles = ('SM_Lily', 'SM_PV', 'SM_Reed', 'SM_Bulrush', 'SM_Sedge', 'SM_Boulders', 'SM_Branch')

for actor in bank['actors'].get_all_level_actors():
    label = actor.get_actor_label()
    if label not in ('LakeVegetation', 'VillageTrees', 'LakeBankFlora', 'VillageMeadow'):
        continue
    for group in actor.get_components_by_class(u.InstancedSkinnedMeshComponent):
        for tree in biomes.wind_tree_transforms(group):
            p = tree.translation
            counts[label + ' trees'] += 1
            if biomes.planting_mask(p.x, p.y).x < 0:
                errors['tree beyond forest boundary'] += 1
            if lane(p.x, p.y, 30):
                errors['tree in casting lane'] += 1
            ground = height(p.x, p.y)
            if ground < water or p.z > ground + 15:
                errors['submerged or floating tree'] += 1

    for group in actor.get_components_by_class(u.InstancedStaticMeshComponent):
        counts[label] += group.get_instance_count()
        if label == 'LakeBankFlora' and not group.get_attach_parent():
            errors['detached bank plants'] += 1
        name = group.get_editor_property('static_mesh').get_name()
        for i in range(group.get_instance_count()):
            p = group.get_instance_transform(i, world_space=True).translation
            if label == 'VillageMeadow':
                if biomes.village_plant_blocked(p.x, p.y, False):
                    errors['plant in a village exclusion area'] += 1
                continue
            ground = height(p.x, p.y)
            if name.startswith('SM_Lily'):
                counts['lilies'] += 1
                if ground > water - 15 or abs(p.z - water) > 1:
                    errors['lily out of water'] += 1
            elif p.z > ground + 6:
                errors['floating ' + name] += 1
            if name.startswith(obstacles) and lane(p.x, p.y):
                errors['casting lane obstructed by ' + name] += 1

for required in ('LakeVegetation trees', 'VillageMeadow', 'LakeBankFlora', 'lilies'):
    if not counts[required]:
        errors['missing ' + required] += 1
u.log('GREEN_AUDIT %s errors=%s' % (counts, errors))
assert not errors, str(errors)
