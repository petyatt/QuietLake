"""Create the painted-log detail material for the village pilot house in Unreal Editor."""

import random
import struct
import zlib
from pathlib import Path

import unreal


FOLDER = '/Game/Village/Lakeside'
MATERIAL = 'M_House03_WoodDetail'
TEXTURE = 'T_VillageLogGrain_Height'
LIB = unreal.MaterialEditingLibrary
ASSETS = unreal.AssetToolsHelpers.get_asset_tools()


def write_grain(path):
    """Generate a periodic height tile with narrow fibres and irregular grain."""
    rng = random.Random(639)

    def field(columns, rows):
        values = [rng.uniform(-1, 1) for _ in range(columns * rows)]

        def sample(u, v):
            x, y = u * columns, v * rows
            ix, iy = int(x // 1), int(y // 1)
            fx, fy = x - ix, y - iy
            fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
            row0, row1 = iy % rows * columns, (iy + 1) % rows * columns
            col0, col1 = ix % columns, (ix + 1) % columns
            a = values[row0 + col0] * (1 - fx) + values[row0 + col1] * fx
            b = values[row1 + col0] * (1 - fx) + values[row1 + col1] * fx
            return a * (1 - fy) + b * fy

        return sample

    bend = field(5, 6)
    bands = field(8, 18)
    fibres = field(19, 54)
    splits = field(14, 32)
    pores = field(37, 151)
    size = 512
    data = bytearray()
    for y in range(size):
        data.append(0)
        for x in range(size):
            u, v = x / size, y / size
            v += 0.042 * bend(u, v)
            split = max(0, (0.28 - splits(u, v)) / 1.28) ** 3
            grain = 0.42 * bands(u, v) + 0.44 * fibres(u, v) + 0.14 * pores(u, v)
            grain = min(1, max(-1, grain - 0.32 * split + 0.028))
            data.append(round(128 + grain * 126))

    def chunk(tag, payload):
        return struct.pack('>I', len(payload)) + tag + payload + struct.pack('>I', zlib.crc32(tag + payload))

    header = struct.pack('>IIBBBBB', size, size, 8, 0, 0, 0, 0)
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header)
                     + chunk(b'IDAT', zlib.compress(data)) + chunk(b'IEND', b''))


def load_grain():
    target = FOLDER + '/Textures'
    path = Path(unreal.Paths.project_saved_dir()).resolve() / (TEXTURE + '.png')
    write_grain(path)
    task = unreal.AssetImportTask()
    for name, value in dict(filename=str(path), destination_name=TEXTURE, destination_path=target,
                            automated=True, replace_existing=True, save=False).items():
        task.set_editor_property(name, value)
    ASSETS.import_asset_tasks([task])
    texture = unreal.load_asset(target + '/' + TEXTURE)
    if not texture or (texture.blueprint_get_size_x(), texture.blueprint_get_size_y()) != (512, 512):
        raise RuntimeError('The log detail height tile did not import at 512x512')
    texture.set_editor_property('srgb', False)
    texture.set_editor_property('compression_settings', unreal.TextureCompressionSettings.TC_GRAYSCALE)
    if not unreal.EditorAssetLibrary.save_loaded_asset(texture):
        raise RuntimeError('Could not save the log detail height tile')
    return texture


def make_material(texture):
    base_property = unreal.MaterialProperty.MP_BASE_COLOR
    normal_property = unreal.MaterialProperty.MP_NORMAL
    rough_property = unreal.MaterialProperty.MP_ROUGHNESS
    original = unreal.load_asset(FOLDER + '/M_House03')
    sources = {}
    for prop in (base_property, normal_property, rough_property):
        sample = LIB.get_material_property_input_node(original, prop)
        if not isinstance(sample, unreal.MaterialExpressionTextureSample):
            raise RuntimeError(f'Expected a texture sample on {prop} in M_House03')
        sources[prop] = (sample.get_editor_property('texture'), sample.get_editor_property('sampler_type'),
                         LIB.get_material_property_input_node_output_name(original, prop))

    path = FOLDER + '/' + MATERIAL
    material = (unreal.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path)
                else ASSETS.create_asset(MATERIAL, FOLDER, unreal.Material, unreal.MaterialFactoryNew()))
    if not material:
        raise RuntimeError('Could not create the pilot house material')
    LIB.delete_all_material_expressions(material)
    material.set_editor_property('used_with_instanced_static_meshes', True)

    def node(cls, x, y, **props):
        expression = LIB.create_material_expression(material, cls, x, y)
        for name, value in props.items():
            expression.set_editor_property(name, value)
        return expression

    def wire(src, output, dest, pin):
        if not LIB.connect_material_expressions(src, output, dest, pin):
            raise RuntimeError(f'Could not connect {output} to {pin}')

    def connect(src, output, prop):
        if not LIB.connect_material_property(src, output, prop):
            raise RuntimeError(f'Could not connect {prop}')

    def custom(code, inputs, output, x, y, label):
        item = node(unreal.MaterialExpressionCustom, x, y, code=code, output_type=output, description=label)
        pins = []
        for name, _, _ in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property('input_name', name)
            pins.append(pin)
        item.set_editor_property('inputs', pins)
        for name, src, src_output in inputs:
            wire(src, src_output, item, name)
        return item

    samples = {}
    for index, (prop, (asset, sampler, output)) in enumerate(sources.items()):
        samples[prop] = (node(unreal.MaterialExpressionTextureSample, -970, index * 240,
                              texture=asset, sampler_type=sampler), output)
    base, base_out = samples[base_property]
    normal, normal_out = samples[normal_property]
    connect(*samples[rough_property], rough_property)
    world = node(unreal.MaterialExpressionWorldPosition, -990, -570)
    local = node(unreal.MaterialExpressionTransformPosition, -750, -570,
                 transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
                 transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_INSTANCE)
    wire(world, '', local, '')
    tile = node(unreal.MaterialExpressionTextureObject, -980, -355, texture=texture,
                sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
    depth = node(unreal.MaterialExpressionPixelDepth, -980, -180)
    vec3 = unreal.CustomMaterialOutputType.CMOT_FLOAT3
    grain = custom('''
        // The two wall projections keep the fibres horizontal on both sides of the house.
        float3 face = abs(normalize(cross(ddx(P), ddy(P)) + float3(0, 0, 1e-8)));
        float2 weights = pow(face.yx, 6.0);
        weights /= max(weights.x + weights.y, 1e-4);
        float h1 = Texture2DSample(Height, HeightSampler, P.xz / float2(120.0, 46.0)).r;
        float h2 = Texture2DSample(Height, HeightSampler, P.yz / float2(120.0, 46.0) + 0.37).r;
        float height = dot(float2(h1, h2) - 0.5, weights);
        // The painted boards are blue in the baked atlas. Fade through grey wear and at a distance.
        float paint = smoothstep(0.002, 0.026, Base.b - Base.r) * smoothstep(0.019, 0.060, Base.b);
        float side = 1.0 - smoothstep(0.77, 0.99, face.z);
        float fade = 1.0 - smoothstep(460.0, 975.0, Depth);
        return float3(height, paint * side * fade, 0.0);
    ''', [('P', local, ''), ('Height', tile, ''), ('Depth', depth, ''), ('Base', base, base_out)],
        vec3, -475, -445, 'Painted log grain')

    colour = custom('return saturate(Base * (1.0 + Grain.x * Grain.y * 1.35));',
                    [('Base', base, base_out), ('Grain', grain, '')], vec3, 185, -250, 'Fibre colour')
    connect(colour, '', base_property)
    vertex_normal = node(unreal.MaterialExpressionVertexNormalWS, -970, 745)
    gradient = custom('''
        float3 dx = ddx(World);
        float3 dy = ddy(World);
        float3 n = normalize(Normal);
        float3 r1 = cross(dy, n);
        float3 r2 = cross(n, dx);
        float det = dot(dx, r1);
        float3 slope = (ddx(Grain.x) * r1 + ddy(Grain.x) * r2) * sign(det) / max(abs(det), 1e-5);
        return clamp(slope * Grain.y * 0.56, -0.33, 0.33);
    ''', [('World', world, ''), ('Normal', vertex_normal, ''), ('Grain', grain, '')],
        vec3, -465, 440, 'Log surface gradient')
    tangent_gradient = node(unreal.MaterialExpressionTransform, -150, 440,
                            transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
                            transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_TANGENT)
    wire(gradient, '', tangent_gradient, '')
    bump = custom('return normalize(Baked - float3(Gradient.xy, 0.0) * saturate(Baked.z));',
                  [('Baked', normal, normal_out), ('Gradient', tangent_gradient, '')],
                  vec3, 190, 330, 'Combine baked normal and grain')
    connect(bump, '', normal_property)

    if '-nullrhi' not in unreal.SystemLibrary.get_command_line().lower():
        LIB.recompile_material(material)
    if not unreal.EditorAssetLibrary.save_loaded_asset(material):
        raise RuntimeError('Could not save the pilot house material')
    unreal.log(f'QUIET_LAKE_VILLAGE_WOOD_DETAIL_READY {material.get_path_name()}')


make_material(load_grain())
