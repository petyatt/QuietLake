"""Bake /Game/Biomes/PCG_VillageTrees on the lake level with the full editor's -ExecCmds="py <this file>"."""
import time
import traceback

import unreal

MAP = '/Game/Maps/Lake'
GRAPH = '/Game/Biomes/PCG_VillageTrees'
LABEL = 'VillageTrees'
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def bake():
    world = unreal.EditorLoadingAndSavingUtils.load_map(MAP)
    graph = unreal.load_asset(GRAPH)
    if not world or not graph:
        raise RuntimeError('Could not load the lake and its village tree graph')
    expected = sum(len(settings.get_editor_property('points_to_create'))
                   for node in graph.get_editor_property('nodes')
                   for settings in [node.get_settings()]
                   if isinstance(settings, unreal.PCGCreatePointsSettings))
    if expected == 0:
        raise RuntimeError('No planting sites in ' + GRAPH)
    previous = [actor for actor in actors.get_all_level_actors() if actor.get_actor_label() == LABEL]
    volume = actors.spawn_actor_from_class(unreal.PCGVolume, unreal.Vector(4000, 14300, 900))
    volume.set_actor_scale3d(unreal.Vector(160, 115, 30))
    component = volume.get_component_by_class(unreal.PCGComponent)
    component.set_editor_property('generation_trigger', unreal.PCGComponentGenerationTrigger.GENERATE_ON_DEMAND)
    component.set_editor_property('regenerate_in_editor', False)
    component.set_graph(graph)
    unreal.LakeBiomeLibrary.generate_pcg_component(component, True)
    deadline = time.monotonic() + 480
    while not component.get_editor_property('generated'):
        if time.monotonic() > deadline:
            raise RuntimeError('PCG generation timed out')
        yield

    sources = volume.get_components_by_class(unreal.InstancedStaticMeshComponent)
    count = sum(group.get_instance_count() for group in sources)
    if count != expected:
        raise RuntimeError(f'PCG generated {count} trees for {expected} sites')
    for group in sources:
        mesh = group.get_editor_property('static_mesh')
        for i in range(group.get_instance_count()):
            transform = group.get_instance_transform(i, world_space=True)
            p = transform.translation
            if unreal.LakeBiomeLibrary.village_plant_blocked(p.x, p.y, False):
                raise RuntimeError(f'Tree on a path, building or bed at {p}')
            unreal.log(f'VILLAGE_TREE {mesh.get_name()} {p.x:.0f} {p.y:.0f} {p.z:.0f} {transform.scale3d.x:.3f}')

    baked = unreal.LakeBiomeLibrary.bake_instances(volume, LABEL)
    if not baked:
        raise RuntimeError('Could not bake the village trees')
    baked_count = sum(group.get_instance_count()
                      for cls in (unreal.InstancedStaticMeshComponent, unreal.InstancedSkinnedMeshComponent)
                      for group in baked.get_components_by_class(cls))
    if baked_count != expected:
        raise RuntimeError('Incomplete village tree bake')
    for actor in [volume, *previous]:
        if not actors.destroy_actor(actor):
            raise RuntimeError('Could not remove ' + actor.get_name())
    baked.set_actor_label(LABEL)
    if not unreal.EditorLoadingAndSavingUtils.save_map(world, MAP):
        raise RuntimeError('Could not save ' + MAP)
    unreal.log(f'VILLAGE_TREES saved {expected} trees')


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
        unreal.log_error('VILLAGE_TREES failed\n' + traceback.format_exc())
    unreal.unregister_slate_post_tick_callback(handle)
    unreal.SystemLibrary.quit_editor()


handle = unreal.register_slate_post_tick_callback(tick)
