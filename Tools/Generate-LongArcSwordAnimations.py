"""Long arc v4. Importable without Unreal for the offline validation script.
Rig and sequence plumbing adapted from Generate-WeightedSwordAnimations.py.
"""
import math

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

def rotate(q,v):
    a=q[:3];t=mul(cross(a,v),2)
    return add(v,add(mul(t,q[3]),cross(a,t)))

# Normal time, skill time, arm azimuth/elevation, reach fraction,
# blade azimuth/elevation, chest turn, load, lean, grip roll (degrees).
# +Y forward, -X right. Positive azimuth crosses to the left.
POSES = [
    [0,0,-17,-34,0.69,-24,49,-5,0,0,54],
    [0.16,0.21,-52,-9,0.78,-92,40,-16,-0.65,3,47],
    [0.26,0.33,-61,6,0.85,-109,26,-13,-0.8,2,37],
    [0.34,0.394,-43,4,0.93,-75,14,-4,-0.35,-2,29],
    [0.415,0.431,-9,-2,0.971,-40,7,5,0.12,-4,24],
    [0.475,0.466,24,-7,0.978,-3,0,12,0.54,-5,21],
    [0.54,0.503,48,-13,0.97,31,-7,17,0.82,-6,18],
    [0.61,0.536,63,-18,0.935,58,-14,19,1,-6,15],
    [0.71,0.65,67,-27,0.81,81,-28,16,0.78,-4,12],
    [0.83,0.81,39,-39,0.71,42,-18,8,0.35,-3,27],
    [0.93,0.94,0,-38,0.66,-9,22,-1,0.07,-1,46],
    [1,1,-17,-34,0.69,-24,49,-5,0,0,54],
]
CHARGE = POSES[1][2:]
CLIPS = [('SlashRun',36,False), ('SlashPlant',36,True),
         ('SkillRun',42,False), ('SkillPlant',42,True),
         ('Guard',30,False), ('ChargeGuard',30,False)]

def sample(t, skill=False):
    # Monotone Hermite slopes keep speed through the contact keys.
    col = int(skill)
    times = [row[col] for row in POSES]
    i = next(k for k in range(len(times)-1) if t <= times[k+1])
    dt = times[i+1]-times[i]
    u = (t-times[i])/dt
    def slope(k,j):
        if k == 0 or k == len(times)-1:
            return 0
        a = (POSES[k][j]-POSES[k-1][j])/(times[k]-times[k-1])
        b = (POSES[k+1][j]-POSES[k][j])/(times[k+1]-times[k])
        return 2*a*b/(a+b) if a*b > 0 else 0
    return [(1-3*u*u+2*u**3)*POSES[i][j] + (3*u*u-2*u**3)*POSES[i+1][j]
            + dt*u*(1-u)*((1-u)*slope(i,j)-u*slope(i+1,j)) for j in range(2,11)]

def params(kind,t):
    if kind == 'ChargeGuard': return CHARGE
    if kind == 'Guard': return POSES[0][2:]
    if kind.startswith('Skill') and t < POSES[1][1]:
        return CHARGE
    return sample(t,kind.startswith('Skill'))

def axis(yaw,pitch):
    a,b = math.radians(yaw),math.radians(pitch)
    return (math.sin(a)*math.cos(b),math.cos(a)*math.cos(b),math.sin(b))

def targets(row,shoulder,length):
    a,e,r,y,p,turn_angle,load,lean,roll = row
    wrist = add(shoulder,mul(axis(a,e),r*length))
    pole = add(axis(a-90,0),(0,0,-.95))
    # Explicit grip plane avoids a roll flip when blade and forearm align.
    fingers = add(mul(axis(y+90,0),math.cos(math.radians(roll))),
                  mul(axis(y,p+90),math.sin(math.radians(roll))))
    z = axis(y,p)
    x = mul(fingers,-1)
    return wrist,pole,basis_quat(x,cross(z,x),z)

def endpoints(wrist,q):
    return [add(wrist,rotate(q,(-5,0,d))) for d in (13,90)]

def shift(load):
    return (2*load,3*load,-3.5*abs(load))

def proxy(row,plant,length=60):
    # Offline surrogate only. Unreal uses the actual FK shoulder and bone lengths.
    yaw,load,lean = row[5:8]
    center = add((0,0,143),shift(load)) if plant else (0,0,143)
    shoulder = add(center,mul(axis(yaw-90,0),19))
    wrist,pole,q = targets(row,shoulder,length)
    return shoulder,wrist,q


def active(kind,t):
    return .280 <= .71*t < .380 if kind.startswith('Skill') else .34 <= t <= .61

def summary(points):
    x,y,z = zip(*points)
    angles = [math.degrees(math.atan2(a,b)) for a,b in zip(x,y)]
    return (max(x)-min(x),min(y),max(y),max(y)-min(y),max(angles)-min(angles))

def step(points):
    return max(norm(sub(a,b)) for a,b in zip(points,points[1:]))

def report(kind,frames,poses):
    # Each record holds shoulder, wrist, hand quaternion and arm length.
    contact = [i for i in range(frames+1) if active(kind,i/frames)]
    reach = [norm(sub(w,s))/length for s,w,q,length in poses]
    ends = [endpoints(w,q) for s,w,q,length in poses]
    print(kind,'width/minY/maxY/depth/bearing span (cm, degrees)')
    for j,label in enumerate(('base','tip')):
        points = [pair[j] for pair in ends]
        print(label, ' '.join('%.2f'%v for v in summary([points[i] for i in contact])),
              'peak step %.2f'%step(points))
    print('active reach %.3f..%.3f'%(min(reach[i] for i in contact),max(reach[i] for i in contact)))
    return ends

def generate():
    global unreal,FOLDER,IDLE,idle,skel,pose,names,local,mesh,all_names,chain_names,parents,L,W0
    import unreal

    FOLDER='/Game/Larpsouls/Animations'
    IDLE='/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle'
    idle=unreal.load_asset(IDLE)
    assert isinstance(idle,unreal.AnimSequence)
    skel=idle.get_skeleton()
    pose=idle.get_anim_pose_at_frame(0,unreal.AnimPoseEvaluationOptions())
    names=[str(x) for x in unreal.AnimationLibrary.get_animation_track_names(idle)]
    local={n:pose.get_bone_pose(n,unreal.AnimPoseSpaces.LOCAL) for n in names}
    mesh=unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple')
    all_names=[str(n) for n in pose.get_bone_names()]
    chain_names=['root','pelvis']+['spine_%02d'%i for i in range(1,6)]+[b+'_'+side for side in ('r','l') for b in ('clavicle','upperarm','lowerarm','hand','thigh','calf','foot')]
    parents={n:str(mesh.get_bone_parent(n)) for n in chain_names}
    L={n:(xyz(pose.get_bone_pose(n,unreal.AnimPoseSpaces.LOCAL).translation),quat(pose.get_bone_pose(n,unreal.AnimPoseSpaces.LOCAL).rotation)) for n in all_names}
    W0={n:(xyz(pose.get_bone_pose(n,unreal.AnimPoseSpaces.WORLD).translation),quat(pose.get_bone_pose(n,unreal.AnimPoseSpaces.WORLD).rotation)) for n in all_names}
    for kind,frames,whole in CLIPS:
        build(kind,frames,whole)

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

def animate(row,whole):
    twist,weight,lean = row[5:8]
    C={}
    pelvis=L['pelvis']
    if whole:
        C['pelvis']=(add(pelvis[0],rotate(qinv(W0["root"][1]),shift(weight))),pelvis[1])
        turn('pelvis',-twist*.30,lean*.2,C)
        # lock the feet at the idle floor positions while the hips rotate/shift
        for side in ('r','l'):
            foot='foot_'+side
            if all(n in L for n in ('thigh_'+side,'calf_'+side,foot)):
                solve_limb('thigh_'+side,'calf_'+side,foot,W0[foot][0],(0,1,.08),C,W0[foot][1])
    # Running variant has no leg or pelvis changes. Both breathe through chest twist.
    turn('spine_01',-twist*(.20 if whole else .25),lean*.2,C)
    turn('spine_03',-twist*(.22 if whole else .35),lean*.4,C)
    turn('spine_05',-twist*(.28 if whole else .40),lean*.4,C)

    start = fk('upperarm_r',C)[0]
    length = norm(L['lowerarm_r'][0])+norm(L['hand_r'][0])
    wrist,pole,grip = targets(row,start,length)
    solve_limb('upperarm_r','lowerarm_r','hand_r',wrist,pole,C,grip)
    # Free hand draws back as the sword travels left.
    counter = (31+5*abs(weight),14-.50*twist,108+6*abs(weight))
    solve_limb('upperarm_l','lowerarm_l','hand_l',counter,(1,-.3,-.8),C)
    # Close the right fingers around the grip.
    for n in names:
        if any(n.startswith(f) for f in ['index_','middle_','ring_','pinky_']) and n.endswith('_r') and 'metacarpal' not in n:
            p,q=L[n]
            C[n]=(p,qmul(q,qaxis((0,0,1),-27)))

    hand,q = fk('hand_r',C)
    if norm(sub(hand,wrist)) > .1:
        raise ValueError('Check arm length, bone parents and scale')
    return C,(start,hand,q,length)

def build(kind,frames,whole):
    name = 'LS_Long'+kind+'_v4'
    path = FOLDER+'/'+name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.log_warning('Existing clip skipped: '+path)
        return
    samples,records = zip(*(animate(params(kind,i/frames),whole) for i in range(frames+1)))
    if 'Guard' not in kind:
        report(kind,frames,records)
        for bone in ('upperarm_r','lowerarm_r','hand_r'):
            angles = [2*math.degrees(math.acos(min(1,abs(dot(a[bone][1],b[bone][1])))))
                      for a,b in zip(samples,samples[1:])]
            unreal.log('LS_LONG '+name+' '+bone+' max local step %.1f'%max(angles))
            if max(angles) > 90:
                raise ValueError('Check joint continuity before baking '+name+' '+bone)
    factory=unreal.AnimSequenceFactory();factory.set_editor_property('target_skeleton',skel)
    seq=unreal.AssetToolsHelpers.get_asset_tools().create_asset(name,FOLDER,unreal.AnimSequence,factory);assert seq
    ctrl=seq.get_editor_property('controller');ctrl.open_bracket('Long arc v4',False)
    ctrl.set_frame_rate(unreal.FrameRate(60,1),False);ctrl.set_number_of_frames(unreal.FrameNumber(frames),False)
    for n in names:
        values=[P.get(n,L[n]) for P in samples]
        positions=[unreal.Vector(*P) for P,Q in values];rots=[unreal.Quat(*qnorm(Q)) for P,Q in values]
        for k in range(1,len(rots)):
            if dot(quat(rots[k-1]),quat(rots[k])) < 0:
                rots[k]=unreal.Quat(*mul(quat(rots[k]),-1))
        ctrl.add_bone_track(n,False)
        if not ctrl.set_bone_track_keys(n,positions,rots,[local[n].scale3d]*(frames+1),False):
            ctrl.close_bracket(False)
            raise RuntimeError('Failed bone track '+n)
    ctrl.close_bracket(False)
    seq.set_editor_property('additive_anim_type',unreal.AdditiveAnimationType.AAT_LOCAL_SPACE_BASE)
    seq.set_editor_property('ref_pose_type',unreal.AdditiveBasePoseType.ABPT_ANIM_FRAME)
    seq.set_editor_property('ref_pose_seq',idle);seq.set_editor_property('ref_frame_index',0)
    if not unreal.EditorAssetLibrary.save_loaded_asset(seq,False):
        raise RuntimeError('Failed to save '+name)
    unreal.log('LS_LONG '+seq.get_path_name()+' frames='+str(frames))

if __name__ == '__main__':
    generate()
