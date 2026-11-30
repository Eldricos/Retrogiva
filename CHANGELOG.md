# Changelog

## 0.1.0-dev — M0.1
- Initialized repository and develop branch.
- Recorded architecture, roadmap, licensing, testing and preliminary upstream target dependency audit.
- Added C++20 standalone bootstrap and two CTest checks; GCC and Clang Debug/Release all pass (8 executions).
- No renderer or upstream engine implementation imported yet. Next: M1.1 file-level core include/symbol closure and extraction.

## 0.1.0-dev — M1.1
- Imported 15 unchanged Reluva3D core files, including MD5 dependency of filesystem.
- Added retrogiva_core static library and eight regression tests.
- M0 CI passed (owner confirmed). M1.1 CI pending.
- Next: M1.2 archive/image dependency closure, after M1.1 validation.

## 0.1.0-dev — M1.2
- Imported archive, ZIP, inflate, image and BMP code plus palette dependency and vendored stb_image/license.
- Added retrogiva_image and six regression topics (16 total).
- M1.1 CI passed (owner confirmed); M1.2 CI pending.
- Next: M1.3 shared graphics and renderer after validation.

## 0.1.0-dev — M1.3
- Imported 16 graphics source/header files and stb_truetype with attribution.
- Added retrogiva_graphics, moved palette ownership, included header-only software rasterizer and camera utilities.
- Added ten graphics tests (26 total). M1.2 CI passed (owner confirmed); M1.3 CI pending.
- Next: M1.4 audio dependency closure and extraction after validation.

## 0.1.0-dev — M1.4
- Imported 15 audio files and four platform interface headers, including Pro Logic dependency and headless System.
- Vendored minimp3, stb_vorbis and dr_flac with notices.
- Added retrogiva_audio and nine regression topics (35 total). M1.3 CI passed (owner confirmed); M1.4 CI pending.
- Next: M1.5 SDL3 platform integration after validation.

## 0.1.0-dev — M1.5
- Imported 15 platform/backend/network/shader files and pinned SDL3 release-3.4.14.
- Added optional full SDL3 build, retained default headless build; runtime window and silent audio lifecycle, compute factory registration.
- Expanded CI to eight jobs; 39 headless / 40 full tests. M1.4 CI passed (owner confirmed); M1.5 CI pending.
- Next: M1.6 first GPU scene and physical hardware validation.

## 0.1.0-dev — M1.5.1
- Fix Linux SDL3 CI configuration failure caused by missing XScreenSaver development headers; expand Linux dependency installation using SDL documentation.
- M1.5 initial CI: six of eight jobs passed; both Linux full builds blocked before compilation. Corrected CI pending.

## 0.1.0-dev — M1.6
- Added procedural indoor GPU demo, textured room and rotating cube, camera controls, filtering/fog/culling toggles, diagnostic HUD and generated tone.
- Full executable defaults to demo; dummy platform smoke retained separately.
- Four headless demo tests (43 headless / 44 full). M1.5.1 CI verified successful; M1.6 CI and real GPU validation pending.

## 0.1.0-dev — M2.1
- Added RGB565 CPU reference and 4x4 ordered dither, texture colour comparisons, profile definitions and 800x600 mode.
- Four new headless tests; 47 headless / 48 full. M1.6 CI verified; hardware validation still outstanding.
- Next: M2.2 GPU framebuffer quantization and regenerated shaders, then material pipeline.

## 0.1.0-dev — M2.2
- Added framebuffer colour mode to renderer interface and SDL GPU final-frame pass with RGB565/ordered dithering after gamma and before HUD.
- Added cross-platform build-time shader generation and CI shader artifact, SPIR-V validation, MSL translation and source hash verification.
- Demo defaults to unquantized textures and dithered framebuffer; P frame mode, O texture mode.
- Added CPU shader-formula regression; 48 headless / 49 full tests. M2.1 CI verified; M2.2 shader/build and hardware validation pending.
- Next: M2.3 texture sampling and presentation after validation.

## 0.1.0-dev — M2.2.1
- Correct Windows CI shader header argument handling with quoted typed filepath and explicit bash shell.
- Initial M2.2 CI: seven of nine jobs passed; both Windows full builds failed before compilation. Corrected CI pending.

## 0.1.0-dev — M2.3
- Added five sampler modes, optional retro texture dimension validation and aspect/integer presentation reference.
- Demo live sampling, integer scaling, scene presentation filter, VSync and fullscreen toggles; retain independent colour modes.
- Added three tests (51 headless / 52 full). M2.2.1 CI verified successful; M2.3 CI and hardware validation pending.
- Next: M2.4 retro material system.

## 0.1.0-dev — M2.4
- Added material definitions, validated named library, draw translation and stable opaque/transparent queue.
- Added unlit/vertex/directional lighting, cutout/alpha/additive, opaque lightmap/reflection/emission layers and UV animation.
- Demo uses material queue and optional material panels; seven new tests (58 headless / 59 full).
- M2.3 CI verified; M2.4 CI and physical validation pending. Next: M2.5 atmospheric rendering and lightmap fog composition.

## 0.1.0-dev — M2.5
- Added atmospheric settings, exponential fog, final layered-material fog overlay, ranked local vertex lights, deterministic flicker and analytical steam demo.
- Five new tests (63 headless / 64 full); M2.4 CI verified, M2.5 CI pending.
- Next M2.6 rendering profiles and hardware validation.

## 0.1.0-dev — M2.6
- Unified persistent rendering profiles, live preset switching (resolution on restart), PPM capture and opt-in GPU/CPU framebuffer comparison.
- Windows CI hardware validation package and checklist; four new tests (67 headless / 68 full).
- M2.5 CI verified; M2.6 CI and hardware acceptance pending before M3.

## 0.1.0-dev — M2.6.1
- Hardened package workflow: immutable action/SDL refs, no persisted credentials, Windows metadata, reduced package, licenses, dependency report, checksum manifest and unsigned provenance metadata.
- Require successful Defender update/custom scan before upload; fail closed if unavailable.
- M2.6 CI passed; browser warning cause unresolved. M2.6.1 CI and hardware acceptance pending.

## 0.1.0-dev — M2.6.2
- Fix CMake syntax error introduced when pinning SDL: release comment consumed closing parenthesis.
- No changes to package security checks or rendering. Corrected CI pending.

## 0.1.0-dev — M2.6.3
- Record Defender unavailability and require independent Linux ClamAV scan before final Windows package publication. Active Defender failures still block.
- Verify candidate inventory, checksums and provenance before/after scan, record scanner version and regenerate manifest. Unvalidated staging artifact expires in one day.
- M2.6.2 builds/tests passed; security gate blocked. M2.6.3 CI pending.

## 0.1.0-dev — M2.6.5
- M2.6.3 security CI passed, browser accepted package, owner GPU comparison passed all modes; interactive diagnostics need refinement.
- Add one-second tone, callback frame/nonzero/peak reporting, SDL audio error checks and device log; isolated gradient/checker/receding floor/backface scene on X.
- Add two CPU regressions, 69/70 tests. Security gate unchanged. CI and hardware retest pending.

## 0.1.0-dev — M2.6.7
- M2.6.5 CI and owner diagnostics passed; presentation/configuration checklist passed except VSync inconclusive.
- Report SDL VSync request success and actual configured interval, check GPU presentation errors, remove demo delay when confirmed disabled, add frame/endFrame timing logs.
- Preserve saved requested VSync and startup fullscreen preference. Security gate and tests unchanged; final CI/hardware retest pending.

## 0.1.0-dev — M2 acceptance
- M2.6.7 CI and owner VSync interval verification passed; M2 accepted on tested Windows hardware. Effective ~144 FPS limit remains even with SDL VSync disabled; physical uncapped presentation unverified.
- Document hardware acceptance and remaining limitations; M3 next. Documentation-only change.

## 0.1.0-dev — M3.1
- Vendor cgltf v1.15 and license, add SDL-independent asset probe and four synthetic tests for JSON/GLB, malformed input and no external IO.
- No runtime scene import yet; 73 headless/74 full tests, CI pending. Package license collection extended.

## 0.1.0-dev — M3.2
- Convert embedded static GLB triangle primitives to native vertices and indices, preserve source material slots and compute bounds.
- Bounded little-endian accessor reads, normalized UV/color, optional defaults, index and size checks. Five new tests; 78/79 tests. M3.1 CI passed; M3.2 CI pending.

## 0.1.0-dev — M3.3
- Add static scene hierarchy, scene selection, shared mesh instances, world transforms, normal matrices, mirrored cull guidance and conservative bounds.
- Validate hierarchy and transforms iteratively; four regression tests, 82/83 tests. M3.2 CI passed; M3.3 CI pending. No runtime rendering yet.

## 0.1.0-dev — M3.4
- Import embedded PNG/JPEG, shared image slots, retro material factors, alpha modes, unlit, emission and approximate samplers; bind uploaded texture IDs separately.
- Add combined static asset loader, vertex alpha and emissive tint, five tests (87/88). M3.3 CI passed; M3.4 CI pending. No runtime GPU upload yet.

## 0.1.0-dev — M3.5
- Import and validate TEXCOORD_1, explicit RGB baked lightmap associations, shared atlas sampler variants and combined asset validation.
- Four new tests, 91 headless/92 full. M3.4 CI passed; M3.5 CI pending. No GPU rendering or Blender exporter changes.

## 0.1.0-dev — M3.6
- Add versioned Blender object metadata, twelve classifications, active-scene typed references, helper visibility and separate render instance list.
- Five new regression tests, 96 headless/97 full. M3.5 CI passed; M3.6 CI pending.

## 0.1.0-dev — M3.7
- Retrogiva Exporter add-on, Python schema validation, source ZIP packaging, native retrogiva-tool GLB validator and headless Blender CI smoke. Existing CTest counts unchanged. M3.6 CI passed; M3.7 CI pending.

## 0.1.0-dev — M3.7.1
- Fix missing NumPy dependency in Ubuntu Blender export CI; verify import inside Blender. Retain full export and native validation gates.

## 0.1.0-dev — M3.8.1
- Add imported scene GPU resource ownership, shared mesh/texture cache, mirrored material culling, free-fly SDL viewer and native validator in Windows package. Extend Blender fixture with textured lightmapped floor and mirrored door. Three mock-renderer tests. M3.7 CI passed; M3.8.1 pending.

## M3 acceptance
- Static Blender pipeline and imported environment viewer accepted after CI and owner Windows functional validation. M4 next; RGB lightmap fidelity and Blender GUI remain unverified.

## 0.1.0-dev — M4.1
- Add indoor world indexing, explicit room membership and unassigned fallback, native world inspection and Blender fixture CI assertion. Three new tests; viewer rendering unchanged. CI pending.

## 0.1.0-dev — M4.1.1
- Repair corrupted CI workflow insertion; retain exact world report assertions and all prior jobs. No C++ changes.

## 0.1.0-dev — M4.2
- Room volume validation, transformed box containment, overlap handling and camera membership HUD; native room point query and Blender integration assertions. Four tests added. M4.1 CI passed; M4.2 pending.

## 0.1.0-dev — M4.3
- Validate portal geometry, build bidirectional adjacency and open/closed connectivity, native diagnostics and separate Blender two-room fixture. Three regression tests. M4.2 CI passed; M4.3 pending.

## 0.1.0-dev — M4.3.1
- Correct the reversed-winding portal seam test index; no runtime or validation changes.

## 0.1.0-dev — M4.4
- Add conservative portal visibility, frustum tests, viewer opt-in filtering and diagnostics, native visibility queries and Blender assertions. Five tests. M4.3 CI passed; M4.4 pending.

## 0.1.0-dev — M4.5
- RGB PNG atlas preservation through exporter 0.2.0 and explicit native material association; backward compatible legacy AO, native byte diagnostics, two C++ tests and one Python schema test. M4.4 CI passed; M4.5 pending.

## 0.1.0-dev — M4.6
- Authored point lights, deterministic flicker/pulse, room/radius selection, additive local lighting, normal transform correction, viewer diagnostics and native Blender fixture. Four C++ tests and one Python test. M4.5 CI passed; M4.6 pending.

## 0.1.0-dev — M4.7
- Nine-room steampunk diagnostic generator, shutter/portal toggle, CPU timing and combined CI integration; include diagnostic GLB in scanned Windows package. M4.6 CI passed; M4.7 pending.

## 0.1.0-dev — M4.8.1
- Fix diagnostic spawn axes, share native viewer visibility inspection, improve animated lighting contrast/tessellation and synchronize diagnostic indicators, extend timing metadata. M4.7 CI passed; focused retest pending.

## M4 acceptance
- Record successful CI and Windows functional acceptance, corrected spawn and visible animated lights; 70% draw reduction at stationary horizontal spawn. Standalone GPU regression result not supplied; carry forward. M5 next.

## 0.1.0-dev — M5.1
- Add explicit static collision extraction, source/triangle bounds, mirrored transforms, native inspection, five C++ regression tests and Blender collision fixture. CI pending.

## 0.1.0-dev — M5.2
- Static collision BVH, AABB candidates and nearest finite ray/segment queries, native diagnostics and six regression tests. M5.1 CI passed; M5.2 pending.

## 0.1.0-dev — M5.3
- Static overlap and continuous sphere/capsule sweeps, closest contact witnesses, conservative advancement, native queries and eight regression tests. M5.2 CI passed; M5.3 pending.

## 0.1.0-dev — M5.4
- CPU upright character controller, gravity, grounding, slide/corner constraints, ceiling contact, penetration recovery, fixed-timestep accumulator and native simulation diagnostic. Nine regression tests. M5.3 CI passed; M5.4 pending.

## 0.1.0-dev — M5.4.1
- Preserve grounded collision clearance by suppressing gravity while support is confirmed; resume falling after leaving support. Strengthen stationary regression; retain Blender assertion. Retry CI pending.

## Temporary CI budget mode
- Limit build matrix to Linux Debug/Release headless/full; retain Blender/shader validation and existing Windows package steps, temporarily skip dependent package-security job. Restore Windows and scan gate together before M5.8. No engine changes. CI pending.

## Public pre-alpha preparation
- Update README to current engine capabilities, restore full CI and mandatory Windows scan gate; no runtime changes. Public source authorized, formal release not implied. M5.4.1 Windows tests still pending.

## 0.1.0-dev — M5.5
- Configurable grounded steps, rounded tread transition, walkable ramp following and bounded step-down; six regression cases. M5.4.1 full public CI passed; M5.5 pending.
