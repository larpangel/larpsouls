# Independent combat QA — d0114cd

**Reviewed:** 2027-01-02, 17:34 China time. **Exact experimental commit:** `d0114cdfda5fb8e63e63d30d5372d3207f499996` on `alicegpt/contact-lab-v1`. Accepted rollback `85c32932457056cb8a3049e83062ea0d1cb95066` (`baseline/combat-v1`) remains untouched. This is a report only; no changes to the experimental implementation, assets, live game, or baseline.

## Executive verdict
**88/100 provisional offline QA**, not an in-engine playability rating. Geometry 35/35, response/ordering 17/25, authored-motion/edge proxy 16/20, portable regressions 20/20. The weighting is an engineering judgment: geometry and established regression tests are excellent; the contact-response integration has a demonstrable initial-overlap gap and a code-derived timing risk. Wrist/offhand visual fidelity, full UE link, frame cost, and gameplay acceptance remain unscored. **Critical: none observed. High: one reproducible response issue, one code-derived integration risk.** Do not redesign a promising solver just to chase a perfect score.

### Confirmed independent results
All 54 downloaded test and header source blobs were checked against exact Git object hashes. GCC 14.2 C++17 -O2; Linux cloud, not an Unreal runtime. Re-executed contact (5,868), enemy-reflex (36), steel-pair (336), blade sweep (174,747), charge modes (75,826), charge edges (30), armed enemies (8,492), evade (12,041), impact (30,030), knockback (129,600), movement (2,037), combined scenarios (24), technique (1,055), HUD/boss/regen/hit-reaction/projectile/parry assertions. All functional assertions passed after supplying the existing CSV fixture and HUD math header; strict GCC HUD build has a pre-existing style warning (see Very low). No implementation modification.

| Independent geometric test | Result |
|---|---:|
| 2,400 randomized static tapered hull pairs | 1,034 overlaps; zero missed; zero false positives beyond 0.001 cm tolerance |
| 2,000 moving pairs, 30/60/120 FPS | 1,028 dense witnessed contacts; zero missed; zero unconfirmed impacts |
| Moving pair status/TOI swap and interval split | 0 mismatches; 0 losses; max swapped time difference 6.66e-16 normalized |
| Solver budgets, moving pairs | 0 unresolved, 0 invalid, avg 7.22 narrow probes, max 86 of 96 |
| Edge quality bounds | 0 nonfinite/out-of-range scores |
| Recorded round replay | 7,371 windows; 454 responses, 454 witnesses; 0 misses/unresolved/split losses; 144/144 controlled stations |

Independent hull reference built the documented diamond rings and used every vertex-triple normal and every cross product of vertex-pair directions (a superset of convex SAT axes). No production `tapered::separate` or production Hull in the reference. Seed `std::mt19937_64(0xC0B47)`; randomized uniform scales .55–1.65, axes and rotation up to ±2.05 rad, per-axis travel ±30 cm; half the pairs centered around an intentionally close contact. Moving witness sampled 129 times, with enclosing-radius rejection; every reported impact also checked against the independent static reference at its exact returned time and tolerance. Sampling cannot prove absence of every possible intervening contact.

### Authored movement and edge quality (reproduced locally recorded poses)
Private pose audit from existing accepted animation data, SHA256 `e7fdb56e5dd98e0955f1c2b97e619721692ddf34691723a9681f354c7b6eaac0`; only four 101-frame clip measurements were used in private cloud test. No pose data was published.
- Re-ran `sword_orientation_audit.py`, `sword_replay_test.cpp`, `tapered_steel_test.cpp`, and `fit_edge.py`.
- Tapered replay: seven rolls × 7,371 = **51,597** recording windows; all seven had 0 witnessed misses, 0 unresolved, 0 lost splits. At +5°, 429 closing responses, 7 initial overlaps, 425 dense witnesses.
- Reproduced original A held-out body quality 71.22 → 76.51; steel 48.49 → 47.60; equally weighted 59.86 → 62.05. Idle forward-point cosine 0.842. B and A_Med retain their original roll.
- Independently generated 600 novel target positions per clip using NumPy seed 20270102, lateral [-65,65] cm, forward [70,200] cm, height [85,135] cm, lateral/forward movement up to 120/100 cm/s, same sample for all angles. Motion-relative edge scores were computed at first capsule-proxy entry, preserving original baseline target membership (lost hits count zero).

| Clip | Roll | Fixed-target quality | Common-hit delta | Hits lost vs original |
|---|---:|---:|---:|---:|
| A fast | 0° | 72.85 | 0 | 0 (550 hits) |
| A fast | +5° | 77.42 | +4.63 | 1 |
| A fast | +10° | 81.31 | +8.63 | 3 |
| A fast | +15° | 84.58 | +12.01 | 4 |
| B fast | 0° | 72.69 | 0 | 0 (215 hits) |
| B fast | +5° | 71.61 | -0.72 | 3 |
| Heavy A | 0° | 92.39 | 0 | 0 (552 hits) |
| Heavy A | +5° | 92.00 | -0.39 | 0 |

**Recommendation:** retain the conservative +5° only on A for now. The new holdout confirms the benefit and the costs of bigger adjustments; optimizing only body proxy would be misleading. This says nothing definitive about in-engine IK or visual comfort.

## Ranked faults / risks
Severity is consequences, not confidence; entries marked "risk" require live reproduction. Critical = catastrophic/fundamental break; High = materially undermines contact or combat correctness; Medium = noticeable or plausible limitation; Low = minor; Very low = cosmetic/maintenance.

| Rank | Status | Finding / reproduction | Suggested remedy (for AliceGPT; no code changed) |
|---|---|---|---|
| Critical | None observed | No crash or foundational geometry miss in the offline test sample. | Keep testing, don't invent defects. |
| High | **Verified model + source behavior** | Initial overlap ignored even while blades continue moving inward. Unit test two aligned tapered blade proxies at initial lateral separation 4.9, 4.0, 1.0 cm, one moves inward 2 cm per 1/60s: `edgeSweep` returns Overlap (2), time 0, closing 35.6643; `respond` returns Rest (0). At 6 and 5.1 cm, Impact/response are correctly produced. Live `FindSteel` only accepts Impact. The first active sample can inherit overlap from windup, and sustained overlap can therefore be ignored. 7 initial overlaps in authored +5 replay; at least 66 of our 1,028 witnessed moving cases were initial overlap rather than newly entered impacts. | Treat entering active-window overlap as distinct state: bounded separation/re-query or contact hold if closing, with per-swing dedup and no repeated clash/impulse when separating. Validate held contact, overlap caused by clipping, separation/re-entry. Do not indiscriminately turn every resting overlap into a clash. |
| High | **Code-derived risk, unverified in UE** | Cross-actor damage ordering: `AfterActors` dispatches `Bridge->SampleSlashAfterActors` before looping `Think/Sample` for enemies. If an enemy would hit earlier within a shared frame but a later player hit kills/disables it, the earlier contact may disappear. Two actors' individually clipped samples are not a globally chronological candidate batch. | Reproduce at 15/30 FPS using two actions whose valid contacts are in the same frame but separated in time; record time and HP for both. If incorrect, stage immutable candidates and resolve in shared absolute-time order with deterministic tie handling. Preserve perfect-parry and cast ledgers. |
| Medium | Known limitation / test gap | Arm target reach clamp, elbow/wrist limits, visual mesh lag, two-hand grip, and body/scenery clearance of corrected hand targets not established in engine. Offline arc fit good does not certify wrist trajectory. | Instrument p50/p95/max hold wrist error, angular error, offhand error, and penetration after correction. Compare stationary/moving, FPP/TPP, A/B/heavy, guard/attack, 15/30/60/120. Report actual contact frame and subsequent separation; compare baseline authored path. |
| Medium | Known scope boundary | Round/extended body hit proxy remains different from tapered steel profile; edge score diagnostic only. Inactive swords, terrain and body contact do not yet have one fully unified arbitration path. This is intentional phase scope, not a newly measured regression. | Keep separate until stable; use explicit coverage checklist, then introduce only one contact category at a time. |
| Low | Measured trade-off | A +5° holdout loses 1/550 original body proxy hits; steel held-out mean drops 0.89 points. Body quality improves by 4.57 points in novel sample. | Keep +5°; check real animation, not just optimization score. Avoid increasing angle simply because the body metric likes it. |
| Very low | Confirmed pre-existing | GCC -Werror flags misleading indentation in LSHudMath.h line 52 (two ifs on one line); test passes with only that warning demoted. No experimental behavior fault. | Style cleanup later, not a priority. |

## Follow-up test matrix
1. Full UE5.9 module link on an isolated experimental checkout, without modifying or restarting accepted v1. Verify no new native warnings/errors relative to baseline.
2. Run isolated arena 15/30/60/120 FPS; use `ls.SteelClash 2`, `ls.EnemyGuardMS -1` and 55, compare `ls.TaperedSteel 1/0`, `ls.EdgeRoll 5/0`. Keep original authored assets. Check stage gates, hit/clash/projectile ordering, parry stun and health.
3. Compare visual blade and actual simulated blade at collision, hold, and release; measure wrist/offhand errors and corrected path clearance. Do not judge pose by one static screenshot.
4. Re-run independent randomized geometry and original replay for each new experimental commit. Record hashes and failures, keep results attributed to tested revision. No source edits or automatic merges.

**QA boundary:** source and test-only data read from exact hashes. Existing stable branch and laptop playtest left untouched. This report is for AliceGPT to cross-check and implement any chosen fixes separately. No real-world injury model; these are game mechanics and abstract hit volumes.
