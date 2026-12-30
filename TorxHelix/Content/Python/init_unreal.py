"""Create actual Unreal texture, sound and material packages in this project on first Editor launch."""
from pathlib import Path
import unreal as ue
from types import SimpleNamespace

lib = ue.EditorAssetLibrary
tools = ue.AssetToolsHelpers.get_asset_tools()
matlib = ue.MaterialEditingLibrary
mp = ue.MaterialProperty
folder = '/Game/Helix'
source = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())) / 'SourceArt'

def ingest():
    lib.make_directory(folder)
    tasks = []
    for path in sorted(source.iterdir()):
        if path.suffix.lower() not in ('.png', '.wav', '.ogg'):
            continue
        ident = path.stem.replace('-', '_')
        if path.suffix.lower()=='.wav':
            ident=ident.replace('SFX_', 'Drive_')
            if ident in ('Drive_08','Drive_11','Drive_29'):
                ident=ident.replace('Drive_', 'Recorded_')
        if path.suffix.lower()=='.ogg' and ident=='SFX_32':
            ident='Race_Music'
        if ident in ('Helix_Run', 'Runners'):
            ident += '_Crew'
        if lib.does_asset_exist(folder + '/' + ident):
            continue
        task = ue.AssetImportTask()
        for field, value in dict(filename=str(path), destination_path=folder,
                                 destination_name=ident, automated=True, save=True, replace_existing=False).items():
            task.set_editor_property(field, value)
        tasks.append(task)
    if tasks:
        tools.import_asset_tasks(tasks)
    for name in ['Rack', 'Deck', 'Vault', 'Helix_Run_Crew', 'Runners_Crew'] + [prefix+str(i) for prefix in ('Suit','Face') for i in range(5)]:
        texture = lib.load_asset(folder + '/' + name)
        if not texture:
            raise RuntimeError('Missing texture ' + name)
        if texture.get_editor_property('never_stream') is False and name.startswith(('Helix_Run','Runners','Suit','Face')):
            texture.set_editor_property('never_stream', True)
            lib.save_loaded_asset(texture)
    for i in range(37):
        name='Race_Music' if i==32 else ('Recorded_%02d' if i in (8,11,29) else 'Drive_%02d') % i
        if not lib.does_asset_exist(folder + '/' + name):
            raise RuntimeError('Missing audio cue %d' % i)

        if 30<=i<=32:
            bed=lib.load_asset(folder + '/' + name)
            if not bed.get_editor_property('looping'):
                bed.set_editor_property('looping', True)
                lib.save_loaded_asset(bed)

def make_material(name, tex=None):
    asset = folder + '/' + name
    if lib.does_asset_exist(asset):
        return
    mat = tools.create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())
    mat.set_editor_property('two_sided', True)
    mat.set_editor_property('use_material_attributes', False)
    def node(kind, x, y):
        return matlib.create_material_expression(mat, getattr(ue, 'MaterialExpression' + kind), x, y)
    def scalar(value, y):
        e = node('Constant', -450, y)
        e.set_editor_property('r', value)
        return e
    def pin(a, output, b, name):
        if not matlib.connect_material_expressions(a, output, b, name):
            raise RuntimeError('Failed to connect ' + name)
    def port(a, prop):
        if not matlib.connect_material_property(a, '', prop):
            raise RuntimeError('Failed to connect material property ' + str(prop))
    if tex:
        rgb = node('TextureSample', -930, -300)
        rgb.set_editor_property('texture', lib.load_asset(folder + '/' + tex))
        if tex == 'Vault':
            mat.set_editor_property('shading_model', ue.MaterialShadingModel.MSM_UNLIT)
            port(rgb, mp.MP_EMISSIVE_COLOR)
        else:
            port(rgb, mp.MP_BASE_COLOR)
            port(scalar(.26 if tex=='Deck' else .49, 250), mp.MP_ROUGHNESS)
            port(scalar(.66 if tex=='Deck' else .0 if tex.startswith('Face') else .43, 450), mp.MP_METALLIC)
            if tex == 'Rack':
                mul = node('Multiply', -400, 50)
                mul.set_editor_property('const_b', .51)
                pin(rgb, '', mul, 'A')
                port(mul, mp.MP_EMISSIVE_COLOR)
    else:
        rgb = node('VertexColor', -920, -280)
        port(rgb, mp.MP_BASE_COLOR)
        mul = node('Multiply', -670, -70)
        pin(rgb, '', mul, 'A')
        pin(rgb, 'A', mul, 'B')
        emission = node('Multiply', -390, -70)
        emission.set_editor_property('const_b', 5.25)
        pin(mul, '', emission, 'A')
        port(emission, mp.MP_EMISSIVE_COLOR)
        port(scalar(.33, 230), mp.MP_ROUGHNESS)
        port(scalar(.48, 390), mp.MP_METALLIC)
    matlib.recompile_material(mat)
    lib.save_loaded_asset(mat, False)

def bootstrap():
    ingest()
    make_material('M_ArmorLit')
    for t in ('Deck','Rack','Vault'):
        make_material('M_RackLit' if t == 'Rack' else 'M_' + t, t)
    for i in range(5):
        make_material('M_Face%d' % i, 'Face%d' % i)
        make_material('M_Suit%d' % i, 'Suit%d' % i)
    ue.log('TorX Helix Run content ready. Press Play in Entry.')

# Asset discovery completes asynchronously. Avoid creating duplicate packages on a second startup.
def defer_init():
    state = SimpleNamespace(handle=None)
    def ready(delta):
        if ue.AssetRegistryHelpers.get_asset_registry().is_loading_assets():
            return
        ue.unregister_slate_post_tick_callback(state.handle)
        bootstrap()
    state.handle = ue.register_slate_post_tick_callback(ready)
if not getattr(ue, "is_running_commandlet", lambda: False)():
    defer_init()
