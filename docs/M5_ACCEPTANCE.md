# M5.8 — hardware acceptance (pending)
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
| A1 | Spawn/reset, stand still 5 seconds | Grounded, no vertical drift, reset restores position/orientation | Pending |
| A2 | Walk flat floor, diagonally into west wall, then corner | Smooth movement, wall slide, stop at corner, no visible penetration or stuck | Pending |
| A3 | West narrow corridor (0.8m clear) | Pass through with 0.6m diameter capsule | Pending |
| A4 | Blue three 0.18m stairs west of centre | Ascend and descend without getting stuck | Pending |
| A5 | Red 0.4m step near centre | Cannot climb from floor | Pending |
| A6 | Blue gentle ramp east, red steep ramp farther east | Gentle ascent/descent; steep ascent rejected | Pending |
| A7 | Low ceiling south of centre | Character passes only if clearance permits; no clipping | Pending |
| A8 | North ledge and lower landing | Airborne then grounded after 1m drop | Pending |
| A9 | Back wall/pillar, orbit with mouse | Camera retracts immediately, recovers smoothly; no sustained visible clipping | Pending |
| A10 | B toggle, R reset, repeat A9 | Camera state resets, no crash | Pending |
| A11 | T timing on, stationary and moving 5 seconds each | Supply WALK and SCENE_TIMING lines; no recurring stalls | Pending |
| A12 | --scene steampunk-diagnostic.glb | Existing free-fly and lighting remain functional | Pending |
| A13 | --gpu-verify | Exact RGB verification in all three modes; report output | Pending |

Known exclusions: no visible character mesh, jumping, crouching, dynamic collision, swept lateral orbit path or guaranteed safe camera when anchor overlaps. Course is procedural, not a production level. A7 is a clearance observation, not a promise that 1.85m blocks a 1.8m capsule. If falling outside course use R. Record partial or failed cases instead of accepting by default. No fixed FPS threshold without agreed hardware target; report actual measurements and pacing settings. M5 remains open until evidence reviewed. M6 follows acceptance.
