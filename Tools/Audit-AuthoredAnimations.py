import unreal, json, re
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))
registry=unreal.AssetRegistryHelpers.get_asset_registry()
folders=[p.name for p in root.iterdir() if p.is_dir() and re.search(r'greystone|dogun|sword|shield',p.name,re.I)]
result={"folders":folders,"assets":[]}
for folder in folders:
    path="/Game/"+folder
    registry.scan_paths_synchronous([path],True)
    for ad in registry.get_assets_by_path(path,recursive=True):
        cls=str(ad.asset_class_path.asset_name)
        if cls not in ("AnimSequence","AnimMontage","BlendSpace","BlendSpace1D","AnimBlueprint","SkeletalMesh","Skeleton","IKRigDefinition","IKRetargeter"): continue
        row={"class":cls,"path":str(ad.package_name),"name":str(ad.asset_name)}
        for tag in ("Skeleton","SequenceLength","NumberOfFrames","NumberOfKeys","EnableRootMotion","AdditiveAnimType","PreviewSkeletalMesh","RateScale"):
            try:
                val=ad.get_tag_value(tag)
                if val is not None: row[tag]=str(val)
            except Exception: pass
        result["assets"].append(row)
result["assets"].sort(key=lambda item:item["path"])
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/"AuthoredAnimationAudit.json"
out.write_text(json.dumps(result,indent=2),encoding="utf-8")
unreal.log(f"LS_AUTHORED_AUDIT: {len(result['assets'])} assets in {folders}; {out}")
