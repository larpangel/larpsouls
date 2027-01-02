"""Original two-bone IK keyframed slash for the local UE5.9 mannequin.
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
shoulder=xyz(world['upperarm_r'].translation)
old_elbow=xyz(world['lowerarm_r'].translation)
old_hand=xyz(world['hand_r'].translation)
length_a=norm(sub(old_elbow,shoulder));length_b=norm(sub(old_hand,old_elbow))
q_clav=quat(world['clavicle_r'].rotation)
q_upper=quat(world['upperarm_r'].rotation)
q_lower=quat(world['lowerarm_r'].rotation)

def pose_for(hand_target,blade,pole):
    d=sub(hand_target,shoulder);direction=unit(d)
    dist=max(abs(length_a-length_b)+.5,min(length_a+length_b-.5,norm(d)))
    along=(length_a*length_a-length_b*length_b+dist*dist)/(2*dist)
    height=math.sqrt(max(0,length_a*length_a-along*along))
    bend=sub(pole,mul(direction,dot(pole,direction)))
    if norm(bend)<.01:bend=cross(direction,(0,0,1))
    elbow=add(shoulder,add(mul(direction,along),mul(unit(bend),height)))
    hand=add(shoulder,mul(direction,dist))
    upper=qmul(qbetween(sub(old_elbow,shoulder),sub(elbow,shoulder)),q_upper)
    lower=qmul(qbetween(sub(old_hand,old_elbow),sub(hand,elbow)),q_lower)
    # Right hand's fingers point -X; sword blade points +Z towards thumb side.
    z=unit(blade)
    x0=mul(unit(sub(hand,elbow)),-1)
    x=unit(sub(x0,mul(z,dot(x0,z))))
    y=unit(cross(z,x));x=unit(cross(y,z))
    wrist=basis_quat(x,y,z)
    return {'upperarm_r':qnorm(qmul(qinv(q_clav),upper)),
            'lowerarm_r':qnorm(qmul(qinv(upper),lower)),
            'hand_r':qnorm(qmul(qinv(lower),wrist))}
# Right side is negative X, forward +Y in the mannequin skeleton's local space.
# Component-space grip locations and blade directions are editable animation design parameters.
poses=[
    (0.00,None,None,None),
    (0.21,(-42,-4,147),(-.63,-.27,.73),(-1,-.45,-.65)),
    (0.39,(-38,20,139),(-.83,.54,.12),(-1,-.25,-.75)),
    (0.47,(-18,43,133),(-.05,1,.12),(-1,-.25,-.7)),
    (0.55,(8,37,126),(.87,.44,-.2),(-.9,-.1,-.8)),
    (0.70,(17,23,117),(.77,.25,-.55),(-.7,0,-.85)),
    (1.00,None,None,None),
]
base={k:quat(local[k].rotation) for k in ('upperarm_r','lowerarm_r','hand_r')}
keys=[(t,base if h is None else pose_for(h,b,p)) for t,h,b,p in poses]
def pose_at(t):
    for i in range(len(keys)-1):
        a,A=keys[i];b,B=keys[i+1]
        if t<=b:
            u=(t-a)/(b-a);u=u*u*(3-2*u)
            return {n:qslerp(A[n],B[n],u) for n in A}
    return base

def build(name,frames):
    path=FOLDER+'/'+name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        assert isinstance(unreal.load_asset(path),unreal.AnimSequence)
        unreal.log('ALICE_SLASH existing '+path)
        return
    factory=unreal.AnimSequenceFactory()
    factory.set_editor_property('target_skeleton',skel)
    seq=unreal.AssetToolsHelpers.get_asset_tools().create_asset(name,FOLDER,unreal.AnimSequence,factory)
    assert seq
    ctrl=seq.get_editor_property('controller')
    ctrl.open_bracket('Original sword slash',False)
    ctrl.set_frame_rate(unreal.FrameRate(60,1),False)
    ctrl.set_number_of_frames(unreal.FrameNumber(frames),False)
    samples=[pose_at(i/frames) for i in range(frames+1)]
    for n in names:
        b=local[n];q0=quat(b.rotation)
        # No lower-body deltas. Additive reference uses the exact same idle frame.
        rots=[]
        for i,P in enumerate(samples):
            q=P.get(n,q0)
            # Close fingers moderately during active pose; avoid permanent locked fist at endpoints.
            if any(n.startswith(f) for f in ['index_','middle_','ring_','pinky_']) and n.endswith('_r') and 'metacarpal' not in n:
                t=i/frames;weight=math.sin(math.pi*t)
                q=qmul(q,qaxis((0,0,1),-25*weight))
            rots.append(unreal.Quat(*qnorm(q)))
        ctrl.add_bone_track(n,False)
        assert ctrl.set_bone_track_keys(n,[b.translation]*(frames+1),rots,[b.scale3d]*(frames+1),False),n
    ctrl.close_bracket(False)
    seq.set_editor_property('additive_anim_type',unreal.AdditiveAnimationType.AAT_LOCAL_SPACE_BASE)
    seq.set_editor_property('ref_pose_type',unreal.AdditiveBasePoseType.ABPT_ANIM_FRAME)
    seq.set_editor_property('ref_pose_seq',idle)
    seq.set_editor_property('ref_frame_index',0)
    assert unreal.EditorAssetLibrary.save_loaded_asset(seq,False)
    unreal.log('ALICE_SLASH '+seq.get_path_name()+' frames='+str(frames)+' original upper-body additive keys')
build('LS_SwordSlash_v1',32)
build('LS_SwordSkill_v2',42)


