# M8.9 — Combat, navigation and AI final acceptance (accepted)

Use only the final retrogiva-m8-windows-x64 artifact from a successful package-security job. Do not use candidate-UNVALIDATED or bypass security warnings. Executables are unsigned development builds. This gate consolidates M8, rather than repeating every earlier individual test.

## Accepted evidence

| Stage | Successful CI revision | Actions run | Owner hardware report |
|---|---|---|---|
| M8.1 Health | b708c4c3 | 46566353889 | 14/14 |
| M8.2 Weapon | e9aa302c | 46573323529 | 15/15 |
| M8.3 Combat | eab3e0ed | 46577388733 | 15/15 |
| M8.4 Animated enemies | 3a3a5d4c | 46582483736 | 16/16 |
| M8.5 Navigation | baea4952 | 46590020320 | 16/16 |
| M8.5.1 Ramp correction | ef4791e0 | 46744681203 | 5/5 |
| M8.6 Routes | 7d75e2c6 | 46751922718 | 17/18 |
| M8.7 Behaviour | bb574c61 | 46760873286 | 20/20 |
| M8.8 Integrated | 13971c1c | 46763879601 | 24/24 |

142/143 owner-reported checks, not independent physical executions. Exact local package provenance not supplied for each earlier test. M8.6 gate-open manual route test remains pending: the owner accepted proceeding because static graph routes do not change with the gate. Native ROUTE PASS explicitly verifies closed obstruction and opened traversal. M8.5 ramp issue corrected and retested. M8.2 third-person indicator overlap corrected in M8.8. Room-local navigation means enemies cannot follow across unlinked doorways even when still sensing the player; owner reports this in M8.8. Treat as deferred M9 scope, not a claim of fully dynamic navigation.

Previous package: run 46763879601, commit 13971c1ca4a2273a2b8201715a66fbafd1d40b5b, all 11 jobs independently verified successful (Blender exporter, shaders, all eight Windows/Linux Debug/Release headless ON/OFF builds, package-security). ClamAV 37 files scanned, zero infected; PACKAGE_SECURITY PASS executable SHA256 ae29aded686e77450028c020a91e60111b837230310daab047c39113b6d7b826. This is M8.8 evidence only.

## M8.8 performance and completion evidence

Owner supplied 416 lines of gameplay telemetry. 19 SCENE_TIMING and 19 MECHANISM_TIMING interval samples, all after both automata were defeated; 640x480, dynamic lights and lightmaps on, visibility off. Observed FPS 143–144, frameMs mean 6.948842 range 6.943–6.954; queueMs mean .478947 range .441–.591; endFrameMs mean 4.239421 range 4.009–4.365; mechanism meanMs mean .084 range .006–.375, 624 collision triangles, up to 144 rebuilds per interval. 98 visible nodes, 256–260 draws depending on avatar visibility, six rooms. Timing means are unweighted across reporting intervals, not individual-frame percentile or GPU measurements. Both corpses continue to render. No active-AI comparison or isolated AI timings in this trace. No claim of memory stability or uncapped throughput. 

One explicit INTEGRATED OBJECTIVE PASS; two enemies at 0 HP with held Death time 1.042, player 80/100 HP, eight shots, 4 loaded/18 reserve, red key collected, security unlocked, lift fully raised with grounded rider at Y=2.150, final trigger fired, exit gate fully open. Initial lift blockage resolved after repositioning/toggling; no persistent stuck state in supplied samples. Owner reports all 24 M8.8 checks PASS, no noticeable stalls/crashes.

## Final package identity

Download only the scanned artifact from the successful M8.9 run. Extract to a fresh directory, inspect reports and verify every manifest entry before executing. Manifest is not a signature. Do not bypass OS warnings.

```powershell
Get-Content COMMIT.txt
Get-Content BUILD-PROVENANCE.json
Get-Content CLAMAV-SCAN.txt
Get-Content DEFENDER-SCAN.txt
$count = 0
Get-Content SHA256SUMS.txt | ForEach-Object {
    if ($_ -notmatch '^([0-9a-f]{64})  (.+)$') { throw "Invalid manifest entry" }
    $expected = $Matches[1]; $file = $Matches[2]
    if ((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant() -ne $expected) {
        throw "Checksum mismatch: $file"
    }
    $count++
}
"PACKAGE CHECKSUMS PASS count=$count"
```

Compare commit/run with GitHub Actions; ClamAV zero infected, Defender clean or explicitly unavailable. Record actual commit, checksum count, GPU/API/driver, resolution and pacing settings.

## Native and GPU regression

```powershell
.\retrogiva-tool.exe --validate-combat combat-diagnostic.glb
.\retrogiva-tool.exe --validate-enemy enemy-diagnostic.glb
.\retrogiva-tool.exe --validate-navigation navigation-diagnostic.glb
.\retrogiva-tool.exe --validate-navigation route-diagnostic.glb
.\retrogiva-tool.exe --validate-behaviour behaviour-diagnostic.glb
.\retrogiva-tool.exe --validate-integrated integrated-diagnostic.glb
.\retrogiva-tool.exe --validate-combined combined-diagnostic.glb
.\retrogiva-tool.exe --validate-weighted-avatar blender-avatar.glb
.\retrogiva.exe --gpu-verify
.\retrogiva.exe --gpu-skin-verify
```

Expect COMBAT PASS, ENEMY PASS, NAVIGATION PASS (6 sources, 22 triangles, 21 links, 2 components), NAVIGATION TRAVERSAL PASS and NAVIGATION VALIDATED, ROUTE PASS, BEHAVIOUR PASS, INTEGRATED PASS, COMBINED PASS, WEIGHTED AVATAR PASS, GPU_VERIFY PASS and GPU_SKIN_VERIFY PASS. GPU modes each 4096 pixels, zero mismatches/maxError=0, nonblank skin output. Record actual outputs.

## Extended gameplay

```powershell
.\retrogiva.exe --gameplay integrated-diagnostic.glb blender-avatar.glb
```

Complete three routes, reset between each, at least five minutes total. Confirm objective only after both defeated, red key collected, security unlocked, lift and final trigger traversed. Use both first-person and shoulder aiming across completions; X original framing optional inspection. Include one separate player-death/reset cycle by enemy damage, ensure death suppresses movement, use/fire/reload, R restores enemy spawns/health, ammunition, locks, key, triggers, lift and objective. No required diagnostic J/N healing during completion routes. Verify V/H/M toggles and Y debug overlay, no crashes, persistent sticking, repeated visual stalls or geometry disappearance.

## Active-AI timing baseline

Use T; keep resolution, pacing, lighting and visibility fixed for comparisons; Y off for measured phases. Supply representative full SCENE_TIMING, MECHANISM_TIMING, AI_STATE, HEALTH and ENEMY_ANIM lines (prefer at least five interval samples per phase when feasible; shorter attack samples are fine). Include phase labels. Record:

1. Idle, both enemies alive, before opening entry gate (5 seconds).
2. Active pursuit (several seconds; retreat and repeat if needed).
3. Attack / combat (short samples; do not require remaining stationary until death).
4. Both enemies defeated, stationary after mechanism motion stops (5 seconds).
5. Ordinary walking and occupied lift travel.
6. Matched stationary view V off/on, unchanged camera and lighting, 5 seconds each.

May use behaviour-diagnostic.glb for extended pursuit/attack if integrated course pursuit is too brief; label scene and do not compare different scenes as a controlled AI-only benchmark. For best comparison use same view and both alive/defeated with same player avatar visibility; if not possible report conditions. FrameMs, queueMs, endFrameMs are CPU interval means including pacing, not GPU timestamps. Mechanism meanMs is mean CPU mechanism time per frame; rebuilds are interval totals. No dedicated AI CPU timer, memory profiler or percentile measurement in M8.9. Assess overall observed performance, not isolated AI cost or uncapped FPS. Prior post-defeat measurements are reference only.

## Regression smoke

```powershell
.\retrogiva.exe --gameplay combined-diagnostic.glb blender-avatar.glb
.\retrogiva.exe --gameplay behaviour-diagnostic.glb blender-avatar.glb
.\retrogiva.exe --gameplay route-diagnostic.glb blender-avatar.glb
.\retrogiva.exe --gameplay interaction-diagnostic.glb blender-avatar.glb
.\retrogiva.exe --character walk-diagnostic.glb blender-avatar.glb
.\retrogiva.exe --walk walk-diagnostic.glb
.\retrogiva.exe --scene steampunk-diagnostic.glb
```

Brief smoke only: load, basic movement/interaction, relevant behaviour and reset. Previous individual acceptance stands unless regression observed.

## Final gate

| ID | Acceptance | Status |
|---|---|---|
| C1 | Final package provenance, manifest and security evidence | PASS |
| C2 | Native M8 and combined/weighted avatar regression validators | PASS |
| C3 | Static and skin GPU verifiers | PASS |
| C4 | Three integrated objective completions and full resets | PASS |
| C5 | Enemy-caused player death, action suppression and reset | PASS |
| C6 | Both cameras, crosshair, visibility/lighting and navigation toggles | PASS |
| C7 | Five-minute stability, no persistent stalls or crashes | PASS |
| C8 | Active and defeated enemy, mechanism and visibility timing evidence | PASS |
| C9 | Previous gameplay and legacy mode smoke | PASS |

## Scope and deferred work

M9 proposed: connect room navigation with door-dependent links, improve unreachable-target behaviour, attack animation/FX, spatial audio, HUD, save/load and playable vertical slice. M10: resource sharing, navigation queries, BVH rebuild scaling, profiling and production readiness. No dynamic links, actor-to-actor avoidance or physical actor obstruction, automatic nav generation, funnel smoothing, enemy elevator traversal, hearing/factions, attack animation or audio yet. M8.9 changes documentation and package contents only; no gameplay source changes. Final owner results and successful final CI/security evidence reviewed below.

## Final evidence — 2026-12-01 (owner local date)
Acceptance preparation revision 8cedadd91aadc95b1385c99093b28952c1c3316d, GitHub Actions run 46769122822 independently verified all 11 jobs successful, including Blender exporter, shaders, eight Windows/Linux Debug/Release headless ON/OFF builds and package-security. ClamAV scanned 38 files, zero infected; PACKAGE_SECURITY PASS executable SHA256 4cbbda0a33446a500dec286b9888e587e2f5043f2e48927e3c0bf34f63a449a0. Owner reports C1–C9 PASS, including package identity/checksums/security, native and GPU validators, three complete objectives/reset, enemy-caused death/action suppression/reset, both cameras and toggles, at least five minutes stability, performance evidence and legacy smoke. Local exact commit/manifest count, local security report contents, exact native/GPU output and current GPU/driver not separately supplied; accepted owner checklist together with independently verified CI. Previous M7 hardware was RTX 2080 Vulkan but not independently re-established in M8.9. The new trace contains no objective completion markers; the three completions are owner-reported, not counted from the trace. Unsigned development build; manifest not signature and scan not guarantee of safety.

Owner trace: 1519 lines, 67 SCENE_TIMING and 67 MECHANISM_TIMING intervals, all 640x480 lights/maps on, observed 143–145 FPS, frameMs 6.944–6.954 (mean 6.949731), queueMs .372–.542 (mean .449821), endFrameMs 4.034–4.490 (mean 4.345179), mechanism meanMs .006–.382 (mean .041448), 624 collision triangles and up to 144 rebuilds per interval. Unweighted means of interval reports, not per-frame percentiles. Phase labels are supplied by owner, not a controlled benchmark; combat section includes pursuit, attacks, one defeated enemy, and final defeat. Sampled phases:

| Phase | Intervals | frameMs mean | queueMs mean | mechanism meanMs range |
|---|---:|---:|---:|---:|
| Both alive idle | 5 | 6.949600 | .516600 | .007–.008 |
| Pursuit | 3 | 6.950667 | .411333 | .006–.194 |
| Combat sequence | 23 | 6.949478 | .429783 | .006–.135 |
| Both defeated stationary | 5 | 6.950600 | .468200 | .006–.007 |
| Ordinary walking | 14 | 6.949571 | .457500 | .006–.007 |
| Occupied lift | 5 | 6.949800 | .438600 | .224–.382 |
| Visibility off matched view | 6 | 6.950500 | .458167 | .007 |
| Visibility on matched view | 6 | 6.949167 | .458000 | .007 |

No sustained change in sampled frame pacing during pursuit/combat. No inference of isolated AI cost, uncapped throughput, GPU time, memory behaviour or frame percentiles. Draws differ with camera/animation: 362 idle, 358 pursuit, 259–362 combat, 263 defeated; draw-count change is not an AI-only cost measure. Matched spawn view after reset: visibility off/on 99/98 nodes, 263/260 draws, six rooms both, queue mean essentially identical; only ~1.1% draw reduction, no demonstrated speedup. Retain conservative visibility semantics for now, revisit selective visibility and resource sharing M10. Different idle sections show 362 vs 263 draws even with both alive; not enough evidence to attribute cause, investigate with per-pass/per-instance draw diagnostics rather than assume death removes all draws. Occupied lift trace confirms carrying=1, grounded=1, sampled feet heights .267–2.151, no player blocked/stuck, peak reported interval mean mechanism .382ms (~5.5% of 6.95ms), not instantaneous peak. Door motion during pursuit up to .194ms/136 rebuilds. Prior M7 occupied lift .393–.472ms not a controlled comparison.

Combat trace: world hit, eight target hits, both enemies killed, one reload, player 60 HP and 3 loaded/18 reserve after nine shots in that sampled sequence. Later separate post-defeat samples show 80 HP and 11 shots (do not combine as one run). Death poses hold at 1.042s. AI pursuing, attacking, blocked and dead states observed; rapid ATTACK/PURSUING transitions near attack boundary and BLOCKED while visible with player OFF_MESH confirm M9 needs state hysteresis and more robust reachable-goal selection. Cross-room door connectivity remains deferred. No runtime changes for closure. C1–C9 accepted; M8 closed. Tested acceptance package remains 8cedadd; documentation-only closure commit is not a new hardware-tested binary.
