import unreal, json, traceback
from pathlib import Path
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/"AuthoredRetargetReport.json"
folder="/Game/Larpsouls/Animations/AuthoredLocal"
lib=unreal.EditorAssetLibrary
if lib.does_directory_exist(folder) and lib.list_assets(folder,recursive=True):
    raise RuntimeError('AuthoredLocal already contains assets; do not overwrite or duplicate them.')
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
gait=["Idle"]+[f"{g}_{d}" for g in ("Jog","TravelMode") for d in ("Fwd","Right","Bwd","Left")]
attacks=["Attack_A_Fast","Attack_B_Fast","Attack_C_Fast","Attack_D_Fast","Attack_A_Med","Attack_D_Med","RMB_Targeting","Deflect_InPlace"]
dog="/Game/SwordAndShield_AnimSample_Free"
try:
    run(base+"/Meshes/Greystone",[base+"/Animations/"+x for x in gait+attacks],"GS_")
    run(dog+"/Demo/Meshes/SKM_Manny_Simple",[dog+"/Animations/InPlace/"+x for x in ("Locomotion/AS_SWS_Idle_Combat","Locomotion/AS_SWS_Walk_F_Loop","Locomotion/AS_SWS_Jog_F_Loop","Combat/AS_SWS_Combo_01","Combat/AS_SWS_Combo_02","Combat/AS_SWS_Guard_Loop","Combat/AS_SWS_Evade_F","Feedback/AS_SWS_Hit_Light_F")],"DG_")
finally:
    out.write_text(json.dumps(report,indent=2),encoding="utf-8")
unreal.log("LS_AUTHORED_RETARGET_PASS "+str(len(report)))
