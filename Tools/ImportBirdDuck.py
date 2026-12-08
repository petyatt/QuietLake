"""Imports the prepared duck into Unreal: skeletal mesh with the two paddling clips, the colour,
normal and ORM textures, the adult and duckling materials, and assigns the adult material.

    UnrealEditor.exe C:/Fish/QuietLake.uproject -ExecutePythonScript=C:/Fish/Tools/ImportBirdDuck.py

Run it in the full editor, not in a commandlet, and **without** -NullRHI: the material has to compile.
The skeleton keeps the Tripo bone names; the wing bones added in Blender (Duck_Wing_L/R) travel with it.
"""
import os

import unreal

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..")) if "__file__" in dir() else "C:/Fish"
if not os.path.isdir(os.path.join(ROOT, "Content")):
    ROOT = "C:/Fish"
FBX = os.path.join(ROOT, "Tools", "GeneratedBirds", "SKM_Duck.fbx")
TEX_DIR = os.path.join(ROOT, "Tools", "GeneratedBirds")
DIR = "/Game/Birds"
TEX = DIR + "/Textures"
EAL = unreal.EditorAssetLibrary
EAT = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary


def log(msg):
    print("QUIET_LAKE_BIRD_DUCK_IMPORT", msg)


def wipe():
    """Delete what a previous run left, in dependency order: animations keep a reference to the
    skeleton, so they have to go before the mesh and the skeleton, or the delete fails. A half-made
    asset whose skeleton is already gone cannot even be loaded: tidy it up by its file."""
    paths = list(EAL.list_assets(DIR, recursive=True))
    order = [unreal.AnimSequence, unreal.SkeletalMesh, unreal.Skeleton]

    def rank(path):
        try:
            asset = EAL.load_asset(path)
        except Exception:  # noqa: BLE001
            return -1  # broken link: get rid of it before anything else
        for index, kind in enumerate(order):
            if isinstance(asset, kind):
                return index
        return len(order)

    for path in sorted(paths, key=rank):
        try:
            EAL.delete_asset(path)
        except Exception as exc:  # noqa: BLE001
            log("could not delete %s: %s" % (path, exc))
            file_path = os.path.join(ROOT, path.replace("/Game/", "Content/") + ".uasset")
            if os.path.isfile(file_path):
                os.remove(file_path)
                log("removed the file instead: %s" % file_path)


def import_texture(filename, name, normal=False, srgb=False, masks=False):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", filename)
    task.set_editor_property("destination_path", TEX)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    EAT.import_asset_tasks([task])
    texture = EAL.load_asset(TEX + "/" + name)
    if texture is None:
        raise RuntimeError("texture %s did not import" % name)
    texture.set_editor_property("srgb", srgb)
    if normal:
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
    elif masks:
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    texture.set_editor_property("never_stream", False)
    texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    EAL.save_loaded_asset(texture)
    log("texture %s %dx%d" % (name, texture.blueprint_get_size_x(), texture.blueprint_get_size_y()))
    return texture


def make_material(name, color, normal, orm, rough_tint):
    material = EAT.create_asset(name, DIR, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("two_sided", False)
    # The ducks are skeletal meshes: without this usage flag the engine falls back to the default
    # material in game ("missing usage flag SkeletalMesh") and the duck shows up untextured.
    if not try_set(material, "used_with_skeletal_mesh", True):
        log("could not set the skeletal mesh usage flag")
    # base colour
    base = MEL.create_material_expression(material, unreal.MaterialExpressionTextureSample, -400, 0)
    try_set(base, "texture", color)
    try_set(base, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
    MEL.connect_material_property(base, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    # normal, softened a little
    nrm = MEL.create_material_expression(material, unreal.MaterialExpressionTextureSample, -400, 250)
    try_set(nrm, "texture", normal)
    try_set(nrm, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    normal_scale = MEL.create_material_expression(material, unreal.MaterialExpressionConstant, -650, 400)
    normal_scale.set_editor_property("r", 0.7)
    flatten = MEL.create_material_expression(material, unreal.MaterialExpressionMultiply, -450, 400)
    MEL.connect_material_expressions(nrm, "RGB", flatten, "A")
    MEL.connect_material_expressions(normal_scale, "", flatten, "B")
    MEL.connect_material_property(flatten, "", unreal.MaterialProperty.MP_NORMAL)
    # roughness from the green channel of the ORM map
    orm_sample = MEL.create_material_expression(material, unreal.MaterialExpressionTextureSample, -400, 600)
    try_set(orm_sample, "texture", orm)
    # The ORM map is imported with mask compression, so the sample has to be a mask sample.
    try_set(orm_sample, "sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    mask = MEL.create_material_expression(material, unreal.MaterialExpressionComponentMask, -200, 600)
    mask.set_editor_property("r", False)
    mask.set_editor_property("g", True)
    mask.set_editor_property("b", False)
    mask.set_editor_property("a", False)
    MEL.connect_material_expressions(orm_sample, "RGB", mask, "")
    rough_scale = MEL.create_material_expression(material, unreal.MaterialExpressionConstant, -450, 750)
    rough_scale.set_editor_property("r", rough_tint[0])
    rough_add = MEL.create_material_expression(material, unreal.MaterialExpressionConstant, -450, 850)
    rough_add.set_editor_property("r", rough_tint[1])
    rough = MEL.create_material_expression(material, unreal.MaterialExpressionMultiply, -250, 800)
    MEL.connect_material_expressions(mask, "", rough, "A")
    MEL.connect_material_expressions(rough_scale, "", rough, "B")
    rough_sum = MEL.create_material_expression(material, unreal.MaterialExpressionAdd, -100, 800)
    MEL.connect_material_expressions(rough, "", rough_sum, "A")
    MEL.connect_material_expressions(rough_add, "", rough_sum, "B")
    MEL.connect_material_property(rough_sum, "", unreal.MaterialProperty.MP_ROUGHNESS)
    # a soft sheen on plumage
    spec = MEL.create_material_expression(material, unreal.MaterialExpressionConstant, -200, 950)
    spec.set_editor_property("r", 0.30)
    MEL.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    MEL.recompile_material(material)
    EAL.save_loaded_asset(material)
    log("material %s" % material.get_path_name())
    return material


def try_set(obj, prop, value):
    """Import option names move between engine versions: set what this build knows."""
    try:
        obj.set_editor_property(prop, value)
        return True
    except Exception as exc:  # noqa: BLE001
        log("option %s skipped: %s" % (prop, exc))
        return False


def import_duck():
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", FBX)
    task.set_editor_property("destination_path", DIR)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", True)
    options = unreal.FbxImportUI()
    try_set(options, "import_mesh", True)
    try_set(options, "import_as_skeletal", True)
    try_set(options, "import_animations", True)
    try_set(options, "import_materials", False)
    try_set(options, "import_textures", False)
    try_set(options, "mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    data = options.get_editor_property("skeletal_mesh_import_data")
    try_set(data, "import_morph_targets", False)
    try_set(data, "create_physics_asset", False)
    task.set_editor_property("options", options)
    EAT.import_asset_tasks([task])
    for path in EAL.list_assets(DIR, recursive=False):
        log("imported %s" % path)


def rename_imported():
    """The fbx is called SKM_Duck, so the mesh comes in as SKM_Duck and its skeleton as
    SKM_Duck_Skeleton already; the clips are named after the file and actions, and are renamed here."""
    assets = [EAL.load_asset(path) for path in EAL.list_assets(DIR, recursive=False)]
    assets = [asset for asset in assets if asset is not None]
    for anim in [asset for asset in assets if isinstance(asset, unreal.AnimSequence)]:
        low = anim.get_name().lower()
        target = "AS_Duck_Flee" if "flee" in low else "AS_Duck_Swim"
        if anim.get_name() != target:
            EAL.rename_asset(anim.get_path_name(), DIR + "/" + target)
            log("animation %s -> %s" % (anim.get_name(), target))
    mesh = EAL.load_asset(DIR + "/SKM_Duck")
    if mesh is None:
        raise RuntimeError("no SKM_Duck imported into %s" % DIR)
    return mesh


def main():
    wipe()
    import_duck()
    color = import_texture(os.path.join(TEX_DIR, "T_Duck_Color.png"), "T_Duck_Color", normal=False, srgb=True)
    normal = import_texture(os.path.join(TEX_DIR, "T_Duck_Normal.png"), "T_Duck_Normal", normal=True, srgb=False)
    orm = import_texture(os.path.join(TEX_DIR, "T_Duck_ORM.png"), "T_Duck_ORM", normal=False, srgb=False, masks=True)
    chick = import_texture(os.path.join(TEX_DIR, "T_Duck_Duckling.png"), "T_Duck_Duckling", normal=False, srgb=True)

    make_material("M_Bird_Duck", color, normal, orm, (0.55, 0.12))
    make_material("M_Bird_Duckling", chick, normal, orm, (0.35, 0.45))

    mesh = rename_imported()
    material = EAL.load_asset(DIR + "/M_Bird_Duck")
    slots = mesh.get_editor_property("materials")
    for slot in slots:
        slot.set_editor_property("material_interface", material)
    mesh.set_editor_property("materials", slots)
    EAL.save_loaded_asset(mesh)
    log("mesh material %s slots=%d" % (material.get_path_name(), len(slots)))

    for path in EAL.list_assets(DIR, recursive=False):
        asset = EAL.load_asset(path)
        if isinstance(asset, unreal.AnimSequence):
            log("animation %s length=%.2f" % (asset.get_name(), asset.get_editor_property("sequence_length")))
    log("DONE")


main()
