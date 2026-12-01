# M7.9 — Interactive gameplay final acceptance (accepted)

Use only the final retrogiva-m7-windows-x64 artifact from a successful package-security job. Do not use candidate-UNVALIDATED or bypass security warnings. Executables are unsigned development builds. This gate consolidates M7, not a repeat of all earlier individual mechanism tests.

## Evidence already accepted

| Stage | Successful CI revision | Hardware owner report |
|---|---|---|
| M7.1 Entity lifecycle | 5ddff425 | CI only |
| M7.2 Entity import | a52692b9 | CI only |
| M7.3 Interaction | eea47175 | 7/7 |
| M7.4 Doors | 4517003a | 12/12 |
| M7.5 Elevators | 95d51023 | 13/13 |
| M7.6 Inventory | c2a040d6 | 13/13 |
| M7.7 Triggers | cd556729 | 12/12 |
| M7.8 Combined environment | c25748ce | 15/15 |

72/72 owner-reported checks across M7.3–M7.8, not independent physical executions. Exact tested package commit not supplied with each report. M7.4 side-contact opening issue resolved and verified in M7.8. M7.2 and M7.7 fixture failures corrected before acceptance. GitHub Actions run 46552876667 at c25748cec1d9affdeadc086dd40edebcb0e8e177: Blender exporter, shaders, all eight Linux/Windows Debug/Release headless ON/OFF builds and package-security passed. ClamAV 28 files scanned, 0 infected; executable SHA256 03404403df466c967862a57eba1cde2931bf4f29242f1e32c9a0c90581f004bd. This is prior-package evidence only, not the M7.9 package.

## Final package identity

From extracted package in PowerShell, verify every listed checksum before running executables (manifest is not a signature):
```powershell
Get-Content COMMIT.txt
Get-Content BUILD-PROVENANCE.json
Get-Content CLAMAV-SCAN.txt
Get-Content SHA256SUMS.txt | ForEach-Object {
    if ($_ -notmatch '^([0-9a-f]{64})  (.+)$') { throw "Invalid manifest entry" }
    $expected = $Matches[1]; $file = $Matches[2]
    if ((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant() -ne $expected) {
        throw "Checksum mismatch: $file"
    }
}
```
Compare commit/run to the successful GitHub run; verify ClamAV zero infected, Defender clean or explicitly unavailable. Record actual commit, GPU/API/driver, resolution and pacing settings.

## Native and GPU regression

```powershell
.\retrogiva-tool.exe --inspect-entities interaction-diagnostic.glb
.\retrogiva-tool.exe --validate-combined combined-diagnostic.glb
.\retrogiva-tool.exe --validate-avatar avatar.glb
.\retrogiva-tool.exe --validate-avatar blender-avatar.glb
.\retrogiva-tool.exe --validate-weighted-avatar blender-avatar.glb
.\retrogiva.exe --gpu-verify
.\retrogiva.exe --gpu-skin-verify
```
Expect ENTITIES PASS count=10, COMBINED PASS rooms=6 portals=5 stages=6, both AVATAR PASS frames=180 clips=3, positive mixed/moved weighted vertices, GPU_VERIFY PASS and GPU_SKIN_VERIFY PASS with all three modes each 4096 pixels, mismatched=0, maxError=0 and nonblank skin output. Record actual outputs.

## Extended gameplay and performance

```powershell
.\retrogiva.exe --gameplay combined-diagnostic.glb blender-avatar.glb
```
Complete the route three times, R between completions. Manual entry door, green plate, red card left in storage, security reader, elevator, raised walkway, final plate and exit marker. Confirm COMBINED OBJECTIVE PASS each time; verify reset clears objective, restores card/locks/triggers/lift. Include B camera switching, V optimization comparison, H/M lighting toggle. Spend at least five minutes total in combined gameplay; no crashes, persistent stuck states, visible geometry disappearance or recurring stalls.

Use T logging, hold fixed resolution and pacing settings; record a representative full SCENE_TIMING and MECHANISM_TIMING pair per phase: idle with all mechanisms stopped (5s), moving door (repeat open/close for ~5s), occupied lift (repeat trips for ~10s), and ordinary walking (5s). Repeat idle/walking with V toggled if practical. Note FPS, frameMs, queueMs, endFrameMs, meanMs, rebuilds and triangles; meanMs averages CPU mechanism work per frame, rebuilds are interval counts, not per-frame. CPU timings include pacing and are not GPU timestamps. No invented performance budget; identify noticeable stalls and document measurements. No claim of bounded memory use without measurements.

Legacy smoke:
```powershell
.\retrogiva.exe --gameplay interaction-diagnostic.glb blender-avatar.glb
.\retrogiva.exe --character walk-diagnostic.glb blender-avatar.glb
.\retrogiva.exe --walk walk-diagnostic.glb
.\retrogiva.exe --scene steampunk-diagnostic.glb
```

## Final gate

| ID | Acceptance | Status |
|---|---|---|
| C1 | Final package identity, checksums and security evidence | PASS |
| C2 | Native combined, entity and avatar validators pass | PASS |
| C3 | Static and skin GPU verifiers pass | PASS |
| C4 | Three complete routes and resets, objective correct | PASS |
| C5 | Five-minute gameplay stability, no recurring stalls | PASS |
| C6 | Both cameras, V visibility, H/M lighting correct | PASS |
| C7 | Timing evidence collected in stationary, door, lift and walking phases | PASS |
| C8 | Original interaction diagnostic smoke | PASS |
| C9 | Character, walk and static scene legacy smoke | PASS |

## Scope / deferred work

Full collision BVH rebuild on moving mechanisms, passenger clearance temporary BVH, once-per-frame mechanism and trigger updates, center-ray single passenger support, vertical-only fixed travel, conservative closing, no mechanism-world collisions, no automatic door/portal connectivity, moving nodes always rendered under visibility optimization. Trigger AABB feet samples, edge commands rather than continuous ownership, no chained/timed events. Keycard-only inventory, no persistence; diagnostic-specific completion, synthetic RGB lightmap rather than Cycles bake. No combat, AI, navigation or production performance guarantee. M8 combat/navigation/enemy AI follows final acceptance; M9 presentation/save/load/vertical slice; M10 optimization/tooling/production readiness. Final closure requires owner results; this revision changes documentation and package contents only.

## Final evidence — 2026-11-30 (owner local date)
Tested commit `1f76e1383284e152376e2452d2a39d4b0dfbc9f9`. GitHub Actions run 46559070242 independently verified success in all 11 jobs, including package-security. ClamAV scanned 29 files, zero infected; PACKAGE_SECURITY PASS executable SHA256 350c452744474e117578121b9a200ce0c55e1427cffcf3353f3b0e296557fc80. Owner supplied PACKAGE CHECKSUMS PASS for all 29 manifest entries, including provenance and security reports. Local report contents not separately supplied; CI security evidence and local checksum result accepted together. Unsigned development build; checksums are not authentication or a guarantee of safety.

Owner native outputs: ENTITIES PASS count=10; COMBINED PASS rooms=6 portals=5 stages=6; both AVATAR PASS frames=180 clips=3; WEIGHTED AVATAR PASS vertices=1168 mixed=272 moved=240 joints=13. Windows SDL GPU Vulkan NVIDIA GeForce RTX 2080, NVIDIA 610.74.0.0. GPU_VERIFY PASS and GPU_SKIN_VERIFY PASS, all six modes 4096 pixels each, mismatched=0 maxError=0; skin lit=256/256/288. Owner confirms three complete routes/reset, at least five minutes without recurring stalls/crashes, both cameras/visibility/lighting toggles, original interaction and legacy character/walk/scene smoke. Two explicit objective completions in supplied trace; third confirmed by owner.

Performance baseline (640x480, 624 collision triangles, lights/maps on, observed pacing approximately 144 FPS; configured pacing not supplied): sampled 143–145 FPS, interval mean frameMs 6.927–6.956; idle mechanism meanMs .008–.010, walking without mechanism motion .008–.009, sustained door movement .212–.253, sustained occupied lift .393–.472. Up to 144 rebuilds per reporting interval; highest observed mechanism interval mean .472ms, not a per-frame peak. Matched stationary view after card collection: visibility off/on rooms 6/3, nodes 98/52, draws 252/138, representative queueMs .312/.226, FPS essentially unchanged. No uncapped throughput, GPU time, frame percentile or memory measurements. Retain current dynamic BVH for this scope and revisit scaling in M10. All C1–C9 accepted. M7 closed; closure commit documentation only, tested package remains the above revision.
