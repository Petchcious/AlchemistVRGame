"""Run in Unreal's PythonScript commandlet after import_fx.py."""
import unreal as u
from pathlib import Path
tools=u.AssetToolsHelpers.get_asset_tools()
a=u.EditorAssetLibrary
e=u.MaterialEditingLibrary
dest='/Game/Gloves'
tex=a.load_asset(dest+'/T_BlastFrames')
def material(name,shader,atlas=False):
    m=a.load_asset(dest+'/'+name) if a.does_asset_exist(dest+'/'+name) else tools.create_asset(name,dest,u.Material,u.MaterialFactoryNew())
    e.delete_all_material_expressions(m)
    m.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property('two_sided',True)
    c=e.create_material_expression(m,u.MaterialExpressionCustom,-480,0)
    c.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT4)
    c.set_editor_property('code',shader)
    names=['Pos','ClockSec','Born','Ice','Seed']+(['Atlas'] if atlas else [])
    inputs=[]
    for name in names:
        i=u.CustomInput()
        i.set_editor_property('input_name',name)
        inputs.append(i)
    c.set_editor_property('inputs',inputs)
    p=e.create_material_expression(m,u.MaterialExpressionPreSkinnedPosition,-940,0)
    vi=e.create_material_expression(m,u.MaterialExpressionVertexInterpolator,-670,0)
    assert e.connect_material_expressions(p,'',vi,'')
    for j,name in enumerate(names):
        if name=='Atlas':
            n=e.create_material_expression(m,u.MaterialExpressionTextureObject,-760,775)
            n.set_editor_property('texture',tex)
            n.set_editor_property('sampler_type',next(getattr(u.MaterialSamplerType,k) for k in dir(u.MaterialSamplerType) if k.endswith('MASKS') and 'VIRTUAL' not in k))
        else:
            n=vi if not j else e.create_material_expression(m,u.MaterialExpressionTime if j==1 else u.MaterialExpressionScalarParameter,-700,j*155)
            if j>1:n.set_editor_property('parameter_name',name)
            if j==1:n.set_editor_property('ignore_pause',False)
        assert e.connect_material_expressions(n,'',c,name)
    for alpha in [False,True]:
        n=e.create_material_expression(m,u.MaterialExpressionComponentMask,-225,200 if alpha else 0)
        for k in ['r','g','b','a']:n.set_editor_property(k,(k=='a')==alpha)
        assert e.connect_material_expressions(c,'',n,'')
        assert e.connect_material_property(n,'',u.MaterialProperty.MP_OPACITY if alpha else u.MaterialProperty.MP_EMISSIVE_COLOR)
    e.recompile_material(m)
    assert a.save_loaded_asset(m)


material('M_FlashFilament',"""
float t=saturate(Pos.x*.01+.5);
float y=Pos.y*.02;
float age=ClockSec-Born;
float a=floor(age*25)*.48+Seed*6.28;
float pulse=.23+.77*smoothstep(.1,.55,abs(sin(age*35+1.4)));
float env=sin(t*3.14159);
float path=env*(.57*sin(5.5*t+a)+.14*sin(t*11-a)+.014*sin(65*t+3*a));
float d=abs(y-path);
float width=.006+.043*pow(t,2)+.015*env;
float edge=clamp(fwidth(d),.003,.048);
float hot=1-smoothstep(width,width+edge,d);
float bloom=exp(-d*14);
float fleck=pow(saturate(cos(38*t+Seed*12)),22)*exp(-42*abs(y-path-.15*sin(22*t-a)));
float3 tint=lerp(float3(3.9,.86,.12),float3(.16,.77,3.85),Ice);
float3 core=lerp(float3(4.1,3.1,1.27),float3(1.9,3.3,4.25),Ice);
return float4(lerp(tint,core,hot),pulse*smoothstep(0,.18,t)*saturate(hot+bloom*.78+fleck));
""")
print('FILAMENT_READY')
material("M_CrossImpact","""
float2 p=Pos.xy*.02;
float r=length(p);
float t=saturate((ClockSec-Born)/.44);
float a=atan2(p.y,p.x+.00001);
float teeth=pow(abs(cos(a*7+.34*sin(a*11))),14);
float cuts=pow(abs(sin(a*19+sin(a*5))),32);
float shock=.17+.76*(1-pow(1-t,3))+.008*sin(a*13);
float rim=1-smoothstep(.006,.023,abs(r-shock));
float streak=smoothstep(.25,.5,r)*(1-smoothstep(.6,.98,r))*cuts;
float shape=.22+.09*sin(5*a)+.45*teeth+.14*cuts;
float ink=(1-smoothstep(shape,shape+.012,r))*(1-smoothstep(.09,.23,t));
float white=1-smoothstep(shape*.47,shape*.53,r);
float3 tint=lerp(float3(2.8,.78,.08),float3(.14,.83,2.8),Ice);
float3 col=lerp(tint,lerp(float3(.012,.004,.018),float3(2.3,2.2,1.9),white),ink);

float rays=min(abs(p.x*.46+p.y),abs(p.x*.55-p.y));
float cut=(1-smoothstep(.011,.036,rays))*(1-smoothstep(.65,.99,r));
float flash=smoothstep(.07,.11,t)*(1-smoothstep(.13,.23,t));
float intensity=cut*flash;
return float4(lerp(col,tint+float3(2.7,2.5,2),intensity),
              saturate(ink+intensity+(rim+streak)*(1-t)*(1-t)));
""")

