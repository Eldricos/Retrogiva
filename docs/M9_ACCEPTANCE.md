# M9 acceptance — 2026-12-02

M9.1–M9.10 accepted on tested Windows hardware. Tested implementation revision 93e512a6f8d4a54f0dd8e43ac276c615c2e45ded (inferred from preceding test sequence, owner did not explicitly supply SHA). CI run 47022562436 independently verified successful during uncapped acceptance. M9.9 owner 10/10 quality checks and M9.10 11/11 uncapped presentation checks passed. Final 13/13 functional regression checks reported PASS: four native validators (filesystem, codec, scene, vertical slice), ten repeated save/load/restart cycles, weapon reload and moving elevator restore, no phantom movement audio, mute/ambient preference preservation, transactional invalid save rejection, legacy diagnostics, clean exit/relaunch. Four controlled performance tests accepted from supplied telemetry, completing 14/14 final checks.

## Stationary performance baseline
31 approximately one-second SCENE_TIMING records per configuration (124 total). All samples retained. Arithmetic means of interval-reported metrics, not per-frame percentiles. Default third-person spawn, eye 0.850,1.602,3.680, direction 0,0,-1; feet approximately 0,0.002,2. VSync off, lights/maps on, audio three voices, FX 120 live, collision 624 triangles, zero mechanism rebuilds and recorded audio/particle drops. No camera movement. Hardware CPU/GPU/RAM, driver, thermal state and exact window mode not independently documented. No GPU timestamps or per-frame latency distribution.

| Metric | P1 640x480 off | P2 640x480 on | P3 800x600 off | P4 800x600 on |
|---|---:|---:|---:|---:|
| Samples | 31 | 31 | 31 | 31 |
| Mean FPS | 398.548387 | 394.709677 | 386.806452 | 354.870968 |
| FPS min–max | 352–418 | 359–404 | 356–403 | 321–361 |
| Mean frameMs | 2.502129 | 2.526032 | 2.578903 | 2.813355 |
| Mean queueMs | 0.790387 | 0.730000 | 0.770419 | 0.904452 |
| Mean endFrameMs | 0.592226 | 0.580613 | 0.645097 | 0.638258 |
| Mean fenceWaitMs | 0.020742 | 0.020290 | 0.020226 | 0.020161 |
| Mean renderPresentMs | 0.295903 | 0.291194 | 0.308484 | 0.304710 |
| Draws | 611 | 588 | 611 | 588 |
| Nodes | 260 | 250 | 260 | 250 |
| Rooms | 6 | 6 | 6 | 6 |

Visibility toggle labels are off/on. Pixel count +56.25%, FPS at visibility off -2.95%; on -10.09%. Visibility enabled reduces draws 3.76% at spawn but observed FPS -0.96% at 640x480 and -8.26% at 800x600. Prior manual mission comparison +32.4% mean FPS with visibility enabled, not matched workload. P4 higher queue time merits repeat alternating runs with temperature/clock tracking; no causal CPU/GPU bottleneck established. Retain synchronized gameplay default. See M9_INTEGRATION.md for prior mission baseline.

## Closure
No reported blocking defects. Remaining limitations: linear slice, room-local navigation, synthetic lightmaps, melee-range enemy archetype, single-slot grounded saves without concurrent writer/power-loss guarantee, no leak instrumentation or GPU timestamps, hardware acceptance limited to tested Windows configuration. M10 priorities: repeatable benchmark tooling with per-frame statistics, profiling, draw submission and moving mechanism BVH scheduling, visibility cost/benefit, packaging and production readiness. No implementation of M10 authorized by this acceptance record.
