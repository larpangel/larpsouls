"""Create two original unlit materials in the local prototype. No textures required."""
import unreal
folder='/Game/Larpsouls/Weapons'
ed=unreal.MaterialEditingLibrary
for name,trail in [('M_LS_VisibleEnergyBlade',False),('M_LS_VisibleSlashTrail',True)]:
    path=folder+'/'+name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        m=unreal.load_asset(path);assert isinstance(m,unreal.Material)
        unreal.log('ALICE_EFFECT existing '+path);continue
    m=unreal.AssetToolsHelpers.get_asset_tools().create_asset(name,folder,unreal.Material,unreal.MaterialFactoryNew())
    assert m
    m.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property('two_sided',True)
    if trail:m.set_editor_property('blend_mode',unreal.BlendMode.BLEND_ADDITIVE)
    color=ed.create_material_expression(m,unreal.MaterialExpressionVertexColor if trail else unreal.MaterialExpressionVectorParameter,-550,-100)
    if not trail:
        color.set_editor_property('parameter_name','EnergyColor')
        color.set_editor_property('default_value',unreal.LinearColor(.03,.85,1,1))
    power=ed.create_material_expression(m,unreal.MaterialExpressionScalarParameter,-550,100)
    power.set_editor_property('parameter_name','GlowStrength');power.set_editor_property('default_value',3.)
    multi=ed.create_material_expression(m,unreal.MaterialExpressionMultiply,-250,-50)
    assert ed.connect_material_expressions(color,'RGB',multi,'A')
    assert ed.connect_material_expressions(power,'',multi,'B')
    assert ed.connect_material_property(multi,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    if trail:assert ed.connect_material_property(color,'A',unreal.MaterialProperty.MP_OPACITY)
    assert unreal.EditorAssetLibrary.save_loaded_asset(m,False)
    unreal.log('ALICE_EFFECT '+m.get_path_name()+' unlit '+('additive ribbon' if trail else 'opaque cyan blade'))
