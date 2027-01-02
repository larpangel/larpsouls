"""Offline Python 3 checks. Optional --svg FILE creates a top-down contact sheet."""
import argparse
import math
import runpy
from pathlib import Path
from types import SimpleNamespace

g = SimpleNamespace(**runpy.run_path(str(Path(__file__).resolve().parents[1] /
                                         'Generate-LongArcSwordAnimations.py')))
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--svg', type=Path)
args = parser.parse_args()
if not __debug__:
    raise RuntimeError('Run with assertions enabled')

svg = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 800 560" width="1200" height="840">',
       '<rect width="800" height="560" fill="#101627"/>',
       '<g font-family="sans-serif" fill="#e3ebff">',
       '<text x="25" y="28">Long arc v4   /   overhead · forward ↑ · character right → · circles every 50 cm</text>']

def preview(panel,kind,ends,indices):
    def point(p):
        return '%.2f,%.2f'%(-p[0],-p[1])
    svg.append(f'<g transform="translate({200+400*(panel%2)} {255+255*(panel//2)})">')
    svg.append(f'<text x="-168" y="-190">{kind}  /  frames {indices[0]}–{indices[-1]}</text>')
    for r in (50,100,150):
        svg.append(f'<path d="M {-r},0 A {r},{r} 0 0 1 {r},0" stroke="#35415a" fill="none"/>')
    svg.append('<ellipse rx="21" ry="10" fill="#637494"/>')
    for j,color in enumerate(('#63dcce','#ffc979')):
        points = ' '.join(point(ends[i][j]) for i in indices)
        svg.append(f'<polyline points="{points}" stroke="{color}" stroke-width="3" fill="none"/>')
    for k,i in enumerate(indices):
        base,tip = ends[i]
        svg.append(f'<polyline points="{point(base)} {point(tip)}" stroke="#c7daf7" opacity="{.25+.75*k/(len(indices)-1)}"/>')
        svg.append(f'<circle cx="{-tip[0]}" cy="{-tip[1]}" r="3" fill="#ffc979"/>')
    svg.append('</g>')

for col in (0,1):
    times = [row[col] for row in g.POSES]
    assert times[0] == 0 and times[-1] == 1
    assert all(a < b for a,b in zip(times,times[1:]))
for panel,(kind,n,plant) in enumerate(g.CLIPS):
    assert n > 0 and n % 2 == 0
    if 'Guard' in kind:
        assert g.params(kind,0) == g.params(kind,1)
        continue
    skill = kind.startswith('Skill')
    active = [i for i in range(n+1) if g.active(kind,i/n)]
    assert active == (list(range(17,23)) if skill else list(range(13,22)))
    assert g.params(kind,0) == g.params('ChargeGuard' if skill else 'Guard',0)
    assert g.params(kind,1) == g.params('Guard',0)
    for length in range(54,69):
        records = []
        for i in range(n+1):
            row = g.params(kind,i/n)
            shoulder,wrist,q = g.proxy(row,plant,length)
            assert abs(g.norm(q)-1) < 1e-6
            assert .60 < g.norm(g.sub(wrist,shoulder))/length < 1
            assert abs(row[5]) <= 20
            if i in active:
                assert row[2] > .93
            records.append((shoulder,wrist,q,length))
        ends = [g.endpoints(w,q) for s,w,q,l in records]
        for base,tip in ends:
            assert abs(g.norm(g.sub(tip,base))-77) < 1e-5 and tip[2] > 50
        assert g.step([v[1] for v in records]) < 33
        assert g.step([v[1] for v in ends]) < 75
        for a,b in zip(records,records[1:]):
            assert abs(g.dot(a[2],b[2])) > math.cos(math.radians(20))  # <40 deg
        bases,tips = zip(*(ends[i] for i in active))
        assert all(b[0] > a[0] for a,b in zip(tips,tips[1:]))
        assert tips[-1][0]-tips[0][0] > 210 and bases[-1][0]-bases[0][0] > 90
        assert min(p[1] for p in tips)>65 and min(p[1] for p in bases)>28
        if length == 60:
            g.report(kind,n,records)
            preview(panel,kind,ends,active)
svg.append('</g></svg>')
if args.svg:
    args.svg.write_text('\n'.join(svg),encoding='utf-8')
print('Passed: 4 cuts x 15 arm lengths, guard transitions and timing')
