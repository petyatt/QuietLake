"""Build the shared lake-bed light multiplier in a terrain material."""
import unreal

lib = unreal.MaterialEditingLibrary
LABEL = 'Refracted lake sunlight'

# Distances are in cm. A narrow band around a fold in the projected wave field
# approximates the finite-width line where neighbouring refracted rays converge.
FOCUS = """
float depth = -25.0 - P.z;
// The surface shader handles the return path. Account for light lost on the
// way down to the silt, retaining diffuse light even in the deep basin.
float bedLight = lerp(0.12, 1.0, exp2(-max(depth, 0.0) / 38.0));
float strength = saturate(Sun) * smoothstep(0.02, 0.24, ToSun.z)
               * smoothstep(2.0, 22.0, depth) * (1.0 - smoothstep(90.0, 275.0, depth));
float3 ray = refract(-ToSun, float3(0, 0, 1), 1.0 / 1.333);
float2 surfaceXY = P.xy - ray.xy * depth / max(0.1, -ray.z);
float footprint = max(length(ddx(surfaceXY)), length(ddy(surfaceXY)));
if (strength <= 0.0 || footprint >= 10.0) return bedLight;

// Four crossing surface waves with different wavelengths. Long undulations bend
// the short crests; changing wind shifts their amplitude continuously.
float2 q = surfaceXY + 8.0 * sin(surfaceXY.yx * float2(0.026, 0.017) + Time * float2(0.38, -0.29));
float4 dx = float4(0.96, -0.35, 0.60, 0.12);
float4 dy = float4(0.28,  0.94, 0.80,-0.99);
float4 phase = (q.x * dx + q.y * dy) * float4(0.112, 0.085, 0.177, 0.213)
             - Time * float4(1.4, 1.05, 1.82, 2.24);
float4 bend = cos(phase) * float4(0.88, 0.75, 0.49, 0.30)
            * lerp(0.90, 1.22, saturate(Wind)) * lerp(0.64, 1.32, smoothstep(8.0, 105.0, depth));
float crossSlope = dot(bend, dx * dy);
float area = (1.0 - dot(bend, dx * dx)) * (1.0 - dot(bend, dy * dy)) - crossSlope * crossSlope;
float width = 0.18 + 0.065 * footprint;
float ribbon = exp2(-area * area / (width * width));
float filtered = (1.0 - smoothstep(1.5, 10.0, footprint)) * 0.18 / width;
return bedLight * (1.0 + strength * filtered * (1.85 * ribbon - 0.16));
"""


def bed_light(mat, position):
    for expr in lib.get_material_expressions(mat):
        if isinstance(expr, unreal.MaterialExpressionCustom) and expr.get_editor_property('description') == LABEL:
            expr.set_editor_property('code', FOCUS)
            if not lib.connect_material_expressions(position, '', expr, 'P'):
                raise RuntimeError('Cannot reconnect lake caustics to world position')
            return expr

    def node(cls, **props):
        expr = lib.create_material_expression(mat, cls)
        for key, value in props.items():
            expr.set_editor_property(key, value)
        return expr

    weather = unreal.load_asset('/Game/Weather/MPC_Weather')
    inputs = {
        'P': position,
        'Time': node(unreal.MaterialExpressionTime),
        'Sun': node(unreal.MaterialExpressionCollectionParameter, collection=weather, parameter_name='Sunshine'),
        'Wind': node(unreal.MaterialExpressionCollectionParameter, collection=weather, parameter_name='Wind'),
        'ToSun': node(unreal.MaterialExpressionSkyAtmosphereLightDirection),
    }
    factor = node(unreal.MaterialExpressionCustom, description=LABEL, code=FOCUS,
                  output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', name)
        pins.append(pin)
    factor.set_editor_property('inputs', pins)
    for name, expr in inputs.items():
        if not lib.connect_material_expressions(expr, '', factor, name):
            raise RuntimeError('Cannot connect lake caustic input ' + name)
    return factor
