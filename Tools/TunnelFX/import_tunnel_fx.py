"""Creates the glove, water and tunnel effect assets and places the actors in FMATunnel.
Run with Unreal's PythonScript commandlet while the editor is closed. Safe to run again."""
import unreal as u
from pathlib import Path

tools = u.AssetToolsHelpers.get_asset_tools()
lib = u.EditorAssetLibrary
mel = u.MaterialEditingLibrary
MP = u.MaterialProperty
F3, F4 = u.CustomMaterialOutputType.CMOT_FLOAT3, u.CustomMaterialOutputType.CMOT_FLOAT4
ROOT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))


def node(m, cls, x, y, **props):
    n = mel.create_material_expression(m, cls, x, y)
    for k, v in props.items():
        n.set_editor_property(k, v)
    return n


def custom(m, code, out, wires, y=0):
    c = node(m, u.MaterialExpressionCustom, -480, y, output_type=out, code=code)
    inputs = []
    for name in wires:
        i = u.CustomInput(); i.set_editor_property('input_name', name); inputs.append(i)
    c.set_editor_property('inputs', inputs)
    for name, source in wires.items():
        assert mel.connect_material_expressions(source, '', c, name), name
    return c


def scalar(m, name, y, value=0.0):
    return node(m, u.MaterialExpressionScalarParameter, -800, y, parameter_name=name, default_value=value)


def finish(m):
    mel.recompile_material(m)
    assert lib.save_loaded_asset(m, False)
    u.log('TUNNELFX ' + m.get_name())


def translucent(path, code, extra):
    folder, name = path.rsplit('/', 1)
    if lib.does_asset_exist(path):
        # C++ defaults keep these assets rooted, so change the shader text and leave the graph alone.
        m = lib.load_asset(path)
        c = mel.get_inputs_for_material_expression(m, mel.get_material_property_input_node(m, MP.MP_EMISSIVE_COLOR))[0]
        if c.get_editor_property('code') != code:
            c.set_editor_property('code', code)
            finish(m)
        return
    m = tools.create_asset(name, folder, u.Material, u.MaterialFactoryNew())
    m.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property('two_sided', True)
    wires = {'UV': node(m, u.MaterialExpressionTextureCoordinate, -800, 0), 'Clock': node(m, u.MaterialExpressionTime, -800, 100)}
    wires.update(extra(m))
    c = custom(m, code, F4, wires)
    for alpha in (False, True):
        mask = node(m, u.MaterialExpressionComponentMask, -225, 200 if alpha else 0, r=not alpha, g=not alpha, b=not alpha, a=alpha)
        assert mel.connect_material_expressions(c, '', mask, '')
        assert mel.connect_material_property(mask, '', MP.MP_OPACITY if alpha else MP.MP_EMISSIVE_COLOR)
    finish(m)


translucent('/Game/Gloves/M_SoftPuff', """
float2 p=UV*2-1;
float r=length(p);
// Drifting wisps: bend the space first so no regular lobes appear.
float2 q=p*1.7+Seed*float2(3.1,-2.3);
q+=.45*float2(sin(q.y*2.3+Seed*9+Clock*.6),sin(q.x*2.1-Seed*7-Clock*.5));
q+=.22*float2(sin(q.y*5.3-Seed*5),sin(q.x*4.7+Seed*3+Clock*.4));
float n=.5+.25*sin(q.x*3.1+q.y*1.3)+.25*sin(q.y*3.7-q.x*1.9);
float body=saturate(1-r-.30*(1-n));
return float4(Color*(.8+.4*n),saturate(body*body*2.2)*Opacity);
""", lambda m: {'Seed': scalar(m, 'Seed', 200), 'Opacity': scalar(m, 'Opacity', 300),
                'Color': node(m, u.MaterialExpressionVectorParameter, -800, 400, parameter_name='Color',
                              default_value=u.LinearColor(.5, .5, .5, 1))})

translucent('/Game/FMATunnel/M_FT_Puddle', """
float2 p=UV*2-1;
float r=length(p);
float a=atan2(p.y,p.x+.0001);
float edge=r+.07*sin(2*a+.7)+.05*sin(3*a+2.1)+.02*sin(5*a);
float mask=1-smoothstep(.72,.90,edge);
float beat=frac(Clock/1.31);
float w=(r-beat*.8)*22;
float ring=exp(-w*w)*(1-beat)*(1-beat);
float beat2=frac(Clock/.97+.4);
float w2=(length(p-float2(.22,-.15))-beat2*.6)*26;
ring+=.6*exp(-w2*w2)*(1-beat2)*(1-beat2);
// Broken lantern light on the surface.
float2 q=p*4+.35*float2(sin(p.y*9+Clock*1.1),sin(p.x*8-Clock*.9));
float glint=pow(saturate(.5+.25*sin(q.x*2.3+q.y*1.1)+.25*sin(q.y*2.9-q.x*.7+Clock*.6)),7);
float3 col=float3(.010,.010,.011)+float3(.10,.12,.125)*ring+float3(.17,.10,.032)*glint;
return float4(col,mask*.80);
""", lambda m: {})

translucent('/Game/FMATunnel/M_FT_Drip', """
float Y=(1-UV.x)*6.2;
float X=(UV.y-.5)*.16;
float a=0;
for(int i=0;i<7;i++)
{
  float k=Clock/1.31+i*.1739;
  float id=floor(k)*7+i;
  float t=frac(k)*1.31;
  float fall=4.9*t*t;
  float side=(frac(sin(id*12.9898)*43758.5)-.5)*.055;
  float len=.018+.011*9.8*t;
  float d=length(float2((X-side)/.0045,(Y-fall)/len));
  a+=1-smoothstep(.45,1.1,d);
}
float thread=exp(-pow(X/.0035,2))*(.45+.55*sin(Y*11-Clock*31))*.30;
float alpha=saturate(a*.85+max(0,thread));
return float4(float3(.42,.50,.52),alpha);
""", lambda m: {})

# Glove: the ink glows with Heat, the fabric darkens and shines with Wet.
glove = lib.load_asset('/Game/Gloves/M_FlameGlove')
base = mel.get_material_property_input_node(glove, MP.MP_BASE_COLOR)
if 'Heat' not in [str(x) for x in mel.get_scalar_parameter_names(glove)]:
    stamp = base.get_editor_property('code').split('float3 fabric')[0]
    pos, nrm = list(mel.get_inputs_for_material_expression(glove, base))[:2]
    heat, wet = scalar(glove, 'Heat', 500), scalar(glove, 'Wet', 600)
    skin = custom(glove, stamp + """
float3 fabric = lerp(float3(0.88, 0.86, 0.82), float3(0.36, 0.37, 0.38), Wet);
float3 red = float3(0.63, 0.009, 0.022) * (1 - 0.4 * Wet);
return lerp(fabric, red, stamp);""", F3, {'RestPosition': pos, 'RestNormal': nrm, 'Wet': wet}, 0)
    glow = custom(glove, stamp + """
float halo = exp(-ink * 7.0) * smoothstep(0.12, 0.42, RestNormal.z);
float pulse = 0.88 + 0.12 * sin(Clock * 5.0);
float3 ember = lerp(float3(2.6, 0.16, 0.02), float3(7.0, 2.3, 0.35), Heat);
return ember * pulse * (stamp * smoothstep(0.05, 0.9, Heat) + halo * 0.10 * Heat * Heat);""", F3,
                  {'RestPosition': pos, 'RestNormal': nrm, 'Heat': heat,
                   'Clock': node(glove, u.MaterialExpressionTime, -800, 700)}, 400)
    rough = custom(glove, 'return lerp(0.82, 0.22, Wet);', u.CustomMaterialOutputType.CMOT_FLOAT1, {'Wet': wet}, 700)
    assert mel.connect_material_property(skin, '', MP.MP_BASE_COLOR)
    assert mel.connect_material_property(glow, '', MP.MP_EMISSIVE_COLOR)
    assert mel.connect_material_property(rough, '', MP.MP_ROUGHNESS)
    finish(glove)

# Lanterns: a Flicker factor on the existing colour.
for name in ('M_FT_Lantern', 'M_FT_Halo'):
    m = lib.load_asset('/Game/FMATunnel/' + name)
    if 'Flicker' not in [str(x) for x in mel.get_scalar_parameter_names(m)]:
        old = mel.get_material_property_input_node(m, MP.MP_EMISSIVE_COLOR)
        mul = node(m, u.MaterialExpressionMultiply, -100, 0)
        assert mel.connect_material_expressions(old, '', mul, 'A')
        assert mel.connect_material_expressions(scalar(m, 'Flicker', 600, 1.0), '', mul, 'B')
        assert mel.connect_material_property(mul, '', MP.MP_EMISSIVE_COLOR)
        finish(m)

# Sounds
path = '/Game/FMATunnel/ATT_TunnelDrip'
att = lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset('ATT_TunnelDrip', '/Game/FMATunnel', u.SoundAttenuation, u.SoundAttenuationFactory())
s = att.get_editor_property('attenuation')
s.set_editor_property('attenuation_shape_extents', u.Vector(60, 0, 0))
s.set_editor_property('falloff_distance', 900)
s.set_editor_property('spatialize', True)
att.set_editor_property('attenuation', s)
lib.save_loaded_asset(att, False)
for wav, name in (('tunnel_ambience_loop', 'S_TunnelAmbienceLoop'), ('tunnel_drip_loop', 'S_TunnelDripLoop')):
    t = u.AssetImportTask()
    t.filename = str(ROOT / 'SourceAudio' / 'Tunnel' / (wav + '.wav'))
    t.destination_path, t.destination_name = '/Game/FMATunnel', name
    t.automated = t.replace_existing = True
    t.save = False
    tools.import_asset_tasks([t])
    wave = lib.load_asset('/Game/FMATunnel/' + name)
    wave.set_editor_property('looping', True)
    if 'Drip' in name:
        wave.set_editor_property('attenuation_settings', att)
        wave.set_editor_property('volume', .6)
    assert lib.save_loaded_asset(wave, False)
    u.log('TUNNELFX %s %.1fs' % (name, wave.get_editor_property('duration')))

sulfur = lib.load_asset('/Game/Inventory/DA_Sulfur')
sulfur.set_editor_property('explosive', True)
assert lib.save_loaded_asset(sulfur, False)

# Actors
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
assert levels.load_level('/Game/Level/FMATunnel')
if not [a for a in actors.get_all_level_actors() if 'TunnelFX' in [str(t) for t in a.tags]]:
    def put(cls, label, x, y):
        a = actors.spawn_actor_from_class(u.load_class(None, '/Script/OculusInteractionSamples.' + cls), u.Vector(x, y, 0))
        a.set_actor_label(label)
        a.tags = ['TunnelFX']
        a.set_folder_path('TunnelFX')
    put('TunnelMood', 'Tunnel Mood', 0, 0)
    for i, (x, y) in enumerate(((620, -150), (1450, 130), (2250, -110), (3700, 140), (5100, -120))):
        put('WaterLeak', 'Water Leak %02d' % (i + 1), x, y)
    assert levels.save_current_level()
u.log('TUNNELFX actors %s' % [(a.get_actor_label(), a.get_actor_location().to_tuple()) for a in actors.get_all_level_actors() if 'TunnelFX' in [str(t) for t in a.tags]])
u.log('TUNNELFX_READY')
