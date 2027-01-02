# Adaptive guard interpolation and trace QA — 6bdb20e

2 January 2027, independent cloud-only QA of exact Dot test branch 6bdb20eb780725cfdd30f309060a4d7afe9b8c30. Original AliceGPT branch remains d0114cd. No implementation or laptop changes.

## Medium — compounded guard acquisition smoothing

Exact `animation_timing.hpp` compiled with GCC 14.2, C++17, strict warnings; header Git bytes verified. Source `LSSwordAnimInstance.cpp` uses exponential target response 16/s and independent overlay weight 14/s, then multiplies the latter by authored guard weight. `PreparePlayerGuard` forecasts up to 140ms with bounded 22 virtual-unit target displacement. This creates smooth entry but can underreach a short-horizon prediction.

Ideal fixed step calculation: target response `a=1-exp(-16*t)`; overlay response `b=1-exp(-14*t)`; ideal incremental correction `a*b`, with authored guard weight assumed 1 and a linear translation approximation. These are not actual evaluated UE IK distances, and frame sample delays or joint constraints can further reduce them.

| Lead | Ideal correction fraction | Full 60 FPS steps before deadline |
|---:|---:|---:|
| 25ms | 9.74% | 4.87% |
| 50ms | 27.72% | 27.72% |
| 75ms | 45.43% | 39.79% |
| 100ms | 60.13% | 60.13% |
| 140ms | 76.77% | 74.52% |
| 200ms | 90.09% | 90.09% |

Example: an ideal 22-unit target shift at 50ms would only yield roughly 6.1 units in the simplified compounded model; an already fully-ramped guard or changing target has different behavior. This is a design warning about initial acquisition latency, not proof that any live game parry will miss. The closed-form constant-target frame independence tests still pass.

Recommendation: instrument the target and actual hand from consecutive frames, distinguish guard entry from established tracking, and compare one response filter versus two while retaining measured collision authority. Prefer early target acquisition and bounded interpolation rather than forcing a hit or adding arbitrary snap movement. Validate actual wrist error and pose reach at 30, 60, and 120fps; no runtime score assigned. A narrower forecast horizon must not itself mint contact.

Reproduce: for each lead t and each frame fps, start p=w=0; for every completed game-time frame `dt=1/fps`, update `p+=(1-p)*smooth_alpha(dt,16); w+=(1-w)*smooth_alpha(dt,14)`; print p*w and ideal `smooth_alpha(t,16)*smooth_alpha(t,14)`. Test rates 15/30/60/120/240.

## Medium — explicit action ownership in telemetry before training

Trace schema has `actor`, `other`, and one `serial`. `player_swing_start` uses the player's slash ID; `enemy_swing_start` uses the enemy duel ID; `steel_commit`, `guard_perfect`, `guard_late_steel` use the **enemy** serial while the first actor is the player. This is recoverable with event-specific rules, but a uniform key (actor,serial) would correlate a steel outcome to the wrong pose sequence.

Synthetic reproducible fixture based on exact call forms: player 101 has slash serials 1 and 2, enemy 202 has duel serial 1. During player slash 2, steel_commit is actor101/other202/serial1. Naive (actor,serial) links player slash 1; correct enemy action is (202,1), and the contemporaneous player action is (101,2). Parser currently only extracts records; no failed learner or actual dataset has been observed. Guard-plan target error is a **pre-correction request** and docs already distinguish it, not a verified post-IK error.

Recommendation: schema v2 with explicit serial_owner or separate player_action_id/enemy_action_id, plus frame/sample interval identifiers and run ID to support correct offline joins; retain observed/pre-correction vs predicted fields and measured/committed/resolved outcome distinction.

## Severity summary
Critical/high: no new confirmed findings; existing initial-overlap and global ordering concerns remain open. Medium: two source-backed test/data-quality risks above. Low/very low: no new findings. Original 88/100 offline geometry score unchanged. This run covers specific virtual timing math and schema semantics only. No native UE compile or real playtest.
