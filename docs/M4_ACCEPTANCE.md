# M4 acceptance — indoor world and lighting

## Evidence
Validated implementation commit 94e0af42ac3578cad66ec2eed3721c22997c17ea, CI 46348434491: all 11 jobs successful; 121 headless/122 full C++ tests per configuration (972 planned executions across eight builds), seven Python tests, actual Blender GLB export, native asset and spawn validation, shader generation, package-security (19 files scanned, zero detections; not a guarantee of safety). Final artifact 15344933726. Earlier M4.5 CI 46338719793 demonstrated exact 12 RGB channel values through Blender export/native decode.

Owner Windows hardware test of M4.7: all functional checklist items reported passed, including room transitions, visibility, shutter, combined lighting, fog and presentation. Owner reported subtle flicker/pulse and initial camera looking upward. M4.8.1 corrected authoring orientation and refined tessellation, light contrast and synchronized diagnostic indicators. Owner confirmed lights now flash/flicker visibly and supplied timing from actual horizontal spawn. Native CI retained 64 nodes before shutter mask; runtime retains 63 after hiding open shutter. The original upward-facing 220->1 node benchmark is not representative and is superseded.

## Representative measurements
Owner-supplied five reports per configuration, stationary eye (0,1.6,8), dir (0,0,-1), 640x480, M4.8.1. Arithmetic means of reported samples, CPU timings in milliseconds.

| Visibility | Dynamic lights | Lightmaps | FPS | Frame ms | Queue ms | End frame ms | Rooms | Nodes | Draws |
|---|---|---|---:|---:|---:|---:|---:|---:|---:|
| Off | On | On | 143.4 | 6.896 | 0.7092 | 3.9644 | 9 | 220 | 530 |
| On | On | On | 143.2 | 6.9492 | 0.1412 | 5.1542 | 3 | 63 | 159 |
| On | Off | On | 143.4 | 6.950 | 0.0662 | 5.219 | 3 | 63 | 96 |
| On | Off | Off | 143.2 | 6.9494 | 0.0500 | 5.370 | 3 | 63 | 65 |

Like-for-like visibility comparison: 71.36% fewer nodes, 70% fewer draw calls, 80.09% less mean CPU queue time (5.02x speedup). Frame rate stable 143–144 FPS; consistent with prior refresh-limited observations, but no isolated GPU time or uncapped throughput demonstrated. CPU frame time includes pacing; endFrame includes submission/presentation; queue does not include all visibility work. Do not generalize to arbitrary levels.

## Acceptance and limitations
Accept M4 indoor world functionality and representative workload reduction on tested Windows setup, based on earlier functional checklist and focused owner report. Separate M4.8.1 GPU_VERIFY output, device/driver log and itemized repeat of each visual check were not supplied; exact GPU pixel regression remains unconfirmed for this revision. M2 exact framebuffer verification is historical, not a substitute. Carry standalone GPU verification into next hardware session; no additional full checklist requested. No independently measured GPU lighting colour fidelity, actual Cycles bake, Blender GUI authoring validation, shadows, cross-room light propagation, generalized door/emissive binding or collision. Keep visibility opt-in as implemented; no runtime changes in this acceptance commit. M5 next: collision representation, spatial queries, swept movement, third-person controller/camera and diagnostic acceptance. 
