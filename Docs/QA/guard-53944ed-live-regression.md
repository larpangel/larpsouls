# Directional guard: live regression and candidate review

2027-01-02 20:07 China time. Original experimental source `d0114cdfda5fb8e63e63d30d5372d3207f499996` unchanged. Stable checkpoint unchanged. Native laptop playtest was explicitly requested by Angel; this report does not change any source or running game.

## Evidence (native 688d082)
- Actual 250 ms timing setting; 30 body-block events, 21 within the advertised timing window, two actual perfect parries (234 and 160 ms, both enemy C_1).
- Snapshot: 113 enemy swing starts, 78 player swing starts, 69 incoming body damage events, 10 confirmed steel commits, seven bind starts, nine measured guard contacts, two perfect guard outcomes. The denominators are heterogeneous, not a controlled success-rate estimate.
- 272 sampled guard plans: mean pre-correction gap 24.61 virtual cm, maximum 64.94; 118 exceeded original 22-unit translation cap. The current trace does not assign attack direction explicitly. Angel specifically reports left-originating slashes are very difficult to intercept.

## Severity 
**High (feel/advertised timing; verified in live play):** timely RMB frequently produces a body-block without actual virtual blade interception. The code intentionally requires measured contact for perfect; do not fake a contact. Confirmed timing mismatch is for usability, not a demonstrated collision-integrity defect.

**Medium (remaining):** larger pose envelope may reach a joint clamp or appear unnatural; requires native visual test of both attack clips and both sides, no assumed improvement. Held guard / reaction and bind poses must preserve their priority. Trace ownership ambiguity from prior report is unchanged.

## Candidate 53944ed
Changes presentation only, widening the authored virtual guard correction and prioritizing quick acquisition, retaining measured contact and body fallback. Single acquisition target filter removed, subsequent tracking and overlay smoothed. Guard-specific bounded IK differs from normal steel reaction. Reported exact-source portable MSVC tests: 410,318 checks passed (100,300 new; 310,018 existing). Candidate is not yet natively linked or visually accepted.

Independent fixed-step scalar blend envelope (ideal stationary goal, *not* evaluated arm accuracy):
| Elapsed | Previous response including authored guard raise | Candidate |
|---:|---:|---:|
| 25ms | 4.4% | 44.5% |
| 50ms | 24.9% | 83.5% |
| 75ms | 45.4% | 93.3% |
| 100ms | 60.1% | 97.3% |
| 140ms | 76.8% | 99.4% |
| 200ms | 90.1% | 99.9% |
No score uplift until controlled native retest. Prior offline baseline 88/100 provisional; this is not a new whole-system score. Use `ls.GuardPoseResponsive 0` to compare former pose behavior with the same rules. 
