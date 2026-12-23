"""Creates or updates M_GroundFire, the flame column of a normal snap hit.
Run with Unreal's PythonScript commandlet. Safe to run again."""
import unreal as u

lib, mel, MP = u.EditorAssetLibrary, u.MaterialEditingLibrary, u.MaterialProperty
PATH = '/Game/Gloves/M_GroundFire'
# UV.x runs up from the floor, UV.y across.
CODE = """
struct FNoise
{
  float Hash(float2 p) { return frac(sin(dot(p,float2(41.31,289.17)))*4373.5); }
  float Value(float2 p)
  {
    float2 i=floor(p), f=frac(p);
    f=f*f*(3-2*f);
    return lerp(lerp(Hash(i),Hash(i+float2(1,0)),f.x),lerp(Hash(i+float2(0,1)),Hash(i+1),f.x),f.y);
  }
} N;
float t=max(0,Clock-Born);
float age=saturate(t/Life);
float h=UV.x, x=(UV.y-.5)*2;
// Shoots up in about a tenth of a second.
float top=.05+.95*(1-exp(-t*16));
// Bend the space so the flames lick and curl, more so higher up.
float w1=N.Value(float2(x*1.9+Seed*31,h*2.8-t*4.2))-.5;
float w2=N.Value(float2(x*4.6-Seed*17,h*6.5-t*7.5))-.5;
float w3=N.Value(float2(x*11+Seed*7,h*15-t*12))-.5;
float xw=x+(.10+.85*h)*(w1*.80+w2*.48)+w3*.09;
// Pointed tongues of different heights.
float tongue=1-abs(2*N.Value(float2(xw*4.6+Seed*23,h*1.3-t*3.6))-1);
float reach=top*(.34+.66*tongue)*(1-.45*xw*xw);
float width=.50+.20*smoothstep(0,.4,h)-.22*smoothstep(.5,1,h);
float body=min(.55*(width-abs(xw)),.62*(reach-h))+w3*.035;
// Loose licks torn off above the tongues.
float lick=N.Value(float2(xw*3.8+Seed*41,h*4.6-t*7));
body=max(body,min(.42*(lick-.70),.45*(width-abs(xw)))-.25*smoothstep(.80,1,h/top));
body-=.16*(1-smoothstep(0,.05,h))*smoothstep(.15,.5,abs(x));
// Thins into rising streaks as it dies.
float streak=1-abs(2*N.Value(float2(x*7+w1*1.6+Seed*53,h*.9-t*1.9))-1);
float die=smoothstep(.45,1,age);
body=lerp(body,min(body+.05,.34*(streak-.74)),smoothstep(0,.45,die))-.085*die*die*die;
float frame=(1-smoothstep(.80,.98,abs(x)))*(1-smoothstep(.90,.99,h));
float alpha=smoothstep(0,.012,body)*frame;
float3 red=lerp(float3(1.9,.17,.008),float3(.02,.22,1.9),Ice);
float3 orange=lerp(float3(2.6,.62,.02),float3(.05,.75,2.7),Ice);
float3 gold=lerp(float3(2.9,1.55,.10),float3(.25,1.7,3.0),Ice);
float3 core=lerp(float3(3.0,2.5,.95),float3(1.5,2.6,3.0),Ice);
// Flat bands, like drawn fire, with dark strokes curling through the middle.
float curl=1-abs(2*N.Value(float2(xw*3.4+Seed*11,h*4.2-t*5.2))-1);
float heat=body-.13*smoothstep(.55,1,curl)*(.35+h)-.05*h;
float3 color=lerp(red,orange,smoothstep(.008,.018,heat));
color=lerp(color,gold,smoothstep(.026,.036,heat));
color=lerp(color,core,smoothstep(.058,.072,heat));
// Hot haze around the flames.
float haze=.42*exp(min(0,body)*13)*(1-die)*(1-smoothstep(.45,.95,abs(x)))*(1-smoothstep(.55,.97,h))*smoothstep(0,.06,h);
// Embers.
float2 q=float2(x*9+Seed*8,h*9-t*4.5);
q.x+=.5*sin(q.y*.8+t*2);
float r=N.Hash(floor(q));
float2 d=frac(q)-.5+float2(r-.5,frac(r*17)-.5)*.6;
float ember=step(.62,r)*(1-smoothstep(.3,1,length(d*float2(11,6))));
ember*=smoothstep(.1,.3,t)*(1-smoothstep(.8,1,age))*(1-smoothstep(.55,.95,abs(x)))*(1-smoothstep(.75,1,h));
float cover=saturate(alpha+ember);
float total=cover+haze*(1-cover);
float3 solid=lerp(gold,color,alpha/max(cover,.001));
return float4((solid*cover+orange*.75*haze*(1-cover))/max(total,.001),total);
"""

if lib.does_asset_exist(PATH):
    m = lib.load_asset(PATH)
    c = mel.get_inputs_for_material_expression(m, mel.get_material_property_input_node(m, MP.MP_EMISSIVE_COLOR))[0]
    c.set_editor_property('code', CODE)
else:
    m = u.AssetToolsHelpers.get_asset_tools().create_asset('M_GroundFire', '/Game/Gloves', u.Material, u.MaterialFactoryNew())
    m.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property('two_sided', True)
    wires = {'UV': mel.create_material_expression(m, u.MaterialExpressionTextureCoordinate, -800, 0),
             'Clock': mel.create_material_expression(m, u.MaterialExpressionTime, -800, 100)}
    for i, (name, value) in enumerate((('Born', 0.), ('Life', 1.2), ('Ice', 0.), ('Seed', 0.))):
        p = mel.create_material_expression(m, u.MaterialExpressionScalarParameter, -800, 200 + i * 100)
        p.set_editor_property('parameter_name', name)
        p.set_editor_property('default_value', value)
        wires[name] = p
    c = mel.create_material_expression(m, u.MaterialExpressionCustom, -480, 0)
    c.set_editor_property('output_type', u.CustomMaterialOutputType.CMOT_FLOAT4)
    c.set_editor_property('code', CODE)
    inputs = []
    for name in wires:
        i = u.CustomInput(); i.set_editor_property('input_name', name); inputs.append(i)
    c.set_editor_property('inputs', inputs)
    for name, source in wires.items():
        assert mel.connect_material_expressions(source, '', c, name), name
    for alpha in (False, True):
        mask = mel.create_material_expression(m, u.MaterialExpressionComponentMask, -225, 200 if alpha else 0)
        for channel in 'rgba':
            mask.set_editor_property(channel, (channel == 'a') == alpha)
        assert mel.connect_material_expressions(c, '', mask, '')
        assert mel.connect_material_property(mask, '', MP.MP_OPACITY if alpha else MP.MP_EMISSIVE_COLOR)
mel.recompile_material(m)
assert lib.save_loaded_asset(m, False)
u.log('GROUNDFIRE_READY')
