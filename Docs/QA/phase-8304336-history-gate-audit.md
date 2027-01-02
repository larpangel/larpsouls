# Independent retimed phase and history-gate audit

2027-01-02 21:06 China time. Dot experimental branch pinned at `83043361a487b7933177bfe6b26a5927db65eded`. AliceGPT branch unchanged at `d0114cdfda5fb8e63e63d30d5372d3207f499996`. No native run or laptop access; Angel explicitly away. All checks used exact GitHub source blobs in isolated cloud scratch. No source implementation changes.

## High – history eligibility truncated by current active-window gate
Code-derived and portable reproduced. `FindSteel` exits at `if(!Span ... )continue;` before the separate measured-history fallback. Consequently an opponent still committed but just past its current steel window cannot be matched against one of its otherwise eligible retained poses, even if the current player is still in the steel window. Similarly, current player `Active` is required even when history would have supplied its earlier valid pose. This is narrower than the proposed adjustable two-sided temporal forgiveness setting.

Reproduction: same committed, unspent virtual action; historical phase .34, current previous/end .38/.40, allowed interval .02–.36, history age 1–200ms, slider 200ms. Exact `history_sample` accepts all 200; exact `blade::clip` returns no current span in all 200, causing early exit before spatial query. This is a gating reproduction, not proof that all 200 would also intersect or be eligible in native Unreal. Earlier live logs did show two successful rewinds (50 and 100ms) under overlapping current action windows. 

Suggested change: keep strict instantaneous queries gated by current overlap; run a separate measured-history-only path when the *current* side is active and the *historical* side is still committed but in recovery of the same action, subject to age, obstruction, continuity, same actor/action, and no prior accepted damage. No retroactive body hits or changes to actual input timing. Explicitly test both directions and slider zero.

## Medium – retimed clock sensitivity to irregular frame advances
Native `rate_for_step` uses the preceding observed game dt as the estimate for the next step. Independent scalar playback model randomized normal clip open .15–.26, phase width .12–.18, total .7–1.65s, 30/60 FPS. The target active time is 42% of duration. 20,000 cases each:
| Clock pattern | Total-time absolute error p95/max (ms) | Active-time absolute error p95/max (ms) | Active error >50 ms |
|---|---:|---:|---:|
| Constant delta | 0.000 / 0.000 | 19.735 / 25.044 | 0 |
| Uniform ±40% jitter | 18.916 / 71.107 | 29.796 / 77.841 | 86 |
| Jitter with 3.5% chance of 3x frame | 48.707 / 297.870 | 53.934 / 304.303 | 1166 |
The active estimate treats within-frame progression linearly; boundary discretization is expected. This is not a native engine timing measurement. Severe hitches may also trigger deliberate continuous-motion rejection. Candidate's nominal 504ms active duration at 1.2s is an intended animation clock target, not guaranteed exact measured live duration.

Suggested test: report actual montage active start/end timestamps at both 30 and 60 FPS and irregular frame time. Keep existing motion safety checks; consider an elapsed-time authoritative curve or phase-boundary correction if deviations matter.

**Score:** no new global numeric score; previous 88/100 offline baseline remains provisional and not comparable to an unlinked candidate with major live behavior changes. High regression coverage gap above, medium timing sensitivity; no new critical issue established. Candidate retains existing guard-pose scoring and slider design pending user-requested native compilation. No raw pose assets shared.
