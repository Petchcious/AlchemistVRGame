"""Shared by import_ground_fire.py and import_big_blast.py: shader code for drawn, billowing fire,
and the function that writes a material."""
import unreal as u

lib, mel, MP = u.EditorAssetLibrary, u.MaterialEditingLibrary, u.MaterialProperty

# Puffs are lumpy balls drawn over each other in order. "heat" picks a flat colour band.
TOON = """
struct FToon
{
  float Ice, Rough, Glint, Rim, Under, Soft, Cover, Heat, Near;
  float Hash(float2 p) { return frac(sin(dot(p,float2(41.31,289.17)))*4373.5); }
  float4 Rand(float i, float s) { return frac(sin(float4(i*12.99+s*78.23,i*39.35+s*11.14,i*73.16+s*52.24,i*26.65+s*93.99)+1.7)*4375.85); }
  float Value(float2 p)
  {
    float2 i=floor(p), f=frac(p);
    f=f*f*(3-2*f);
    return lerp(lerp(Hash(i),Hash(i+float2(1,0)),f.x),lerp(Hash(i+float2(0,1)),Hash(i+1),f.x),f.y);
  }
  float3 Ramp(float h)
  {
    float3 soot=lerp(float3(.075,.030,.020),float3(.020,.035,.075),Ice);
    float3 red=lerp(float3(.95,.085,.010),float3(.02,.13,.95),Ice);
    float3 orange=lerp(float3(2.5,.52,.018),float3(.05,.70,2.6),Ice);
    float3 yellow=lerp(float3(3.3,1.75,.12),float3(.30,1.9,3.4),Ice);
    float3 cream=lerp(float3(4.3,3.8,2.2),float3(2.5,3.8,4.4),Ice);
    float3 c=lerp(soot,red,smoothstep(.10,.15,h));
    c=lerp(c,orange,smoothstep(.27,.33,h));
    c=lerp(c,yellow,smoothstep(.47,.53,h));
    return lerp(c,cream,smoothstep(.70,.77,h));
  }
  // One ball of drawn fire. eaten 0 to 1 opens holes, lick 0 to 1 leaves bright crescents on it.
  void Puff(float2 p, float2 c, float r, float hot, float s, float eaten, float lick)
  {
    float2 q=(p-c)/max(r,.001);
    float m=length(q);
    [branch] if(m>2.6||r<.05) { Near=max(Near,r>.05?(1-m)*r-.9*(1-smoothstep(.08,.6,r)):-9); return; }
    float lump=Value(q*2.3+s*19.7), fine=Value(q*5.3-s*7.1);
    float z=1-m*(1+(.24-.40*lump-.14*fine)*Rough);
    Near=max(Near,z*r-.9*(1-smoothstep(.08,.6,r)));
    z-=eaten*(.10+1.25*Value(q*2.1+s*31.3));
    float body=smoothstep(0,Soft,z);
    float h=hot+Rim*(.62*min(z,.55)-.30)+Under*q.y+.16*(lump-.5);
    float2 e=q-float2(.20*(s>.5?1:-1),-.17);
    float arc=smoothstep(.76,.80,length(e)+.10*(fine-.5))*smoothstep(.03,.07,z)*smoothstep(.36,.46,Value(q*1.6+s*5));
    h=lerp(h,max(h,Glint),arc*lick);
    Heat=lerp(Heat,h,body);
    Cover=max(Cover,body);
  }
  // One ball of drawn smoke: flat light, with a dark crescent on the underside.
  void Curl(float2 p, float2 c, float r, float s, float lean, float eaten)
  {
    r*=1-.45*eaten;
    float2 q=(p-c)/max(r,.001);
    float m=length(q);
    [branch] if(m>1.6||r<.01) return;
    float z=1-m*(1.10-.24*Value(q*2.1+s*19.7)-.10*Value(q*5.1-s*7.1))-eaten*eaten*1.1*Value(q*1.8+s*31.3);
    float body=smoothstep(0,.07,z);
    float under=smoothstep(.70,.77,length(q-float2(lean*.24,.24))+.08*(Value(q*3+s*3)-.5));
    Heat=lerp(Heat,.86+.28*(s-.5)-.66*under,body);
    Cover=max(Cover,body);
  }
  // Bright line from a to b that thins toward b.
  void Streak(float2 p, float2 a, float2 b, float w, float on)
  {
    float2 d=b-a;
    float k=saturate(dot(p-a,d)/max(dot(d,d),.001));
    float body=smoothstep(0,.02,w*on*(1-k*.85)-length(p-a-d*k));
    Near=max(Near,w*on-length(p-a-d*k)-(1-on)*2);
    Heat=lerp(Heat,.95,body);
    Cover=max(Cover,body);
  }
} F;
F.Ice=Ice; F.Rough=1; F.Glint=.92; F.Rim=1; F.Under=-.10; F.Soft=.05; F.Cover=0; F.Heat=0; F.Near=-9;
"""


def make(name, code, scalars, extra, on_top):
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
    mel.recompile_material(m)
    assert lib.save_loaded_asset(m, False)


def uv(m):
    return {'UV': mel.create_material_expression(m, u.MaterialExpressionTextureCoordinate, -800, 0)}
