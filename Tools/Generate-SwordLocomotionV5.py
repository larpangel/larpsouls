"""Sword v5: absolute in-place locomotion, transitions and upper-body actions.
Run via UE 5.9 Python commandlet. Importing is safe without unreal.
Math, grip convention and controller API adapted from our v4 generator.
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


FOLDER = '/Game/Larpsouls/Animations/SwordV5'
PREFIX = 'LS_SW5_'
# UE actor-local headings, degrees clockwise. Mesh space: +Y forward, -X right.
HEADINGS = {'F':0, 'FR':45, 'R':90, 'BR':135, 'B':180, 'BL':-135, 'L':-90, 'FL':-45}
# intervals at 60 Hz, planted fraction, forward stride (cm/cycle), ankle lift (cm)
GAITS = {'Walk':(60,.60,96,8), 'Run':(42,.43,130,16), 'Sprint':(34,.35,148,22)}
SPECIAL = {'Idle':120, 'Draw':14, 'Charge':30, 'Slash':36, 'Skill':42}
# Normal / skill normalized time, arm azimuth / elevation, extension, blade
# azimuth / elevation, chest turn, weight, lean, roll. Positive azimuth = left.
POSES = [
    [0,0,-28,-53,0.845,-23,-22,-6,0,-2,32],
    [0.095,0.145,-46,-23,0.81,-69,19,-14,-0.45,1,38],
    [0.213,0.28,-61,5,0.86,-103,31,-17,-0.82,3,41],
    [0.28,0.34,-59,10,0.91,-105,25,-11,-0.64,1,35],
    [0.34,0.394,-43,5,0.945,-76,14,-3,-0.25,-2,28],
    [0.414,0.43,-9,-1,0.973,-40,8,6,0.17,-4,23],
    [0.476,0.467,23,-6,0.978,-4,1,12,0.51,-5,21],
    [0.54,0.503,48,-12,0.969,31,-6,17,0.82,-6,18],
    [0.61,0.536,63,-17,0.948,58,-13,19,1,-6,15],
    [0.697,0.62,67,-24,0.84,79,-23,16,0.8,-5,12],
    [0.795,0.746,39,-36,0.735,54,-32,9,0.36,-3,19],
    [0.906,0.89,-4,-49,0.78,4,-30,-1,0.09,-2,29],
    [1,1,-28,-53,0.845,-23,-22,-6,0,-2,32],
]
READY = POSES[0][2:]
LOADED = POSES[2][2:]

def clips():
    for kind,n in SPECIAL.items():
        yield kind,n,None,0
    for gait,(n,*_) in GAITS.items():
        for label,yaw in HEADINGS.items():
            yield gait+'_'+label,n,gait,yaw

def gait_pose(t,gait,yaw):
    """One periodic contact clock. R strike at phase 0, L at 0.5."""
    phase = t % 1.
    tier = list(GAITS).index(gait) if gait else 0
    n,d,travel,lift = GAITS[gait or 'Walk']
    m = float(gait is not None)
    dx,dy = -math.sin(math.radians(yaw))*m, math.cos(math.radians(yaw))*m
    side = abs(dx)
    stride = 1/math.hypot(dx/49,dy/travel) if m else 0.
    w = math.tau*(phase-d/2)
    wave = math.cos(math.tau*phase)
    hip = (-m*2.4*math.cos(w),0,-3-m*(2+1.6*math.cos(2*w)*(1 if tier else -1)))
    hip_turn = -m*(4+2*tier)*dy*wave
    feet = {}
    for suffix,s in [('r',-1),('l',1)]:
        p = (phase+(0 if s<0 else .5))%1
        u = max(0.,(p-d)/(1-d))
        # Stance derivative is exactly -stride. Swing joins with matching velocity.
        along = stride*(d/2-p+u*u*(3-2*u))
        height = m*lift*(1-.4*side)*(4*u*(1-u))**2
        feet[suffix] = (s*(12+9*side)+dx*along,s*(3+4*side)+dy*along,height)
    return hip,hip_turn,feet,stride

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


def controls(kind,t,gait,yaw):
    if kind == 'Charge': return LOADED
    if kind == 'Draw':
        return sample(t*POSES[2][0])
    if kind == 'Skill':
        if t < POSES[2][1]:
            # Coil from the held pose, keeping continuity on release.
            r = LOADED.copy()
            pulse = math.sin(math.pi*t/POSES[2][1])**2
            r[1] += 6*pulse
            r[4] += 7*pulse
            r[5] -= 2*pulse
            return r
        return sample(t,True)
    if kind == 'Slash': return sample(t)
    r = READY.copy()
    phase = t%1.
    wave = math.cos(math.tau*phase)
    if gait:
        tier = list(GAITS).index(gait)
        longitudinal = math.cos(math.radians(yaw))
        swing = wave*longitudinal
        r[0] -= 3*tier+3*wave
        r[1] += 3*swing-2*tier
        r[3] -= 5*tier+4*swing
        r[4] += 3*math.sin(math.tau*phase)
        r[5] += (3+2*tier)*swing
        r[6] = -swing*(.45+.22*tier)
        r[7] -= (3+3*tier)*longitudinal
    elif kind == 'Idle':
        breath = math.sin(math.tau*phase)
        r[1] += 1.3*breath
        r[4] += 1.8*breath
        r[7] += .55*breath
    return r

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
    # Align both joint frames to the elbow/knee plane. Independent shortest
    # swings can leave the elbow hinge twisted when the arm crosses the chest.
    old_a,old_b = unit(sub(old_mid,start)),unit(sub(old_end,old_mid))
    new_a,new_b = unit(sub(mid,start)),unit(sub(finish,mid))
    old_normal = cross(old_a,old_b)
    if norm(old_normal) < .025:
        # Straight reference: no trustworthy hinge, retain the shortest swing.
        U=qnorm(qmul(qbetween(old_a,new_a),q1))
        D=qnorm(qmul(qbetween(old_b,new_b),q2))
    else:
        old_z,new_z = unit(old_normal),unit(cross(new_a,new_b))
        def orient(src,dst,Q):
            before = basis_quat(src,cross(old_z,src),old_z)
            after = basis_quat(dst,cross(new_z,dst),new_z)
            return qnorm(qmul(qmul(after,qinv(before)),Q))
        U,D = orient(old_a,new_a,q1),orient(old_b,new_b,q2)
    set_world_q(upper,U,changed);set_world_q(lower,D,changed)
    if end_q is None:end_q=qmul(D,L[end][1])
    set_world_q(end,end_q,changed)
    return mid,finish


def cross_heading(pair,C):
    delta = sub(fk(pair+'_l',C)[0],fk(pair+'_r',C)[0])
    return math.degrees(math.atan2(delta[1],delta[0]))

def leg_pose(t,gait,yaw):
    hip,heading,feet,stride = gait_pose(t,gait,yaw)
    C = {}
    turn('pelvis',heading-cross_heading('thigh',C),0,C)
    # Work in mesh cm, then convert the pelvis translation into root local space.
    start = W0['pelvis'][0]
    desired = (hip[0],hip[1],start[2]+hip[2])
    targets_by_side = {}
    drop = 0.
    for side,(x,y,h) in feet.items():
        target = (x,y,floor_z+h)
        targets_by_side[side] = target
        joint = add(fk('thigh_'+side,C)[0],sub(desired,start))
        a,b,dz = sub(joint,target)
        reach = norm(L['calf_'+side][0])+norm(L['foot_'+side][0])-1
        if a*a+b*b >= reach*reach:
            raise ValueError('Unreachable stride: '+side)
        drop = max(drop,dz-math.sqrt(reach*reach-a*a-b*b))
    if drop > 18:
        raise ValueError('Check leg scale or stride before baking')
    position = sub(desired,(0,0,drop))
    C['pelvis'] = (rotate(qinv(W0['root'][1]),sub(position,W0['root'][0])),C['pelvis'][1])
    for side,sign in [('r',-1),('l',1)]:
        foot = 'foot_'+side
        target = targets_by_side[side]
        # Face the toes slightly outward, retaining the calibration foot pitch.
        q = W0[foot][1]
        toe = 'ball_'+side
        if toe in W0:
            u,v,_ = sub(W0[toe][0],W0[foot][0])
            q = qmul(qaxis((0,0,1),math.degrees(math.atan2(u,v))-sign*6),q)
        solve_limb('thigh_'+side,'calf_'+side,foot,target,(.15*sign,1,.03),C,q)
        if norm(sub(fk(foot,C)[0],target)) > .1:
            raise ValueError('Ankle target missed: '+foot)
    return C

def arm_length(side):
    return norm(L['lowerarm_'+side][0])+norm(L['hand_'+side][0])

def pose_at(kind,t,gait,yaw):
    C = leg_pose(t,gait,yaw)
    row = controls(kind,t,gait,yaw)
    twist,weight,lean = row[5:8]
    # Neutralize reference heading and pelvic yaw before distributing chest turn.
    neutral = cross_heading('upperarm',C)
    for bone,ratio in [('spine_01',.22),('spine_03',.34),('spine_05',.44)]:
        turn(bone,-twist*ratio-(neutral if bone=='spine_01' else 0),lean*ratio,C)
    if 'neck_01' in parents:
        turn('neck_01',twist*.78,-lean*.65,C)

    # Independent shoulder girdle. Set slope from the clavicle anchor rather
    # than inheriting the high shrug. Protract the weapon side into the cut.
    for side,sign in [('r',-1),('l',1)]:
        clav = 'clavicle_'+side
        anchor,q = fk(clav,C)
        old = sub(fk('upperarm_'+side,C)[0],anchor)
        lead = max(0.,weight) if side=='r' else 0.
        direction = axis(sign*90+twist-sign*(5+9*lead),-6+7*lead)
        set_world_q(clav,qmul(qbetween(old,direction),q),C)
    shoulder = fk('upperarm_r',C)[0]
    length = arm_length('r')
    target,pole,q = targets(row,shoulder,length)
    solve_limb('upperarm_r','lowerarm_r','hand_r',target,pole,C,q)
    wrist,hand_q = fk('hand_r',C)
    if norm(sub(wrist,target)) > .1:
        raise ValueError('Wrist target missed')
    # Free arm counter-swings from the shoulder without sharing the blade pose.
    free = fk('upperarm_l',C)[0]
    rate = .5 if gait else .30
    vector = unit((.32,.23-rate*weight,-.86))
    left = add(free,mul(vector,.87*arm_length('l')))
    solve_limb('upperarm_l','lowerarm_l','hand_l',left,(.6,-1,-.1),C)
    for bone in grip_bones:
        p,q = L[bone]
        C[bone] = (p,qmul(q,qaxis((0,0,1),-27)))
    return C,(shoulder,wrist,hand_q,length)

def angle(a,b):
    return 2*math.degrees(math.acos(min(1,abs(dot(a,b)))))

def verify(kind,n,samples,records):
    loops = kind not in ('Slash','Skill','Draw')
    for bone in samples[0]:
        values = [c[bone] for c in samples]
        if loops and (norm(sub(values[0][0],values[-1][0]))>.001 or
                      angle(values[0][1],values[-1][1])>.01):
            raise ValueError('Loop seam: '+kind+' '+bone)
        peak = max(angle(a[1],b[1]) for a,b in zip(values,values[1:]))
        if not math.isfinite(peak) or peak > 75:
            raise ValueError('%s %s joint step %.2f'%(kind,bone,peak))
    if kind in ('Slash','Skill'):
        ends = report(kind,n,records)
        tips = [b for i,(a,b) in enumerate(ends) if active(kind,i/n)]
        if summary(tips)[0]<180 or min(p[1] for p in tips)<35:
            raise ValueError('Blade path too narrow or behind target')
    if any('root' in c for c in samples):
        raise ValueError('Unexpected root key override')

def moving_paths(batch):
    """Pre-compression mesh-space override, including the real rig's spine pivot.
    This samples gait offsets, not real-time play rates or live collisions.
    """
    for kind in ('Slash','Skill'):
        attack = batch[kind]
        indices = [i for i in range(len(attack)) if active(kind,i/(len(attack)-1))]
        base_widths,tip_widths,front = [],[],[]
        for name,cycle in batch.items():
            if '_' not in name: continue
            for offset in range(0,len(cycle)-1,4):
                bases,tips = [],[]
                for i in indices:
                    lower = cycle[(i+offset)%(len(cycle)-1)]
                    upper = attack[i]
                    merged = lower.copy()
                    for b in upper:
                        if b!='pelvis' and not b.startswith(('thigh_','calf_','foot_')):
                            merged[b]=upper[b]
                    set_world_q('spine_01',fk('spine_01',upper)[1],merged)
                    for side in ('r','l'):
                        if fk('foot_'+side,lower)!=fk('foot_'+side,merged):
                            raise ValueError('Action changed the feet')
                    base,tip = endpoints(*fk('hand_r',merged))
                    bases.append(base)
                    tips.append(tip)
                    front.append(tip[1])
                base_widths.append(summary(bases)[0])
                tip_widths.append(summary(tips)[0])
        if min(tip_widths)<180 or min(front)<35:
            raise ValueError('Check the masked moving tip path: '+kind)
        print('SW5',kind,len(tip_widths),'moving paths; base width, tip width, tip Y:')
        for values in (base_widths,tip_widths,front):
            print('%.2f .. %.2f cm'%(min(values),max(values)))
        yield len(tip_widths)

def write_clip(kind,n,samples):
    name = PREFIX+kind
    frames = n
    factory=unreal.AnimSequenceFactory();factory.set_editor_property('target_skeleton',skel)
    seq=unreal.AssetToolsHelpers.get_asset_tools().create_asset(name,FOLDER,unreal.AnimSequence,factory)
    if not seq: raise RuntimeError(name)
    ctrl=seq.get_editor_property('controller');ctrl.open_bracket('Sword v5 absolute',False)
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

    # Factory defaults to absolute. Do not configure an additive reference.
    if seq.get_editor_property('additive_anim_type') != unreal.AdditiveAnimationType.AAT_NONE:
        raise RuntimeError('Expected non-additive sequence: '+name)
    if not unreal.EditorAssetLibrary.save_loaded_asset(seq,False):
        raise RuntimeError('Save failed: '+name)
    unreal.log('LS_SW5 saved '+name)

def generate():
    global unreal,skel,names,local,parents,L,W0,grip_bones,floor_z
    import unreal

    IDLE='/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle'
    idle=unreal.load_asset(IDLE)
    if not isinstance(idle,unreal.AnimSequence): raise RuntimeError(IDLE)
    skel=idle.get_skeleton()
    pose=idle.get_anim_pose_at_frame(0,unreal.AnimPoseEvaluationOptions())
    tracks={str(x) for x in unreal.AnimationLibrary.get_animation_track_names(idle)}
    mesh=unreal.load_asset('/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple')
    all_names=[str(n) for n in pose.get_bone_names()]
    chain_names=['root','pelvis']+['spine_%02d'%i for i in range(1,6)]+[b+'_'+side for side in ('r','l') for b in ('clavicle','upperarm','lowerarm','hand','thigh','calf','foot')]
    missing = set(chain_names)-set(all_names)
    if missing: raise ValueError('Rig mismatch: '+str(missing))
    if 'neck_01' in all_names: chain_names.append('neck_01')
    names = sorted((tracks | set(chain_names)) & set(all_names))
    local = {n:pose.get_bone_pose(n,unreal.AnimPoseSpaces.LOCAL) for n in names}
    grip_bones = [n for n in names if n.endswith('_r') and 'metacarpal' not in n
                  and n.startswith(('index_', 'middle_', 'ring_', 'pinky_'))]
    parents={n:str(mesh.get_bone_parent(n)) for n in chain_names}
    L={n:(xyz(pose.get_bone_pose(n,unreal.AnimPoseSpaces.LOCAL).translation),quat(pose.get_bone_pose(n,unreal.AnimPoseSpaces.LOCAL).rotation)) for n in all_names}
    W0={n:(xyz(pose.get_bone_pose(n,unreal.AnimPoseSpaces.WORLD).translation),quat(pose.get_bone_pose(n,unreal.AnimPoseSpaces.WORLD).rotation)) for n in all_names}

    floor_z = min(W0['foot_r'][0][2],W0['foot_l'][0][2])
    # Fail the whole batch before writing anything if a target already exists.
    paths = [FOLDER+'/'+PREFIX+kind for kind,*_ in clips()]
    clashes = [p for p in paths if unreal.EditorAssetLibrary.does_asset_exist(p)]
    if clashes:
        raise RuntimeError('Choose a fresh PREFIX rather than overwriting '+str(clashes))
    batch = []
    for kind,n,gait,yaw in clips():
        samples,records = zip(*(pose_at(kind,i/n,gait,yaw) for i in range(n+1)))
        verify(kind,n,samples,records)
        batch.append((kind,n,samples))
    counts = list(moving_paths({kind:samples for kind,n,samples in batch}))
    unreal.log('LS_SW5 moving path counts '+str(counts))
    if not unreal.EditorAssetLibrary.does_directory_exist(FOLDER):
        unreal.EditorAssetLibrary.make_directory(FOLDER)
    for args in batch:
        write_clip(*args)

if __name__ == '__main__':
    generate()
