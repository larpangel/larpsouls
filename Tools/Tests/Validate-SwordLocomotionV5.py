"""Offline v5 validation with a synthetic biped; no UE, files or third-party packages."""
from pathlib import Path
import importlib.util
import math

if not __debug__:
    raise RuntimeError('Run without -O to keep checks enabled')
path = Path(__file__).resolve().parents[1]/'Generate-SwordLocomotionV5.py'
spec = importlib.util.spec_from_file_location('sword5',path)
g = importlib.util.module_from_spec(spec)
spec.loader.exec_module(g)
I = (0.,0.,0.,1.)

def install_rig():
    g.L,g.parents,g.grip_bones,g.floor_z = {},{},[],9.
    def joint(name,parent,translation):
        g.parents[name] = parent
        g.L[name] = (translation,I)
    joint('root',None,(0,0,0))
    joint('pelvis','root',(0,0,99))
    previous = 'pelvis'
    for i in range(1,6):
        name = 'spine_%02d'%i
        joint(name,previous,(0,0,8))
        previous = name
    joint('neck_01',previous,(0,0,6))
    for side,s in [('r',-1),('l',1)]:
        joint('thigh_'+side,'pelvis',(s*9,0,-2))
        joint('calf_'+side,'thigh_'+side,(0,5,-44))
        joint('foot_'+side,'calf_'+side,(0,-5,-44))
        joint('ball_'+side,'foot_'+side,(0,12,-5))
        joint('clavicle_'+side,previous,(s*4,0,5))
        joint('upperarm_'+side,'clavicle_'+side,(s*15,0,0))
        joint('lowerarm_'+side,'upperarm_'+side,(s*8,10,-28))
        joint('hand_'+side,'lowerarm_'+side,(-s*5,26,12))
    g.W0 = {b:g.fk(b,{}) for b in g.L}

def distance(a,b):
    return g.norm(g.sub(a,b))

def sheet(paths,out):
    """Optional side-by-side diagnostic of absolute synthetic poses, no assets."""
    svg = ['<svg xmlns="http://www.w3.org/2000/svg" width="1260" height="1100" viewBox="0 0 1260 1100">',
           '<rect width="1260" height="1100" fill="#111827"/>',
           '<g font-family="sans-serif" fill="#e5eefb">',
           '<text x="25" y="32" font-size="19">Sword v5 / synthetic rig · front three-quarter · gold = blade</text>']
    chains = [('foot_r','calf_r','thigh_r','pelvis','thigh_l','calf_l','foot_l'),
              ('pelvis','spine_01','spine_03','spine_05','neck_01'),
              ('spine_05','clavicle_l','upperarm_l','lowerarm_l','hand_l'),
              ('spine_05','clavicle_r','upperarm_r','lowerarm_r','hand_r')]
    def xy(point):
        x,y,z = point
        return '%.2f,%.2f'%(.91*x+.40*y, -.97*z+.22*y-.1*x)
    for row,name in enumerate(('Idle','Run_F','Sprint_R','Slash','Skill')):
        poses = paths[name]
        times = (0,.25,.5,.75) if row<3 else (.28,.41,.48,.59)
        if name=='Skill': times=(.28,.41,.47,.52)
        for col,t in enumerate(times):
            c = poses[round((len(poses)-1)*t)]
            svg.append(f'<g transform="translate({160+col*310} {240+row*210})">')
            svg.append(f'<text x="-126" y="10">{name} · {t:.0%}</text>')
            for chain,color in zip(chains,('#a3bbd5','#c5d7ee','#68a4bc','#5de5bf')):
                pts = ' '.join(xy(g.fk(b,c)[0]) for b in chain)
                svg.append(f'<polyline points="{pts}" fill="none" stroke="{color}" stroke-width="6" stroke-linecap="round"/>')
            base,tip = g.endpoints(*g.fk('hand_r',c))
            pts = ' '.join(map(xy,(g.fk('hand_r',c)[0],base,tip)))
            svg.append(f'<polyline points="{pts}" fill="none" stroke="#ffcf77" stroke-width="3"/>')
            svg.append('</g>')
    out.write_text('\\n'.join(svg+['</g></svg>']),encoding='utf-8')

def run(out=None):
    install_rig()
    catalog = list(g.clips())
    assert len(catalog) == len({row[0] for row in catalog}) == 29
    for col in (0,1):
        times = [row[col] for row in g.POSES]
        assert times[0]==0 and times[-1]==1 and all(a<b for a,b in zip(times,times[1:]))
    assert g.controls('Draw',0,None,0)==g.READY
    assert g.controls('Draw',1,None,0)==g.LOADED
    assert g.controls('Skill',0,None,0)==g.LOADED
    assert all(g.controls(k,1,None,0)==g.READY for k in ('Slash','Skill'))
    paths = {}
    frames = 0
    for kind,n,gait,yaw in catalog:
        assert n>0 and n%2==0
        samples,records = [],[]
        for i in range(n+1):
            t = i/n
            c,record = g.pose_at(kind,t,gait,yaw)
            samples.append(c)
            records.append(record)
            frames += 1
            assert g.fk('root',c)==((0,0,0),I)
            assert all(math.isfinite(x) for p,q in c.values() for x in (*p,*q))
            assert all(abs(g.norm(q)-1)<1e-6 for p,q in c.values())
            _,_,feet,stride = g.gait_pose(t,gait,yaw)
            assert feet['l'][0]-feet['r'][0]>12
            for side in ('r','l'):
                target = g.add(feet[side],(0,0,g.floor_z))
                assert distance(g.fk('foot_'+side,c)[0],target)<.01
            shoulder,wrist,q,length = record
            base,tip = g.endpoints(wrist,q)
            assert abs(distance(base,tip)-77)<1e-5
            if gait or kind=='Idle':
                assert shoulder[2]-wrist[2]>30 and 20<tip[2]<110
                assert g.fk('hand_l',c)[0][2]<g.fk('upperarm_l',c)[0][2]-25
            if gait and 0<t<g.GAITS[gait][1]:
                # stance foot + nominal actor travel is stationary
                start = g.gait_pose(0,gait,yaw)[2]['r']
                travel = g.mul(g.axis(-yaw,0),stride*t)
                assert distance(g.add(feet['r'],travel),start)<1.e-5
        g.verify(kind,n,samples,records)
        if gait:
            paths[kind] = samples
            assert g.step([c['pelvis'][0] for c in samples]) < 6
        if kind in ('Slash','Skill'):
            active = [i for i in range(n+1) if g.active(kind,i/n)]
            assert active == (list(range(13,22)) if kind=='Slash' else list(range(17,23)))
            for i in active:
                shoulder,wrist,q,length = records[i]
                assert .93 < distance(shoulder,wrist)/length < .99
        if not gait:
            paths[kind] = samples

    assert list(g.moving_paths(paths)) == [280,280]
    if out: sheet(paths,out)
    print('PASS',frames,'poses and 560 moving attack paths')

if __name__=='__main__':
    import argparse
    parser = argparse.ArgumentParser()
    parser.add_argument('--svg', type=Path)
    run(parser.parse_args().svg)
