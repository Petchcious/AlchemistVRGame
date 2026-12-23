"""Run in Unreal's PythonScript commandlet after bake.py."""
import unreal as u
from pathlib import Path
tools=u.AssetToolsHelpers.get_asset_tools()
a=u.EditorAssetLibrary
e=u.MaterialEditingLibrary
dest='/Game/Gloves'
task=u.AssetImportTask()
task.set_editor_property('filename',str(Path(__file__).with_name('T_BlastFrames.png')))
task.set_editor_property('destination_path',dest)
task.set_editor_property('automated',True)
task.set_editor_property('replace_existing',True)
tools.import_asset_tasks([task])
tex=a.load_asset(dest+'/T_BlastFrames')
tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_MASKS)
tex.set_editor_property('srgb',False)
assert a.save_loaded_asset(tex)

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
material('M_BlastFrames',"""
float t=max(0,ClockSec-Born);
float2 p=float2(Pos.y,-Pos.x)*.01;
p.x*=Seed>.5?-1:1;
float2 uv=p*.98+.5;
float k=min(31,floor(t*39));
float2 tile=float2(fmod(k,8),floor(k/8));
float3 f=Texture2DSampleLevel(Atlas,AtlasSampler,(tile+uv)/8,0).rgb;
float smoke=saturate((t-.20)/3.55);
float frame=smoke*30.999;
float2 cell=float2(fmod(floor(frame),8),4+floor(frame/8));
float2 next=float2(fmod(floor(frame)+1,8),4+floor((floor(frame)+1)/8));
float3 s=lerp(Texture2DSampleLevel(Atlas,AtlasSampler,(cell+uv)/8,0).rgb,Texture2DSampleLevel(Atlas,AtlasSampler,(next+uv)/8,0).rgb,frac(frame));
float3 coal=lerp(float3(.028,.019,.024),float3(.23,.20,.19),smoothstep(.15,.85,s.g));
float3 red=lerp(float3(1.35,.052,.002),float3(.022,.24,1.6),Ice);
float3 gold=lerp(float3(3.6,1.07,.02),float3(.06,1.55,3.8),Ice);
float3 flame=lerp(lerp(red,gold,f.g),lerp(float3(4,3.5,1.62),float3(2,3.4,4),Ice),f.b);
coal+=red*s.b*.47*(1-smoothstep(.42,1.5,t));
float haze=s.r*.68*(1-smoke*.55);
float sparks=0;
[unroll] for(int j=0;j<2;j++){
 float2 q=float2(p.x*10+Seed*8+j*3,p.y*7+t*(1.6+j*.84));
 q.x+=sin(q.y*.75+2*t+j)*.43;
 float h=frac(sin(dot(floor(q),float2(21.73,53.91)))*173.1);
 float2 d=frac(q)-.5+float2(h-.5,frac(17*h)-.5)*.65;
 d.x+=d.y*.29;
 sparks+=step(.53,h)*(1-smoothstep(.25,1,length(d*float2(24,12))))*(.68+.32*sin(t*12+h*43));
}
sparks*=smoothstep(.12,.4,t)*(1-smoothstep(1.7,3.65,t))*(1-smoothstep(.27,.49,length(p)));
float alpha=f.r+haze*(1-f.r);
float3 color=(flame*f.r+coal*haze*(1-f.r))/max(alpha,.001);
return float4(lerp(color,gold*1.8,saturate(sparks*2)),saturate(alpha+sparks));
""",True)
material('M_BlastScorch',"""
float t=max(0,ClockSec-Born);
float2 p=Pos.xy*.02;
float a=atan2(p.y,p.x+.0001)+Seed*6.28;
float r=length(p);
float grit=sin(82*p.x+sin(p.y*61))*cos(93*p.y);
float tear=pow(saturate(cos(19*a+sin(a*7))),7);
float edge=.57+.06*sin(a*8)+.032*cos(31*a)+.22*tear+.05*grit;
float soot=1-smoothstep(edge-.29,edge+.12,r);
float heat=exp(-48*abs(edge-.18-r))*tear*(1-smoothstep(.25,2.7,t));
float3 ash=float3(.018,.011,.01)*(1.1+grit*.55)+lerp(float3(2.5,.27,.01),float3(.02,.34,2.5),Ice)*heat;
return float4(ash,.9*soot*smoothstep(0,.14,t)*(1-smoothstep(6,10,t)));
""")
print("BLAST_READY")

