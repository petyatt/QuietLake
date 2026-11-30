# Exports every tree species from Procedural Vegetation Editor as a skeletal mesh with Dynamic Wind
# data, and creates the Dynamic Wind data asset the foliage component uses as its transform provider.
#
# Run in the full editor (async PVE results are waited on through slate tick callbacks):
#   UnrealEditor.exe C:/Fish/QuietLake.uproject -ExecCmds="py C:/Fish/Tools/ExportWindTrees.py" \
#       -unattended -nosplash -abslog=C:/Fish/Saved/Logs/WindExport.log
#
# Re-running replaces the assets in place; it takes about a minute for all seven species.
import unreal

OUT_FOLDER = '/Game/Plants/PV/Wind'
# Our own preset: same bone groups as the PVE sample tree, stronger wind response (see
# Tools/CreateLakeWindSettings.py).
WIND_PRESET = '/Game/Plants/PV/Wind/DA_LakeTreeWindSettings'

# (graph name, skeletal mesh name, dynamic wind data asset name)
SPECIES = [
    ('Birch_A', 'SK_PV_Birch_A_Wind', 'DA_Wind_Birch'),
    ('Birch_B', 'SK_PV_Birch_B_Wind', 'DA_Wind_BirchB'),
    ('Alder_A', 'SK_PV_Alder_A_Wind', 'DA_Wind_Alder'),
    ('Pine_A', 'SK_PV_Pine_A_Wind', 'DA_Wind_PineA'),
    ('Pine_B', 'SK_PV_Pine_B_Wind', 'DA_Wind_PineB'),
    ('Spruce_A', 'SK_PV_Spruce_A_Wind', 'DA_Wind_SpruceA'),
    ('Spruce_B', 'SK_PV_Spruce_B_Wind', 'DA_Wind_SpruceB'),
]

state = {'index': 0, 'stage': 'start', 'pending': None, 'ticks': 0}
sub = unreal.get_editor_subsystem(unreal.ProceduralVegetationEditorSubsystem)


def log(msg):
    unreal.log('WIND_EXPORT ' + msg)


def finish(code):
    log('DONE code=%d exported=%d' % (code, state['index']))
    unreal.unregister_slate_post_tick_callback(state['handle'])
    unreal.SystemLibrary.quit_editor()


def current():
    return SPECIES[state['index']]


def start_species():
    graph_name, mesh_name, data_name = current()
    graph_path = '/Game/Plants/PV/PV_' + graph_name
    asset = unreal.EditorAssetLibrary.load_asset(graph_path)
    if not asset:
        log('ERROR graph asset not found: ' + graph_path)
        finish(1)
        return
    graph = sub.get_graph(asset)
    if not graph:
        log('ERROR no graph inside ' + graph_path)
        finish(1)
        return
    state['graph'] = graph
    settings_list = sub.get_export_settings(graph)
    if not settings_list:
        log('ERROR no export nodes in ' + graph_path)
        finish(1)
        return
    log('[%d/%d] %s -> %s nodes=%d' % (state['index'] + 1, len(SPECIES), graph_name, mesh_name, len(settings_list)))
    state['pending'] = sub.execute_graph(graph)
    state['stage'] = 'executing'


def begin_export():
    graph_name, mesh_name, data_name = current()
    settings_list = sub.get_export_settings(state['graph'])
    node = settings_list[0]
    node_name = node.get_editor_property('node_name')
    settings = node.get_editor_property('settings')
    folder = unreal.DirectoryPath()
    folder.set_editor_property('path', OUT_FOLDER)
    wind = unreal.EditorAssetLibrary.load_asset(WIND_PRESET)
    settings.set_editor_property('content_browser_folder', folder)
    settings.set_editor_property('mesh_name', mesh_name)
    settings.set_editor_property('replace_policy', unreal.PVAssetReplacePolicy.REPLACE)
    settings.set_editor_property('export_mesh_type', unreal.PVExportMeshType.SKELETAL_MESH)
    settings.set_editor_property('create_nanite_foliage', True)
    settings.set_editor_property('wind_settings', wind)
    log('export node=%s wind=%s' % (node_name, wind))
    state['pending'] = sub.export_with_settings(state['graph'], node_name, settings, True, True)
    state['stage'] = 'exporting'


def on_export_done(res):
    graph_name, mesh_name, data_name = current()
    if res.get_editor_property('error'):
        log('ERROR export %s: %s' % (graph_name, res.get_editor_property('error')))
        finish(1)
        return
    value = res.get_editor_property('value')
    log('%s succeeded=%s warnings=%s' % (
        graph_name,
        value.get_editor_property('succeeded'),
        list(value.get_editor_property('warnings'))))
    for node in value.get_editor_property('nodes'):
        log('node=%s status=%s assets=%s' % (
            node.get_editor_property('node_name'),
            node.get_editor_property('status'),
            list(node.get_editor_property('created_assets'))))
    mesh = unreal.EditorAssetLibrary.load_asset(OUT_FOLDER + '/' + mesh_name)
    log('mesh=%s class=%s' % (mesh, mesh.get_class().get_name() if mesh else 'None'))
    if not mesh:
        log('ERROR skeletal mesh missing: ' + mesh_name)
        finish(1)
        return
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    data_path = OUT_FOLDER + '/' + data_name
    if unreal.EditorAssetLibrary.does_asset_exist(data_path):
        log('dynamic wind data exists: %s' % unreal.load_asset(data_path))
    else:
        try:
            data = tools.create_asset(data_name, OUT_FOLDER, unreal.DynamicWindData, unreal.DynamicWindDataFactory())
            log('dynamic wind data=%s' % data)
            if data:
                unreal.EditorAssetLibrary.save_loaded_asset(data, False)
        except Exception as exc:
            log('ERROR creating DynamicWindData %s: %s' % (data_name, exc))
    state['index'] += 1
    state['stage'] = 'start'
    state['pending'] = None
    if state['index'] >= len(SPECIES):
        finish(0)


def tick(delta_seconds):
    try:
        tick_inner(delta_seconds)
    except Exception as exc:
        import traceback
        log('ERROR tick exception: %s' % exc)
        log(traceback.format_exc())
        finish(1)


def tick_inner(delta_seconds):
    state['ticks'] += 1
    if state['stage'] == 'start':
        start_species()
        return
    pending = state['pending']
    if pending is None:
        return
    if not pending.get_editor_property('is_complete'):
        if state['ticks'] > 60 * 60 * 10:
            log('ERROR timeout stage=%s' % state['stage'])
            finish(1)
        return
    err = pending.get_editor_property('error')
    if state['stage'] == 'executing':
        if err:
            log('ERROR execution: ' + err)
            finish(1)
            return
        begin_export()
        return
    if state['stage'] == 'exporting':
        on_export_done(pending)


state['handle'] = unreal.register_slate_post_tick_callback(tick)
log('registered tick callback, species=%d' % len(SPECIES))
