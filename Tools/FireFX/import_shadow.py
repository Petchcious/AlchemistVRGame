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

material('M_ShadowWave',"""
float t=max(0,ClockSec-Born);
float2 p=Pos.xy*.02;
float r=length(p);
float a=atan2(p.y,p.x+.0001)+Seed*6.28;
float age=saturate(t/.85);
float radius=.05+.88*(1-(1-age)*(1-age));
float noise=.48*sin(17*a)+.29*sin(29*a+6*r)+.18*sin(71*a);
float d=r-radius-.009*noise;
float edge=max(.004,fwidth(r)*.72);
float rim=1-smoothstep(.005,.012+edge,abs(d));
float echo=1-smoothstep(.001,.007+edge,abs(r-radius*.79+.015*noise));
float wake=saturate(1+d*5)*smoothstep(.01,.03,-d);
float ray=pow(saturate(cos(48*a+sin(25*a))),6)*wake;
float3 hue=lerp(float3(3.7,1.04,.095),float3(.1,1.2,3.7),Ice);
float3 col=lerp(hue,float3(3.8,3.4,2.7),rim);
float alpha=rim+.75*max(0,noise+.34)*echo+ray*.8+wake*.28+exp(-abs(d)*32)*.4;
float flare=saturate(alpha)*(1-smoothstep(.40,1,age));
float shade=.65*smoothstep(.03,.16,age)*(1-smoothstep(.44,1,age));
shade*=smoothstep(.08,.30,r)*(1-smoothstep(.78,.99,r))*(.83+.15*noise);
float opacity=flare+shade*(1-flare);
return float4((col*flare+float3(.012,.006,.016)*shade*(1-flare))/max(opacity,.001),opacity);
""")

