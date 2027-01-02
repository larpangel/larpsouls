"""Reconstruct recorded sword axes. NumPy only. Pass the local audit JSON and
optionally a temporary output file for sword_replay_test. Never commit poses.
"""
import json
import sys

import numpy as np

with open(sys.argv[1], encoding="utf-8-sig") as source:
    clips = {a["name"]: a["samples"] for a in json.load(source)}

# Seconds of playback differ. The recorded phase and weapon axes are shared.
attacks = [("A_Fast", .21, .36, .60, 1.12),
           ("B_Fast", .19, .32, .60, 1.12),
           ("A_Med", .280/.98, .380/.98, .98, 1.65)]


def norm(x):
    return np.linalg.norm(x, axis=-1)


def unit(x):
    return x / np.maximum(norm(x)[..., None], 1e-10)


def dot(a, b):
    return (a*b).sum(-1)


def frame(rows):
    # +Z is along the blade. The configured offset is -5 cm on hand X.
    # The diamond mesh is widest along X. Both signs are cutting edges.
    base, tip, wrist = [np.array([r[k] for r in rows])
                        for k in ("base", "tip", "hand_r")]
    z = unit(tip-base)
    y = unit(np.cross(z, wrist-base))
    x = np.cross(y, z)
    grip = base-13*z
    assert np.max(norm(grip+5*x-wrist)) < 1e-4
    assert np.max(abs(norm(tip-base)-77)) < 1e-4
    assert np.max(abs(dot(x, z))) < 1e-6
    assert np.allclose([r["phase"] for r in rows], np.arange(101)/100)
    return np.column_stack([grip, x, y, z])


def sample(raw, t):
    # Short intervals between recorded 1% poses. Re-orthogonalize after lerp.
    p = np.array([np.interp(t, np.arange(101)/100, v) for v in raw.T]).T
    grip, x, y, z = np.split(p, 4, axis=-1)
    z = unit(z)
    y = unit(np.cross(z, x))
    return grip, np.cross(y,z), y, z


def hits(raw, lo, hi, duration, side):
    # Model a stationary opponent in front of the chest. Each of twelve
    # sections has five stations. Count one earliest entry per target.
    t = np.linspace(lo, hi, 241)
    g, x, y, z = sample(raw, t)
    turn = np.array([side,side,1])
    g, x, y, z = [a*turn for a in (g,x,y,z)]
    points = g[:,None,:]+z[:,None,:]*np.linspace(13,90,49)[None,:,None]
    v = np.gradient(points, (t[1]-t[0])*duration, axis=0)
    records = []
    for distance in range(70,191,10):
        for lateral in range(-60,61,10):
            target = turn*np.array([lateral,distance,110])
            delta = target-points
            delta[:,:,2] -= np.clip(delta[:,:,2],-40,40)
            gap = norm(delta)-21.15  # 20 cm torso proxy + 1.15 cm blade
            if gap[0].min() <= 0:
                continue
            entries = np.flatnonzero(gap.min(1)<=0)
            if not entries.size:
                continue
            i = entries[0]
            j = gap[i].argmin()
            u = unit(v[i,j]-z[i]*dot(z[i],v[i,j]))
            point = max(0.,dot(z[i],unit(target-g[i])))
            drive = max(0.,dot(unit(v[i,j]),unit(delta[i,j])))
            records.append((min(11,j//4), point, dot(x[i],u),dot(y[i],u),
                            drive, norm(v[i,j])))
    return np.array(records)


idle = frame(clips["GS_Idle"])
print("Idle aim at 150 cm, mean positive cosine:",
      round(np.maximum(0,dot(idle[:,9:],unit([0,150,110]-idle[:,:3]))).mean(),3))
raws = []
for name, lo, hi, player, enemy in attacks:
    raw = frame(clips["GS_Attack_"+name])
    raws.append(raw)
    a = hits(raw,lo,hi,player,1)
    b = hits(raw,lo,hi,enemy,-1)
    assert len(a)>0 and np.allclose(a[:,:5],b[:,:5])
    assert np.allclose(a[:,5]*player,b[:,5]*enemy)
    zone, point, x, y, drive, speed = a.T
    assert np.allclose(x*x+y*y,1)
    roll = np.arange(-90,91)
    edge = np.abs(x[:,None]*np.cos(np.radians(roll))+y[:,None]*np.sin(np.radians(roll)))
    # Diagnostic only. Moving toward contact and leading with an edge are
    # separate from simply pointing the weapon at an opponent.
    print(name, len(a), "/ 169 entries. Mean point, edge, flat, approach:",
          np.round([point.mean(),abs(x).mean(),abs(y).mean(),drive.mean()],3))
    print("Sections from base to tip:",np.bincount(zone.astype(int),minlength=12))
    print("Mean edge score for -15, 0, +15, 90 degree roll:",
          np.round(edge[:,[75,90,105,180]].mean(0),3))
    print("Strong edge (>0.9) with weak point (<0.5):",
          int(((abs(x)>.9)&(point<.5)).sum()))
if len(sys.argv)>2:
    np.savetxt(sys.argv[2], np.vstack(raws), fmt="%.15g")

# Two parallel sword axes. Independently rotate each diamond section.
# Exact 2D separating-axis test along the line of approach. Edge normals
# of both polygons are necessary. A projected thickness alone is not exact.
def section_limits():
    angles = np.radians(np.arange(0,180,15))
    a, b = np.meshgrid(angles,angles)
    def corners(angle,w,h):
        x = np.stack([np.cos(angle),np.sin(angle)],-1)*w
        y = np.stack([-np.sin(angle),np.cos(angle)],-1)*h
        return np.stack([x,y,-x,-y],axis=-2)
    values = []
    for z in 13+77*(np.arange(12)+.5)/12:
        w = np.interp(z,[8,78,91],[2.6,1.7,0])
        h = np.interp(z,[8,78,91],[.8,.65,0])
        p, q = corners(a,w,h), corners(b,w,h)
        bound = np.full_like(a,np.inf)
        for polygon in (p,q):
            for i in (0,1):
                e = polygon[...,i+1,:]-polygon[...,i,:]
                n = unit(np.stack([-e[...,1],e[...,0]],-1))
                hp = np.max(np.abs(dot(p,n[...,None,:])),axis=-1)
                hq = np.max(np.abs(dot(q,n[...,None,:])),axis=-1)
                bound = np.minimum(bound,(hp+hq)/np.maximum(np.abs(n[...,0]),1e-12))
        assert np.allclose(bound,bound.T)
        assert np.isclose(bound[0,0],2*w) and np.isclose(bound[6,6],2*h)
        values.append(bound)
    return np.array(values)


limits = section_limits()
diff = 2.30-limits
print("Parallel orientation cases:",diff.size,"mean absolute threshold error cm:",
      round(float(np.mean(np.abs(diff))),3))
print("Worst early / late cm:", np.round([diff.max(),-diff.min()],3))
print("Proximal, middle, distal center distances cm at 0/0, 0/90, 90/90:")
for i in (0,5,11):
    print(i+1,np.round([limits[i,0,0],limits[i,0,6],limits[i,6,6]],3))
