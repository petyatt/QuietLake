"""Build the depth response shared by the landscape and procedural lake bed."""
import unreal

lib = unreal.MaterialEditingLibrary
LABEL = 'Lake bed attenuation'
DEPTH = """
// The water surface handles the return path. Preserve diffuse light in the basin.
float depth = max(0.0, -25.0 - P.z);
return lerp(0.12, 1.0, exp2(-depth / 38.0));
"""


def bed_light(mat, position):
    factor = next((e for e in lib.get_material_expressions(mat)
                   if isinstance(e, unreal.MaterialExpressionCustom)
                   and e.get_editor_property('description') == LABEL), None)
    if factor is None:
        factor = lib.create_material_expression(mat, unreal.MaterialExpressionCustom)
        factor.set_editor_property('description', LABEL)
        factor.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT1)
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', 'P')
        factor.set_editor_property('inputs', [pin])
    factor.set_editor_property('code', DEPTH)
    if not lib.connect_material_expressions(position, '', factor, 'P'):
        raise RuntimeError('Cannot connect lake bed position')
    return factor
