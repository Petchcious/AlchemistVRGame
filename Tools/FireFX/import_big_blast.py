"""Creates or updates M_BigBlast (the blast itself) and M_BlastVeil (what it does to the view).
Run with Unreal's PythonScript commandlet. Safe to run again."""
import unreal as u

lib, mel, MP = u.EditorAssetLibrary, u.MaterialEditingLibrary, u.MaterialProperty
NOISE = """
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
float b=t-Boom;
"""
# A camera-facing square, 18 m wide. Order as in the clip: spiral, dark frame, white sphere, torn fire.
BLAST = NOISE + """
float2 p=float2(UV.y-.5,UV.x-.5)*18;
float r=length(p);
float a=atan2(p.y,p.x);
float2 dir=p/max(r,.001);
float3 cream=lerp(float3(5.2,4.7,3.0),float3(3.2,4.7,5.4),Ice);
float3 yellow=lerp(float3(4.2,2.5,.30),float3(.45,2.6,4.4),Ice);
float3 orange=lerp(float3(2.8,.70,.03),float3(.06,.85,2.9),Ice);
float3 red=lerp(float3(1.1,.075,.015),float3(.02,.12,1.1),Ice);
if(b<-.075)
{
  // Everything winds into the centre.
  float k=saturate(t/max(Boom-.075,.01));
  float rr=r*(1+k*1.3);
  float spin=a+3.1*log(rr+.12)+k*7;
  float arc=pow(saturate(.5+.5*cos(spin*2+1.1*N.Value(p*1.4+Seed*9))),14);
  float thin=pow(saturate(.5+.5*cos(spin*3+2.1)),40);
  float glow=exp(-r*r*.42);
  float body=saturate(1.25-r/2.7);
  float3 c=lerp(red,orange,saturate(body*1.2))+yellow*glow*.8;
  c=lerp(c,cream,saturate(arc*smoothstep(3.1,.5,r)+thin*.7*smoothstep(3.4,1,r)));
  float alpha=saturate(smoothstep(0,.45,body)*.9+(arc+thin)*smoothstep(3.6,1.2,r))*smoothstep(0,.03,t);
  return float4(c,alpha);
}
if(b<0)
{
  // Impact frame: two flat inks, no light at all.
  float n=.6*N.Value(p*.62+Seed*13)+.4*N.Value(p*1.5-Seed*7);
  float ink=smoothstep(.485,.50,n+.10*exp(-r*r*.3));
  float3 maroon=lerp(float3(.19,.018,.030),float3(.018,.05,.20),Ice);
  float ragged=7.6+1.3*N.Value(dir*5+Seed*5);
  return float4(lerp(float3(.024,.018,.016),maroon,ink),1-smoothstep(ragged-.15,ragged,r));
}
// The sphere swallows the view, then tears open.
float grow=1-exp(-b*9);
float flare=N.Value(dir*4.2+Seed*21+b*1.5)*.65+N.Value(dir*11-Seed*5)*.35;
float R=.8+5.4*grow;
float edge=R*(.80+.42*flare);
float d=edge-r;
float2 q=p*.75-dir*b*4.2;
q+=.8*float2(N.Value(q*1.3+Seed*3),N.Value(q*1.3+7.7))-.4;
float tear=.62*N.Value(q*1.1+Seed*31)+.38*N.Value(q*2.6-Seed*11);
float die=smoothstep(.16,.95,b);
float hot=min(d*.55,2.6*(tear-die*1.02)+.55*(1-die));
float alpha=smoothstep(0,.05,hot);
float3 c=lerp(red,orange,smoothstep(.06,.12,hot));
c=lerp(c,yellow,smoothstep(.20,.30,hot));
c=lerp(c,cream,smoothstep(.42,.58,hot));
// One darker ring runs outward through the light, like the arcs in the clip.
float ring=exp(-pow((r-R*.72)/(.10+.30*grow),2))*smoothstep(.02,.10,b)*(1-smoothstep(.22,.40,b));
c=lerp(c,yellow,ring*.75*step(.45,flare));
// Hot air around the sphere.
float haze=.62*exp(-max(0,r-edge)*.75)*(1-smoothstep(.10,.60,b));
float total=alpha+haze*(1-alpha);
c=(c*alpha+orange*.8*haze*(1-alpha))/max(total,.001);
// Melts into the floor instead of being cut off by it.
total*=smoothstep(-Floor-.05,-Floor+.75,p.y);
return float4(c,total*(1-smoothstep(.80,1.0,b))*(1-smoothstep(7.4,8.9,r)));
"""
# A sphere around the eyes. View points away from the eye, Aim at the blast.
VEIL = NOISE + """
float3 v=normalize(-View);
float3 side=normalize(cross(float3(0,0,1),Aim)+float3(.0001,0,0));
float3 up=cross(Aim,side);
float face=dot(v,Aim);
float2 dir=normalize(float2(dot(v,side),dot(v,up))+.00001);
float3 cream=lerp(float3(4.2,3.8,2.5),float3(2.6,3.8,4.4),Ice);
float3 yellow=lerp(float3(3.6,2.1,.35),float3(.45,2.1,3.7),Ice);
float3 orange=lerp(float3(2.2,.50,.03),float3(.05,.62,2.3),Ice);
if(b<0)
{
  // Dark frame with speed lines that point at the blast.
  float on=step(-.075,b);
  float n=N.Value(dir*13+Seed*17);
  float lines=smoothstep(.70,.74,n)*(1-smoothstep(.70,.90,face+.10*N.Value(dir*31)));
  float shade=lerp(.86,.30,smoothstep(.55,.95,face));
  float3 ink=lerp(float3(.016,.008,.010),float3(.007,.010,.018),Ice);
  return float4(lerp(ink,cream*.8,lines),saturate(max(shade,lines))*on*Strength);
}
// A hard white hit, then it cools through yellow and orange while the sphere shows.
float flash=smoothstep(0,.03,b)*(.62*(1-smoothstep(.06,.17,b))+.38*(1-smoothstep(.10,.70,b)));
float toward=lerp(.55,1,smoothstep(-.4,.85,face));
float power=flash*toward;
float3 c=lerp(orange,yellow,smoothstep(.12,.38,power));
c=lerp(c,cream,smoothstep(.45,.80,power));
return float4(c,saturate(power*1.05)*.97*Strength);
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


def aim(m):
    p = mel.create_material_expression(m, u.MaterialExpressionVectorParameter, -800, 200)
    p.set_editor_property('parameter_name', 'Aim')
    p.set_editor_property('default_value', u.LinearColor(1, 0, 0, 0))
    return {'View': mel.create_material_expression(m, u.MaterialExpressionCameraVectorWS, -800, 0), 'Aim': p}


BASE = [('Born', 0.), ('Boom', .2), ('Ice', 0.), ('Seed', 0.)]
make('M_BigBlast', BLAST, BASE + [('Floor', 1.35)], lambda m: {'UV': mel.create_material_expression(m, u.MaterialExpressionTextureCoordinate, -800, 0)}, False)
make('M_BlastVeil', VEIL, BASE + [('Strength', 1.)], aim, True)
u.log('BIGBLAST_READY')
