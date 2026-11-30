# Creates the lake's tree wind settings asset: the PVE sample tree preset copied with a stronger
# wind response, so Dynamic Wind bends the trees at the wind speeds the lake actually uses.
#
# Run with the editor commandlet:
#   UnrealEditor-Cmd.exe C:/Fish/QuietLake.uproject -run=pythonscript \
#       -script=C:/Fish/Tools/CreateLakeWindSettings.py -unattended -nopause -nosplash
#
# Re-running replaces the asset. ExportWindTrees.py embeds it into every skeletal tree.
import unreal

SOURCE = '/ProceduralVegetationEditor/SampleAssets/WindSettings/DefaultTreeWindSettings'
FOLDER = '/Game/Plants/PV/Wind'
NAME = 'DA_LakeTreeWindSettings'
PATH = FOLDER + '/' + NAME

TRUNK_RESPONSE = 6.0
BRANCH_RESPONSE = 3.0
BRANCH_STIFFNESS = 1.15

FIELDS = [
    'bUseDualInfluence', 'Influence', 'MinInfluence', 'MaxInfluence', 'ShiftTop', 'bIsTrunkGroup',
    'bOverrideBaseFrequencyScale', 'BaseFrequencyScale',
    'bOverrideTipFrequencyScale', 'TipFrequencyScale',
    'bOverrideModalFrequencyScale', 'ModalFrequencyScale',
    'bOverrideFlutterFrequencyScale', 'FlutterFrequencyScale',
    'bOverrideTipFalloffPower', 'TipFalloffPower',
    'bOverrideBaseSettlingTimeScale', 'BaseSettlingTimeScale',
    'bOverrideTipSettlingTimeScale', 'TipSettlingTimeScale',
    'bOverrideBaseMaxBendAngle', 'BaseMaxBendAngle',
    'bOverrideTipMaxBendAngle', 'TipMaxBendAngle',
    'bOverrideLengthFrequencyVariation', 'LengthFrequencyVariation',
    'bOverrideStiffnessCompensationScale', 'StiffnessCompensationScale',
    'WindResponseScale',
]


def copy_group(src):
    dst = unreal.DynamicWindSimulationGroupData()
    for field in FIELDS:
        try:
            dst.set_editor_property(field, src.get_editor_property(field))
        except Exception as exc:
            unreal.log('WIND_SETTINGS skip %s: %s' % (field, exc))
    return dst


source = unreal.load_asset(SOURCE)
if not source:
    raise RuntimeError('source preset not found: ' + SOURCE)
source_groups = source.get_editor_property('SimulationGroupData')

groups = []
for src in source_groups:
    group = copy_group(src)
    if group.get_editor_property('bIsTrunkGroup'):
        group.set_editor_property('WindResponseScale', TRUNK_RESPONSE)
    else:
        group.set_editor_property('WindResponseScale', BRANCH_RESPONSE)
        group.set_editor_property('bOverrideStiffnessCompensationScale', True)
        group.set_editor_property('StiffnessCompensationScale', BRANCH_STIFFNESS)
    groups.append(group)

if unreal.EditorAssetLibrary.does_asset_exist(PATH):
    unreal.EditorAssetLibrary.delete_asset(PATH)

factory = unreal.DataAssetFactory()
factory.set_editor_property('DataAssetClass', unreal.PVWindSettings)
asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, FOLDER, unreal.PVWindSettings, factory)
asset.set_editor_property('SimulationGroupData', groups)
if not unreal.EditorAssetLibrary.save_loaded_asset(asset):
    raise RuntimeError('failed to save ' + PATH)

check = unreal.load_asset(PATH)
for i, group in enumerate(check.get_editor_property('SimulationGroupData')):
    unreal.log('WIND_SETTINGS [%d] trunk=%s response=%.2f stiffness=%.2f override=%s' % (
        i, group.get_editor_property('bIsTrunkGroup'),
        group.get_editor_property('WindResponseScale'),
        group.get_editor_property('StiffnessCompensationScale'),
        group.get_editor_property('bOverrideStiffnessCompensationScale')))
unreal.log('WIND_SETTINGS saved %s' % PATH)
unreal.SystemLibrary.quit_editor()
