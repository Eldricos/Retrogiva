# M5.8 — hardware acceptance (accepted with camera follow-up)
M5.7.1 workflow fix 9a47ff2: owner reports CI passed. This is automated evidence, not physical hardware acceptance. Use final retrogiva-m5-windows-x64 from successful package-security job only. Both M4 and M5 GLBs included in checksums and scan. Executable unsigned; do not bypass browser or antivirus warnings. Record COMMIT.txt, GPU/driver, resolution, and any unexpected errors. Run from extracted package directory in PowerShell.

```powershell
Get-Content COMMIT.txt
.\retrogiva.exe --gpu-verify
.\retrogiva-tool.exe --inspect-collision walk-diagnostic.glb
.\retrogiva.exe --walk walk-diagnostic.glb
```

## Functional checks
Use mouse look, WASD movement, B first/third person, R reset, T timing logs. North is initial forward. Gold walls/pillar, blue traversable, red challenge. Reset between cases as needed.

| ID | Test | Acceptance | Result |
|---|---|---|---|
| A1 | Spawn/reset, stand still 5 seconds | Grounded, no vertical drift, reset restores position/orientation | PASS |
| A2 | Walk flat floor, diagonally into west wall, then corner | Smooth movement, wall slide, stop at corner, no visible penetration or stuck | PASS |
| A3 | West narrow corridor (0.8m clear) | Pass through with 0.6m diameter capsule | PASS |
| A4 | Blue three 0.18m stairs west of centre | Ascend and descend without getting stuck | PASS |
| A5 | Red 0.4m step near centre | Cannot climb from floor | PASS |
| A6 | Blue gentle ramp east, red steep ramp farther east | Gentle ascent/descent; steep ascent rejected | PASS |
| A7 | Low ceiling south of centre | Character passes only if clearance permits; no clipping | PASS |
| A8 | North ledge and lower landing | Airborne then grounded after 1m drop | PASS |
| A9 | Back wall/pillar, orbit with mouse | Camera retracts immediately, recovers smoothly; no sustained visible clipping | Accepted after M5.8.1 retest; character-follow validation deferred |
| A10 | B toggle, R reset, repeat A9 | Camera state resets, no crash | PASS |
| A11 | T timing on, stationary and moving 5 seconds each | Supply WALK and SCENE_TIMING lines; no recurring stalls | PASS |
| A12 | --scene steampunk-diagnostic.glb | Existing free-fly and lighting remain functional | PASS |
| A13 | --gpu-verify | Exact RGB verification in all three modes; report output | PASS |

Known exclusions: no visible character mesh, jumping, crouching, dynamic collision, swept lateral orbit path or guaranteed safe camera when anchor overlaps. Course is procedural, not a production level. A7 is a clearance observation, not a promise that 1.85m blocks a 1.8m capsule. If falling outside course use R. Record partial or failed cases instead of accepting by default. No fixed FPS threshold without agreed hardware target; report actual measurements and pacing settings. M5 remains open until evidence reviewed. M6 follows acceptance.

## Owner hardware evidence — 2026-11-30
Tested commit 47806d9e46563496466fe85836e28472cdf27e5f on Windows, Vulkan, NVIDIA GeForce RTX 2080, driver 610.74.0.0, 640x480. Owner reports A1–A8 and A10–A12 passed; A13 independently evidenced by supplied GPU_VERIFY PASS (4096 pixels per mode, zero mismatches and maxError=0 for all three). A9 failed: intermittent brief camera sticking, wall ride-up, slow extension after low ceiling. Supplied 21 timing samples show 143–144 FPS, frame 6.944–6.955 ms, queue .026–.029 ms, endFrame 5.271–5.467 ms, 15 nodes/30 draws; feet height .002m and no reported stuck events. All supplied WALK samples show zero boom with eye at anchor, consistent with first-person mode, not evidence of third-person behavior. Collision inspection: 15 sources, 172 triangles. GPU verification satisfies the outstanding M4 standalone check on this revision. M5 acceptance blocked only by A9; next investigate camera anchor overlap, orbit direction and recovery rate, add explicit camera-mode logging and focused tests. No runtime change in this evidence commit.

## M5.8.1 focused retest procedure
After successful CI, use new scanned M5 Windows artifact. Launch --walk, confirm THIRD PERSON HUD (B toggles), enable T, repeat orbit at wall/corner and pillar, walk beneath and out of low ceiling, report any remaining hitch or vertical motion. Supply WALK mode=third lines including obstructed, limit, radius, reducedRadius and pitch, ideally before/during/after each symptom. Retest B/R. Previously passed movement and GPU checks need not be repeated unless regressions appear. A9 was initially failed; see final disposition below.

## Final disposition — 2026-11-30
Owner reports the M5.8.1 tests pass and explicitly accepts the current camera implementation for now, noting that accurate third-person assessment requires a visible character for the camera to follow. Accept M5 collision, movement and baseline camera obstruction on the tested Windows setup, with this limitation. The original A9 failure remains recorded in the hardware evidence above. No new detailed third-person telemetry or independently verified CI run was supplied with the final report; do not infer specific visual results beyond the owner's acceptance. Revisit camera framing, orbit continuity, wall/ceiling transitions, clipping and recovery with a visible animated character during M6 integration; continuous lateral camera sweeps remain deferred. M5 closed for current scope; M6 skeletal animation, glTF skinning and blending next.
