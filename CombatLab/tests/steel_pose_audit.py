"""Offline cross-check using the local UE AuthoredPoseAudit.json (NumPy).
This is a geometric replay, not a gameplay or montage playback test.
Reconstruct the weapon axes from recorded blade base, tip and hand_r
for the original (-5,0,0) grip. Assume stationary actor and zero pitch.
"""
import json
import sys
import numpy as np

with open(sys.argv[1], encoding="utf-8-sig") as source:
    clips = {a["name"]: a["samples"] for a in json.load(source)}


def at(clip, key, t):
    points = np.array([row[key] for row in clip])
    phases = [row["phase"] for row in clip]
    return np.stack([np.interp(t, phases, x) for x in points.T], axis=-1)


def norm(x):
    return np.linalg.norm(x, axis=-1)


def unit(x):
    return x / norm(x)[..., None]


def basis(s, t):
    z = unit(at(s, "tip", t) - at(s, "base", t))
    y = unit(np.cross(z, at(s, "hand_r", t) - at(s, "base", t)))
    return np.stack([np.cross(y, z), y, z], -1)


def rotation(a, b):
    rel = b @ a.swapaxes(-2, -1)
    theta = np.arccos(np.clip((np.trace(rel, axis1=-2, axis2=-1)-1)*.5, -1, 1))
    return rel, theta


def errors(s, t, lo, dt, fraction, count):
    # Compare full 3D shortest-arc interpolation with intermediate recorded poses.
    k = np.minimum(np.floor(fraction*count), count-1)
    a0 = lo + k*dt/count
    b0 = a0 + dt/count
    u = fraction*count-k
    a, b = basis(s, a0), basis(s, b0)
    rel, theta = rotation(a, b)
    skew = rel-rel.swapaxes(-2, -1)
    axis = np.stack([skew[...,2,1], skew[...,0,2], skew[...,1,0]], axis=-1)
    axis = axis / np.maximum(norm(axis)[...,None], 1e-12)
    v = a[...,2]
    angle = (theta*u)[...,None]
    tip_dir = (v*np.cos(angle) + np.cross(axis,v)*np.sin(angle)
               + axis*(axis*v).sum(-1)[...,None]*(1-np.cos(angle)))
    actual = basis(s,t)[...,2]
    return np.degrees(np.arccos(np.clip((actual*tip_dir).sum(-1),-1,1))), np.degrees(theta)


idle = clips["GS_Idle"]
for name, start, end in [("GS_Attack_A_Fast", .21, .36), ("GS_Attack_B_Fast", .19, .32)]:
    s = clips[name]
    t = np.arange(round(100*start), round(100*end)+1)/100
    hand, elbow, shoulder = [at(s, key, t) for key in ("hand_r","lowerarm_r","upperarm_r")]
    reach = norm(hand-elbow)+norm(elbow-shoulder)
    baseline = at(idle, "upperarm_r", np.linspace(0,1,101))
    # Previous 140ms bind could outlast the 80ms montage blend-out.
    old = norm(hand[:,None,:]-baseline[None,:,:])-reach[:,None]
    new = norm(hand-shoulder)-reach
    print(name, "maximum excess reach (cm), idle shoulder vs held clip",
          round(float(old.max()),2), round(max(0.,float(new.max())),2))
    assert new.max() < .01
    for fps in (30,60,120,240):
        dt = 1/(.60*fps)
        t = np.linspace(start,end,101)[:,None]
        u = np.linspace(0,1,21)[None,:]
        lo = t-u*dt
        count = 8 if dt>.04 else 4 if dt>.018 else 1
        before, original_angle = errors(s,t,lo,dt,u,1)
        after, segment_angle = errors(s,t,lo,dt,u,count)
        print(fps,"FPS, peak step (deg) and p95 blade axis error (deg) before/after",
              np.round([original_angle.max(),segment_angle.max(),
                        np.percentile(before,95),np.percentile(after,95)],2))
        assert segment_angle.max() < 120.
        assert np.percentile(after,95) <= np.percentile(before,95)+1e-5
