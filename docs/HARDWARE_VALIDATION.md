# Retrogiva M2 hardware validation
Internal development package. GPL-3.0-or-later; corresponding source is in Eldricos/Retrogiva at the commit in COMMIT.txt. Windows x64, Vulkan-capable GPU and current drivers, Microsoft Visual C++ 2015–2022 x64 redistributable if needed. No Blender assets required. Extract the complete artifact and open PowerShell in its folder.

1. Run `./retrogiva.exe --gpu-verify`. Report GPU line and all MODE/GPU_VERIFY lines. Three 64x64 PPM files are saved; existing gpu-mode-N.ppm files in this directory are overwritten. Exit 0 indicates exact RGB agreement; exit 1 indicates failure. Test uses asymmetric known RGBA input and all three framebuffer modes, gamma 1, no overlay.
2. Run `./retrogiva.exe --demo-640`. Check room, rotating cube, HUD, camera WASD/mouse, Tab release/capture, T audio, R reset, Esc exit.
3. P cycles frame colour; O texture colour; F five samplers. Check stable dither in screen pixels, filtering changes and clean HUD.
4. G cycles fog; M material panels; H local lights and flicker; J steam; C culling. Check grille holes, glass, reflection, lightmap and fog, emissive scrolling, steam occlusion. Known steam limitation: opaque non-cutout geometry only.
5. I toggles integer scaling; L smooth/sharp; V VSync; U fullscreen; resize window, check 4:3 aspect and exit fullscreen. Alt+Enter also supported.
6. B cycles reference / late90s / sharp. All non-resolution settings change immediately; profile resolution applies at next launch. K saves pre-HUD PPM screenshot (capture-N.ppm). Report FPS and any glitches.
7. Exit normally, launch with no arguments to verify saved settings and profile resolution. Also explicitly run --demo-800 for 800x600. Settings saved to retrogiva.ini in working directory; delete that file to reset.
8. Report results and any errors. Capture images may be supplied for inspection. CI does not run a physical GPU test.

No installer, no bundled Vulkan driver or MSVC runtime. Package is a development test build, not a production distribution.

## Package integrity
If the browser or antivirus blocks the package, stop and report the exact warning. Do not bypass protection. Check GitHub artifact ZIP SHA256 and extracted SHA256SUMS.txt, review DEFENDER-SCAN.txt, DEPENDENCIES.txt and BUILD-PROVENANCE.json. Executable remains unsigned. Scan evidence is not a guarantee of safety. See PACKAGE_SECURITY.md.

Use only final artifact retrogiva-m2-windows-x64 from successful package-security job; never use candidate-UNVALIDATED. Review CLAMAV-SCAN.txt and Defender status (unavailable is not a clean Defender result). If blocked again, stop; seek vendor review.

## M2.6.5 diagnostic retest
Owner RTX 2080/Vulkan/NVIDIA 610.74.0.0: GPU_VERIFY PASS, 4096 exact pixels in each of three modes; room controls mostly passed, ~143 FPS; T inaudible, O/F/C visually inconclusive. Press T once and wait two seconds; report Audio output, Audio initialized, TONE requested and TONE result lines, whether audible. Peak/nonzero frames measure mixer PCM before SDL submission, not sound at speakers. X toggles isolated diagnostic geometry and resets camera. Use P to select RGBA8888 framebuffer; O cycles ramp quantization (left); F cycles checker filtering (right and receding floor); C toggles orange back-facing panel above checker (hidden with culling on). Approach ramp if differences subtle. X returns to room. Then perform existing presentation/persistence checklist. Do not bypass security warnings.

## M2.6.7 — final VSync retest
M2.6.5 owner confirmed all diagnostic tests including audio. Final presentation checklist passed except VSync: FPS stayed <=143 with both requests. Use current package --demo-640, leave camera stationary, wait at least four seconds with VSync on, press V, wait four seconds, press V again and wait four seconds. Report SDL VSync requested/accepted/confirmed logs and PACING lines for both states. Repeat in fullscreen only if useful. Confirmed=0 means SDL reports disabled, not proof of unsynchronized physical scanout; driver/compositor caps can remain. The demo omits explicit delay only when SDL confirms 0. endFrameMs includes rendering submission, overlay and presentation, not isolated swap wait. No need to alter driver/security settings. Other hardware checks previously passed.

## M3.8 scene viewer acceptance (pending)
Download scanned retrogiva-m3-windows-x64 and separate retrogiva-m3-scene GLB artifact from successful CI; do not use candidate-UNVALIDATED. Scene GLB and exporter ZIP are separate, not part of scanned Windows package. Run retrogiva-tool.exe --validate-glb blender-smoke.glb, then retrogiva.exe --scene blender-smoke.glb. Check visible floor texture, lightmap M on/off, mirrored door with C culling on, hidden room helper, spawn/reset R, free fly WASD/QE and mouse, G fog, P color precision, K capture, U fullscreen, Tab relative mouse, Esc exit. Record SCENE PASS console, visual observations and approximate FPS. Verify invalid file rejected. No collision expected. Test on trusted authored assets only.

M3.8 functional acceptance recorded in M3_ACCEPTANCE.md; owner reported all viewer tests worked. FPS and device log not supplied.

## M4 diagnostic package (M4.8 acceptance pending)
Use only final retrogiva-m4-windows-x64 from successful package-security job. The bundled steampunk-diagnostic.glb is included in candidate checksums, provenance and mandatory scan. Do not use candidate-UNVALIDATED or bypass warnings. Run retrogiva-tool.exe --inspect-world steampunk-diagnostic.glb, --inspect-lights and --inspect-lightmaps. Run retrogiva.exe --scene steampunk-diagnostic.glb. Spawn lower corridor facing hall. V toggles visibility; H local lights; M baked lightmaps; O diagnostic security shutter; T console timing; G fog; P frame color; K capture; R reset camera. For comparative timing hold stationary, use same resolution/settings, wait several seconds per mode, report SCENE_TIMING lines and visual differences. FrameMs includes pacing; queueMs CPU draw queue construction; endFrameMs CPU submission/presentation; not GPU timestamps. Fly through all rooms, test opening/closing shutter with V both off/on, look away/back, outside fallback, check no disappearing geometry other than intentional shutter. No collision or gameplay. RGB atlas procedural not actual bake. Further detailed acceptance checklist in M4.8.

## M4.8.1 focused retest
Use new successful scanned retrogiva-m4-windows-x64 only. Run retrogiva-tool.exe --inspect-spawn steampunk-diagnostic.glb: expected eye approximately 0,1.6,8 and dir 0,0,-1, restricted visibility includes lower_corridor/hall/upper_corridor with more than one retained node. Launch --scene, verify initial and R reset horizontal, no unexpected geometry disappearance with V, record T timing at stationary reset for V off/on with M and H on, then H off and M off. Timing now labels maps, camera, resolution. Inspect engineering/boiler flicker and security pulse including indicator synchronization; H off returns steady indicator emission. Provide --gpu-verify result if not already supplied. No need to repeat other previously passed checks. Do not bypass security warnings.

M4 functional acceptance recorded in M4_ACCEPTANCE.md. Carry standalone --gpu-verify output into next hardware session; no repeat of full M4 checklist necessary. Latest owner timing and visible animation verified by report, not independent GPU execution.

## M5.8 collision and camera acceptance
Use only the successful scanned retrogiva-m5-windows-x64 artifact. Both diagnostic GLBs bundled. Follow M5_ACCEPTANCE.md (also included in package). Do not bypass security warnings.

## M6.4 GPU skinning verification
Use only the final scanned Windows artifact from successful package-security. Run `./retrogiva.exe --gpu-skin-verify` in extracted directory; expect three SKIN_MODE lines with 4096 pixels, zero mismatches, nonblank lit counts, then GPU_SKIN_VERIFY PASS. Also run --gpu-verify to check unchanged static framebuffer path. Report GPU/driver and console lines. No physical GPU execution in CI. Do not bypass security warnings.

## M6.6 animated character
Use final scanned retrogiva-m6-windows-x64. Run `./retrogiva.exe --gpu-skin-verify` and `./retrogiva.exe --character walk-diagnostic.glb avatar.glb`. WASD walk, B first/third, R reset, T logs ANIM and WALK. Check visible explorer, idle/walk transitions, facing travel, blocked movement returns idle, falling Air, return to idle, no model visible in first person. Camera framing remains M6.7. Report glitches and logs; no need for full M5 retest. No bypass of warnings.

## M6.7 focused camera retest
Use final scanned retrogiva-m6-windows-x64; launch --character walk-diagnostic.glb avatar.glb. T timing on. Under low ceiling, angle high then low; avatar must not fill view from inside, expect CAMERA ADJUSTED and a useful lower viewpoint. Move in/out while holding requested pitch, verify prompt smooth restoration. Back against wall/pillar, orbit, check AUTO FIRST PERSON only when necessary and avatar hidden, restore outside. B manual first/third, R reset. Provide WALK lines with pitch/effectivePitch/adjusted/fallback/boom/limit and ANIM visible. Verify no static/character regression. No need to repeat passed GPU skin check unless renderer changed.

## M6.8 Blender rig diagnostic
Use final scanned retrogiva-m6-windows-x64, run `./retrogiva-tool.exe --validate-weighted-avatar blender-avatar.glb`, then `./retrogiva.exe --character walk-diagnostic.glb blender-avatar.glb`. Check elbows/knees/ankles bend without disconnected segments, materials appear, idle/walk/air and interrupted transitions work, camera under low ceiling remains usable, B/R work. Compare original avatar.glb if needed. T logs WALK/ANIM. Source Blender file is in separate retrogiva-m6-blender-avatar artifact. No need to repeat prior GPU check unless regression appears.

## M6.9 final hardware acceptance
Follow bundled M6_ACCEPTANCE.md using only the successful final scanned retrogiva-m6-windows-x64 package. Prior owner results recorded; focused final regression includes both GPU verifiers, weighted rig, movement/camera, timing and legacy mode smoke. Do not bypass security warnings.

M6 functional acceptance recorded in M6_ACCEPTANCE.md; all nine owner checks passed on M6.8 runtime revision 6662fb2. M6.9 packaging-only revision not independently verified. No repeat required unless regressions arise.

## M7.3 interaction diagnostic
Use final scanned retrogiva-m7-windows-x64 only. Run `./retrogiva-tool.exe --inspect-entities interaction-diagnostic.glb` (ENTITIES PASS count=5), then `./retrogiva.exe --gameplay interaction-diagnostic.glb blender-avatar.glb`. Approach door/reader/card/lift, turn toward/away, verify E prompt appears only in range with clear static collision line of sight. Screen wall tests occlusion from south; walk around wall to reach card. Press E once/hold (no repeat) and check INTERACT console, REQUEST feedback; press without target for MISS. B camera modes, R reset. No object motion or collection expected yet. Do not bypass security warnings.

## M7.4 door diagnostic
Use final scanned retrogiva-m7-windows-x64; --inspect-entities interaction-diagnostic.glb expects count=6. Launch --gameplay interaction-diagnostic.glb blender-avatar.glb. Service door left/west of spawn: closed blocks player, E opens vertically, pass through, face doorway and E closes. Stand in doorway while closing (or step into path) and verify it pauses with DOOR BLOCKED; move clear to resume. Reverse while moving, R resets closed. Security door remains locked, reader/card/lift requests only. Check camera retracts against closed door, other collision still works. T logs DOOR_STATE fraction/requested/blocked/locked. Do not bypass security warnings.

## M7.5 elevator diagnostic
Use latest final scanned retrogiva-m7-windows-x64. Launch --gameplay interaction-diagnostic.glb blender-avatar.glb. Walk through service door or around barrier to blue lift west of security door. Step onto low platform, E raises; stand near centre/west side to ride to upper landing, step off/on, E lowers. Reverse midtravel, check no falling through, animation idle when carried, camera follows. Near eastern overhead bar, raising with rider should pause before contact; move clear to resume. R returns both doors and lift to initial position. T logs LIFT_STATE fraction/requested/blocked/carrying. Test service door again. Do not bypass security warnings.

## M7.6 keycard diagnostic
Use final scanned retrogiva-m7-windows-x64; --gameplay interaction-diagnostic.glb blender-avatar.glb. Before collection E on security door shows LOCKED and E on reader shows ACCESS DENIED red. Approach red_card east of door (around screen wall) and E; card disappears, HUD KEYCARDS 1: red, no repeat collection. Return to reader, E grants access and opens security door; step back if obstructed. Walk through, toggle unlocked door from either side; reader reopens without consuming key. R restores card, empty inventory and closed locked door. Repeat service door/lift smoke. T logs INVENTORY and DOOR_STATE. Do not bypass security warnings.

## M7.7 trigger diagnostic
Use final scanned retrogiva-m7-windows-x64. Inspect interaction-diagnostic.glb expects count=10; --gameplay with blender-avatar.glb logs TRIGGERS PASS count=3. Green plate east/right of spawn opens automatic_door on entry, holds requested open while standing still, closes on exit; repeat. Purple plate southwest of spawn calls lift upward once; lower manually and revisit, no second call until R. Red plate north of spawn requests security_door; without key remains locked. After reader unlock, red plate can open it. T logs TRIGGER_STATE inside/fired, event logs TRIGGER edge/target/result. R restores mechanisms, inventory and trigger state. Do not bypass security warnings.

## M7.8 combined diagnostic
Latest scanned retrogiva-m7-windows-x64: run `./retrogiva-tool.exe --validate-combined combined-diagnostic.glb` then `./retrogiva.exe --gameplay combined-diagnostic.glb blender-avatar.glb`. Route north: E entry gate, green pressure plate, red card left in storage, reader left of security gate, step onto blue lift and E, walk forward onto raised walkway, green final plate then exit marker. Expect COMBINED OBJECTIVE PASS. R resets. V compare optimized/unrestricted, H/M lights/lightmaps, B cameras, T timing including MECHANISM_TIMING. Test opening while touching gate face, closing obstruction, repeat previous interaction scene. Do not bypass security warnings.

## M7.9 final hardware acceptance
Follow bundled M7_ACCEPTANCE.md in the final scanned retrogiva-m7-windows-x64 package. Record exact commit, package checksums/security, native/GPU validators, three complete routes with resets, five-minute stability, mechanism timing by phase and legacy smoke. Prior M7.8 functional results accepted; no need to repeat all 72 earlier checks. Do not bypass security warnings.

M7 final acceptance complete on tested revision 1f76e138; see M7_ACCEPTANCE.md. No repeat required for documentation-only closure. M8 follows.

## M8.1 health diagnostic
Use latest successful scanned retrogiva-m7-windows-x64 (artifact name retained until dedicated M8 combat course). Launch `./retrogiva.exe --gameplay combined-diagnostic.glb blender-avatar.glb`. HP 100/100; J once ->75, N ->95, N ->100, further N unchanged. Four J from full ->0, one KILLED/PLAYER DEAD, further J/N no change; WASD/E suppressed, camera still usable, R restores 100 and all world state. Test death after key pickup, reset restores key and lock. T HEALTH telemetry. Complete ordinary M7 route with no diagnostic damage; smoke legacy modes. Do not bypass security warnings.

## M8.2 pulse weapon diagnostic
Use latest scanned retrogiva-m7-windows-x64; `./retrogiva.exe --gameplay combined-diagnostic.glb blender-avatar.glb`. LMB fire single shot, F reload; six loaded/24 reserve initially. Click slowly six times, then empty; quick clicks show cooldown. F reload, clicks during reload rejected, 1.2s later six/18. Partial reload only needed units, full F no transfer. Exhaust reserve if desired. B both views, mouse yaw/pitch, inspect SHOT eye-origin and normalized direction, projected reticle is not hit marker. No actual hit/damage. J death cancels reload and suppresses firing; R restores ammo/sequence/health/world. Tab/focus loss clear pending clicks. T WEAPON_STATE. M7 gameplay and legacy smoke. Do not bypass security warnings.

## M8.3 mechanical target diagnostic
Use final scanned retrogiva-m8-windows-x64. Run `./retrogiva-tool.exe --validate-combat combat-diagnostic.glb` then `./retrogiva.exe --gameplay combat-diagnostic.glb blender-avatar.glb`. B first person if reticle overlaps avatar. Five cyan boxes: left open, center near/far, right behind wall and far right behind moving gate. LMB four hits kill a target, N heals player only, F reload. World hits do not damage targets; center far target becomes hittable after near dies. Open gate with E then test far-right target. T target health, R restores targets and ammunition. Test ordinary combined M7 level. Do not bypass security warnings.

## M8.4 animated enemy diagnostic
Use final scanned retrogiva-m8-windows-x64. Run `./retrogiva-tool.exe --validate-enemy enemy-diagnostic.glb` and `./retrogiva.exe --gameplay enemy-diagnostic.glb blender-avatar.glb`. Sibling automaton.glb required. Five original automata idle independently; B first person for aim. Shoot one, verify hit response then idle, other enemies unaffected. Four hits produce held defeated pose, subsequent shots pass through defeated actor proxy, R restores all. T ENEMY_ANIM and TARGET_STATE. Compare floor/wall/cover contrast and previous combat-diagnostic.glb and combined-diagnostic.glb. Walk clip tested by native validator only; no enemy locomotion/AI yet. Do not bypass security warnings.

## M8.5 navigation diagnostic
Use final scanned retrogiva-m8-windows-x64. `./retrogiva-tool.exe --validate-navigation navigation-diagnostic.glb` expects NAVIGATION VALIDATED triangles=22 components=2 ramp=1 hole=1. Launch `./retrogiva.exe --gameplay navigation-diagnostic.glb blender-avatar.glb`. Y x-ray triangulation, green main component/orange disconnected island, T NAV_LOCATION. Walk around obstacle, onto ramp and landing; component unchanged, projected height follows slope. Walk onto floor margin outside nav polygon, OFF_MESH, movement still works; Y off restores ordinary view. R resets player; check enemy and combined diagnostics. Island deliberately inaccessible by ordinary walking. No pathfinding yet. Do not bypass security warnings.

### M8.5 ramp traversal retest
After the corrected package passes CI, run --validate-navigation; expect additional NAVIGATION TRAVERSAL PASS ascent=1 descent=1. In gameplay walk straight up the center of the ramp onto the flat platform, stop, turn and walk back down. Verify no sticking, grounded support, Y/T main component and height near 1m on landing. The platform is deliberately open-surface collision, not a solid side barrier. No full repeat of previous checks needed unless regression observed.

## M8.6 route diagnostic
Use scanned retrogiva-m8-windows-x64. Run `./retrogiva-tool.exe --validate-navigation route-diagnostic.glb` then `./retrogiva.exe --gameplay route-diagnostic.glb blender-avatar.glb`. Y overlay, T route state; 1 automaton walks to upper landing, 2 returns, 3 unreachable island, 4 right corridor (may stop at closed gate depending on route). E opens gate, repeat 4. Verify walk/idle transitions, death stops motion, R restores spawn. Native validator explicitly tests gate blocked and opened. Prior enemy/navigation/combined scenes remain unchanged. Do not bypass security warnings.

## M8.7 behaviour diagnostic
Use final scanned retrogiva-m8-windows-x64. Run `./retrogiva-tool.exe --validate-behaviour behaviour-diagnostic.glb`, then `./retrogiva.exe --gameplay behaviour-diagnostic.glb blender-avatar.glb`. Two idle automata beyond initial sensing range. Approach one from side, observe pursuit, Walk, close pulse HP reduction and cooldown. Retreat behind cover or beyond sensor range, observe Searching then Returning/Idle. T AI_STATE, AI_EVENT and AI_PULSE; Y remaining routes. Kill one, confirm other remains independent; player death stops pulse damage; R resets all. No dedicated enemy attack animation yet. Previous diagnostics unchanged. Do not bypass security warnings.

## M8.8 integrated combat course
Use final scanned retrogiva-m8-windows-x64. Run `./retrogiva-tool.exe --validate-integrated integrated-diagnostic.glb`, then `./retrogiva.exe --gameplay integrated-diagnostic.glb blender-avatar.glb`. Open entry gate; defeat engineering automaton; pressure plate passage; defeat storage automaton; collect red card, unlock security, ride lift, final plate and exit. Both enemies required for INTEGRATED OBJECTIVE PASS. Default shoulder view, B first/third, X optional original inspection view. Check central crosshair no avatar overlap in default shoulder, fallback in narrow spaces, target green, world amber, actual cover obstruction, ammo/reload, enemy damage/death, R full reset. T timing, Y nav routes, V visibility, H lights, M lightmaps. Verify old combined, combat, enemy, navigation, route and behaviour diagnostics. Do not bypass security warnings.

## M8.9 final acceptance
See M8_ACCEPTANCE.md for consolidated evidence and final C1–C9 checklist. Use only final scanned retrogiva-m8-windows-x64 from the successful M8.9 run. Verify commit/provenance and all manifest hashes, native validators and both GPU verifiers. Three integrated completions/reset, separate enemy-caused death/reset, at least five minutes stability, both cameras/toggles, active and defeated AI timing samples, previous gameplay and legacy smoke. Do not bypass security warnings. No repeat of all 143 earlier checks required.

M8 final acceptance complete on acceptance revision 8cedadd; see M8_ACCEPTANCE.md. Owner C1–C9 PASS; no retest required for documentation-only closure. M9 follows.

## M9.1 cross-room navigation
Use final scanned retrogiva-m8-windows-x64 (artifact name retained). Run `./retrogiva-tool.exe --validate-navigation crossroom-diagnostic.glb` then `./retrogiva.exe --gameplay crossroom-diagnostic.glb blender-avatar.glb`. Start on center strip in room A, enemy in B. Closed gate prevents pursuit; E opens gate, retreat along center strip toward spawn, observe enemy physically cross doorway. E closes when in range; verify collision blocks passage and Y route stops or changes, reopen and observe retry. T NAV_DOORS revision, AI_STATE, NAV_LOCATION. Retreat beyond sensing range along strip and observe return when open. R restores gate/enemy. Native validator exercises closure before crossing, reopened routes and both directions. Smoke M8 integrated and route diagnostics. Navigation strip intentionally narrow; off-mesh goals outside strip still unsupported. Do not bypass security warnings.

## M9.2 refined automaton
Use scanned retrogiva-m8-windows-x64. Run `./retrogiva-tool.exe --validate-refined refined-diagnostic.glb` then `./retrogiva.exe --gameplay refined-diagnostic.glb blender-avatar.glb`. Open gate and lure automaton along strip; step slightly outside strip and observe reachable approach, move around engagement boundary; observe Attack pose before damage, shoot during windup to cancel, break sight/retreat to cancel, kill enemy during attack. Close gate while enemy occupies doorway; verify blocked then closes when clear. R reset. T logs AI_STATE and ENEMY_ANIM, Y routes. Smoke old crossroom, integrated and enemy diagnostics. No audio/particles yet. Do not bypass security warnings.

## M9.3 particles
See PARTICLES.md. Run native --validate-particles and graphical --particles crossroom-diagnostic.glb. Z visibility, I continuous emission, L burst, 8 capacity stress, R deterministic reset, T telemetry. Verify depth occlusion, camera-facing sprites, lifetime, both blend modes, <=2 particle draws, bounded capacity and normal regression scenes.

## M9.4 gameplay effects
Use final scanned retrogiva-m8-windows-x64. Run `./retrogiva-tool.exe --validate-effects effects-diagnostic.glb` and `./retrogiva.exe --gameplay effects-diagnostic.glb blender-avatar.glb`. Shoot closed gate, open gate, shoot automaton, observe enemy cue and death burst. Aim into empty space if available; native miss test covers enclosed scenes. Z hide, I ambient emission, R reset, T FX_STATE/SCENE_TIMING. Check counters only increment on accepted events, max 1024 and two draws, no gameplay changes. Regression M9.3 and M9.2. Do not bypass warnings.

## M9.5 spatial audio
Use scanned package. Run `./retrogiva-tool.exe --validate-spatial`, `./retrogiva-tool.exe --validate-audio-scene audio-diagnostic.glb`, `./retrogiva.exe --spatial-audio audio-diagnostic.glb`. Begin with low listening volume. Two marked loop sources, low tone left/high tone right at spawn. Fly toward/away and rotate; Z mute, I stop/restart loops, L ping, 8 low-gain voice stress, R reset, T telemetry. Check 32 max voices, cleanup, left/right PCM peaks, no audio dropouts/crash on exit; old gameplay and particles unchanged. See SPATIAL_AUDIO.md.

## M9.6 gameplay audio
Use scanned Windows package. `./retrogiva-tool.exe --validate-game-audio game-audio-diagnostic.glb` then `./retrogiva.exe --gameplay game-audio-diagnostic.glb blender-avatar.glb`. Low listening volume. Fire at gate, open it, fight automaton, reload, hear footsteps and death; test side lift at x=2.6,z=4, card at x=-2,z=3, reader at x=1.65,z=-4.7; deny before card then collect and grant. 6 mute, 7 ambient, Z particles, I particle emission, R reset, T GAME_AUDIO and FX_STATE. Confirm loops stop while blocked/stationary, no rejected shot cues, no duplicate death, max 32 voices, silent fallback on audio failure, clean exit. Regression older diagnostics.

## M9.7 HUD
Use scanned package. `./retrogiva-tool.exe --validate-hud`; `./retrogiva.exe --gameplay game-audio-diagnostic.glb blender-avatar.glb` for health/ammo/keycards/prompts/damage/death/audio status, `./retrogiva.exe --gameplay integrated-diagnostic.glb blender-avatar.glb` for mission progress/completion. 5 toggles legacy debug overlay; Y navigation implies legacy debug display while enabled; T telemetry independent; J/N diagnostic damage/heal and R reset. Test both supported internal resolutions (640x480 and 800x600 via existing config), fullscreen/window and camera switch. Existing K scene capture excludes overlay by design; use OS screenshot for HUD. See HUD.md. Regression old non-gameplay diagnostics.

## M9.8 save/load
Run `./retrogiva-tool.exe --validate-save-codec` and `./retrogiva-tool.exe --validate-save-scene game-audio-diagnostic.glb`. In gameplay, F5 saves grounded state to retrogiva-quicksave.rgs in working directory; F9 restores; R restarts without deleting save. Test after combat, reload, key collection/unlock, moving lift while grounded, defeat and integrated completion; quit/relaunch and load. Check wrong scene, missing/malformed/truncated file (back up actual save first), no partial mutation, subsequent firing and interactions, audio/particles/AI resume, telemetry SAVE_STATE. F5 overwrites single slot. Hardware pending.

## M9.9 vertical slice
After successful CI and scanned package, run `./retrogiva-tool.exe --validate-vertical-slice vertical-slice.glb` and `./retrogiva.exe --gameplay vertical-slice.glb blender-avatar.glb`. Complete both encounters, collect red card, open security, ascend lift, cross final plate and reach exit; verify VERTICAL SLICE OBJECTIVE PASS. Inspect signage, textures, room differentiation, lighting, audio/particles, HUD at both resolutions, camera modes, save/load during reload and lift, corpse final pose on load, completed save, reset and legacy diagnostics. T telemetry, V visibility comparison. Report any visual clipping or performance regression.

### M9.9 acceptance result
Owner reports all ten final quality review items PASS on 6392a39, including complete mission and comparable performance (qualitative, no new timing logs). Previous gameplay features and final death pose on load also reported working. CI push run 47011698433 independently confirmed success. Close-range enemy attacks versus ranged player weapon are a nonblocking combat design observation, deferred. See VERTICAL_SLICE.md.

## M9.10 integration baseline (pending)
Run packaged `./retrogiva-tool.exe --validate-save-filesystem`, `--validate-save-codec`, `--validate-save-scene game-audio-diagnostic.glb`, and `--validate-vertical-slice vertical-slice.glb`. See M9_INTEGRATION.md for controlled timing capture, repeated save/reset/load, audio preferences and lifecycle checks. No gameplay feature expansion.

M9.10 uncapped test: `[render]` then `vsync=0` in retrogiva.ini. Compare startup GPU_PRESENT and SCENE_TIMING including fenceWaitMs/renderPresentMs at both resolutions and visibility settings. Test U/Alt+Enter, restore vsync=1 and restart, verify normal gameplay and no instability. Actual refresh cap removal must be hardware confirmed.

M9.10 uncapped presentation acceptance: owner 11/11 PASS, two logged mission completions at 640x480, 66 samples, 311–681 FPS, no sampled audio/particle drops. See M9_INTEGRATION.md for quantitative baseline and remaining checks.

### Final M9.10 acceptance
Owner reported 13/13 functional regression tests PASS, including four native validators, ten repeated save/load/restart cycles, reload and moving elevator restore, no phantom mechanism sounds, mute and ambient preference preservation, transactional rejection, legacy diagnostics and clean exit/relaunch. Controlled stationary P1–P4 accepted from 124 supplied timing records. See M9_ACCEPTANCE.md for baseline and limitations. M9 closed; M10 not started.
