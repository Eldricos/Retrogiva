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
