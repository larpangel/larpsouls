# Independent QA — directional guard families and contact presentation

Checked 2027-01-02 22:37 China time. Exact source `fd0bef862d7de4b2b69b6d50ecb265c7c4c08a55`. AliceGPT source `d0114cdfda5fb8e63e63d30d5372d3207f499996` unchanged. Diff from f58630f: six paths, presentation/selector and portable tests only. No laptop access, game launch, asset use, source implementation changes or merge in this scheduled run.

## Results

- Verified Git blob hashes for 10 exact portable files; GCC C++17 `-O2 -Wall -Wextra -Werror` adaptive guard and animation timing suites passed, including 100,000 high-guard preference/weight checks and 100,008 newly added family/contact presentation checks.
- Independent seed `0xfd0bef8`: 100,000 virtual left-to-right line paths in random translated/rotated defender coordinates correctly selected high guard in unknown and B-crossing cases; 100,000 corresponding mirrored paths selected normal guard. 100,000 randomized out-of-range weights and contact-blend ages remained bounded and monotone; malformed nonfinite inputs rejected. Contact blend settled by 66.667/66.667/58.333/55.556/58.333 ms at 30/60/120/144/240 FPS respectively (55ms nominal; expected one-frame quantization).
- Scope score: **100/100** for tested left/right straight-path selectors, valid prefix mapping and scalar visual blending. Not a hit-rate or a rig-quality score; previous overall 88/100 remains provisional. Angel reported the playable update feels much better; this pass did not rerun native visual checks.

## Severity-ranked findings

| Severity | Finding | Confidence / proposed next step |
| --- | --- | --- |
| Critical | None demonstrated | Scope limited |
| High | None newly demonstrated | Strict active-phase and measured-contact gates unchanged |
| Medium | A-named clips still force high guard even if a strong opposite geometric path is supplied; endpoint-only predictor misses a curved virtual path whose endpoints coincide | 100,000/100,000 constructed cases of each limitation. This is deliberate A-family fallback / current two-sector architecture, not a measured regression. Future data-driven sector classifier should inspect intermediate trajectory samples relative to defender and use family only when geometric evidence is ambiguous |
| Low | High contact visual target is fixed world-space for the short reaction; movement/turning could make the visible pose less stable | Source review; compare native moving and stationary contact traces before adjustment |
| Very low | Prefix convention recognizes any A/B suffix rather than a fixed enumeration | Intended extensibility; document naming convention |

## Reproduction (independent test)
```cpp
// 100000 trials seed 0xfd0bef8: random defender origin/yaw,
// transform a left-side start [-100,-40] and right-side end [20,80]
// into world, project positions back on defender right vector.
assert(prefer_high_guard(false,false,start,end-start));
assert(prefer_high_guard(false,true,start,end-start));
assert(!prefer_high_guard(false,false,-start,start-end));
assert(!prefer_high_guard(false,true,-start,start-end));
// Expected future architecture limitation: named A overrides strong right.
assert(prefer_high_guard(true,false,-start,start-end));
// For a curved path (center -> left -> center) endpoints alone cannot detect it.
assert(!prefer_high_guard(false,false,0.,0.));
```
For blend, sample `guard_contact_visual_blend(frame/FPS)` until 1.0, ensuring monotonicity, 55ms nominal and max frame quantization. No physical sword advice; all inputs are fictional virtual game-animation coordinates. Native manifold, IK visual acceptance, contact timing and audio still require matched user trials.
