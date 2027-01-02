import json,unreal,wave
from pathlib import Path
root=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/"LarpsoulsSFX"
folder="/Game/Larpsouls/Audio/Combat"
files=sorted(root.glob("LS_*.wav"))
assert len(files)==17,files
tasks=[]
for f in files:
    path=folder+"/"+f.stem
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        continue
    t=unreal.AssetImportTask()
    t.set_editor_property("filename",str(f))
    t.set_editor_property("destination_path",folder)
    t.set_editor_property("destination_name",f.stem)
    t.set_editor_property("automated",True)
    t.set_editor_property("replace_existing",False)
    t.set_editor_property("save",True)
    tasks.append(t)
if tasks:unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
report=[]
for f in files:
    a=unreal.load_asset(folder+"/"+f.stem)
    assert a and isinstance(a,unreal.SoundWave),str(f)
    with wave.open(str(f),"rb") as w:
        report.append({"path":a.get_path_name(),"source_seconds":w.getnframes()/w.getframerate()})
    unreal.log("LS_SFX_IMPORT "+json.dumps(report[-1]))
(root/"UEImportReport.json").write_text(json.dumps(report,indent=2),encoding="utf-8")
unreal.log("LS_SFX_IMPORT_PASS "+str(len(report)))
