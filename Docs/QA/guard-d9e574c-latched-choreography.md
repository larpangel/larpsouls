# Guard jitter and simultaneous animation choreography
2027-01-02 20:38 China time. Original AliceGPT branch remains d0114cd. The previous live patch 9fbf357 compiled and ran; the separate experimental candidate d9e574c compiled (9 native actions). Stable source untouched. No raw pose data transferred.

## Verified live finding
9fbf357 playtest: 66 enemy and 42 player starts, 11 measured guard contacts, 10 committed steel responses, 6 bind starts, 4 perfect guards, 6 late steel guards, 27 failed body blocks (16 within advertised 250ms). Seven guard contacts used the declared virtual tolerance. Three future forecasts; zero normal measured-tolerance logs at the snapshot. This is uncontrolled gameplay; denominators are not comparable rates.

**High – user experience**: directional defense remains unreliable and the user reports visual jitter. Logs corroborate repeated targeting (381 plans, mean pre-correction gap 34.84 virtual units, 38 maximum target shift); this does not measure perceived jitter directly. Verified full damage on failed blocks. No critical finding established.

## Candidate review
d9e574c latches a component-space guard target per incoming actor/action, uses a bounded authored guard reference and no repeated target pursuit. Guard-only measured tolerance uses 4 virtual units. Mutual normal authored A/B clips can choose a one-time small local visual rig adjustment from a bounded future near-contact; no hypothetical contact awards damage reduction, bind, or hit. Actual draw/pose sample and obstruction checks remain authoritative. Portable exact-source tests: 629,318 checks (100,000 new envelope checks), native compiled. Visual and outcome acceptance pending. Compare with `ls.GuardPlanLatch 0`, `ls.ClashChoreo 0`, `ls.GuardAssistRadius 0`.

**Medium – remaining risk:** latch fixes frame-to-frame forecast chasing, but a large change in the relative positions after planning may invalidate the static target. Test moving guards, target handoff, RMB release/repress, and both authored directions separately. Choreography candidate is a heuristic, not trained AI; actual collision success remains unverified. Monitor frame cost and avoid rewarding forecast alone. Previous provisional 88/100 baseline not upgraded without matched comparative native test.
