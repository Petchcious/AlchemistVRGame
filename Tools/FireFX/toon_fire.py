"""Shared by import_ground_fire.py and import_big_blast.py: shader code for drawn, billowing fire,
and the function that writes a material."""
import unreal as u

lib, mel, MP = u.EditorAssetLibrary, u.MaterialEditingLibrary, u.MaterialProperty

TOON = """
// Fire painted the way the film does it: a few big masses with round scalloped edges, no lines
// inside, and light that bleeds softly over every edge. Fields are distances, positive inside.
struct FToon
{
  float Ice, Boil;
  float Hash(float2 p) { return frac(sin(dot(p,float2(41.31,289.17)))*4373.5); }
  float4 Rand(float i, float s) { return frac(sin(float4(i*12.99+s*78.23,i*39.35+s*11.14,i*73.16+s*52.24,i*26.65+s*93.99)+1.7)*4375.85); }
  float Value(float2 p)
  {
    float2 i=floor(p), f=frac(p);
    f=f*f*(3-2*f);
    return lerp(lerp(Hash(i),Hash(i+float2(1,0)),f.x),lerp(Hash(i+float2(0,1)),Hash(i+1),f.x),f.y);
  }
  // Smooth on purpose. 0 smoke, .2 deep red, .4 red orange, .6 orange, .8 yellow, 1 cream.
  float3 Ramp(float h)
  {
    float3 c=lerp(lerp(float3(.035,.012,.010),float3(.010,.016,.040),Ice),lerp(float3(.30,.022,.008),float3(.008,.045,.34),Ice),smoothstep(0,.2,h));
    c=lerp(c,lerp(float3(1.9,.17,.008),float3(.02,.26,2.0),Ice),smoothstep(.2,.4,h));
    c=lerp(c,lerp(float3(3.0,.72,.020),float3(.06,.90,3.0),Ice),smoothstep(.4,.6,h));
    c=lerp(c,lerp(float3(3.9,2.35,.10),float3(.40,2.3,3.9),Ice),smoothstep(.6,.8,h));
    return lerp(c,lerp(float3(5.4,4.9,2.9),float3(3.2,4.8,5.6),Ice),smoothstep(.8,1,h));
  }
  // A ball with round lobes and sharp valleys. d.x is the union. d.z and d.w are the two nearest
  // balls without lobes, so z-w is small in the crease between them.
  void Ball(float2 p, float2 c, float r, float s, inout float4 d)
  {
    if(r<.03) return;
    float2 q=p-c;
    float m=length(q), n=r-m;
    d.zw=n>d.z?float2(n,d.z):float2(d.z,max(d.w,n));
    // Most balls lie behind another one here. Skip their outline.
    [branch] if(n+.12*r<=d.x) return;
    float a=atan2(q.y,q.x);
    // Uneven lobes: some wide, some narrow, some nearly gone.
    float lobes=3+floor(s*3);
    a+=.55*sin(a+s*31)+.30*sin(a*2-s*17);
    // Lobes shape the rim only. Reaching the centre they would paint a fan.
    float z=r*(.90+smoothstep(.35,.85,m/r)*((.06+.09*(.5+.5*sin(a+s*47)))*abs(sin(a*lobes*.5+s*20+Boil*.25))+.035*abs(sin(a*(lobes+5)*.5-s*9-Boil*.4))))-m;
    d.x=max(d.x,z);
  }
  // One ball of drawn smoke, painted over the ones before: light on top, one dark crescent below.
  void Curl(float2 p, float2 c, float r, float s, float lean, inout float2 o)
  {
    if(r<.02) return;
    float2 q=p-c;
    float a=atan2(q.y,q.x)+.5*sin(s*31), m=length(q)/r;
    float z=.93+.11*abs(sin(a*(3+floor(s*3))*.5+s*20))-m;
    float body=smoothstep(0,.05,z);
    float under=smoothstep(-.03,.03,length(q/r-float2(lean*.30,.34))-.84);
    o=lerp(o,float2(under,1),body);
  }
  // Light over an edge: 1 inside, falling off over w outside.
  float Bleed(float d, float w) { return exp(-max(0,-d)/w); }
} F;
F.Ice=Ice; F.Boil=0;
"""


def make(name, code, scalars, extra, on_top, fade=0.):
    path = '/Game/Gloves/' + name
    if lib.does_asset_exist(path):
        m = lib.load_asset(path)
        c = mel.get_inputs_for_material_expression(m, mel.get_material_property_input_node(m, MP.MP_EMISSIVE_COLOR))[0]
        have = [str(n) for n in mel.get_scalar_parameter_names(m)]
        inputs = list(c.get_editor_property('inputs'))
        added = {}
        for key, value in scalars:
            if key not in have:
                s = mel.create_material_expression(m, u.MaterialExpressionScalarParameter, -800, 900)
                s.set_editor_property('parameter_name', key)
                s.set_editor_property('default_value', value)
                i = u.CustomInput(); i.set_editor_property('input_name', key); inputs.append(i)
                added[key] = s
        if added:
            wired = list(mel.get_inputs_for_material_expression(m, c))
            names = [str(i.get_editor_property('input_name')) for i in inputs]
            c.set_editor_property('inputs', inputs)
            for key, source in list(zip(names, wired)) + list(added.items()):
                assert mel.connect_material_expressions(source, '', c, key), key
        c.set_editor_property('code', code)
    else:
        m = u.AssetToolsHelpers.get_asset_tools().create_asset(name, '/Game/Gloves', u.Material, u.MaterialFactoryNew())
        m.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)
        m.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
        m.set_editor_property('two_sided', True)
        m.set_editor_property('disable_depth_test', on_top)
        wires = {'Clock': mel.create_material_expression(m, u.MaterialExpressionTime, -800, 100)}
        wires.update(extra(m))
        for i, (key, value) in enumerate(scalars):
            s = mel.create_material_expression(m, u.MaterialExpressionScalarParameter, -800, 300 + i * 100)
            s.set_editor_property('parameter_name', key)
            s.set_editor_property('default_value', value)
            wires[key] = s
        c = mel.create_material_expression(m, u.MaterialExpressionCustom, -480, 0)
        c.set_editor_property('output_type', u.CustomMaterialOutputType.CMOT_FLOAT4)
        c.set_editor_property('code', code)
        inputs = []
        for key in wires:
            i = u.CustomInput(); i.set_editor_property('input_name', key); inputs.append(i)
        c.set_editor_property('inputs', inputs)
        for key, source in wires.items():
            assert mel.connect_material_expressions(source, '', c, key), key
        for alpha in (False, True):
            mask = mel.create_material_expression(m, u.MaterialExpressionComponentMask, -225, 200 if alpha else 0)
            for channel in 'rgba':
                mask.set_editor_property(channel, (channel == 'a') == alpha)
            assert mel.connect_material_expressions(c, '', mask, '')
            assert mel.connect_material_property(mask, '', MP.MP_OPACITY if alpha else MP.MP_EMISSIVE_COLOR)
    if fade:
        soften(m, fade)
    mel.recompile_material(m)
    assert lib.save_loaded_asset(m, False)


def soften(m, distance):
    """Fades a sheet where it runs into the floor, a wall or a body, so it never shows a cut edge."""
    source = mel.get_material_property_input_node(m, MP.MP_OPACITY)
    if not isinstance(source, u.MaterialExpressionDepthFade):
        fade = mel.create_material_expression(m, u.MaterialExpressionDepthFade, 0, 300)
        assert mel.connect_material_expressions(source, '', fade, mel.get_material_expression_input_names(fade)[0])
        assert mel.connect_material_property(fade, '', MP.MP_OPACITY)
        source = fade
    source.set_editor_property('fade_distance_default', distance)


def uv(m):
    return {'UV': mel.create_material_expression(m, u.MaterialExpressionTextureCoordinate, -800, 0)}
