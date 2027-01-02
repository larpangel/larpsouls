# Blade bind input timing QA — dc9e7a4 (2 January 2027)

Target: `alice/contact-lab-blade-bind-test`, exact commit dc9e7a47d56d8f6ea6d926d48da99b463c40e684. Exact portable header Git blob 36e309fc6ef618c20c94b0215068c5026113d9c6, verified against local bytes. GCC 14.2 C++17, -O2 -Wall -Wextra -Werror. UE and laptop untouched.

## High — press counts depend on the input timestamp resolution

Confirmed in portable model; UE-specific input event delivery has not been tested. `ConsumeBladeBindEdge` passes `GetWorld()->GetTimeSeconds()` to `Contest::edge`. Distinct input edges can be dispatched with frame-level timestamps. The 85 ms minimum accepted-press gap interacts with frame quantization. Prior cross-FPS tests replay identical exact edge timestamps; they did not round edge arrival times to frames.

Adverse test: 1.4 game-second bind, Warden 6.5 CPS, initial phase offset (k+0.5)/(1000*cps), 40 ms hold, every physical down/up delivered in original order, seed k=0..999. Compare exact event times versus timestamps ceil(t*fps-1e-10)/fps; enemy clock unchanged. Test player rates 5,6,7,8,9,10,11,12,14 CPS at 15,30,60,120,240 FPS. No coalescing, input loss, lag, or platform claims.

| FPS | Winner/tie outcome changes / 9000 | Count changes / 9000 |
|---:|---:|---:|
| 15 | 4667 | 5800 |
| 30 | 633 | 3633 |
| 60 | 1400 | 1950 |
| 120 | 208 | 1475 |
| 240 | 104 | 283 |
| All | 7012 / 45000 | 13141 / 45000 |

The 11 CPS stress case is most concerning at the intended 60 FPS cap: count changes in 1000/1000 phases, winner/tie changes in 983/1000, mean accepted player count falls by 6.766 (6–8 fewer). At 240 FPS the same input changes count in only 46/1000 and never changes the result. At 15 FPS, 10 CPS loses seven accepted presses in all 1000 phases. The effect is a beat-frequency interaction between the cooldown and quantized timestamps, not a contradiction of deterministic exact-timestamp tests. Modest 6/7 CPS cases also change winner/tie near the deadline.

**Fairness score:** 84.42% observed outcome invariance over this intentionally adversarial 45,000-case grid, 84.44% at 60 FPS. This is not a weighted gameplay score or a live measured failure rate, and does not supersede the separate d0114cd geometry score of 88/100. Critical: none observed; medium/low/very-low: no new findings this run. Animation/contact integration and actual input delivery remain unverified.

## Candidate correction (test-only)

Preserve distinct rising edges, prefer physical event timestamps rather than rounded world frame time, and avoid an 85 ms hard adjacent-edge gate linked to frame clocks. A bounded burst-tolerant counter or total bout quota can avoid aliasing while suppressing repeated held callbacks. In a separate QA model (not implementation), accept each distinct rising edge before deadline, subject to `1 + floor(duration/.085)` total press cap. Same 45,000 cases: 1679 outcome changes (96.27% invariant), compared with 7012; 11 CPS at 60 FPS: zero outcome changes and mean -0.183 presses. End-of-window quantization remains; solve it with event timestamps or a defensible bounded reconciliation rather than claiming perfection. Validate actual UE event timestamps, pause/dilation, held-key suppression, frame spikes, last-frame presses, and cancellation before selecting a fix. Avoid treating this candidate as a gameplay change.

No game source, baseline, assets, or laptop changes.

### Minimal reproduction

For each of the rates/fps/seeds above:
```cpp
Contest c;
c.start(0, 1.4, 6.5, k);
for (double t=(k+.5)/1000/cps; t<1.4; t+=1./cps) {
  c.edge(true,  round_to_frame(t));
  c.edge(false, round_to_frame(t+.04));
}
c.update(2.4);
// round_to_frame(x) = ceil(x*fps-1e-10)/fps.
// Compare to identity round_to_frame.
```
For listed rates the hold ends before the subsequent press (minimum period 71.4ms). When testing the candidate model, preserve prior `held` state, update AI using the same clock, accept new down edges only until the global per-bout cap. All source blobs are pinned.
