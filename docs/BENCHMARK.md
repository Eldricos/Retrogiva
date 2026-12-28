# M10.1 — Automated benchmark infrastructure
Initial increment: stationary gameplay spawn benchmark. M9 baseline in M9_ACCEPTANCE.md. No changes to normal gameplay defaults.

```powershell
.\retrogiva.exe --benchmark vertical-slice.glb blender-avatar.glb 640x480 off 10 30 P1.csv
.\retrogiva.exe --benchmark vertical-slice.glb blender-avatar.glb 640x480 on 10 30 P2.csv
.\retrogiva.exe --benchmark vertical-slice.glb blender-avatar.glb 800x600 off 10 30 P3.csv
.\retrogiva.exe --benchmark vertical-slice.glb blender-avatar.glb 800x600 on 10 30 P4.csv
```

Arguments: scene, avatar, resolution, visibility, warmup seconds (0–60), measurement seconds (1–120), new CSV filename. Benchmark overrides INI with late90s preset, windowed 1x, VSync off, default gameplay camera and features, no interactive gameplay input. Escape or close aborts without a successful report. Alt+Enter aborts if fullscreen detected. Keep window focused and unchanged; do not resize or minimize. Actual presentation mode is reported by existing GPU_PRESENT log; fallback may cap FPS. Audio availability reported by existing startup logs. Output CSV path must not already exist; single writer assumed. A write failure may leave partial CSV. No per-frame console printing or disk IO in measured region. Up to one million samples in RAM, write after measurement. Each frame starting after warmup is included through first completed frame crossing measurement deadline. CPU wall time frame duration excludes the tiny inter-frame recorder overhead; FPS is 1000 / mean frame duration, not exact wall-clock throughput. Percentiles nearest rank; 1% low is reciprocal of mean of slowest ceil(N/100) frames. CPU fence/present measurements overlap their containing stages as documented in M9. No GPU timestamps. CSV raw frame records plus stdout summary; capture stdout separately with Tee-Object. This first increment measures stationary spawn, not moving route, and does not reproduce manually enabled T telemetry overhead. Do not equate directly to M9 interval averages. Next increment: machine-readable metadata, comparison runner, additional controlled workload and interruption handling. CTest viewer.benchmark covers parsing, stats and CSV. Hardware CI and benchmark execution pending.

## Initial Windows hardware baseline — 2026-12-02
Owner supplied P1–P4 CSV exports, 45,096 sequential frame records. Tested revision inferred as 295eeb4 from preceding instructions; no startup logs or build SHA supplied. CI independently verified successful: 47029182674 Resolution/visibility inferred from test filenames and matching constant draw/node counts. No samples removed. FPS is reciprocal mean recorded CPU frame duration; sums exclude inter-frame overhead and do not establish actual wall-clock throughput.

| Metric | P1 | P2 | P3 | P4 |
|---|---:|---:|---:|---:|
| Frames | 11666 | 11348 | 11498 | 10584 |
| Sum frameMs | 29657.4235 | 29870.0971 | 29828.2629 | 29545.8878 |
| FPS | 393.3585 | 379.9117 | 385.4733 | 358.2224 |
| Mean frameMs | 2.542210 | 2.632190 | 2.594213 | 2.791562 |
| P50 | 2.3838 | 2.4818 | 2.4846 | 2.7362 |
| P95 | 3.3911 | 3.4407 | 3.2919 | 3.5725 |
| P99 | 4.2857 | 4.3373 | 4.3833 | 4.6360 |
| Max | 21.9802 | 6.9483 | 19.4472 | 7.8210 |
| 1% low FPS | 204.6963 | 203.1286 | 193.8333 | 187.4754 |
| Mean queueMs | .879795 | .770252 | .801684 | .899012 |
| Mean endFrameMs | .596524 | .635299 | .647455 | .644339 |
| Mean fenceWaitMs | .020430 | .020944 | .020522 | .020337 |
| Mean renderPresentMs | .297008 | .328055 | .307417 | .308365 |
| Draws | 611 | 588 | 611 | 588 |
| Nodes | 260 | 250 | 260 | 250 |
| Rooms | 6 | 6 | 6 | 6 |

Initial export validation accepted. Single runs only; no causal bottleneck inferred. M10.1 remains in progress: metadata, true wall duration, runner, additional controlled workload and interruption handling pending. Hardware specifications not supplied. No gameplay code changed.

## Second increment — schema 2
Optional trailing `spawn` (default) or `sweep`. Sweep rotates the normal gameplay camera at the spawn, one revolution per ten seconds of measured wall time, with collision-aware camera and stationary player; not a traversal/combat replay. Warmup retains original yaw. For 30-second measurements three revolutions are requested. CSV appends elapsedMs and yaw. JSON sidecar reports actual wall interval from first recorded frame start to last recorded frame end, processing FPS and inter-frame overhead, configuration, requested/accepted presentation, asset fingerprints, GPU driver name as reported by renderer, OS, logical CPUs, RAM and audio availability. Immediate mode required; focus loss after acquisition, fullscreen, minimize, pixel-size changes and unfocused measurement abort. Window changes that revert entirely between observations may escape detection. No overwrite of existing reports under single-writer assumption; failures may leave partial reports. Packaged `run-benchmark.ps1` executes all eight cases, optionally `-SpawnOnly`, `-Repeats 3` alternates configuration order, captures logs and machine.json with packaged commit/executable and asset SHA256, CPU/GPU/driver/OS/RAM and summary.csv. No automatic optimization or GPU timestamps. CI and hardware verification pending. Compare matched workload/schema/configuration and hardware only; use wallFps for overall throughput. 

## Shutdown regression investigation (Windows)
Owner reported complete CSV/JSON but exit -1073741819 (0xC0000005) after first spawn case, preventing matrix progression. Root cause not yet proven. New patch flushes stdout summary, explicitly stops audio and drains shared GPU before local resource destruction on successful benchmark, flushes SDL renderer before GPU idle in 3D destructor, restores synchronized presentation during platform shutdown for unsynchronized runs and logs each benchmark shutdown stage. BENCHMARK PASS means reports written; BENCHMARK EXIT PASS plus process exit 0 means viewer returned after cleanup. Do not ignore nonzero exit. Run a short single case and retain full log, then matrix if successful. If crash persists, last shutdown marker and Windows Application Error faulting module/exception offset are needed. Hardware and CI verification pending.

## Shutdown regression resolution — 2026-12-03
The opt-in immediate-exit experiment (821d0e6) returned exit 0 after reports, audio stop and GPU drain, isolating normal teardown. Enemy instances were declared before SdlSystem but owned AvatarResources that call the renderer during destruction. The scoped EnemyResourceGuard (698c0ce) resets those resources before the renderer dies, including early returns. Owner's Windows/Vulkan RTX 2080 test at 640x480, spawn, visibility off, 2 s warmup / 5 s measurement reported both enemy-resource markers (count=2), BENCHMARK EXIT PASS and exit 0 without the bypass. 1818 frames, wallFps 363.440, processing FPS 366.346, mean 2.730 ms, p99 4.279 ms, 1% low 210.463 FPS. This is a shutdown smoke test, not the final performance baseline. Temporary immediate-exit path removed in 7d94859; shutdown traces retained. Targeted review of viewer/demo renderer owners found no other equivalent ordering issue; not a full memory-safety audit. Final cleanup revision CI and full hardware matrix remain to be validated.

Run the packaged Windows runner from a fresh matching build with the supplied assets and COMMIT.txt:

```powershell
.\run-benchmark.ps1 -Repeats 3 -Warmup 10 -Seconds 30
```

This executes 24 cases (spawn/sweep x two resolutions x two visibility modes x three repeats). Keep the window focused and unchanged, and retain the entire output directory, including machine.json, summary.csv and each CSV/JSON/log. Any nonzero process exit is a failure; do not accept partial matrices as complete. Compare wallFps and tail frame times across matched workloads and repeats.

## Full repeated Windows baseline — 2026-12-03
Accepted owner archive benchmark-20261203-154553.zip: 74 files, 24/24 runs, 296725 sequential frames, 720003.216 ms combined measured wall time. Packaged revision d09ee21380307f0f5a025bb4895f943aba4ce343; executable SHA256 29FDD7DFF36FEDBD3F6204CED3BC97671199274AA832C298A5BC10D8C7907AF9. Windows 10 Home 19045, i7-6700K (4 cores/8 threads), RTX 2080 Vulkan driver 610.74, 32669 MiB reported RAM. Schema 2, immediate presentation, VSync off, 10 s warmup, 30 s measurement, three repeats. CSV counts, finite values, positive frame durations, sequential indices, monotonic elapsed time, frame sum, nearest-rank p99, 1% low, wall FPS, summary and configuration checked; scene/avatar fingerprints consistent. All logs contain enemy cleanup end, shutdown complete and BENCHMARK EXIT PASS; no abort or immediate-exit marker. Completed runner summary implies all native exit checks passed. Windows shutdown regression resolved for this matrix.

Arithmetic means of per-run statistics (draws/nodes are means of per-run frame means; p99 and 1% low are means of per-run metrics, not pooled percentiles):

| Workload | Resolution | Vis | Wall FPS | FPS range | p99 ms | 1% low FPS | Draws | Nodes | Queue ms |
|---|---|---|---:|---|---:|---:|---:|---:|---:|
| Spawn | 640x480 | off | 374.371 | 371.361–379.992 | 4.109 | 213.900 | 611 | 260 | .871 |
| Spawn | 640x480 | on | 349.356 | 321.696–369.869 | 4.478 | 203.122 | 588 | 250 | .933 |
| Spawn | 800x600 | off | 346.111 | 312.763–366.226 | 4.482 | 200.865 | 611 | 260 | .969 |
| Spawn | 800x600 | on | 341.378 | 335.867–346.230 | 4.376 | 202.155 | 588 | 250 | .900 |
| Sweep | 640x480 | off | 365.329 | 341.637–378.721 | 4.450 | 197.437 | 609.024 | 260 | .933 |
| Sweep | 640x480 | on | 598.862 | 567.008–622.834 | 3.349 | 261.820 | 138.661 | 53.312 | .476 |
| Sweep | 800x600 | off | 345.373 | 312.925–383.619 | 4.539 | 200.013 | 609.029 | 260 | .984 |
| Sweep | 800x600 | on | 576.143 | 566.354–585.897 | 3.259 | 272.124 | 139.731 | 53.775 | .465 |

Visibility changes mean wall FPS by -6.68%/-1.37% at spawn and +63.92%/+66.82% in sweep (640/800 respectively). Sweep draw count falls about 77%, queue CPU time about 49–53%; no GPU timestamps, so no definitive GPU/CPU bottleneck attribution. All sweep-on runs beat all matched sweep-off runs. Spawn savings only 23 draws; variability and small sample size limit inference about overhead, especially 800x600. Next: profile visibility traversal separately from submission and consider conservative fallback/caching only after evidence and correctness tests. Sweep is a stationary rotating camera, not traversal or combat. No default changes or cross-engine claims. Hardware baseline accepted; CI not independently checked in this analysis.

## Granular CPU profiling — schema 3
Append five per-frame CPU wall-clock stages to CSV: visibilityMs (selectNodes, including room traversal and node selection), maskMs (subsequent shutter/inventory/combat masking plus small setup), sceneDrawMs (static scene draw-list construction), extraDrawMs (avatar/enemy/particle preparation and remaining queue work), submitMs (beginFrame and draw calls). Existing queueMs contains sceneDrawMs + extraDrawMs; submitMs is outside queueMs. endFrameMs retains its previous meaning. JSON and runner summary include arithmetic per-frame means (meanVisibilityMs, meanMaskMs, meanSceneDrawMs, meanExtraDrawMs, meanSubmitMs). No GPU timestamps: these timings may include synchronous driver work and are not GPU execution times. Extra clock reads only in benchmark mode. Rendering algorithm and workload unchanged. Compare schema 3 runs with each other; schema 2 remains historical baseline. Repeat full matrix using the packaged runner; no changes to command line. CI and Windows validation pending.

### Schema 3 hardware results — 2026-12-03
Owner archive benchmark-20261203-165140.zip, revision 3f11dcf1dd60288da56ef71f4dea40c51f16fcee, same i7-6700K/RTX 2080 Windows 10 hardware. 24/24 runs, 305908 frames, 719989.9876 ms measured wall time. All logs show enemy cleanup end, shutdown complete and BENCHMARK EXIT PASS; no aborts. Frame counts, sequential indices, finite values, positive frame durations, monotonic elapsed time, configuration, schema, new timing means, queue stage sum, frame sum, wall FPS and p99 checked against raw CSV/JSON; no discrepancies within rounding tolerances.

Means of three runs; times in ms, FPS wall-clock:

| Workload | Resolution | Vis | FPS | Visibility | Mask | Scene draws | Extra draws | Submit | End frame | P99 | 1% low FPS |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Spawn | 640x480 | off | 366.799 | .000244 | .000820 | .574201 | .381638 | .858918 | .6278 | 4.328 | 202.704 |
| Spawn | 640x480 | on | 346.056 | .160316 | .000320 | .619915 | .383453 | .830615 | .6187 | 4.521 | 199.399 |
| Spawn | 800x600 | off | 365.691 | .000231 | .000780 | .519034 | .357982 | .853643 | .6759 | 4.291 | 209.971 |
| Spawn | 800x600 | on | 328.169 | .145154 | .000331 | .676157 | .360684 | .827883 | .6800 | 4.641 | 195.473 |
| Sweep | 640x480 | off | 390.636 | .000225 | .000773 | .498942 | .328347 | .846290 | .6235 | 4.285 | 208.117 |
| Sweep | 640x480 | on | 635.450 | .096013 | .000328 | .110640 | .339163 | .229053 | .5522 | 3.079 | 279.982 |
| Sweep | 800x600 | off | 379.459 | .000221 | .000731 | .473707 | .314675 | .846266 | .6786 | 4.361 | 209.280 |
| Sweep | 800x600 | on | 586.763 | .087997 | .000308 | .110777 | .342193 | .235151 | .6263 | 3.147 | 270.169 |

Visibility FPS changes: spawn -5.66%/-10.26%; sweep +62.67%/+54.63% (640/800). Sweep mean draws 609.01->138.97 and 609.03->141.75. Submission cost falls ~73%/72%; static scene draw preparation ~78%/77%. Spawn visibility selection adds .145–.160 ms while only 23 draws are removed; additional gameplay masking is negligible. Static draw preparation also rises in mean at spawn, but varies across repeats; causality not established. No GPU timestamps. Next proposed increment: precompute static room containment eligibility (currently eight corner tests per bounded render node per frame in selectNodes), preserving conservative handling of moving mechanisms, unknown rooms and boundary-spanning nodes; test exact equivalence, then rebenchmark. Avoid approximate camera caching or fallback changes until correctness and benefit established. No algorithm changes in this analysis.

## Static containment caching
Viewer constructs one StaticContainment cache after indoor world build, before frame processing. Cache records the existing eight-corner room containment predicate for each render node using the same .02 world tolerance. Camera-dependent portal traversal and frustum tests remain live. Door/elevator exemption, unassigned/boundary-spanning/unbounded nodes, visibility-off and unrestricted fallback unchanged. Cache is valid only for unchanged static scene/world geometry; portal open state does not invalidate it. Uncached selection retained for diagnostics and equivalence testing; foreign scene/world cache rejected. Existing viewer visibility test now compares masks, node counts, room lists, traversal counts and fallback across camera angles, aspects, room IDs, portal states and moving-mechanism toggles, plus explicit conservative cases. Schema 3 unchanged. CI and hardware measurement pending; rerun matched matrix before claiming improvement.

### Static containment hardware validation — 2026-12-03
Owner archive benchmark-20261203-231334.zip, revision c1d095e32a38ed45e029161fe9a39737ebb64461. Reopened prior schema 3 archive (3f11dcf) for comparison. Both ZIP CRC checks pass, identical asset SHA256 and scene/avatar fingerprints, same reported hardware and configuration. New archive 74 files, 24 runs, 300027 frames, 720005.4069 ms total measured wall time. Checked sequential frame indices, finite values, positive durations, elapsed monotonicity, configuration, queue stage sum, timing means, wall FPS, p99, 1% low and frame sums against CSV/JSON/summary; all passed. All 24 UTF-16 logs show enemy cleanup end, shutdown complete and BENCHMARK EXIT PASS with no abort. Runner completion implies successful exit checks. CI not independently verified.

Mean of three runs (ms except FPS/counts):

| Workload | Width | Vis | Wall FPS | Visibility ms | Scene draw ms | Extra draw ms | Submit ms | P99 ms | 1% low FPS | Draws | Nodes |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Spawn | 640 | off | 367.858 | .000298 | .555065 | .384515 | .878207 | 4.186567 | 224.245 | 611 | 260 |
| Spawn | 640 | on | 325.097 | .135157 | .663770 | .405593 | .898768 | 4.897833 | 182.295 | 588 | 250 |
| Spawn | 800 | off | 341.683 | .000280 | .572395 | .378517 | .919235 | 4.736633 | 188.758 | 611 | 260 |
| Spawn | 800 | on | 349.788 | .122319 | .483421 | .367612 | .861639 | 4.464167 | 200.973 | 588 | 250 |
| Sweep | 640 | off | 374.097 | .000289 | .533062 | .335275 | .885100 | 4.428667 | 196.828 | 609.023 | 260 |
| Sweep | 640 | on | 620.326 | .053057 | .118922 | .360042 | .242472 | 3.185767 | 269.516 | 139.039 | 53.483 |
| Sweep | 800 | off | 366.281 | .000288 | .526357 | .316629 | .868984 | 4.220700 | 211.531 | 609.029 | 260 |
| Sweep | 800 | on | 588.482 | .047751 | .114084 | .352789 | .241415 | 3.251033 | 271.362 | 139.578 | 53.715 |

Visibility-on mean stage time reductions versus 3f11dcf: spawn 15.69%/15.73%, sweep 44.74%/45.74% (640/800). Every cached on-run stage mean below every matched prior on-run stage mean. Overall on FPS changes -6.06%, +6.59%, -2.38%, +0.29% respectively; off controls also vary (+0.29%, -6.57%, -4.23%, -3.47%). No uniform end-to-end improvement established. Spawn counts identical; sweep min/max draw/node counts identical (on 52–591 draws, 16–251 nodes), small frame-weighted mean differences expected with different temporal sampling; not proof of exact per-camera mask or pixel equivalence. Retain cache based on stage gains; visual checks and CI still required. Next proposed increment: inspect frustum testing and reuse per-frame view-projection/plane calculations with conservative invalid/near-plane handling and exact reference-mask tests. No algorithm changes in this analysis.

## Prepared frustum CPU optimisation
Prepare matrix validation and double coefficients once per restricted visibility selection. The new PreparedFrustum uses the original homogeneous clip-space corner arithmetic, six planes and scale-dependent epsilon, but removes the per-box heap allocation and repeated epsilon evaluations, tracking common outside-plane bits and exiting as soon as no plane excludes every corner. Portal traversal is unchanged. Original intersectsFrustum remains the independent reference. The frustum test adds 32768 deterministic randomized box/camera comparisons plus explicit near/far boundaries, degenerate, invalid and extreme inputs; existing viewer visibility tests remain. No approximate plane extraction or changed culling tolerances. Schema 3 unchanged; CI and hardware performance pending. Repeat the same benchmark matrix and compare with containment revision c1d095e.

### Prepared frustum hardware validation — 2026-12-04
Owner archive benchmark-20261204-135919.zip, revision 9ec9f786936cee375f2fe173f79e1591567ddc7e, executable SHA256 7A82A0897B349EF288AFC5DB7C2F06B7F54B4AFFD7233794758110590F2714C0. ZIP CRC passed, 74 files, 24 runs, 317437 frames, 719987.3343 ms total measured wall interval. Same asset hashes and scene/avatar fingerprints as prior schema 3 archives. All raw CSV counts, sequential indices, finite timings, positive frame durations, monotonic elapsed time, frame sums, wall FPS, p99, 1% low, new stage means and queue stage sums checked; all passed. All logs contain enemy cleanup end, shutdown complete and BENCHMARK EXIT PASS, no abort. Schema, workload, width, visibility, warmup and measurement settings checked. CI not independently verified.

Means of three runs, times in ms:

| Workload | Width | Vis | Wall FPS | Visibility | Scene draws | Extra draws | Submit | P99 | 1% low FPS |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|
| Spawn | 640 | off | 359.405 | .000244 | .587295 | .395918 | .894244 | 4.6139 | 186.784 |
| Spawn | 640 | on | 389.052 | .033480 | .490345 | .372134 | .800597 | 4.1206 | 215.679 |
| Spawn | 800 | off | 377.552 | .000206 | .491583 | .349413 | .832199 | 4.1284 | 217.609 |
| Spawn | 800 | on | 370.793 | .032970 | .496354 | .357803 | .818305 | 4.2484 | 202.417 |
| Sweep | 640 | off | 380.676 | .000216 | .602270 | .313253 | .824231 | 4.3069 | 207.048 |
| Sweep | 640 | on | 652.194 | .027897 | .127304 | .359303 | .227401 | 3.0245 | 284.325 |
| Sweep | 800 | off | 379.251 | .000210 | .522051 | .304746 | .829605 | 4.1939 | 210.238 |
| Sweep | 800 | on | 618.233 | .025912 | .118542 | .350323 | .227046 | 3.0742 | 285.675 |

Compared with c1d095e, visibility-on stage means reduced 75.23%, 73.05%, 47.42%, 45.73% (spawn 640/800 then sweep 640/800); every new individual on-run stage mean below every matched prior run. Cumulative reductions vs original schema 3 ~79.12%, 77.29%, 70.94%, 70.55%. On FPS changes +19.67%, +6.01%, +5.14%, +5.06%; off controls -2.30%, +10.50%, +1.76%, +3.54%, so whole-frame gains cannot all be attributed to frustum. New on/off FPS deltas +8.25%, -1.79%, +71.33%, +63.01%. Spawn draws/nodes remain 611/260 off and 588/250 on. Sweep on all runs min/max 52–591 draws, 16–251 nodes, consistent with prior; aggregate counts do not prove pixel or exact mask equivalence. Retain prepared frustum based on repeatable stage reductions; visual and independent CI checks outstanding. Next: separate static scene draw preparation into lighting selection, material/pass construction and ordering profiling without changing output; keep renderer submission and animated preparation as subsequent targets. No engine behavior changes in this documentation increment.

## Material, lighting and draw ordering profiling — schema 4
Static Resources::draws accepts optional SceneDrawTiming. Benchmark mode records lightingMs (local light selection, light-layer bookkeeping and emissive indicator modulation), materialMs (instance/offset and material preparation plus Queue::add pass construction), orderingMs (Queue::ordered including output vector construction). These are nested inside sceneDrawMs, not additional frame stages; filtering, loop overhead, timer calls, queue lifetime and unmeasured gaps remain in sceneDrawMs. Per-item clock reads can perturb performance, so schema 4 is a diagnostic baseline rather than an unbiased FPS comparison with schema 3. Normal interactive mode performs no additional clock reads. No material, lighting, sorting or workload algorithm changes. CSV appends three stage timings; JSON and runner summary append their means. Tests cover serialization, averages, invalid timings and basic profiled/unprofiled draw equivalence. CI and hardware validation pending. Run the same 24-case matrix; compare relative stage costs and retain schema 3 as prior performance baseline.

### Schema 4 hardware profiling — 2026-12-04
Owner archive benchmark-20261204-181342.zip, revision e78e15a13101e4e06252c930faefe32595cce546, executable SHA256 B9E34AE8BC5CD173049A9D5FAB34546DE16042622F6948E9BBBB4201E9349BB5. ZIP CRC passed, 74 files, 24 runs, 312983 frames, 719998.8967 ms total measured wall time. i7-6700K, RTX 2080 Vulkan 610.74, Windows 10 Home 19045. Raw CSV frame counts, sequential indices, finite values, positive frame durations, monotonic elapsed times, frame sums, wall FPS, p99, 1% low, stage means, nested stage bounds and queue stage sums checked; no failures. All logs contain enemy cleanup end, shutdown complete and BENCHMARK EXIT PASS, no abort. Schema 4, 10 s warmup, 30 s measurement verified. Summary contains 24 rows with matching wall FPS. Scene/avatar fingerprints consistent across runs. CI not independently verified.

Arithmetic means of three runs; timings in ms:

| Workload | Width | Vis | Wall FPS | Scene draw | Lighting | Material | Ordering | Residual | P99 | 1% low FPS |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Spawn | 640 | off | 358.007 | .627216 | .056989 | .272403 | .263505 | .034320 | 4.462333 | 202.323 |
| Spawn | 640 | on | 377.979 | .513058 | .050001 | .245999 | .185579 | .031479 | 4.139733 | 213.550 |
| Spawn | 800 | off | 354.784 | .603827 | .051783 | .260326 | .259030 | .032687 | 4.260233 | 213.132 |
| Spawn | 800 | on | 361.157 | .566328 | .061390 | .262757 | .208365 | .033817 | 4.251233 | 210.539 |
| Sweep | 640 | off | 390.867 | .529674 | .050681 | .254833 | .192470 | .031689 | 4.150067 | 223.150 |
| Sweep | 640 | on | 637.051 | .132315 | .013190 | .068476 | .039882 | .010767 | 3.247300 | 267.563 |
| Sweep | 800 | off | 376.263 | .546446 | .048054 | .252498 | .214264 | .031631 | 4.106967 | 222.985 |
| Sweep | 800 | on | 621.476 | .118152 | .012297 | .062207 | .034098 | .009550 | 3.072500 | 289.646 |

At 640 spawn on, material and ordering constitute 84.1% of scene preparation, lighting 9.7%; material means .237676–.252794 ms across repeats, ordering .112013–.317103 ms. Material preparation is the more repeatable target. Ordering includes output-vector construction, not merely sorting. Material includes instance/offset handling, copies, validation and pass construction; nested timings include clock overhead. Schema 4 diagnostic instrumentation prevents clean FPS attribution against schema 3. Spawn counts 611/260 off, 588/250 on; sweep on draw extrema 52–591. No evidence of count regression, not pixel equivalence. Next proposed increment: eliminate avoidable draw-list allocations/copies, initially reserve exact final capacity and preserve opaque insertion/transparent stable depth ordering; then investigate contiguous pass storage and material pass construction independently. Reference tests for pass fields and ordering required. Static light influence caching lower priority. No engine code changed during analysis.

## Draw queue ordering allocation optimisation
Queue::ordered now counts final passes and transparent items, reserves final output and transparent ranking storage, copies opaque groups directly in insertion order, and computes transparent depth once per item before stable back-to-front sorting. Invalid camera vectors retain transparent insertion order; equal depths remain stable. No material pass generation, lighting, rendering defaults or queue ownership changes. Existing material.ordering test includes an independent reconstruction of the old ordering using public passes, mixed opaque/cutout/translucent/additive materials, multipass fog, animation, mirrored geometry, repeated/equal depths, invalid camera vectors and queue reuse. Compares counts and relevant draw fields, not exhaustive pixel equivalence. Schema 4 unchanged; compare orderingMs and sceneDrawMs against e78e15a hardware baseline. CI and hardware validation pending. Contiguous pass storage deferred to a separate increment.

### Draw queue ordering hardware validation — 2026-12-23
Owner archive benchmark-20261223-213950.zip, revision 9289529832256b84bc5ccf0e2aa878da6d9af2e5, executable SHA256 FABCD0A46D77C8732D324DD6DF2B3486BC9FF4BE77EC8398D85BA29401012E6F. Compared directly with raw schema 4 archive benchmark-20261204-181342.zip (e78e15a). Both archives have 74 files and pass ZIP CRC checks. New archive 24 runs, 323726 frames, 719995.1295 ms measured wall interval. CPU/GPU/driver/OS/RAM match, all three asset SHA256 hashes and scene/avatar fingerprints match; asset directory paths differ. Verified sequential frame indices, finite values, positive frame durations, monotonic elapsed time, configuration, frame sums, wall FPS, nearest-rank p99, 1% low, all eight stage means, nested stage bounds, queue stage sums and summary consistency. All logs show enemy cleanup end, shutdown complete and BENCHMARK EXIT PASS, no aborts. No validation discrepancies. CI not independently verified.

Arithmetic means of three runs, time in ms:

| Workload | Width | Vis | Wall FPS | Ordering | Material | Lighting | Scene draw | P99 | 1% low FPS |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|
| Spawn | 640 | off | 389.859498 | .064378 | .257398 | .056597 | .409240 | 4.163633 | 208.502550 |
| Spawn | 640 | on | 377.854717 | .100902 | .253307 | .058399 | .444918 | 4.270633 | 210.511842 |
| Spawn | 800 | off | 375.652046 | .077801 | .248977 | .052406 | .410287 | 4.400367 | 181.175157 |
| Spawn | 800 | on | 384.350198 | .044193 | .249847 | .080864 | .411206 | 4.108100 | 209.970715 |
| Sweep | 640 | off | 400.791573 | .080400 | .253283 | .049835 | .415113 | 4.033800 | 217.945074 |
| Sweep | 640 | on | 663.600631 | .012038 | .070186 | .013491 | .106355 | 2.975900 | 277.537894 |
| Sweep | 800 | off | 381.436010 | .086617 | .245742 | .050346 | .413716 | 4.182433 | 199.593064 |
| Sweep | 800 | on | 623.438519 | .011596 | .060417 | .011671 | .093174 | 3.047167 | 276.781126 |

Compared with schema 4 baseline e78e15a, ordering stage means decreased 45.63–78.79% across all eight configurations; five configurations have nonoverlapping repeat ranges, three overlap. Static scene preparation means decreased 13.28–34.75% across all eight. Wall FPS increased in seven cases (+.32–8.90%); spawn 640 on essentially flat (-.03%). Tail metrics mixed, especially 800 off; do not claim uniform frame stability gains. Session gap 19 days, uncontrolled background conditions and per-item instrumentation limit attribution. Spawn counts unchanged (611/260 off, 588/250 on); sweep extrema unchanged (605–611 draws and 260 nodes off; 52–591 draws and 16–251 nodes on). Aggregate counts are not proof of pixel equivalence. Accept ordering optimisation for repeatable targeted stage improvements; visual and independent CI checks outstanding. Material preparation now dominates remaining static scene CPU work. Next proposed increment: contiguous pass storage and direct append generation to remove per-object vectors, preserving public passes API and exact group order; assess allocations and equivalence before benchmarking. No engine code changed in this analysis.

## Contiguous material pass storage
Queue owns one contiguous DrawCall vector and lightweight group descriptors (first/count offsets), replacing individual per-group vectors. Internal appendPasses writes directly into shared storage after existing validation; public passes API wraps the same generator. Queue::add rolls back appended draws on exceptions; failed validation occurs before append. Queue::clear resets both vectors retaining capacity. Ordered output still reserves final size and copies opaque groups in insertion order, transparent groups in stable depth order. Static viewer reserves group capacity from visible item count and hints two passes per item; growth is allowed and offsets remain valid. Existing reference ordering tests retained; new stress test forces buffer growth across 257 five-pass groups, rejects late-invalid UV inputs between groups, checks pass sequence and clear/reuse. Public passes and queue share generation, so comparison tests validate storage/order rather than independently proving generation equivalence; existing layer/lighting/animation tests provide independent assertions. Schema 4 unchanged. CI and hardware validation pending; compare materialMs, orderingMs and sceneDrawMs to 9289529. No caching of animated material or light data.

### Contiguous material storage hardware validation — 2026-12-23
Owner archive benchmark-20261223-222701.zip, revision 18088c2cc9cd5730c1957a7e45e7ab2447a4521b, executable SHA256 21F107E2BF09E861899F670F6A12C57A1080D1F45E35BC6CC23147699D7035EE. Reopened previous archive benchmark-20261223-213950.zip (9289529). Both ZIP CRC checks pass. New archive 74 files, 24 runs, 329922 frames, 719993.1955 ms wall measurement. Hardware and all three asset hashes match; scene/avatar fingerprints match. Checked raw CSV counts, sequential indices, finite timings, positive frame durations, monotonic elapsed, frame sums, wall FPS, p99, 1% low, eight stage means, nested stage bounds, queue stage sums and summary consistency; no errors. All 24 logs contain BENCHMARK SHUTDOWN enemy_resources_end, BENCHMARK SHUTDOWN complete and BENCHMARK EXIT PASS, no abort. Schema 4, 10 s warmup, 30 s measure. CI not independently verified.

Means of three runs, times in ms:

| Workload | Width | Vis | Wall FPS | Material | Ordering | Scene draw | Lighting | Submit | P99 | 1% low FPS |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Spawn | 640 | off | 399.876594 | .252166 | .023876 | .361153 | .056923 | .852573 | 4.181333 | 202.332275 |
| Spawn | 640 | on | 401.087678 | .263881 | .026587 | .376482 | .058818 | .800605 | 4.047167 | 218.765861 |
| Spawn | 800 | off | 399.833051 | .226431 | .023156 | .325659 | .050948 | .833320 | 3.978167 | 214.365647 |
| Spawn | 800 | on | 393.943491 | .230642 | .022564 | .350266 | .068114 | .809988 | 4.008267 | 213.329807 |
| Sweep | 640 | off | 396.679819 | .281257 | .030259 | .395497 | .056579 | .866644 | 4.110500 | 221.058985 |
| Sweep | 640 | on | 647.901662 | .060688 | .008176 | .093968 | .013849 | .232794 | 3.001400 | 286.168272 |
| Sweep | 800 | off | 402.191853 | .239445 | .023651 | .345183 | .055633 | .829489 | 4.070767 | 207.460550 |
| Sweep | 800 | on | 624.318127 | .058745 | .010040 | .091943 | .013370 | .225307 | 3.002567 | 271.851047 |

Material means improved in six cases (2.03–13.53%), regressed in spawn 640 on (+4.17%) and sweep 640 off (+11.04%); no case has all new material repeats below all baseline repeats. Ordering improved in all eight (13.42–73.65%); seven have all new repeats below all prior repeats. Scene draw means improved in all eight (1.32–20.63%). FPS improved six cases, declined sweep 640 off/on (-1.03/-2.37%); tail metrics mixed. Spawn counts and sweep extrema unchanged; not proof of pixel equivalence. Accept contiguous storage for overall stage savings and ordering gains, not a demonstrated repeatable material-stage gain. Next proposed increment: inspect invariant material preparation and reuse queue buffer capacity or cache validated static pass templates only with explicit dynamic-field handling and reference tests. Prefer a separately measurable increment; renderer submission remains largest measured spawn CPU stage. No engine code changes during analysis.

## Invariant material pass caching
Static viewer lazily caches one validated pass template per item, keyed by exact fog values and lightmap/cull toggles. Only unchanged transforms, finite time, no active local light layers/lights, non-local lighting, no emissive or animated emission, and zero UV spin/scroll are eligible. Dynamic light selection remains live before eligibility, moving transforms and animated materials fall back to the original generator. Templates generated at time zero; Queue::addPrepared updates time in every copied pass and preserves group ordering. Resource reload clears templates. Public draws has optional cacheMaterials=false reference switch. Tests compare cached and uncached output across repeated times, toggles, fog, lighting, movement, invalid time and animated/emissive reloads. Cache adds persistent CPU memory; material copying and light selection remain, no queue capacity reuse in this increment. Schema 4 unchanged. CI and hardware validation pending; compare against 18088c2. No claim of performance gain before measurements.

### Invariant material cache hardware validation — 2026-12-24
Owner archive benchmark-20261224-110604.zip, revision 3a6057752bdc23e6e9dc5878eae4755b2ca80f50, executable SHA256 A320979A153B9DEC5D005A575273E3D924B1C5B241BFCB5545CBD0384BD7CFA9. Reopened benchmark-20261223-222701.zip (18088c2) for comparison. Both ZIP CRC checks pass, each 74 files and 24 runs. New archive 332864 frames, 720005.2933 ms measured wall interval. CPU/GPU/driver/OS/RAM and all three asset hashes match; scene/avatar fingerprints match. Validated sequential frame indices, finite values, positive frame durations, monotonic elapsed, frame sums, wall FPS, p99, 1% low, eight stage means, nested timings, queue stage sums, workload settings and summary consistency. All logs contain enemy cleanup end, shutdown complete and BENCHMARK EXIT PASS, no BENCHMARK ABORT. No validation discrepancies. CI not independently verified.

Arithmetic means of three runs, times in ms:

| Workload | Width | Vis | Wall FPS | Material | Ordering | Lighting | Scene draw | Submit | P99 | 1% low FPS |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Spawn | 640 | off | 403.318277 | .257935 | .023731 | .051568 | .360321 | .853983 | 4.041500 | 212.406383 |
| Spawn | 640 | on | 410.878465 | .244559 | .022278 | .053859 | .347906 | .809506 | 3.833433 | 227.080583 |
| Spawn | 800 | off | 387.901240 | .244983 | .023987 | .049865 | .344333 | .869153 | 4.227200 | 203.530878 |
| Spawn | 800 | on | 391.266267 | .250269 | .022276 | .046491 | .343947 | .827259 | 4.127900 | 198.487036 |
| Sweep | 640 | off | 405.436329 | .332325 | .029467 | .063913 | .455858 | .840196 | 3.934233 | 228.972092 |
| Sweep | 640 | on | 671.306631 | .060133 | .006592 | .013457 | .091012 | .229327 | 2.876367 | 295.890753 |
| Sweep | 800 | off | 397.338494 | .236469 | .029689 | .059769 | .353365 | .855560 | 4.105800 | 185.177054 |
| Sweep | 800 | on | 631.015010 | .052583 | .006649 | .013737 | .083065 | .229034 | 2.870233 | 288.712327 |

Compared with 18088c2, material-stage means improved in four cases (0.91–10.49%) and worsened in four (+2.29–18.16%); repeat ranges overlap in every configuration. Scene preparation improved in five cases (all four visibility-on, plus spawn 640 off), worsened in three. FPS improved five cases (+0.86–3.61%) and declined three (-0.68–2.98%). P99 and 1% low improved in five cases each. Spawn counts unchanged (611/260 off, 588/250 on); sweep extrema unchanged (605–611 draws/260 nodes off, 52–591 draws/16–251 nodes on). Counts do not establish pixel equivalence. Material-cache performance acceptance inconclusive; no evidence of consistent targeted stage improvement. Cache eligibility, hit rate, rebuild rate and retained memory are not measured. Current cache implementation still copies material and runs lighting selection before eligibility; conservative exclusion of lit, emissive, animated and moving items may limit coverage. These are hypotheses, not measured causes. Recommend next isolated increment: expose benchmark cache on/off switch, add coverage counters (eligible, hits, rebuilds, fallback and retained template bytes), run interleaved same-build A/B; decide default enablement only after repeatable benefit. Consider separately reusable queue capacity, and prioritize renderer submission (roughly .81–.87 ms spawn) thereafter. No engine behavior changed during this analysis; cache remains enabled as previously implemented, not yet performance-accepted.

## Material cache controlled A/B — schema 5
Optional benchmark argument after workload: cache-on (default) or cache-off. Interactive rendering retains previous default. Windows runner -MaterialCache ab executes adjacent cache-off/on pairs for every existing workload/resolution/visibility case, reversing pair and matrix order on even repeats. Three repeats = 48 runs; use four repeats for balanced first-position ordering (64 runs). Individual -MaterialCache on/off also supported. Each run is a fresh process; warmup unchanged. CSV appends cacheVisible (visible material groups), cacheEligible (potential eligibility, measured in both modes), cacheHits (template reuse attempts), cacheRebuilds (template generation attempts including empty invalid groups), cacheFallbacks (reference generator attempts, includes all disabled groups), cacheTemplateBytes (retained DrawCall vector capacity bytes across all items, including invisible ones; excludes object metadata/allocator overhead). Invariants: hits+rebuilds<=eligible<=visible; hits+rebuilds+fallbacks=visible. JSON and summary CSV report materialCache flag, five event totals and peak measured template capacity bytes. Count instrumentation in both modes, normal gameplay no event counters. Off runs still evaluate eligibility for comparable diagnostic coverage; this is not an uninstrumented baseline. No cache eligibility or rendering changes for enabled mode, no queue reuse changes. Tests cover parsing, totals, invalid counter relationships, cold/warm/toggle/disabled counters. CI/hardware pending. Decide default only after paired measurements; assess eligibility/visible and hits/eligible, memory and timing differences. Command: .\\run-benchmark.ps1 -MaterialCache ab -Repeats 4 -Warmup 10 -Seconds 30.

### Controlled material cache A/B hardware validation — 2026-12-24
Owner archive benchmark-20261224-163917.zip, revision 4aa6bfd76ec11c3a5fc8fa2ed6af7bdaa4c4052b, executable SHA256 338ACE56FBF04359EA404FD49206F79AE2D3CB2EE91F287CE9DC515CB542E476. ZIP CRC passed, 194 files, 64 runs, 888022 frames, 1919996.8221 ms measured wall interval. Hardware and three asset SHA256 hashes match previous 20261224-110604 archive; scene/avatar fingerprints consistent. Validated all raw frame indices/counts, finite values, positive frame durations, monotonic elapsed, configuration, frame sums, wall/processing FPS, p50/p95/p99, maximum, 1% low, eight stage means, nested timing bounds, queue stage sums, six cache counters/peak bytes, summary fields, and balanced interleaved pair/matrix order. All 64 logs have correct cache mode, enemy resource cleanup end, shutdown complete and BENCHMARK EXIT PASS, no BENCHMARK ABORT. Zero discrepancies. CI and pixel equivalence not independently verified.

**Zero cache coverage:** 443559 off frames, 82336163 visible material evaluations; 444463 on frames, 82223070 visible evaluations. Across both modes 164559233 visible and fallback evaluations; exactly zero eligible, hits, rebuilds and peak retained template capacity bytes in every measured frame. This excludes metadata memory and does not prove absence of warmup-only activity. No measured reuse benefit is possible in this workload. Reasons for exclusion are not individually instrumented: dynamic light layers, emissive/animated materials and transform checks are potential causes, not proven individually.

Arithmetic means of four runs per mode (ms except FPS), off/on:

| Workload | Width | Vis | FPS off/on | Material off/on | Scene draw off/on | Submit off/on | P99 off/on | 1% low FPS off/on |
|---|---:|---|---|---|---|---|---|---|
| Spawn | 640 | off | 404.902/405.161 | .272620/.261188 | .379018/.364367 | .839846/.843142 | 4.079075/4.059450 | 214.787/210.948 |
| Spawn | 640 | on | 395.092/410.598 | .302806/.238574 | .446396/.342240 | .797196/.815460 | 3.972625/4.009200 | 228.214/210.392 |
| Spawn | 800 | off | 389.263/402.398 | .278365/.232869 | .380875/.331269 | .837208/.830893 | 4.254750/3.877000 | 190.537/220.525 |
| Spawn | 800 | on | 384.783/355.227 | .267599/.369321 | .380841/.549935 | .821687/.812246 | 4.409800/4.250175 | 192.058/193.609 |
| Sweep | 640 | off | 416.285/422.459 | .276498/.241099 | .381979/.347913 | .824827/.835178 | 3.934425/4.003425 | 214.970/215.920 |
| Sweep | 640 | on | 675.701/671.896 | .055964/.054411 | .088546/.085767 | .223789/.227520 | 2.782450/2.915050 | 291.288/287.939 |
| Sweep | 800 | off | 402.592/395.612 | .253067/.281960 | .363109/.385668 | .827989/.828722 | 4.028975/4.112900 | 206.137/205.513 |
| Sweep | 800 | on | 627.695/640.537 | .049988/.051810 | .079398/.081445 | .230926/.220979 | 2.931950/2.912175 | 282.274/292.019 |

On improved material timing in 16/32 matched pairs, FPS in 16/32, scene draw in 17/32, P99 and 1% low in 17/32 each. Differences in these measurements cannot be attributed to template reuse; both modes fall back and collect eligibility counters. Spawn counts identical (611/260 off, 588/250 on); sweep extrema identical (605–611/260 off, 52–591/16–251 on). Reject cache as an optimisation for current workload; recommend removal of active cache and related A/B instrumentation in a separate increment while retaining accepted contiguous storage, ordering and visibility changes. Keep historical schema 5 reports interpretable; document schema change if diagnostics removed. Then isolate reusable queue capacity and/or renderer submission profiling (approximately .80–.84 ms at spawn versus .36–.38 ms scene draw in most cache-off spawn cases). No engine code changes during this analysis. Cache still enabled by default until next implementation.

## Retire invariant material cache — schema 6
The controlled schema 5 A/B run found zero eligible material evaluations, hits, rebuilds and retained template capacity during measurement (164,559,233 evaluations). Retire the experiment rather than relax correctness conditions without evidence. Restore the pre-cache rendering implementation at 18088c2: remove PassCache, addPrepared, cache eligibility and counters, cache CLI/runner switches and cache-only tests. Preserve contiguous pass generation, range-based ordering, visibility caches, shutdown fixes, all eight CPU stage measurements and material/order stress tests. No additional optimisation in this commit. Keep all historical benchmark documentation and commits; schema 5 remains the historical A/B format. Schema 6 restores schema 4 frame CSV columns and timing summary fields, with new schema number to distinguish the post-experiment build. Runner rejects mismatched metadata schemas. Tests reject retired CLI argument, check absence of cache diagnostics, and explicitly check fresh moving transforms, fog and time in layered rendering. Standard run: .\\run-benchmark.ps1 -Repeats 3 -Warmup 10 -Seconds 30 (24 runs). Compare against 18088c2 schema 4 and cache-off subset of 4aa6bfd schema 5; instrumentation overhead differs from schema 5, and session variability limits attribution. CI and hardware verification pending. Next isolate reusable queue capacity before renderer submission profiling.

### Post-cache retirement hardware validation — 2026-12-27
Owner archive benchmark-20261227-112931.zip, revision 091af996e65af454f96c65bcbcd49f187090ffc7, executable SHA256 F87A751866027887D169B2789C0F82F2ACBDF5E2EEF9849304D6F03A411570E7. Independently reopened pre-cache archive benchmark-20261223-222701.zip (18088c2, schema 4) and controlled A/B archive benchmark-20261224-163917.zip (4aa6bfd, schema 5, compare cache-off subset). All three ZIP CRC checks pass. New archive 74 files, 24 runs, 337355 frames, 720005.1828 ms measured wall interval. Hardware and all three asset SHA256 hashes match. All 112 runs across the three archives checked against raw CSV and metadata: sequential indices, finite values, positive frame durations, monotonic elapsed, frame sums, wall interval, processing/wall FPS, percentiles, max, 1% low, eight stage means, nested stage bounds, queue stage sums, summary consistency, immediate presentation, 10 s warmup/30 s measurement, resolution, scene/avatar fingerprints, cache totals and peak bytes where present. Logs contain enemy_resources_end, shutdown complete and BENCHMARK EXIT PASS, no abort. Zero discrepancies. CI not independently verified.

Arithmetic means of three schema 6 runs (ms except FPS):

| Workload | Width | Vis | Wall FPS | Material | Ordering | Scene draw | Lighting | Submit | P99 | 1% low FPS |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Spawn | 640 | off | 400.555299 | .277016 | .030083 | .386279 | .052781 | .836539 | 3.931800 | 224.287159 |
| Spawn | 640 | on | 409.992325 | .223299 | .035835 | .335176 | .050368 | .806172 | 3.836500 | 235.561485 |
| Spawn | 800 | off | 401.795225 | .235893 | .023282 | .333751 | .050093 | .827357 | 3.730067 | 238.996905 |
| Spawn | 800 | on | 399.251879 | .228404 | .025507 | .325947 | .046948 | .813841 | 3.984400 | 217.222383 |
| Sweep | 640 | off | 428.038658 | .243930 | .023414 | .343656 | .050747 | .813566 | 3.667200 | 251.805521 |
| Sweep | 640 | on | 669.381181 | .052573 | .007512 | .086569 | .015338 | .226917 | 2.748233 | 327.173713 |
| Sweep | 800 | off | 398.630390 | .255344 | .027235 | .361374 | .053023 | .833406 | 4.052833 | 220.633041 |
| Sweep | 800 | on | 640.714573 | .046064 | .006585 | .074352 | .012278 | .224992 | 2.775200 | 328.427483 |

Compared with schema 4, FPS improved 7/8 (+0.17–7.91%, one -0.89%), material and scene preparation improved 5/8 (scene draw reductions 6.94–19.13% in improved cases). P99 and 1% low improved all eight (P99 reductions 0.44–10.78%, low1 gains 1.82–20.81%). Compared with schema 5 cache-off, FPS improved 5/8 (+2.07–3.77%, others -0.94–1.07%), scene draw improved 7/8, P99 improved 7/8, 1% low improved all eight. Scene draw repeat ranges overlap in all eight cases vs both references; material nonoverlap in one case vs each. No causal attribution of gains to cache retirement: instrumentation changed vs schema 5, separate sessions vary, same hardware is not controlled thermal/background state. Counts unchanged (spawn 611 draws/260 nodes off, 588/250 on; sweep 605–611/260 off, 52–591/16–251 on). Counts are not pixel equivalence. Accept schema 6 as clean baseline, retain retirement. Next isolate reusable queue capacity: retain group/pass buffers in Resources, clear before each frame, preserve visibility-aware reserve and exact ordering, test successive visibility masks/movement/toggles/reload and queue lifecycle; measure before further renderer submission work. Submission remains largest measured spawn CPU stage (.806–.837 ms vs .326–.386 ms scene draw). No engine code changes during analysis.

## Reusable static scene draw queue capacity
Resources now owns a render-thread-only material::Queue scratch member. Clear before every draws() invocation, reserve the existing visibility-based group/two-pass capacity hints, generate all material passes normally, and clear again after the independently owned ordered output is constructed. Both vector capacities persist across frames; release them on Resources::clear(), including upload/reload/failure and destruction, before GPU handle destruction. No material/pass data cache, changes to lights/animation/fog/visibility/order, or change to public draw output ownership. Logical const API retained using mutable scratch; calls on the same Resources must not overlap or race with resource lifecycle. Final output and temporary transparent sorting storage still allocate as before. Retained capacity may reflect the largest prior workload in the current scene. Tests extend material.ordering with 64 reused-vs-fresh queue frames (empty, mixed groups, opposite camera axes) and scene_viewer.visibility with 64 varying masks/toggles/fog/offset frames, independent prior output, clear, smaller reload and failed reload. Existing tests retained. Schema 6 unchanged; compare meanSceneDrawMs, frame times and FPS against 091af99 (benchmark-20261227-112931.zip). Queue reserve/clear is outside the nested material timing, so do not judge this change by meanMaterialMs alone. Allocation counts and memory high-water marks are not instrumented; CI and hardware performance pending. Next target renderer submission profiling/optimisation.

### Reusable draw queue hardware validation — 2026-12-27
Owner archive benchmark-20261227-123452.zip, revision e407350075a6f1d7ec17fed1dba7551c9d3ef6dd, executable SHA256 94DCE4E37D539DD530A0F7A52A68B1FBD0A38232A095C5756C0FDD11748DF290. Reopened baseline benchmark-20261227-112931.zip (091af99). Both archives pass ZIP CRC, 74 files and 24 runs each, schema 6. New archive 331808 frames, 719988.9344 ms measured wall interval; combined 669163 frames. CPU/GPU/OS/RAM and three asset hashes match. Validated raw CSV frame indices/counts, finite/nonnegative timing values, positive durations, monotonic elapsed, frame sums, wall interval, wall/processing FPS, p50/p95/p99, max, 1% low, eight stage means, nested stage bounds, queue stage sums, summary rows, workload and resolution, immediate presentation, 10 s warmup/30 s measurement and scene/avatar fingerprints. All logs contain enemy_resources_end, BENCHMARK SHUTDOWN complete and BENCHMARK EXIT PASS, no abort. No discrepancies. Independent CI and visual verification pending.

Arithmetic means of three runs (ms except FPS):

| Workload | Width | Vis | Wall FPS | Scene draw | Material | Ordering | Lighting | Extra draw | Submit | P99 | 1% low FPS |
|---|---:|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| Spawn | 640 | off | 397.891046 | .355933 | .212543 | .059307 | .058545 | .428776 | .857731 | 3.925333 | 231.799868 |
| Spawn | 640 | on | 388.638265 | .339188 | .159330 | .101889 | .054273 | .490176 | .831564 | 4.087833 | 216.202891 |
| Spawn | 800 | off | 387.296194 | .294919 | .158347 | .063722 | .050354 | .416079 | .882129 | 4.146933 | 217.755731 |
| Spawn | 800 | on | 387.173714 | .297546 | .158827 | .060201 | .055369 | .409375 | .852614 | 4.207800 | 217.625500 |
| Sweep | 640 | off | 424.055206 | .289959 | .157017 | .060323 | .050354 | .367902 | .838781 | 3.803867 | 240.657952 |
| Sweep | 640 | on | 661.909926 | .077179 | .043046 | .011752 | .013860 | .378394 | .232526 | 2.791633 | 317.392220 |
| Sweep | 800 | off | 406.414912 | .284155 | .151901 | .062196 | .048501 | .367408 | .840536 | 3.863367 | 229.891360 |
| Sweep | 800 | on | 633.449663 | .066110 | .036108 | .010820 | .011870 | .362050 | .228359 | 2.828700 | 312.182592 |

Scene preparation improved 7/8 (7.86–21.37% reductions; spawn 640 on +1.20%); all new repeats faster in 5/8. Material means reduced 18.12–40.51% in all eight (nonoverlap in seven). Ordering means increased 56.45–184.33% in all eight (every new repeat slower in all eight; spawn 640 on new range .058060–.189350 vs .022296–.043140). Extra draw means increased 2.85–25.17% (nonoverlap all eight); submission increased .86–6.62% (nonoverlap four). FPS declined seven (-.67–5.21%), increased sweep 800 off +1.95%; only one configuration has all new FPS repeats below all baseline repeats. P99 improved two, 1% low improved three. Draw/node extrema match every corresponding run (spawn 611/260 off, 588/250 on; sweep 605–611/260 off, 52–591/16–251 on). Counts not pixel equivalence. Persistent buffers save material-stage time but ordering and other CPU costs offset savings; memory locality, allocator placement, frame pacing and session effects are hypotheses only. Reserve/clear outside nested stage timers; no direct allocation or cache-miss measurement. Do not claim overall performance improvement or causal attribution based on this cross-build comparison. Reuse acceptance pending. Recommended next increment: same-executable benchmark-only fresh/reused queue switch with balanced interleaved pairs, identical timing instrumentation, optional allocation/capacity diagnostics outside timed stages, then retain or retire reuse based on total frame and scene costs. Avoid combining with renderer submission changes. Current code remains unchanged, reuse active; docs only in this analysis.

## Controlled fresh versus reused queue benchmark — schema 7
Optional benchmark argument after workload: queue-fresh or queue-reuse (default). Interactive rendering retains the existing reusable queue default. Fresh mode constructs a local material::Queue and destroys it at the end of each draws() call, matching the pre-reuse lifetime; reuse mode clears its persistent buffers before/after generation. Both execute identical visibility-aware reserve hints, material generation and ordering with existing timing boundaries. No material caching, renderer submission changes, new per-frame counters or allocation instrumentation: keep measurement overhead as close to schema 6 as possible. Schema 7 adds boolean queueReuse to JSON and summary CSV and queueReuse=0/1 to startup log; per-frame CSV columns and all timing definitions unchanged. Windows runner -QueueMode ab interleaves adjacent fresh/reuse pairs for every case, reverses both pair and matrix ordering on even repeats; four repeats = 64 runs (32 pairs). Single modes -QueueMode fresh or reuse are supported. Runner rejects mismatched schema or mode and names outputs with queue-fresh/queue-reuse. Tests cover defaults, valid and invalid mode parsing, metadata, 64 successive reused-versus-fresh frames with visibility, fog, culling, offsets, and indicator animation. CI/hardware pending. Run .\\run-benchmark.ps1 -QueueMode ab -Repeats 4 -Warmup 10 -Seconds 30. Evaluate paired sceneDrawMs, materialMs, orderingMs, extraDrawMs, submitMs, wall FPS and tails. No allocation counts, retained capacity or CPU cache misses measured; any memory-locality explanation remains a hypothesis. Separate allocation diagnostics only if needed after this comparison. Retain or retire reuse based on paired whole-frame and stage costs; do not combine with renderer submission work.

### Controlled queue reuse A/B hardware validation — 2026-12-27
Owner archive benchmark-20261227-163119.zip, revision 6f6097ae56dec1a10a38899f56725a717f975a3b, executable SHA256 29622EFFE05347B88CCAD302597ADFACA5C507B91D144B2BA0813AC51F3ECF51. ZIP CRC pass, 194 files, 64 runs, 897445 measured frames, 1920003.5717 ms wall interval (fresh 446349 frames/959995.9118 ms, reuse 451096/960007.6599). Also reopened both schema 6 references benchmark-20261227-112931.zip (091af99) and benchmark-20261227-123452.zip (e407350); all three archives CRC pass and hardware/three asset hashes match. Validated 112 runs across archives: raw frame indices/count, finite values, positive durations, monotonic elapsed, frame sums, wall interval, wall/processing FPS, mean/p50/p95/p99/max/1% low, eight stage means, nested timing and queue sums, metadata/summary settings, fingerprints and immediate presentation. All logs contain enemy_resources_end, shutdown complete and EXIT PASS, no ABORT. New archive exact balanced sequence verified (32 adjacent pairs, alternated first mode and matrix order); queue mode agrees in filenames, summary, metadata and startup logs. Zero validation discrepancies. CI and visual equivalence not independently verified.

Arithmetic means of four runs per mode (fresh/reuse; times ms except FPS):

| Workload | Width | Vis | Wall FPS | Material | Ordering | Scene draw | Extra draw | Submit | P99 | 1% low FPS |
|---|---:|---|---|---|---|---|---|---|---|---|
| Spawn | 640 | off | 406.596/416.180 | .250184/.159915 | .032132/.059422 | .359670/.294469 | .396232/.424636 | .836654/.837125 | 3.782550/3.784725 | 235.019/236.849 |
| Spawn | 640 | on | 406.170/417.382 | .267327/.153169 | .021980/.056368 | .365983/.280094 | .394227/.417720 | .804446/.806600 | 3.819575/3.771175 | 239.012/242.244 |
| Spawn | 800 | off | 398.772/397.838 | .236057/.156077 | .023491/.062462 | .338383/.289852 | .367564/.407141 | .838257/.851162 | 3.816450/3.978500 | 235.360/225.181 |
| Spawn | 800 | on | 401.206/392.643 | .230049/.149714 | .022313/.083715 | .323162/.305099 | .366656/.431170 | .809603/.817550 | 3.924875/3.903975 | 226.431/226.239 |
| Sweep | 640 | off | 399.827/412.684 | .296092/.167001 | .065479/.062045 | .443199/.309840 | .345900/.380795 | .868847/.864857 | 4.006375/3.908625 | 225.460/234.662 |
| Sweep | 640 | on | 661.895/672.788 | .057569/.041493 | .007076/.011057 | .091038/.074400 | .373013/.373770 | .231218/.227620 | 2.867650/2.724900 | 305.059/329.704 |
| Sweep | 800 | off | 407.282/413.959 | .236468/.152234 | .023656/.061006 | .332697/.282052 | .328783/.364892 | .829248/.819891 | 3.713075/3.679375 | 240.053/239.951 |
| Sweep | 800 | on | 637.844/635.629 | .048972/.037481 | .007036/.010548 | .076234/.067902 | .356328/.362731 | .224563/.229188 | 2.913300/2.854875 | 303.576/314.579 |

Reuse lowers material means all eight (23.46–43.60%; wins all 32 pairs, all eight nonoverlapping repeat ranges), scene draw all eight (5.59–30.09%; wins 31/32, six nonoverlap). Ordering worsens 30/32 pairs, seven configuration means (+49.92–275.18%, six nonoverlap); sweep 640 off mean -5.24% influenced by fresh r1 unusually high scene draw .796174 ms, material .518546 ms, ordering .183542 ms, FPS 314.313385; retain all runs, report variability rather than exclude without predefined rule. Extra draw increases all eight means, 29/32 pairs, five nonoverlap. Combined queue (scene+extra) lower 21/32 pairs and seven configuration means (-.45–12.48%, spawn 800 on +6.73%); queue+submit improves 20/32 pairs and five configuration means. Submit improves only 14/32 pairs. Wall FPS improves 20/32 pairs and five configuration means (+1.64–3.22%, other three -.23–2.13%); arithmetic mean of paired relative FPS changes +1.28%. P99 improves 21/32, 1% low 20/32; FPS/tail repeat ranges overlap in all eight cases. Counts identical across modes and references (spawn 611/260 off, 588/250 on; sweep 605–611/260 off, 52–591/16–251 on); no pixel equivalence claim. Accept queue reuse for repeatable static preparation savings and modest net queue benefit; overall FPS benefit mixed, not uniform. Same-build paired data support association with storage lifecycle, not proof of allocator/cache-miss mechanism. Retained capacity/allocation counts not measured. Keep existing default reuse, keep schema 7 switch as a diagnostic/reference; no engine code changed during analysis. Next isolated increment: granular renderer submission profiling (spawn reuse .807–.851 ms, scene preparation .280–.305 ms); inspect beginFrame/draw internals before selecting nonoverlapping timing boundaries. Do not change renderer behaviour in profiling increment.

## Granular renderer submission profiling — schema 8
Profiling-only increment after accepting queue reuse. Renderer3D exposes opt-in submission profiling with a default unsupported implementation; SDL GPU backend implements it, resets its draw accumulators at beginFrame, and reads no additional clocks when disabled. Viewer enables it only in benchmark mode before queueStart, samples beginFrameEnd, snapshots the backend immediately after submitEnd and disables it before endFrame (whose optional final-frame colour/gamma draw is excluded). Existing queueReuse switch and all schema 7 timing fields are retained. Eight new per-frame CSV fields, JSON means, and runner summary fields:

| Field | CPU wall-clock scope |
|---|---|
| beginFrameMs | Full renderer beginFrame call, including existing fenceWaitMs, command-buffer acquisition, multisample setup and pass setup |
| drawPrepareMs | Initial draw checks, mesh lookup and skinned range validation (includes rejected draws) |
| drawFlushMs | Existing flush() call for pending uploads before each draw, including no-op calls |
| drawPipelineMs | State/blend normalization, pipeline lookup/creation and conditional bind |
| drawBindingMs | Mesh/vertex/index/palette and texture/sampler lookup/binding |
| uniformPackMs | CPU vertex and fragment uniform structure construction |
| uniformPushMs | Both SDL uniform push calls |
| drawEncodeMs | SDL indexed draw command encoding call |

All draw sub-stages accumulate across the main draw loop including avatar/enemy/effects draws. Early-return paths record elapsed work through their last stage. Sum of beginFrameMs and seven draw fields is nested within submitMs; residual includes loop/dispatch, clock/timer bookkeeping and other unmeasured gaps. fenceWaitMs is nested within beginFrameMs, not additive. endFrame/actual GPU command submission, present and GPU execution are not measured by these new fields. No renderer state changes, binding reordering, pipeline/cache changes or upload optimisations. The per-draw clock instrumentation can materially perturb absolute CPU and FPS measurements; use schema 8 for diagnosis, not direct uninstrumented speedup claims vs schema 7. Tests verify new field means, serialization, invalid values and nesting. Queue mode and schema validated by runner. CI/backend execution/hardware validation pending. Recommended command: .\\run-benchmark.ps1 -QueueMode reuse -Repeats 3 -Warmup 10 -Seconds 30 (24 runs). Choose next renderer optimisation only from measured stage costs; GPU timestamps remain separate work.
