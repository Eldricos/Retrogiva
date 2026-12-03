# M9.10 — Final integration baseline
Status: accepted; see M9_ACCEPTANCE.md. M9.1–M9.9 accepted; last tested gameplay revision 6392a39 (CI 47011698433, owner 10/10 final quality). This milestone consolidates, not expands gameplay.

## Integration audit
- Save codec/scene validation: bounded v1 snapshot, staged collision, registry handles preserved; filesystem tests now added. Single shared slot, grounded save only; no power-loss/concurrent writer guarantee.
- Restore: navigation gate links resynchronized, collision source span refreshed, event ledgers cleared, dead animation terminal pose. Audio reset previously treated restored nonzero gate fraction as movement and cleared mute/ambient preferences: seed positions and preserve session preferences on load. R reset retains its existing policy.
- Particle pool capped at 1024, two blend draws; audio capped at 32 voices. AudioGuard stops SDL callback before mixer/space destruction (source audit; repeated lifecycle hardware verification still needed). GPU avatar/scene resources RAII; no new GPU resources allocated on load.
- Vertical slice native route exercises combat, mechanisms, completed save and reset. Legacy diagnostics retained. Existing SHA-256 provenance and security scan retained, no bypass.
- Scope limits: room-local navigation in slice, linear topology, synthetic lightmaps, some render-only decoration, close-range automata, transient AI/animation/audio/particle state reconstructed, no new enemy archetypes.
- Remaining audit: actual cross-platform CI, repeated hardware lifecycle, quantitative performance, documentation closure. Source inspection not proof of leak-free execution.

## Run
From scanned package working directory:
```powershell
.\retrogiva-tool.exe --validate-save-filesystem
.\retrogiva-tool.exe --validate-save-codec
.\retrogiva-tool.exe --validate-save-scene game-audio-diagnostic.glb
.\retrogiva-tool.exe --validate-vertical-slice vertical-slice.glb
.\retrogiva.exe --gameplay vertical-slice.glb blender-avatar.glb
```
WASD move, mouse aim, left click pulse, E interact, F reload, B camera, X shoulder, F5 save/F9 load, R restart, Esc exit, Tab mouse capture. 5 legacy HUD, T console timing, Y navigation, V visibility, H lights, M lightmaps, 6 mute, 7 ambience, I emitters, Z particle visibility, U fullscreen; J/N diagnostic damage/heal. K scene-only capture.

## Controlled performance baseline
Record CPU/GPU/OS, internal resolution, window/fullscreen, refresh/pacing, visibility/lights/lightmaps settings. Use identical spawn and stationary camera, wait 5 seconds, T telemetry, collect at least 30 SCENE_TIMING records per configuration at 640x480 and 800x600, visibility off/on, lights and maps on. Reset timing via toggles, avoid transition samples. Also record one full mission with telemetry and repeat save/load/reset ten times; report crashes, stuck state, voice/particle drops and any drift. Include raw logs, not just FPS. Frame time is paced, not isolated GPU/CPU throughput; compare queueMs/endFrameMs separately. No fixed performance threshold until actual baseline collected.
## Hardware checklist
Native validators pass; mission completes; 10 cycles save/load/reset without new errors; reload and moving lift restore; stationary open gate does not emit phantom movement sound after load; mute and ambient disabled remain disabled across F9; reenable audio; corpses remain final pose; wrong/missing/malformed save rejected without mutation; legacy diagnostics smoke; both resolutions/cameras and fullscreen; clean quit/relaunch; collect timing and capacity telemetry. Back up real save before destructive tests. Final acceptance requires CI and owner confirmation.

## Uncapped presentation (M9.10 second increment)
Create retrogiva.ini in working directory with [render] section and vsync=0 (default 1). SDL 3.4.14 retained. After SDL's display configuration, explicit GPU SDR IMMEDIATE mode is requested when supported; fall back to MAILBOX then VSYNC with logged result. Normal vsync=1 explicitly restores VSYNC. GPU_PRESENT reports successful request, not independent confirmation of physical display behavior. Reapplied on U/Alt+Enter display changes. Existing two-frame fences retained; no unsafe queue growth. SCENE_TIMING adds fenceWaitMs (beginFrame CPU fence wait), renderPresentMs (CPU SDL_RenderPresent duration, subset of endFrameMs), vsync (requested configuration). Simulation delta uses steady_clock submillisecond precision, clamped as before; no gameplay rate tied to render FPS. Repeat P1–P4 with both vsync=1 and 0, record GPU_PRESENT and startup video driver. If immediate is accepted but FPS remains refresh-bound, investigate compositor/driver or offscreen benchmark; no guarantee of uncapped physical presentation. CI and actual GPU verification pending.

## Uncapped hardware acceptance — 2026-12-02
Owner reports 11/11 PASS: immediate mode accepted, FPS above 144, new timing fields, window/fullscreen, movement, enemy/combat timing, audio/particles, save/load/restart, synchronized mode restoration, no corruption/crashes. Tested code revision assumed 93e512a (owner did not explicitly supply build SHA). CI success independently verified: 47022562436.
Owner-provided log 1615 lines, 66 one-second SCENE_TIMING samples, 640x480, vsync=0, lights/maps on, two manual successful mission playthroughs (different paths/combat and sample counts; not matched-camera benchmark). Arithmetic mean of reported interval values; not per-frame percentiles.

| Metric | Visibility off (38 samples) | Visibility on (28 samples) |
|---|---:|---:|
| FPS mean (range) | 373.316 (311–404) | 494.250 (359–681) |
| frameMs mean (range) | 2.67384 (2.464–3.187) | 2.07114 (1.467–2.779) |
| queueMs mean | 0.84158 | 0.57414 |
| endFrameMs mean | 0.60226 | 0.55236 |
| fenceWaitMs mean | 0.02084 | 0.02018 |
| renderPresentMs mean | 0.30095 | 0.27818 |
| draws mean (range) | 608.895 (603–611) | 298.393 (72–585) |
| nodes mean | 259.526 | 122.393 |
| rooms mean | 6 | 3.571 |

Observed mean FPS +32.4%, frame time -22.5%, draws -51.0% with visibility on (descriptive comparison, not isolated causal speedup). Both VERTICAL SLICE OBJECTIVE PASS, eight shots/eight target hits/two defeated enemies each, red key, lift and final plate progression; final HP90 and HP100, ammo 2/20 and 4/18. Audio maximum sampled 5/32 voices, zero dropped/rejected; particles 168/1024 sampled maximum, zero drops, max two draws. Moving mechanism interval mean up to 0.401ms, up to 510 rebuilds in an interval; candidate for M10 profiling, not blocking. Existing off-mesh navigation limitation remains. No SAVE_STATE lines in this log; save/load test relies on owner's report. No GPU model, 800x600 or synchronized timing samples supplied. Subsequently completed: controlled stationary P1–P4, repeated lifecycle and specific filesystem/audio restoration regression checklist; see M9_ACCEPTANCE.md. No new gameplay code needed for uncapped acceptance.
