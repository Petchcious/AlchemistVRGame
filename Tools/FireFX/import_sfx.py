"""Import SourceAudio/FireSFX into /Game/Gloves/FireSFX. Run with the PythonScript commandlet."""
import unreal as u
from pathlib import Path

DEST = '/Game/Gloves/FireSFX'
SRC = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / 'SourceAudio' / 'FireSFX'
tools = u.AssetToolsHelpers.get_asset_tools()
lib = u.EditorAssetLibrary


def asset(name, cls, factory):
    path = f'{DEST}/{name}'
    return lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name, DEST, cls, factory)


def attenuation(name, inner, falloff):
    a = asset(name, u.SoundAttenuation, u.SoundAttenuationFactory())
    s = a.get_editor_property('attenuation')
    s.set_editor_property('attenuation_shape_extents', u.Vector(inner, 0, 0))
    s.set_editor_property('falloff_distance', falloff)
    s.set_editor_property('distance_algorithm', u.AttenuationDistanceModel.NATURAL_SOUND)
    s.set_editor_property('spatialize', True)
    a.set_editor_property('attenuation', s)
    lib.save_loaded_asset(a, False)
    return a


def concurrency(name, count):
    c = asset(name, u.SoundConcurrency, u.SoundConcurrencyFactory())
    s = c.get_editor_property('concurrency')
    s.set_editor_property('max_count', count)
    s.set_editor_property('resolution_rule', u.MaxConcurrentResolutionRule.STOP_OLDEST)
    c.set_editor_property('concurrency', s)
    lib.save_loaded_asset(c, False)
    return c


blast = attenuation('ATT_FireBlast', 350, 5000)
near = attenuation('ATT_FireNear', 120, 1500)
few_blasts = concurrency('CON_FireBlast', 5)
few_loops = concurrency('CON_FireLoop', 5)

tasks = []
for wav in sorted(SRC.glob('*.wav')):
    t = u.AssetImportTask()
    t.filename = str(wav)
    t.destination_path = DEST
    t.destination_name = 'S_' + ''.join(p.capitalize() for p in wav.stem.split('_'))
    t.automated = t.replace_existing = True
    t.save = False
    tasks.append(t)
tools.import_asset_tasks(tasks)
for t in tasks:
    s = lib.load_asset(f'{DEST}/{t.destination_name}')
    assert s, t.destination_name
    loop = '_loop' in Path(t.filename).stem
    big = 'explosion' in t.filename.lower().rsplit('fire_', 1)[-1]
    s.set_editor_property('looping', loop)
    s.set_editor_property('attenuation_settings', blast if big else near)
    if big or loop:
        s.set_editor_property('concurrency_set', {few_blasts if big else few_loops})
    assert lib.save_loaded_asset(s, False)
    u.log('FIRESFX %s %.2fs loop=%s att=%s' % (t.destination_name, s.get_editor_property('duration'), loop, (blast if big else near).get_name()))
