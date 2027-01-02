import unreal, json, math
from pathlib import Path
folder="/Game/Larpsouls/Animations/AuthoredLocal"
registry=unreal.AssetRegistryHelpers.get_asset_registry();registry.scan_paths_synchronous([folder],True)
opt=unreal.AnimPoseEvaluationOptions()
def v3(v): return [v.x,v.y,v.z]
def q4(q): return [q.x,q.y,q.z,q.w]
def rot(q,v):
    x,y,z,w=q; a,b,c=v; tx,ty,tz=2*(y*c-z*b),2*(z*a-x*c),2*(x*b-y*a)
    return [a+w*tx+y*tz-z*ty,b+w*ty+z*tx-x*tz,c+w*tz+x*ty-y*tx]
def add(a,b):return [x+y for x,y in zip(a,b)]
def diff(a,b):return [x-y for x,y in zip(a,b)]
def stats(vals):return [[round(min(z),2),round(max(z),2)] for z in zip(*vals)]
report=[]
for ad in registry.get_assets_by_path(folder,recursive=False):
    a=ad.get_asset()
    if not isinstance(a,unreal.AnimSequence): continue
    name=a.get_name(); dur=a.get_play_length(); rows=[]
    for i in range(101):
        t=dur*i/100
        pose=a.get_anim_pose_at_time(t,opt)
        bones=[str(b) for b in pose.get_bone_names()]
        assert all(b in bones for b in ("hand_r","lowerarm_r","upperarm_r","foot_r","foot_l","pelvis","root")),name
        parts={b:pose.get_bone_pose(b,unreal.AnimPoseSpaces.WORLD) for b in ("hand_r","lowerarm_r","upperarm_r","foot_r","foot_l","pelvis","root")}
        hand=parts["hand_r"]; h=v3(hand.translation); q=q4(hand.rotation)
        tip=add(h,rot(q,[-5,0,90])); base=add(h,rot(q,[-5,0,13]))
        rows.append({"phase":i/100,"base":base,"tip":tip,**{b:v3(P.translation) for b,P in parts.items()}})
    windows=[]
    for lo,hi in ((.34,.61),(.394,.535),(0,1)):
        sub=[r for r in rows if lo<=r["phase"]<=hi]
        delta=[math.dist(sub[j]["tip"],sub[j-1]["tip"]) for j in range(1,len(sub))]
        windows.append({"window":[lo,hi],"tip_bounds":stats([r["tip"] for r in sub]),"base_bounds":stats([r["base"] for r in sub]),"total_tip_path":round(sum(delta),2)})
    report.append({"name":name,"duration":dur,"windows":windows,"root_bounds":stats([r["root"] for r in rows]),"foot_l_bounds":stats([r["foot_l"] for r in rows]),"foot_r_bounds":stats([r["foot_r"] for r in rows]),"samples":rows})
    unreal.log("LS_AUTHORED_POSE "+name+" "+json.dumps(windows))
out=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/"AuthoredPoseAudit.json"
out.write_text(json.dumps(report),encoding="utf-8")
unreal.log("LS_AUTHORED_POSE_PASS "+str(len(report)))
