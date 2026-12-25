"""Repaints M_SnapFire and M_SnapFireBlue, the fireballs and burning bodies: soft bands of heat and
light around the shape instead of a dark outline. Their shapes stay as they are but move on every frame.
Run with Unreal's PythonScript commandlet. Safe to run again."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from toon_fire import mel, lib, MP, u

PAINT = """// Paint
float body = smoothstep(-0.012,0.028,field);
float3 color = lerp(float3(2.6,0.42,0.012),float3(3.9,2.2,0.09),smoothstep(-0.02,0.075,field));
color = lerp(color,float3(5.4,4.9,2.9),smoothstep(0.05,0.19,light));
float out1 = exp(min(0.0,field)*15.0);
float glow = (0.62*out1+0.30*exp(min(0.0,field)*5.0))*(1.0-smoothstep(0.40,0.95,age));
float3 air = lerp(float3(0.95,0.07,0.006),float3(2.6,0.50,0.014),out1);
float alpha = body+glow*(1.0-body);
return float4(lerp(air*glow,color,body)/max(lerp(glow,1.0,body),0.001),alpha*fade*(1.0-smoothstep(0.70,0.98,r)))"""

for name, tail in (('M_SnapFire', ';'), ('M_SnapFireBlue', '.bgra;')):
    m = lib.load_asset('/Game/Gloves/' + name)
    c = mel.get_inputs_for_material_expression(m, mel.get_material_property_input_node(m, MP.MP_EMISSIVE_COLOR))[0]
    code = c.get_editor_property('code')
    cut = code.find('// Paint') if '// Paint' in code else code.index('float edge = clamp')
    head = code[:cut].replace('// Step the drawing at 24 fps while keeping travel and fading continuous.\n', '').replace(
        'floor(age * Lifetime * 24.0) / 24.0', 'age * Lifetime')
    c.set_editor_property('code', head + PAINT + tail)
    mel.recompile_material(m)
    assert lib.save_loaded_asset(m, False)
u.log('SNAPFIRE_READY')
