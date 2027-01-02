"""Import original disposable sword and create editable charge-blade material.
Run with Unreal's Python commandlet on the local template checkout only.
"""
import os
import unreal

project=unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
filename=os.path.join(project,'Assets','Placeholders','LS_TestSword.gltf')
mesh_path='/Game/Larpsouls/Weapons/LS_TestSword/StaticMeshes/LS_TestSword'
assert os.path.isfile(filename)
if not unreal.EditorAssetLibrary.does_asset_exist(mesh_path):
    task=unreal.AssetImportTask()
    task.set_editor_property('filename',filename)
    task.set_editor_property('destination_path','/Game/Larpsouls/Weapons')
    task.set_editor_property('automated',True)
    task.set_editor_property('replace_existing',False)
    task.set_editor_property('save',True)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
mesh=unreal.load_asset(mesh_path)
assert isinstance(mesh,unreal.StaticMesh), 'Unexpected Interchange output path'
bounds=mesh.get_bounds()
assert abs(bounds.box_extent.z*2-108)<.1, 'Unexpected sword scale'
slots=[str(x.get_editor_property('material_slot_name')) for x in mesh.get_editor_property('static_materials')]
assert slots==['M_LS_Blade','M_LS_Fittings','M_LS_Grip'], slots
path='/Game/Larpsouls/Weapons/M_LS_ChargeBlade'
if unreal.EditorAssetLibrary.does_asset_exist(path):
    mat=unreal.load_asset(path)
else:
    mat=unreal.AssetToolsHelpers.get_asset_tools().create_asset('M_LS_ChargeBlade','/Game/Larpsouls/Weapons',unreal.Material,unreal.MaterialFactoryNew())
    assert mat
    ed=unreal.MaterialEditingLibrary
    def vector(name,value,x,y):
        n=ed.create_material_expression(mat,unreal.MaterialExpressionVectorParameter,x,y)
        n.set_editor_property('parameter_name',name)
        n.set_editor_property('default_value',value)
        return n
    def scalar(name,value,x,y):
        n=ed.create_material_expression(mat,unreal.MaterialExpressionScalarParameter,x,y)
        n.set_editor_property('parameter_name',name)
        n.set_editor_property('default_value',value)
        return n
    base=vector('BladeBase',unreal.LinearColor(.24,.30,.34,1),-450,-100)
    glow=vector('GlowColor',unreal.LinearColor(.03,.65,1,1),-650,170)
    power=scalar('GlowStrength',0,-650,360)
    mult=ed.create_material_expression(mat,unreal.MaterialExpressionMultiply,-350,250)
    assert ed.connect_material_expressions(glow,'RGB',mult,'A')
    assert ed.connect_material_expressions(power,'',mult,'B')
    assert ed.connect_material_property(base,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
    assert ed.connect_material_property(mult,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    assert ed.connect_material_property(scalar('Metallic',.85,-450,60),'',unreal.MaterialProperty.MP_METALLIC)
    assert ed.connect_material_property(scalar('Roughness',.28,-450,100),'',unreal.MaterialProperty.MP_ROUGHNESS)
    # Shader compilation occurs during the normal render-capable launch.
    assert unreal.EditorAssetLibrary.save_loaded_asset(mat,False)
assert isinstance(mat,unreal.Material)
unreal.log('ALICE_SWORD_ASSETS_PASS 108cm, three slots, editable blade material')
