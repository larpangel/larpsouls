import sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / 'Tools'))
from clash_report import parse

sample = ('LogLSArmed: LSClashV1 t=2.4 player=A swing=4 enemy=B serial=19 profile=taper '
          'windowMs=65 reliable=1 speedCMs=400,200 mass=1,1 phase=0.4,0.5 '
          'score=0.65,0.35 gap=0.3 dead=0.12 outcome=PLAYER recoveryMs=140,420 kickCM=3,11 at=0.8')
rows, counts, errors = parse(['LSClashPlan planned','LSClashProbe x','LSClashSkip margin',sample,sample])
assert len(rows) == 1 and counts['PLAYER'] == counts['LSClashPlan'] == counts['LSClashSkip'] == counts['LSClashProbe'] == 1
assert len(errors) == 1 and 'duplicate' in errors[0]
for malformed in ('LSClashV1 broken', sample.replace('140,420','420,140'),
                  sample.replace('400,','nan,'),sample.replace('reliable=1','reliable=0'),
                  sample.replace('0.65','0.60'), sample.replace('dead=0.12','dead=0.4')):
    assert parse([malformed])[2]
assert len(parse([sample,sample.replace('t=2.4','t=1.0')])[0]) == 2
print('Clash log parsing, PIE restart, duplicate and anomaly checks passed')
