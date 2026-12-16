"""Set the lighting of meadow grass and the village lawn, including their backlit blades."""
import unreal


def tune_blades(material):
    lib = unreal.MaterialEditingLibrary
    prop = unreal.MaterialProperty
    colour = lib.get_material_property_input_node(material, prop.MP_BASE_COLOR)
    rough = lib.get_material_property_input_node(material, prop.MP_ROUGHNESS)
    spec = lib.get_material_property_input_node(material, prop.MP_SPECULAR)
    if (not isinstance(colour, unreal.MaterialExpressionCustom)
            or not isinstance(rough, unreal.MaterialExpressionCustom)
            or not isinstance(spec, unreal.MaterialExpressionConstant)):
        raise RuntimeError('Unexpected blade material graph: ' + material.get_path_name())
    if material.get_name() == 'M_GrassBlades':
        code = colour.get_editor_property('code')
        # Thin vertical blades should collect the light falling on the sward, including their backs.
        for factor in ('0.45', '0.60'):
            code = code.replace('return C * '+factor+' * lerp', 'return C * 0.73 * lerp')
        colour.set_editor_property('code', code)
        normal = lib.get_material_property_input_node(material, prop.MP_NORMAL)
        if normal is None:
            normal = lib.create_material_expression(material, unreal.MaterialExpressionConstant3Vector)
        if not isinstance(normal, unreal.MaterialExpressionConstant3Vector):
            raise RuntimeError('Unexpected grass normal input')
        normal.set_editor_property('constant', unreal.LinearColor(0., 0., 1., 1.))
        material.set_editor_property('tangent_space_normal', False)
        if not lib.connect_material_property(normal, '', prop.MP_NORMAL):
            raise RuntimeError('Cannot set grass normals')
    material.set_editor_property('two_sided', True)
    material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    rough.set_editor_property('code', 'return lerp(0.92, 0.78, saturate(Wt));')
    spec.set_editor_property('r', 0.08)
    # Two-sided foliage concentrates transmitted light in the viewing direction.
    # The full albedo here turns a field into a bright stripe when facing either light.
    transmission = lib.get_material_property_input_node(material, prop.MP_SUBSURFACE_COLOR)
    if not isinstance(transmission, unreal.MaterialExpressionMultiply):
        transmission = lib.create_material_expression(material, unreal.MaterialExpressionMultiply)
    transmission.set_editor_property('const_b', 0.055)
    if (not lib.connect_material_expressions(colour, '', transmission, 'A')
            or not lib.connect_material_property(transmission, '', prop.MP_SUBSURFACE_COLOR)):
        raise RuntimeError('Cannot connect grass transmission: ' + material.get_path_name())


if __name__ == '__main__':
    for path in ('/Game/Plants/M_GrassBlades', '/Game/Plants/Shore/M_VillageLawn'):
        mat = unreal.load_asset(path)
        if not mat:
            raise RuntimeError('Missing grass material: ' + path)
        tune_blades(mat)
        unreal.MaterialEditingLibrary.recompile_material(mat)
        if not unreal.EditorAssetLibrary.save_loaded_asset(mat):
            raise RuntimeError('Could not save ' + path)
        unreal.log('QUIET_LAKE_GRASS_LIGHT ' + path)
