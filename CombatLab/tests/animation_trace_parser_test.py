import importlib.util, json
from pathlib import Path

root=Path(__file__).resolve().parents[2]
spec=importlib.util.spec_from_file_location("trace",root/"Tools"/"parse_animation_trace.py")
trace=importlib.util.module_from_spec(spec);spec.loader.exec_module(trace)
common={"v":1,"t":1.23,"actor":42,"serial":7,"phase":.21}
pose={**common,"kind":"pose","role":"player_swing","clip":"GS_Attack_A_Fast","q":[0,0,0,1]}
for key in ("shoulder","elbow","hand","grip","base","tip","visual_base","visual_tip"):pose[key]=[1,2,3]
plan={**common,"kind":"guard_plan","other":43,"forecast":1,"gap":8,"error":2,
      "hand":[1,2,3],"target":[2,2,3],"q":[0,0,0,1]}
event={**common,"kind":"event","other":43,"event":"guard_perfect","value":0}
lines=["Ignore unrelated log lines","LogTemp: LSAnimTrace: "+json.dumps(pose),"LogTemp: LSAnimTrace: "+json.dumps(plan),
       "LogTemp: LSAnimTrace: "+json.dumps(event),"LSAnimTrace: {","LSAnimTrace: "+json.dumps({**pose,"v":2}),
       "LSAnimTrace: "+json.dumps({**pose,"phase":float("nan")}),"LSAnimTrace: "+json.dumps({**pose,"q":[1,0]})]
assert list(trace.extract(lines))==[pose,plan,event,None,None,None,None]
print("7 parser trace cases passed; non-trace line excluded")
