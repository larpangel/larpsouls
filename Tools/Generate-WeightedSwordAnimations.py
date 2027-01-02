"""Weighted full-body / moving sword slash for the local UE5.9 mannequin.
The idle pose is the additive reference only; no template attack frames are used.
Run as Unreal Python commandlet, editor closed. Local generated assets only.
"""
import math
import unreal

FOLDER='/Game/Larpsouls/Animations'
IDLE='/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle'
idle=unreal.load_asset(IDLE)
assert isinstance(idle,unreal.AnimSequence)
skel=idle.get_skeleton()
pose=idle.get_anim_pose_at_frame(0,unreal.AnimPoseEvaluationOptions())
names=[str(x) for x in unreal.AnimationLibrary.get_animation_track_names(idle)]
local={n:pose.get_bone_pose(n,unreal.AnimPoseSpaces.LOCAL) for n in names}
world={n:pose.get_bone_pose(n,unreal.AnimPoseSpaces.WORLD) for n in ['clavicle_r','upperarm_r','lowerarm_r','hand_r']}
def xyz(v): return (v.x,v.y,v.z)
def quat(q): return (q.x,q.y,q.z,q.w)
def add(a,b): return tuple(x+y for x,y in zip(a,b))
def sub(a,b): return tuple(x-y for x,y in zip(a,b))
def mul(a,s): return tuple(x*s for x in a)
def dot(a,b): return sum(x*y for x,y in zip(a,b))
def cross(a,b): return (a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])
def norm(a): return math.sqrt(dot(a,a))
def unit(a):
    n=norm(a)
    assert n>1.e-7
    return mul(a,1/n)
def qnorm(q): return mul(q,1/norm(q))
def qinv(q): return (-q[0],-q[1],-q[2],q[3])
def qmul(a,b):
    v=add(add(mul(a[:3],b[3]),mul(b[:3],a[3])),cross(a[:3],b[:3]))
    return (*v,a[3]*b[3]-dot(a[:3],b[:3]))
def qaxis(axis,degrees):
    h=math.radians(degrees)*.5
    return (*mul(unit(axis),math.sin(h)),math.cos(h))
def qbetween(a,b):
    a,b=unit(a),unit(b)
    d=dot(a,b)
    if d < -.9999:
        axis=cross(a,(1,0,0))
        if norm(axis)<.01:axis=cross(a,(0,1,0))
        return qaxis(axis,180)
    return qnorm((*cross(a,b),1+d))
def qslerp(a,b,t):
    d=dot(a,b)
    if d<0:b=mul(b,-1);d=-d
    d=max(-1,min(1,d))
    if d>.9995:return qnorm(add(mul(a,1-t),mul(b,t)))
    th=math.acos(d)
    return add(mul(a,math.sin((1-t)*th)/math.sin(th)),mul(b,math.sin(t*th)/math.sin(th)))
def basis_quat(x,y,z):
    # Rotation matrix columns = desired bone axes in mannequin/component coordinates.
    m00,m10,m20=x;m01,m11,m21=y;m02,m12,m22=z
    tr=m00+m11+m22
    if tr>0:
        s=math.sqrt(tr+1)*2;q=((m21-m12)/s,(m02-m20)/s,(m10-m01)/s,.25*s)
    elif m00>m11 and m00>m22:
        s=math.sqrt(1+m00-m11-m22)*2;q=(.25*s,(m01+m10)/s,(m02+m20)/s,(m21-m12)/s)
    elif m11>m22:
        s=math.sqrt(1+m11-m00-m22)*2;q=((m01+m10)/s,.25*s,(m12+m21)/s,(m02-m20)/s)
    else:
        s=math.sqrt(1+m22-m00-m11)*2;q=((m02+m20)/s,(m12+m21)/s,.25*s,(m10-m01)/s)
    return qnorm(q)

mesh=unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple')
all_names=[str(n) for n in pose.get_bone_names()]
chain_names=['root','pelvis']+['spine_%02d'%i for i in range(1,6)]+[b+'_'+side for side in ('r','l') for b in ('clavicle','upperarm','lowerarm','hand','thigh','calf','foot')]
parents={n:str(mesh.get_bone_parent(n)) for n in chain_names}
L={n:(xyz(pose.get_bone_pose(n,unreal.AnimPoseSpaces.LOCAL).translation),quat(pose.get_bone_pose(n,unreal.AnimPoseSpaces.LOCAL).rotation)) for n in all_names}
W0={n:(xyz(pose.get_bone_pose(n,unreal.AnimPoseSpaces.WORLD).translation),quat(pose.get_bone_pose(n,unreal.AnimPoseSpaces.WORLD).rotation)) for n in all_names}
def rotate(q,v):
    a=q[:3];t=mul(cross(a,v),2)
    return add(v,add(mul(t,q[3]),cross(a,t)))
def blendv(a,b,t):return add(mul(a,1-t),mul(b,t))
def fk(n,changed):
    pos,Q=changed.get(n,L[n]);p=parents[n]
    if p not in L:return pos,Q
    pp,pq=fk(p,changed)
    return add(pp,rotate(pq,pos)),qnorm(qmul(pq,Q))
def set_world_q(n,Q,changed):
    p=parents[n]
    qparent=fk(p,changed)[1] if p in L else (0,0,0,1)
    changed[n]=(changed.get(n,L[n])[0],qnorm(qmul(qinv(qparent),Q)))
def turn(n,yaw,lean,changed):
    p,Q=fk(n,changed)
    # distribute realistic weight through pelvis, lumbar, thorax; world Z yaw and X lean
    set_world_q(n,qmul(qaxis((0,0,1),yaw),qmul(qaxis((1,0,0),lean),Q)),changed)
def solve_limb(upper,lower,end,target,pole,changed,end_q=None):
    start,q1=fk(upper,changed);old_mid,q2=fk(lower,changed);old_end,q3=fk(end,changed)
    a,b=norm(sub(old_mid,start)),norm(sub(old_end,old_mid))
    d=sub(target,start);direction=unit(d)
    dist=max(abs(a-b)+.4,min(a+b-.4,norm(d)))
    along=(a*a-b*b+dist*dist)/(2*dist);height=math.sqrt(max(0,a*a-along*along))
    bend=sub(pole,mul(direction,dot(pole,direction)))
    if norm(bend)<.01:bend=cross(direction,(0,0,1))
    mid=add(start,add(mul(direction,along),mul(unit(bend),height)))
    finish=add(start,mul(direction,dist))
    U=qnorm(qmul(qbetween(sub(old_mid,start),sub(mid,start)),q1))
    D=qnorm(qmul(qbetween(sub(old_end,old_mid),sub(finish,mid)),q2))
    set_world_q(upper,U,changed);set_world_q(lower,D,changed)
    if end_q is None:end_q=qmul(D,L[end][1])
    set_world_q(end,end_q,changed)
    return mid,finish
def pose_for_weighted(hand,blade,twist,weight,lean,whole,guard=False):
    C={}
    pelvis=L['pelvis']
    if whole:
        C['pelvis']=(add(pelvis[0],(weight*2,abs(weight)*3,-abs(weight)*4)),pelvis[1])
        turn('pelvis',twist*.30,lean*.2,C)
        # lock the feet at the idle floor positions while the hips rotate/shift
        for side in ('r','l'):
            foot='foot_'+side
            if all(n in L for n in ('thigh_'+side,'calf_'+side,foot)):
                solve_limb('thigh_'+side,'calf_'+side,foot,W0[foot][0],(0,1,.08),C,W0[foot][1])
    # Running variant has no leg or pelvis changes. Both breathe through chest twist.
    turn('spine_01',twist*(.20 if whole else .25),lean*.2,C)
    turn('spine_03',twist*(.22 if whole else .35),lean*.4,C)
    turn('spine_05',twist*(.28 if whole else .40),lean*.4,C)
    # Right arm IK: shoulder leads a long arc, wrist pronation keeps true blade direction.
    elbow,wrist=solve_limb('upperarm_r','lowerarm_r','hand_r',hand,(-1,-.20,-.65),C)
    z=unit(blade);x0=mul(unit(sub(wrist,elbow)),-1)
    x=sub(x0,mul(z,dot(x0,z)))
    if norm(x)<.05:x=cross((0,0,1),z)
    if norm(x)<.05:x=cross((1,0,0),z)
    x=unit(x);y=unit(cross(z,x));x=unit(cross(y,z))
    set_world_q('hand_r',basis_quat(x,y,z),C)
    # Left arm counterbalances the hip/shoulder turn, not a synchronized second punch.
    lt=(28+abs(weight)*8,7-twist*.35,105+abs(weight)*7)
    solve_limb('upperarm_l','lowerarm_l','hand_l',lt,(1,-.3,-.8),C)
    # Close the right fingers around the grip.
    for n in names:
        if any(n.startswith(f) for f in ['index_','middle_','ring_','pinky_']) and n.endswith('_r') and 'metacarpal' not in n:
            p,q=L[n]
            C[n]=(p,qmul(q,qaxis((0,0,1),-27)))
    return C
# Negative X = character right; positive Y = forward. The blade traverses
# approximately 170 degrees across the forward half-plane within active time.
GUARD=((-29,33,126),(-.30,.40,.866),-8,-.08,0)
CHARGE=((-42,18,145),(-.64,-.12,.76),-38,-.85,-8)
DESIGN=[
 (0.00,*GUARD),
 (0.18,(-44,4,145),(-.66,-.42,.62),-52,-.85,-8),
 (0.36,(-48,24,141),(-.99,.12,.04),-36,-.5,-5),
 (0.43,(-30,41,137),(-.68,.73,.04),-15,-.15,-3),
 (0.48,(-12,43,133),(0,1,.015),12,.25,2),
 (0.54,(11,39,128),(.92,.38,-.06),45,.85,7),
 (0.64,(21,18,116),(.94,-.16,-.27),60,1,10),
 (0.80,(11,23,115),(.53,.36,-.77),25,.50,5),
 (1.00,*GUARD),
]
def build(name,frames,whole,kind):
    path=FOLDER+'/'+name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        assert isinstance(unreal.load_asset(path),unreal.AnimSequence)
        unreal.log('ALICE_WEIGHTED existing '+path);return
    if kind=='guard':
        rows=[(0,*GUARD),(1,*GUARD)]
    elif kind=='charge':
        rows=[(0,*CHARGE),(1,*CHARGE)]
    else:rows=DESIGN
    keys=[(t,pose_for_weighted(h,b,r,w,l,whole)) for t,h,b,r,w,l in rows]
    def sample(t):
        for i in range(len(keys)-1):
            a,A=keys[i];b,B=keys[i+1]
            if t<=b:
                u=(t-a)/(b-a);u=u*u*(3-2*u)
                return {n:(blendv(A.get(n,L[n])[0],B.get(n,L[n])[0],u),qslerp(A.get(n,L[n])[1],B.get(n,L[n])[1],u)) for n in set(A)|set(B)}
        return keys[-1][1]
    factory=unreal.AnimSequenceFactory();factory.set_editor_property('target_skeleton',skel)
    seq=unreal.AssetToolsHelpers.get_asset_tools().create_asset(name,FOLDER,unreal.AnimSequence,factory);assert seq
    ctrl=seq.get_editor_property('controller');ctrl.open_bracket('Weighted sword slash',False)
    ctrl.set_frame_rate(unreal.FrameRate(60,1),False);ctrl.set_number_of_frames(unreal.FrameNumber(frames),False)
    samples=[sample(i/frames) for i in range(frames+1)]
    for n in names:
        values=[P.get(n,L[n]) for P in samples]
        positions=[unreal.Vector(*P) for P,Q in values];rots=[unreal.Quat(*qnorm(Q)) for P,Q in values]
        ctrl.add_bone_track(n,False)
        assert ctrl.set_bone_track_keys(n,positions,rots,[local[n].scale3d]*(frames+1),False),n
    ctrl.close_bracket(False)
    seq.set_editor_property('additive_anim_type',unreal.AdditiveAnimationType.AAT_LOCAL_SPACE_BASE)
    seq.set_editor_property('ref_pose_type',unreal.AdditiveBasePoseType.ABPT_ANIM_FRAME)
    seq.set_editor_property('ref_pose_seq',idle);seq.set_editor_property('ref_frame_index',0)
    assert unreal.EditorAssetLibrary.save_loaded_asset(seq,False)
    unreal.log('ALICE_WEIGHTED '+seq.get_path_name()+' frames='+str(frames))
build('LS_SlashRun_v3',36,False,'slash')
build('LS_SkillRun_v3',42,False,'slash')
build('LS_SlashPlant_v3',36,True,'slash')
build('LS_SkillPlant_v3',42,True,'slash')
build('LS_SwordGuard_v1',30,False,'guard')
build('LS_SwordChargeGuard_v1',30,False,'charge')

