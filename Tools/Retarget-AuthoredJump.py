import unreal, json, traceback
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/"AuthoredJumpRetargetReport.json"
folder="/Game/Larpsouls/Animations/AuthoredLocal"
lib=unreal.EditorAssetLibrary
reg=unreal.AssetRegistryHelpers.get_asset_registry()
target=unreal.load_asset("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple")
assert target
report=[]
def run(source_path, paths, prefix):
    source=unreal.load_asset(source_path)
    assert source, source_path
    rig_a=unreal.new_object(unreal.IKRigDefinition)
    rig_b=unreal.new_object(unreal.IKRigDefinition)
    retargeter=unreal.new_object(unreal.IKRetargeter)
    setup=unreal.IKRetargetBatchOperation.auto_generate_retarget_assets(source,target,rig_a,rig_b,retargeter)
    unreal.log("LS_AUTHORED_SETUP "+str(setup))
    ads=[]
    for path in paths:
        ad=lib.find_asset_data(path)
        assert ad.is_valid(), path
        ads.append(ad)
    inputs=unreal.IKRetargetBatchOperationInputs()
    for k,v in (("assets_to_retarget",ads),("source_mesh",source),("target_mesh",target),("ik_retarget_asset",retargeter),("prefix",prefix),("target_path",folder),("use_source_path",False),("include_referenced_assets",False)):
        inputs.set_editor_property(k,v)
    results=unreal.IKRetargetBatchOperation.run_batch_retarget(inputs)
    for ad in results:
        asset=ad.get_asset()
        assert asset and isinstance(asset,unreal.AnimSequence), str(ad)
        assert asset.get_editor_property("skeleton")==target.get_editor_property("skeleton"), asset.get_path_name()
        lib.save_loaded_asset(asset,only_if_is_dirty=False)
        info={"path":asset.get_path_name(),"length":asset.get_play_length(),"root_motion":asset.get_editor_property("enable_root_motion"),"additive":str(asset.get_editor_property("additive_anim_type"))}
        report.append(info)
        unreal.log("LS_AUTHORED_RETARGET "+json.dumps(info))
    assert len(results)==len(ads),(len(results),len(ads))
base="/Game/ParagonGreystone/Characters/Heroes/Greystone"
names=["Jump_Start","Jump_Apex","Jump_Fall","Jump_Land"]
missing=[x for x in names if not lib.does_asset_exist(folder+"/GS_"+x)]
try:
    if missing: run(base+"/Meshes/Greystone",[base+"/Animations/"+x for x in missing],"GS_")
    for x in names:
        a=unreal.load_asset(folder+"/GS_"+x)
        assert isinstance(a,unreal.AnimSequence) and a.get_editor_property("skeleton")==target.get_editor_property("skeleton")
        assert not a.get_editor_property("enable_root_motion") and "AAT_NONE" in str(a.get_editor_property("additive_anim_type")), x
        unreal.log("LS_JUMP_CLIP "+x+" length="+str(a.get_play_length()))
finally:
    out.write_text(json.dumps(report,indent=2),encoding="utf-8")
unreal.log("LS_JUMP_RETARGET_PASS")
