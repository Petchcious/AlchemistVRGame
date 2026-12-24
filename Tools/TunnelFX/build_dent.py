"""Build the transient impact mesh and material. Run as an Unreal Python commandlet with GeometryScripting."""
import unreal as u

lib = u.EditorAssetLibrary
mel = u.MaterialEditingLibrary
mp = u.MaterialProperty
root = '/Game/FMATunnel/'


def duplicate(original, name):
    if lib.does_asset_exist(root + name):
        return lib.load_asset(root + name)
    return lib.duplicate_asset(root + original, root + name)


def geometry():
    # Only the hit module switches to this denser visual mesh. Leave collision on the original.
    src = lib.load_asset(root + 'SM_FT_Wall')
    out = duplicate('SM_FT_Wall', 'SM_FT_WallDent')
    mesh = u.DynamicMesh()
    asset = u.GeometryScript_AssetUtils
    _, result = asset.copy_mesh_from_static_mesh(src, mesh, u.GeometryScriptCopyMeshFromAssetOptions(),
                                                   u.GeometryScriptMeshReadLOD())
    assert result == u.GeometryScriptOutcomePins.SUCCESS
    mesh.apply_uniform_tessellation(8)
    _, result = asset.copy_mesh_to_static_mesh(mesh, out, u.GeometryScriptCopyMeshToAssetOptions(),
                                               u.GeometryScriptMeshWriteLOD())
    assert result == u.GeometryScriptOutcomePins.SUCCESS
    assert lib.save_loaded_asset(out, False)
    u.log('DENT triangles ' + str(mesh.get_triangle_count()))


def material():
    mat = duplicate('M_FT_Wall', 'M_FT_WallDent')
    mat.set_editor_property('always_evaluate_world_position_offset', True)
    mat.set_editor_property('max_world_position_offset_displacement', 40.0)
    if mel.get_material_property_input_node(mat, mp.MP_WORLD_POSITION_OFFSET):
        mel.recompile_material(mat)
        assert lib.save_loaded_asset(mat, False)
        return

    def node(cls, x, y, **props):
        n = mel.create_material_expression(mat, cls, x, y)
        for k, v in props.items():
            n.set_editor_property(k, v)
        return n

    def custom(code, wires, kind, y):
        n = node(u.MaterialExpressionCustom, -460, y, output_type=kind, code=code)
        pins = []
        for name in wires:
            pin = u.CustomInput()
            pin.set_editor_property('input_name', name)
            pins.append(pin)
        n.set_editor_property('inputs', pins)
        for name, src in wires.items():
            assert mel.connect_material_expressions(src, '', n, name)
        return n

    pos = node(u.MaterialExpressionWorldPosition, -1250, 800,
               world_position_shader_offset=u.WorldPositionIncludedOffsets.WPT_EXCLUDE_ALL_SHADER_OFFSETS)
    wires = {'Pos': pos}
    names = ['Center', 'Outward', 'Hip', 'Chest', 'HeadPos', 'ElbowL', 'ElbowR',
             'FistL', 'FistR', 'KneeL', 'KneeR', 'FootL', 'FootR']
    for i, name in enumerate(names):
        wires[name] = node(u.MaterialExpressionVectorParameter, -1200, 1050+i*195, parameter_name='Dent'+name)
    wires['Depth'] = node(u.MaterialExpressionScalarParameter, -1200, 3650, parameter_name='DentDepth')
    # Project a set of rounded limb segments onto the wall plane. Wide outer lip, jagged bevel.
    code = """
float3 rel = Pos - Center;
float h = dot(rel,Outward);
if (abs(h)>55 || dot(rel,rel)>40000 || Depth<0.001) return float3(0,0,0);
float3 p = rel - h*Outward;
float d = 1e6;
"""
    for a, b, radius in [('Hip','Chest',27),('Chest','HeadPos',18),
                         ('Chest','ElbowL',15),('ElbowL','FistL',12),
                         ('Chest','ElbowR',15),('ElbowR','FistR',12),
                         ('Hip','KneeL',17),('KneeL','FootL',13),
                         ('Hip','KneeR',17),('KneeR','FootR',13)]:
        code += f"""
{{
float3 pa = p-{a};
float3 ba = {b}-{a};
float t = saturate(dot(pa,ba)/max(dot(ba,ba),0.01));
d = min(d,length(pa-ba*t)-{radius}.0);
}}
"""
    code += """
float jag = sin(dot(p,float3(.25,.18,.13)))*cos(dot(p,float3(-.14,.23,.33)));
d += 3.5*jag;
float bowl = 1.0-smoothstep(-9.0,14.0,d);
float rim = 1.0-smoothstep(0.0,11.0,abs(d-13.0));
return Outward*Depth*(-bowl+rim*(.14+.07*jag));
"""
    offset = custom(code, wires, u.CustomMaterialOutputType.CMOT_FLOAT3, 1100)
    assert mel.connect_material_property(offset, '', mp.MP_WORLD_POSITION_OFFSET)
    # Shade the displaced faces using the interpolated depth, including the emissive brick layer.
    applied = node(u.MaterialExpressionWorldPosition, -1200, 3950)
    tint = custom('return 1.0-0.72*saturate(length(After-Before)/22.0);',
                  {'After':applied,'Before':pos},u.CustomMaterialOutputType.CMOT_FLOAT1,3950)
    for i, prop in enumerate([mp.MP_BASE_COLOR,mp.MP_EMISSIVE_COLOR]):
        base = mel.get_material_property_input_node(mat, prop)
        mul = node(u.MaterialExpressionMultiply, -210, 3800+180*i)
        assert mel.connect_material_expressions(base, '', mul, 'A')
        assert mel.connect_material_expressions(tint, '', mul, 'B')
        assert mel.connect_material_property(mul, '', prop)
    mel.recompile_material(mat)
    assert lib.save_loaded_asset(mat, False)
    u.log('DENT material saved')


if not lib.does_asset_exist(root + 'SM_FT_WallDent'):
    geometry()
material()
