"""Usage: python fit_edge.py <AuthoredPoseAudit.json> <steel_fit.txt>"""
import sys
import numpy as np
steel_path=sys.argv.pop()
from sword_orientation_audit import clips, frame, sample, attacks

with open(steel_path) as f:
    steel=np.array([list(map(float,line.split()[1:])) for line in f if line.startswith("steel-fit ")])
assert np.array_equal(steel[:,0],np.arange(-15,16,5))

def torso(raw,lo,hi,angle):
    t=np.linspace(lo,hi,241)
    g,x,y,z=sample(raw,t)
    rad=np.radians(angle)
    edge=x*np.cos(rad)+y*np.sin(rad)
    # Twist the wrist, preserving the same -5 cm local grip offset.
    g=g+5*(x-edge)
    p=g[:,None,:]+z[:,None,:]*np.linspace(13,90,49)[None,:,None]
    v=np.gradient(p,axis=0)
    rows=[]
    for distance in range(70,191,10):
        for lateral in range(-60,61,10):
            delta=np.array([lateral,distance,110])-p
            delta[:,:,2]-=np.clip(delta[:,:,2],-40,40)
            gap=np.linalg.norm(delta,axis=-1)-21.15
            entries=np.flatnonzero(gap.min(1)<=0)
            if gap[0].min()<=0 or not entries.size:
                rows.append((-1,0.))
                continue
            i=entries[0]
            j=gap[i].argmin()
            u=v[i,j]/np.linalg.norm(v[i,j])
            lateral_v=u-z[i]*np.dot(z[i],u)
            alignment=abs(np.dot(lateral_v,edge[i]))/max(np.linalg.norm(lateral_v),1e-10)
            incidence=max(0.,np.dot(u,delta[i,j])/np.linalg.norm(delta[i,j]))
            rows.append((min(11,j//4),100*alignment*np.sqrt(incidence)))
    return np.array(rows)

for name,lo,hi,_,_ in attacks:
    raw=frame(clips["GS_Attack_"+name])
    rows=np.array([torso(raw,lo,hi,a) for a in steel[:,0]])
    zones=rows[3,:,0]
    test=zones%3==2
    valid=zones>=0
    # Compare the same baseline targets. A lost hit receives zero.
    body=np.array([rows[:,valid&mask,1].mean(1) for mask in (~test,test)]).T
    combined=(body+steel[:,1:])/2 if name=="A_Fast" else body
    fit=combined[:,0]-.015*steel[:,0]**2
    choice=np.argmax(fit)
    if fit[choice]-fit[3]<.5:
        choice=3
    print(name,"roll",steel[choice,0],"body train/test before after",np.round(body[[3,choice]],2),
          "objective before penalty train/test",np.round(combined[[3,choice]],2))
    if name=="A_Fast":
        print("angle body-train body-check steel-train steel-check objective")
        print(np.round(np.column_stack([steel[:,0],body,steel[:,1:],fit]),2))
