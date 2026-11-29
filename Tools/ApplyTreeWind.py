"""Add weather-driven wind to the living PV trees, preserving their material overrides.

Run with UnrealEditor-Cmd -AllowCommandletRendering -run=pythonscript
-script=Tools/ApplyTreeWind.py after
exporting the trees and applying TunePlantMaterials.py. The level needs no rebake.
"""

import unreal as u


ASSETS = u.EditorAssetLibrary
LIB = u.MaterialEditingLibrary
FOLDER = '/Game/Plants/PV/Materials'
MASTER = '/ProceduralVegetationEditor/SampleAssets/Materials/MasterMaterials/MA_Foliage_Trees'
MASTER_NAME = 'M_LakeTreeWind'
TREES = ('Pine_A', 'Pine_B', 'Spruce_A', 'Spruce_B', 'Birch_A', 'Birch_B', 'Alder_A')
WPO = u.MaterialProperty.MP_WORLD_POSITION_OFFSET
ATTRIBUTES = u.MaterialProperty.MP_MATERIAL_ATTRIBUTES
WIND_CODE = """
// The base stays fixed. Bark and leaves share the same slow gust.
float height = max(TreePosition.z - 35.0, 0.0);
float flex = min(height * height * 0.000021, 45.0);
float2 dir = float2(WindDirX, WindDirY);
float2 side = float2(-dir.y, dir.x);
float phase = dot((float2)WorldPosition.xy, float2(0.00065, 0.0008));
float surge = 0.56 + 0.29 * sin(0.85 * Seconds - phase)
                   + 0.10 * sin(1.65 * Seconds + phase * 1.7);
float crosswind = 0.10 * sin(1.15 * Seconds + phase);
return float3((dir * surge + side * crosswind) * flex * saturate(Wind), 0);
"""


def load(path):
    asset = u.load_asset(path)
    if not asset:
        raise RuntimeError('Missing asset: ' + path)
    return asset


def duplicate(source, name):
    path = FOLDER + '/' + name
    if ASSETS.does_asset_exist(path):
        return load(path)
    result = ASSETS.duplicate_asset(source.get_path_name(), path)
    if not result:
        raise RuntimeError('Could not duplicate: ' + path)
    return result


def save(asset):
    if not ASSETS.save_loaded_asset(asset):
        raise RuntimeError('Could not save: ' + asset.get_path_name())


def compile_and_save(material):
    errors = LIB.recompile_material(material)
    if errors:
        raise RuntimeError('Tree wind shader compilation failed: ' + '; '.join(errors))
    save(material)


def make_master():
    material = duplicate(load(MASTER), MASTER_NAME)
    root = LIB.get_material_property_input_node(material, ATTRIBUTES)
    if isinstance(root, u.MaterialExpressionSetMaterialAttributes) and root.get_editor_property('desc') == 'Lake tree wind output':
        bend = next(node for node in LIB.get_material_expressions(material)
                    if isinstance(node, u.MaterialExpressionCustom)
                    and node.get_editor_property('description') == 'Lake tree wind')
        if bend.get_editor_property('code') != WIND_CODE or not material.get_editor_property('has_pixel_animation'):
            bend.set_editor_property('code', WIND_CODE)
            material.set_editor_property('max_world_position_offset_displacement', 50.0)
            material.set_editor_property('has_pixel_animation', True)
            compile_and_save(material)
        return material

    def node(cls, x, y, **properties):
        result = LIB.create_material_expression(material, cls, x, y)
        for key, value in properties.items():
            result.set_editor_property(key, value)
        return result

    bend = LIB.get_material_property_input_node(material, WPO)
    if not bend:
        mpc = load('/Game/Weather/MPC_Weather')
        world = node(u.MaterialExpressionWorldPosition, -1200, 0,
                     world_position_shader_offset=u.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
        local = node(u.MaterialExpressionTransformPosition, -950, 0,
                     transform_source_type=u.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
                     transform_type=u.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_INSTANCE)
        if not LIB.connect_material_expressions(world, '', local, ''):
            raise RuntimeError('Could not transform tree positions to instance space')
        time = node(u.MaterialExpressionTime, -950, 150)
        weather = [node(u.MaterialExpressionCollectionParameter, -950, 300 + i * 130,
                        collection=mpc, parameter_name=name)
                   for i, name in enumerate(('Wind', 'WindDirX', 'WindDirY'))]
        names = ('TreePosition', 'WorldPosition', 'Seconds', 'Wind', 'WindDirX', 'WindDirY')
        inputs = []
        for name in names:
            pin = u.CustomInput()
            pin.set_editor_property('input_name', name)
            inputs.append(pin)
        bend = node(u.MaterialExpressionCustom, -620, 0, code=WIND_CODE, inputs=inputs,
                    description='Lake tree wind',
                    output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
        for name, source in zip(names, (local, world, time, *weather)):
            if not LIB.connect_material_expressions(source, '', bend, name):
                raise RuntimeError('Could not connect wind input: ' + name)
    if not root or not material.get_editor_property('use_material_attributes'):
        raise RuntimeError('Tree master must have a material attributes output')
    joined = node(u.MaterialExpressionSetMaterialAttributes, -260, 0, desc='Lake tree wind output')
    if not u.LakeLevelLibrary.add_set_attribute_inputs(joined, [WPO.value]):
        raise RuntimeError('Could not add the WPO material attribute')
    names = [str(name) for name in LIB.get_material_expression_input_names(joined)]
    output = LIB.get_material_property_input_node_output_name(material, ATTRIBUTES)
    if (len(names) != 2 or not LIB.connect_material_expressions(root, output, joined, names[0])
            or not LIB.connect_material_expressions(bend, '', joined, names[1])
            or not LIB.connect_material_property(joined, '', ATTRIBUTES)):
        raise RuntimeError('Could not connect the tree wind material attributes')
    LIB.disconnect_material_property(material, WPO)
    material.set_editor_property('used_with_instanced_static_meshes', True)
    material.set_editor_property('max_world_position_offset_displacement', 50.0)
    # Tell TSR not to retain old detail on the thin, animated foliage silhouettes.
    material.set_editor_property('has_pixel_animation', True)
    compile_and_save(material)
    return material


def apply():
    master = make_master()
    wind_materials = {}
    for tree in TREES:
        mesh = load('/Game/Plants/PV/SM_PV_' + tree)
        slots = mesh.get_editor_property('static_materials')
        changed = False
        for i, slot in enumerate(slots):
            original = slot.get_editor_property('material_interface')
            if not isinstance(original, u.MaterialInstanceConstant):
                raise RuntimeError(f'Unexpected material on {tree} slot {i}: {original}')
            if original.get_base_material() == master:
                continue
            key = original.get_path_name()
            if key not in wind_materials:
                material = duplicate(original, original.get_name() + '_LakeWind')
                if material.get_base_material() != master:
                    LIB.set_material_instance_parent(material, master)
                    LIB.update_material_instance(material)
                save(material)
                wind_materials[key] = material
            material = wind_materials[key]
            mesh.set_material(i, material)
            changed = True
        if not all(slot.get_editor_property('material_interface').get_base_material() == master
                   for slot in mesh.get_editor_property('static_materials')):
            raise RuntimeError('Tree has a slot without wind: ' + tree)
        if changed:
            save(mesh)
        u.log(f'QUIET_LAKE_TREE_WIND {tree}: {len(slots)} slots')

    levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
    if not levels.load_level('/Game/Maps/Lake'):
        raise RuntimeError('Could not open the lake to update baked material overrides')
    actors = u.get_editor_subsystem(u.EditorActorSubsystem)
    names = {'SM_PV_' + tree for tree in TREES}
    instances = 0
    overrides_changed = False
    for actor in actors.get_all_level_actors():
        for component in actor.get_components_by_class(u.InstancedStaticMeshComponent):
            mesh = component.get_editor_property('static_mesh')
            if not mesh or mesh.get_name() not in names:
                continue
            for i in range(component.get_num_materials()):
                assigned = component.get_material(i)
                default = mesh.get_material(i)
                if (assigned and default and assigned != default
                        and default.get_name() == assigned.get_name() + '_LakeWind'):
                    component.modify()
                    component.set_material(i, None)
                    overrides_changed = True
                assigned = component.get_material(i)
                if not assigned or assigned.get_base_material() != master:
                    raise RuntimeError(f'Unexpected override on {mesh.get_name()} slot {i}: {assigned}')
            instances += component.get_instance_count()
    if not instances:
        raise RuntimeError('No baked trees found on the lake map')
    if overrides_changed and not levels.save_current_level():
        raise RuntimeError('Could not save the lake material overrides')
    u.log(f'QUIET_LAKE_TREE_WIND map: {instances} instances')


apply()
