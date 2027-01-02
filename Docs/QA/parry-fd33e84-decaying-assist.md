# Timed parry envelope audit
2027-01-02 21:37 China time. Dot branch `fd33e84342a13d8d5e9232ed667c7fa8933a279d` built on native laptop by explicit user request; original AliceGPT branch `d0114cd` and stable checkpoint unchanged. No new source changes made by QA.

## Native previous build a6dd2f1
85 enemy starts, 76 incoming body damage events, 41 confirmed late steel blocks, 27 block failures, one perfect parry, five measured guard rewinds, 43 total steel deflections. User reported held block consistent at long range, ineffective at close range (accepted for now), timed parry still difficult. Counts are an uncontrolled session, not a matched rate. The guard search often produced low forecast scores even when timed interception failed. This corroborates the high gameplay feel issue, not a proven geometric engine defect.

## User-selected arcade solution
Fresh timed RMB receives a virtual guard volume with smoothstep falloff; ordinary held block remains unchanged. Peak radius default 90, editable 0–120, disabled at zero, shrinks to regular guard margin at the end of the active timing window. Additional 101,000 portable checks passed, native 18/18 actions compiled. Only actual evaluated current animation samples eligible, no forecast-based hit. Any expanded-only contact must still classify Perfect before reward; cannot downgrade to a late block or give invulnerability. First evaluated frame clips to press time. No expanded guard history stacking.

## Replay screen (not a native success forecast)
Matched ten failed timely guard logs to the same-frame actual centerline-gap diagnostics (400 ms window). Using recorded elapsed time and a smoothstep decay, peak 55 covers 1/10 gaps, 70 covers 4/10, 80 covers 7/10, 90 covers 9/10, 100 and 120 also cover 9/10. This is a spatial eligibility screen only; swept overlap, offscreen motion, obstruction, timing and direction still determine outcomes. It does not prove nine parries would have occurred in Unreal.

## QA severity
High previous playtest feel defect confirmed; this candidate is a design choice intended to improve parry accessibility. Medium residual: a large virtual envelope may cause an interception to look visually distant; tune with user, distinguish real and assisted hits in logs. Boundary checks use conservative radius at interval end, and first-frame assist works from measured current guard rather than reconstructed pre-input pose. Actual successful hit behavior and performance still need user acceptance, no new critical issue established. Previous recovery-gate reproduction was addressed in a6dd2f1, but no matched native outcome proof. Stable baseline retained; no fresh whole-system score until controlled retest.
