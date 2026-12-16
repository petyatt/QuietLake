"""Bake grass and flowers after editing the village layout or PCG_VillageMeadow.

Run a dedicated editor process on /Engine/Maps/Entry with
-ExecCmds="py C:/Fish/Tools/BuildVillageMeadow.py" -RenderOffscreen -unattended.
This script loads and saves Lake, then quits the editor. Check for MEADOW_READY.
The first run creates the graph. Later runs keep the saved graph, including the
VergeDensity, FieldDensity and FlowerDensity settings. Only the tagged
VillageMeadow actor is replaced. To inspect the result run Lake with
-game -VillagePreview -MeadowPreview and check MEADOW_CHECK and Saved/Meadow*.png.

The six source meshes can be rebuilt with Blender using
--background --python Tools/GenerateShorePlants.py -- --village-meadow
and imported via -run=pythonscript -script=Tools/ImportShorePlants.py -VillageMeadowOnly.
"""
import collections
import time
import traceback
import unreal as u

MAP = '/Game/Maps/Lake'
GRAPH = '/Game/Biomes/PCG_VillageMeadow'
TAG = 'QuietLake_VillageMeadow'
EA = u.EditorAssetLibrary
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
BL = u.LakeBiomeLibrary
# Output pin, cull distance in cm, weighted species.
LAYERS = [
    ('Mown', 3300, [('Grass_Low', 3), ('Lawn_B', 1)]),
    ('Field', 5400, [('VillageFescue', 6), ('Grass_A', 3), ('Grass_Low', 1)]),
    ('Verge', 5800, [('Grass_A', 3), ('VillageFescue', 5), ('Sedge_B', 1)]),
    ('Tall', 6800, [('VillageTimothy', 5), ('Grass_B', 3)]),
    ('Daisy', 5500, [('VillageDaisy', 1)]),
    ('Cornflower', 5100, [('VillageCornflower', 1)]),
    ('Buttercup', 4500, [('VillageButtercup', 1)]),
    ('Clover', 3900, [('VillageClover', 1)]),
]


def author():
    if EA.does_asset_exist(GRAPH):
        return u.load_asset(GRAPH)
    graph = u.AssetToolsHelpers.get_asset_tools().create_asset('PCG_VillageMeadow', '/Game/Biomes',
                                                              u.PCGGraph, u.PCGGraphFactory())
    if not graph:
        raise RuntimeError('Cannot create meadow graph')
    graph.get_input_node().set_node_position(-380, -300)
    graph.get_output_node().set_node_position(1150, -300)
    sites, settings = graph.add_node_of_type(u.LakeMeadowSettings)
    sites.set_node_position(-280, 360)
    for i, (label, distance, choices) in enumerate(LAYERS):
        spawn, cfg = graph.add_node_of_type(u.PCGStaticMeshSpawnerSettings)
        spawn.set_node_position(420, i*190)
        spawn.set_editor_property('node_title', label + ' plants')
        selector = cfg.get_editor_property('mesh_selector_parameters')
        entries = []
        for mesh, weight in choices:
            path = '/Game/Plants/Shore/SM_' + mesh
            if not EA.does_asset_exist(path):
                raise RuntimeError('Missing ' + path)
            entries.append('(Descriptor=(StaticMesh="%s.SM_%s",BodyInstance=(CollisionProfileName="NoCollision"),'
                           'InstanceEndCullDistance=%d,bCastShadow=False,bAffectDistanceFieldLighting=False,'
                           'bAffectDynamicIndirectLighting=False),Weight=%d)' % (path, mesh, distance, weight))
        if not BL.set_property_text(selector, 'MeshEntries', '(' + ','.join(entries) + ')'):
            raise RuntimeError('Invalid foliage descriptor for ' + label)
        if not graph.add_edge(sites, label, spawn, 'In'):
            raise RuntimeError('Cannot connect ' + label)
    if not EA.save_loaded_asset(graph, False):
        raise RuntimeError('Could not save ' + GRAPH)
    return graph


def bake():
    world = u.EditorLoadingAndSavingUtils.load_map(MAP)
    graph = author()
    if not world or not graph:
        raise RuntimeError('Missing map or graph')
    previous = [a for a in actors.get_all_level_actors() if a.actor_has_tag(TAG)]
    volume = actors.spawn_actor_from_class(u.PCGVolume, u.Vector(-3000, 13000, 850))
    volume.set_actor_scale3d(u.Vector(245, 150, 40))
    pcg = volume.get_component_by_class(u.PCGComponent)
    pcg.set_editor_property('generation_trigger', u.PCGComponentGenerationTrigger.GENERATE_ON_DEMAND)
    pcg.set_editor_property('regenerate_in_editor', False)
    pcg.set_graph(graph)
    BL.generate_pcg_component(pcg, True)
    deadline = time.monotonic() + 180
    while not pcg.get_editor_property('generated'):
        if time.monotonic() > deadline:
            raise RuntimeError('PCG generation timed out')
        yield

    groups = volume.get_components_by_class(u.InstancedStaticMeshComponent)
    expected = sum(group.get_instance_count() for group in groups)
    if not expected:
        raise RuntimeError('No generated plants')
    planted = BL.bake_instances(volume, 'VillageMeadow')
    if not planted:
        raise RuntimeError('Bake failed')
    planted.set_editor_property('tags', [TAG])
    counts = collections.Counter()
    blocked = 0
    for group in planted.get_components_by_class(u.HierarchicalInstancedStaticMeshComponent):
        mesh = group.get_editor_property('static_mesh').get_name()
        count = group.get_instance_count()
        counts[mesh] += count
        group.set_collision_profile_name('NoCollision')
        group.set_cast_shadow(False)
        group.set_editor_property('affect_distance_field_lighting', False)
        group.set_editor_property('affect_dynamic_indirect_lighting', False)
        end = group.get_editor_property('instance_end_cull_distance')
        if end < 1000:
            end = 5000
        group.set_cull_distances(int(end*.78), end)
        u.log('MEADOW_BAKE %s %d cull %d' % (mesh, count, end))
        for i in range(count):
            p = group.get_instance_transform(i, world_space=True).translation
            if BL.village_plant_blocked(p.x, p.y, False):
                blocked += 1
            if i < 12 and mesh.startswith('SM_Village'):
                u.log('MEADOW_SITE %s %.0f %.0f %.0f' % (mesh, p.x, p.y, p.z))
    if blocked or sum(counts.values()) != expected:
        raise RuntimeError('Invalid bake: %d blocked, %d of %d plants' % (blocked, sum(counts.values()), expected))
    for old in [volume, *previous]:
        if not actors.destroy_actor(old):
            raise RuntimeError('Cannot replace ' + old.get_name())
    planted.set_actor_label('VillageMeadow')
    if not u.EditorLoadingAndSavingUtils.save_map(world, MAP):
        raise RuntimeError('Cannot save ' + MAP)
    u.log('MEADOW_READY %d plants, %d species meshes, %d blocked' % (expected, len(counts), blocked))


job = bake()


def tick(delta):
    if job.gi_running:
        return
    try:
        next(job)
        return
    except StopIteration:
        pass
    except Exception:
        u.log_error('MEADOW_FAILED ' + traceback.format_exc())
    u.unregister_slate_post_tick_callback(handle)
    u.SystemLibrary.quit_editor()


handle = u.register_slate_post_tick_callback(tick)
