# M6.9 — skeletal animation hardware acceptance (accepted)
Owner reports all M6.8 tests passed. Earlier hardware evidence is retained below; this final gate is a focused regression of the packaged build, not a repeat of every earlier milestone. Use only the final retrogiva-m6-windows-x64 artifact from a successful package-security job. Do not use candidate-UNVALIDATED or bypass security warnings. Record COMMIT.txt, GPU/driver, resolution and pacing settings. Executable unsigned.

## Commands
From extracted package in PowerShell:
```powershell
Get-Content COMMIT.txt
.\retrogiva-tool.exe --validate-avatar avatar.glb
.\retrogiva-tool.exe --validate-avatar blender-avatar.glb
.\retrogiva-tool.exe --validate-weighted-avatar blender-avatar.glb
.\retrogiva.exe --gpu-verify
.\retrogiva.exe --gpu-skin-verify
.\retrogiva.exe --character walk-diagnostic.glb blender-avatar.glb
```
Expected both AVATAR PASS frames=180 clips=3; WEIGHTED AVATAR PASS with positive mixed and moved counts; GPU_VERIFY PASS and GPU_SKIN_VERIFY PASS, zero mismatches/maxError in each mode (4096 pixels). Skin diagnostic must have nonblank reference. Record actual output, not expected values.

## Final checks
| ID | Test | Acceptance | Status |
|---|---|---|---|
| B1 | Package identity and native validation | Commit recorded, both avatar validators and weighted validator pass | PASS (owner) |
| B2 | Static and skin GPU checks | All modes exact, both PASS | PASS (owner) |
| B3 | Blender avatar spawn, idle, walking, changing direction | Materials correct, weighted knees/elbows bend, no unexpected separation; faces travel | PASS (owner) |
| B4 | Rapid starts/stops/reversals, blocked wall | Transitions without obvious pose snaps, idle when stopped, no stuck animation | PASS (owner) |
| B5 | Stairs, gentle ramp, ledge and landing | Collision remains functional; Air on fall and returns to idle/walk | PASS (owner) |
| B6 | Low ceiling at high/low pitch, pillar and corner orbit | No visible camera inside avatar; safe adjustment or hidden automatic first person; prompt restoration | PASS (owner) |
| B7 | B manual view toggle, R reset, repeat movement | Avatar hidden in first person, restored in third; reset clears playback and camera | PASS (owner) |
| B8 | T logging: 5 seconds stationary, 5 seconds moving, repeated ceiling transitions | Capture ANIM, WALK, SCENE_TIMING; no recurring visible stalls or errors | PASS (owner) |
| B9 | Legacy --walk and --scene smoke | Original movement and static rendering start and remain usable | PASS (owner) |

B9 commands:
```powershell
.\retrogiva.exe --walk walk-diagnostic.glb
.\retrogiva.exe --scene steampunk-diagnostic.glb
```
Check each briefly, not a full M4/M5 retest. Record failures or partial results. No arbitrary FPS threshold; CPU timings are not GPU timestamps and include pacing. Keep the same resolution/settings for timing.

## Prior evidence
M6.1–M6.5 owner reports CI passed. M6.6 owner reports AVATAR PASS frames=180 clips=3, Windows/Vulkan RTX 2080 NVIDIA 610.74.0.0, GPU_SKIN_VERIFY PASS with 4096 pixels per mode, mismatched=0, maxError=0, lit counts 256/256/288. Low-ceiling issue observed then addressed in M6.7; owner reports everything works and feels much better. M6.8 owner reports all tests passed; no detailed output or exact tested build supplied with that report. M4/M5 static GPU verification previously passed. These are owner-reported results, not independently executed tests.

## Scope and closure
Initial skeletal pipeline, imported Blender rig, local blending, GPU deformation, collision-driven locomotion and follow camera. Production rig/exporter integration, root motion, IK, run/jump states, animation events, masks, phase synchronization, continuous lateral camera sweeps and performance optimization are deferred. No guarantee for arbitrary character geometry or all platforms. M6 accepted for current scope; M7 entities and interactions follows. 

## Final owner hardware evidence — 2026-11-30
Tested commit `6662fb21070e110fa6a9e4b1e6063746c3368edc` (M6.8 runtime), not M6.9 packaging/documentation commit `a78c7a1ae91e9cbef861895c97d9d58df9420f6c`. M6.9 changed no runtime code. Accept functional hardware results on the tested revision; final M6.9 package-specific CI/security status not independently verified. Owner reports B1–B9 PASS and both previous diagnostics work fine. Both avatar validators: AVATAR PASS frames=180 clips=3. WEIGHTED AVATAR PASS vertices=1168 mixed=272 moved=240 joints=13. Windows SDL GPU Vulkan RTX 2080 NVIDIA 610.74.0.0. GPU_VERIFY PASS and GPU_SKIN_VERIFY PASS; each of six modes 4096 pixels, mismatched=0, maxError=0; skin lit counts 256/256/288. B8 accepted by owner report; no raw timing, resolution or pacing settings supplied, so no quantitative performance claim. M6 closed for current functional scope; no runtime changes in closure commit.
