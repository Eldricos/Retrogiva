# Testing

Use CTest and synthetic fixtures; keep tests independent of commercial game data. Linux GCC and Clang Debug/Release for assistant-side tests; Windows MSVC Debug/Release through CI and local milestone checks. Headless tests for gameplay, math, collision and resource loading; physical GPU, audio, input, Blender integration and gameplay feel need targeted local validation.

M0 bootstrap: two distinct tests (version and invalid argument), passed on GCC 14.2 and Clang 17, Debug and Release: 8 executions, zero failures. CMake 3.31.6. No SDL or GPU tested. Direct GitHub access from local shell unavailable (DNS); connector used for repository access. CI results not yet verified.

Commands:
```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

## M1.1
M0 CI passed (owner confirmed). Added eight core CTest topics (bytes, streams, serializer, config, filesystem, text, types, logging), plus existing bootstrap tests. Linux/Windows CI is the validation gate for this import; results pending. No local compilation claimed for this batch.

## M1.2
M1.1 CI passed (owner confirmed). Six new resource topics: directory, priority, zip, compression, images, bitmap. 16 total tests per configuration. Synthetic ZIP and BMP, PNG/TGA round trips, CRC and Adler failures, size limit and truncated input tests. JPEG decoding included but no JPEG fixture yet. CI pending; no local build claimed.

## M1.3
M1.2 CI passed (owner confirmed). Ten graphics topics: matrices, waves, drawing, palette, cursor, font, compute, rasterizer, camera, truetype. 26 total tests per configuration. TrueType test checks initial state and invalid signature only, not actual font rendering; compute test verifies factory dispatch, not GPU. CI pending; no local compilation claimed.

## M1.4
M1.3 CI passed (owner confirmed). Nine audio topics: wav, decode, streams, mixer, controls, resampling, queue, effects, headless. 35 total tests per configuration. WAV positive round trip, compressed invalid-input rejection only (positive MP3/Vorbis/FLAC fixtures deferred), mixer and stream behavior, filter impulse and effects lifecycle. No physical device, spatial audio or reverb acoustic validation yet. CI pending; no local compilation claimed.

## M1.5
M1.4 CI passed (owner confirmed). Four new headless-compatible tests (addresses, loopback, headless lifecycle, backend identification); full builds add dummy-video/software-renderer/dummy-audio SDL lifecycle test. 39 headless / 40 full tests per configuration. CI expands to Windows/Linux x Debug/Release x headless/full. Dummy test does not exercise GPU or physical devices. CI pending; no local build claimed. Full build: cmake -S . -B build-sdl -DRETROGIVA_HEADLESS=OFF -DCMAKE_BUILD_TYPE=Debug; cmake --build build-sdl --config Debug; ctest --test-dir build-sdl -C Debug --output-on-failure. Requires network to fetch SDL unless using installed SDL with RETROGIVA_USE_SYSTEM_SDL=ON. Run retrogiva without args to open flat-color window; Esc closes. --version and --backend do not initialize SDL. Hardware validation deferred M1.6.

## M1.5.1
Run 46195290988: six of eight jobs passed, including both Windows SDL3 builds and all headless builds. Linux SDL3 Debug and Release failed during SDL CMake configuration at missing XSCRNSAVER. Added libxss-dev and other commonly needed SDL Linux development packages (XTest, GLES, libdecor, D-Bus, IBus, USB, PipeWire, FriBidi, Thai) based on https://wiki.libsdl.org/SDL3/README-linux. No engine source or test changes; retain full functionality and all eight jobs. Corrected CI pending.

## M1.6
M1.5.1 CI success verified (46195964769). Four headless demo tests: geometry/winding, deterministic textures, camera and tone. 43 headless / 44 full tests. Existing dummy platform smoke remains separate; real GPU demo not run in CI. Hardware: full build with RETROGIVA_HEADLESS=OFF, run retrogiva --demo; check room, rotating cube, HUD, WASD and mouse, F filtering, G fog, C culling, R reset, T tone, Tab mouse release, Esc exit. Report GPU name, visible issues, sound and shutdown. Camera room bounds only, no cube collision or gameplay. CI pending; no local build claimed.

## M2.1
M1.6 CI success independently verified (46196404529). Physical hardware results not provided. Four retro tests: exhaustive 65536 RGB565 round trips, dither period/endpoints/mean, buffer validation/alpha, profile definitions. 47 headless / 48 full tests per configuration. Demo texture modes and 800x600 launch need hardware verification. No shader changes. CI pending; no local compilation claimed.

## M2.2
M2.1 CI success independently verified (46196977781). Adds retro.framebuffer CPU formula comparison for all 256 input bytes and all 16 ordered threshold positions; this is not GPU execution. 48 headless / 49 full tests per build. Shader generation job compiles GLSL to SPIR-V, validates SPIR-V and translates to MSL; uploads retrogiva-shaders artifact. Full CI builds consume this source-matched header; CMake checks SHA256 of both shader inputs. Headless local builds need no shader tools. For full local builds either install Python 3.10+, glslangValidator, spirv-cross and spirv-val on PATH, or download retrogiva-shaders from the matching CI run, extract and pass -DRETROGIVA_SHADER_HEADER=C:/path/retrogiva_generated_shaders.h. For existing build directories reconfigure with this option. Linux tools: sudo apt install glslang-tools spirv-tools spirv-cross. CI pending; local shader compiler unavailable; no local full build claimed. MSL generation is not a Metal hardware test. Physical verification: P cycles framebuffer colour, O texture colour, F filter; check stable screen-space dither, clean HUD, fog and camera. Existing M1.6 hardware checklist remains outstanding.

## M2.2.1
Initial run 46226025911: shader generation and all four Linux builds plus both Windows headless builds passed. Windows full Debug/Release configuration failed because CMake received the generated shader header path without its .h suffix. Quote the entire typed CMake argument and use bash explicitly for full configuration on both platforms; verify artifact file exists before configuration. Headless configuration no longer receives unused shader header argument. Source-hash checks retained. No engine or shader changes. Corrected CI pending.

## M2.3
M2.2.1 CI success independently verified (46226315453). New retro.sampling, retro.textureLimits, retro.presentation tests cover sampler settings, optional texture dimensions, and CPU reference aspect/integer placement. 51 headless / 52 full tests. CI pending; no local compilation or physical GPU validation. Full builds still need matching shader artifact or shader toolchain (see M2.2). Manual demo: F cycles five sampling modes; P frame colour, O texture colour; I integer scale, L presentation smoothing, V VSync, U fullscreen. Check resize, aspect, HUD, both resolution modes, and previous M1.6/M2.2 checks. CPU layout tests do not execute SDL scaling. Texture size limits not enforced globally; future asset importer can use validator.

## M2.4
M2.3 CI success independently verified (46226744929). Seven new material tests: validation, library, blending, lighting, layers, animation, ordering. 58 headless / 59 full tests. CPU tests verify draw commands, not raster output. Demo M toggles material fixtures; inspect transparent and cutout surfaces, scrolling emissive panel, reflection and lightmap. Actual hardware and local compilation not performed. M2.4 CI pending. Lightmap fog deliberately disabled until M2.5; secondary layers only opaque, transparent ordering per instance center.

## M2.5
M2.4 CI independently verified success (46227768233). Five new atmosphere tests (fog, lights, flicker, steam, composition); updated material.layers expectation. 63 headless / 64 full tests. Fragment shader changed; matching CI shader artifact needed. CPU tests do not execute GPU. Manual checks: G off/linear/exponential, H animated local lighting, J steam, M material panels and fog across lightmap layers. No local compilation or physical verification; CI pending.

## M2.6
M2.5 CI independently verified success (46228409225). Four new render_config tests (presets, config, comparison, capture); 67 headless / 68 full. Windows full Release uploads retrogiva-m2-windows-x64 package after CTest. GPU test is opt-in, not CI. See HARDWARE_VALIDATION.md. Local compilation and hardware validation outstanding; M2.6 CI pending. Resolution changes require relaunch. PPM screenshots exclude HUD; no PNG encoder added.

## M2.6.1
M2.6 CI independently verified successful (46289241267), but browser blocked ZIP. Added mandatory Windows package security checks and audit reports. 67/68 existing tests unchanged. New package checks run only on full Windows Release non-PR builds. Defender availability on hosted runner unverified; no upload if unavailable or scan fails. No local Windows scan or actual malware analysis performed. CI pending.

## M2.6.2
M2.6.1 run 46290099979: shader job passed, all eight build jobs failed at CMake parse before compiling. Inline SDL release comment swallowed FetchContent_Declare closing parenthesis. Move comment to separate line and restore closing parenthesis. Security gates unchanged; corrected CI pending.

## M2.6.3
M2.6.2 run 46290353104 independently verified: all eight builds and tests passed; package failed on unavailable Defender. Linux ClamAV final gate added; Windows candidate is unvalidated and expires in one day. 67/68 tests unchanged. CI scanner installation and database updates unverified; no actual malware scan yet.

## M2.6.5
M2.6.3 run 46299284597 passed all 10 jobs; ClamAV 1.5.4 definitions 28196 scanned 15 files, zero detections; browser accepted final artifact. Owner GPU verify exact on RTX 2080 Vulkan all three modes; interactive ~143 FPS, T inaudible and O/F/C inconclusive. New demo.diagnostics and demo.toneMixer tests, 69 headless/70 full. SDL resume and submission errors now checked, callback PCM telemetry and isolated X fixtures added. Physical audio cause not established. CI pending.

## M2.6.7
M2.6.5 CI run 46302218674 independently confirmed all ten jobs passed, 15 files scanned with zero ClamAV detections. Owner confirmed X diagnostics, audio, texture colour, filters and culling; final acceptance all passed except VSync inconclusive (<=143 FPS either state). Check SDL VSync request/query, log requested/confirmed state, check presentation return, remove explicit delay when confirmed off, log 3-second timing windows. No new CTest cases (69/70 unchanged); CI and physical VSync retest pending. SDL confirmation is not measured display scanout.

## M2 acceptance
Run 46306104485 independently verified all ten jobs passed and package scan zero detections. Owner confirms VSync interval changes and explicit delay removal; FPS remains ~144, so physical uncapped presentation not proven. All other owner acceptance checks passed. See M2_ACCEPTANCE.md. No further M2 manual testing required for progression to M3.

## M3.1
Four gltf tests: json, binary, malformed, external. Synthetic metadata fixtures only, no actual Blender mesh or GPU import. 73 headless/74 full tests (588 planned executions). Parser vendored unchanged; CI pending, no local compilation claimed. No manual hardware test required.

## M3.2
M3.1 run 46309832260 independently verified all ten jobs passed, 17 files scanned, zero detections. Five static_glb tests (indexed, sequential, defaults, bounds, unsupported) generate embedded GLB with interleaved attributes and 8/16/32-bit indices, multiple primitives, reject invalid ranges, nonfinite data and unsupported features. 78 headless/79 full tests, 628 planned executions. CI pending; no local compilation or physical test claimed.

## M3.3
M3.2 run 46311837259 independently verified all 10 jobs passed, 17 files scanned zero detections. Four static_glb tests: hierarchy (nested TRS, bounds, normal transform), selection (default/explicit/implicit and shared mesh), mirrored (matrix, cull, unchanged indices), badScene (cycle, multiple parents, duplicate root, singular/projective transform, invalid quaternion/index). 82 headless/83 full tests, 660 planned executions. CI pending, no local compilation or actual Blender/GPU import claimed.

## M3.4
M3.3 CI run 46314333584 independently verified all ten jobs passed; 17 files scanned zero detections. Five glb_materials topics: images (synthetic PNG and original generated 2x1 JPEG, shared image), materials (base factors, alpha, unlit, binding/fallback), samplers, emission and rejected. Existing material tests retained. 87 headless/88 full tests, 700 planned executions. CI pending; no local compilation or GPU import claimed.

## M3.5
M3.4 CI run 46315514560 independently verified all ten jobs passed; 17 files scanned, zero detections. Four tests: static_glb.secondaryUv, glb_materials.lightmaps, lightmapRejected, lightmapIntegration. Cover normalized and float UV2, missing/invalid accessor, shared lightmap slot, binding, fog draw order, invalid material/atlas and combined asset import. 91 headless/92 full tests, 732 planned executions. CI pending, no local compilation or real Blender/GPU test claimed.

## M3.6
M3.5 CI run 46317100086 independently verified all ten jobs passed; 17 files scanned zero detections. Five object_metadata tests (kinds, invalid, references, rejected, selection). Synthetic extras and GLB fixtures; no real Blender export or gameplay test. 96 headless/97 full tests, 772 planned executions. CI pending; no local compilation claimed.

## M3.7
M3.6 run 46320087773 independently verified all ten jobs passed, 17 files scanned zero detections. New separate blender-exporter job runs five Python unittest cases, builds ZIP, installs distro Blender, exports synthetic room/door/spawn and validates through native CLI. Existing 96/97 CTest cases unchanged (772 executions); additional job pending. No local tests or Blender GUI validation claimed. Add-on ZIP is separate, not scanned by Windows package gate.

### M3.7.1 CI dependency correction
Run 46320799943: all eight engine builds, shaders and package security passed; Blender job passed Python tests, ZIP generation, native validator build and scene preflight, but distro Blender 5.0.1 glTF export failed importing numpy. Install distro python3-numpy alongside Blender; explicitly verify import from Blender's own interpreter before smoke. No engine changes or test bypass; retry pending.

## M3.8.1
M3.7.1 run 46321433564 verified 11/11 jobs, Blender 5.0.1/Python 3.14.4/NumPy 2.3.5, GLB PASS meshes=2 nodes=3 objects=3 visible=1 materials=0 images=0. Add scene_viewer.sharing, rollback, camera tests (99 headless/100 full, 796 planned executions). Extended Blender smoke and native validator; Windows package now includes tool and waits for Blender job. CI pending. No local compile, GPU test or Blender GUI claim.

## M3 acceptance
CI 46322807196 all eleven jobs passed; Windows Release full 100/100 verified from log. Blender exported 5 nodes, 3 meshes, native GLB PASS with 5 objects, 3 visible, 1 material, 2 images. ClamAV 18 files zero detections. Owner reported all viewer tests worked, native validator matched and nonexistent GLB rejected. FPS/device log not supplied. See M3_ACCEPTANCE.md.

## M4.1
Three indoor_world tests: indexing, fallback, rejected. 102 headless/103 full expected, 820 planned CTest executions. Additional native world inspection assertion on existing Blender fixture. CI pending; no local compilation claimed. M4.2 room boundaries next.

### M4.1.1
Run 46325747044 failed before jobs started. Workflow insertion used a JavaScript replacement string containing dollar-apostrophe (regex end anchor followed by shell quote), which expanded to the original suffix and duplicated/truncated YAML. Reconstruct from accepted M3 workflow, use literal replacement callback and grep -Ex for whole-line check. Preserve both world assertions and all existing gates. Retry pending.

## M4.2
M4.1.1 run 46325923204 verified 11/11 jobs, Windows full 103 and Linux headless 102 tests, Blender exact room report, 18 files scanned zero detections. Four new indoor_world tests containment, transformed, overlap, invalidVolume; 106 headless/107 full, 852 planned executions. Blender fixture origin/distant point asserts. No local compile or new hardware validation; CI pending.

## M4.3
M4.2 run 46330724689 verified 11 jobs, headless 106/full 107, Blender inside/outside queries, 18 scanned files zero detections. Three new tests portals/connectivity/invalidPortal, expected 109 headless/110 full (876 executions). Separate Blender two-room portal fixture asserts native geometry and connectivity. No local compilation or GPU test claimed; CI pending.

### M4.3.1
Run 46332101206: shaders and Blender portal integration passed, all eight builds compiled but failed indoor_world.portals (degenerate triangle); package security skipped. Reversed fixture indices {2,1,0,3,2,0}; seam duplicate of vertex 0 must replace index 5, not index 3. Correct test only; preserve all geometry validation and negative tests. Retry pending.

## M4.4
M4.3.1 CI 46336308696 verified all 11 jobs, 109/110 tests, Blender portal report and connectivity, 18 scanned files zero detections. Add visibility.frustum, portals, alternate, fallback and scene_viewer.visibility; 114 headless/115 full expected, 916 planned executions. Blender native forward/back/outside assertions. No local compile or hardware performance claims. CI pending.

## M4.5
M4.4 CI 46337816917 all 11 jobs successful. M4.5 two new C++ tests rgbAtlas/rgbRejected, 116 headless/117 full expected (932 executions), six Python tests. Actual Blender RGB fixture and native exact 2x2 RGB byte assertion. No local compilation or GPU visual validation; CI pending.

## M4.6
M4.5 CI 46338719793 all 11 jobs passed, 116/117 tests, exact 12 RGB bytes, six Python tests, 18 files scanned zero detections. Four new scene_lights tests metadata/animation/selection/composition; 120 headless/121 full (964 planned executions), seven Python tests. Blender explicit light fixture and native report. No local compile or GPU validation; CI pending.

## M4.7
M4.6 CI 46341522113 all 11 jobs, 120/121 tests, seven Python tests, shader and Blender light fixture, 18 files scanned zero detections. M4.7 retains 120/121 tests (964 executions); adds combined diagnostic Blender/native assertions and package GLB validation/hash/scan. No local compile or Blender run; CI pending.

## M4.8.1
M4.7 CI 46344225335 all eleven jobs passed, 120/121 tests, seven Python tests, 9 rooms/10 portals/10 lights, 205 meshes/251 nodes/221 visible, 19 scanned files zero detections. Owner M4.8 checklist passed except reported subtle animation and unexpected upward spawn view. At upward spawn: unrestricted 220 nodes/543 draws, optimized 1/3; 143–144 FPS; queue approximately .73/.010 ms. Not representative horizontal benchmark. GPU_VERIFY output not supplied separately. Add scene_viewer.indicators, 121/122 expected (972 executions), real Blender spawn/visibility and tessellation assertions. CI and focused hardware retest pending.

## M4 acceptance
CI 46348434491 all eleven jobs passed; 121/122 tests, seven Python tests, 19 scanned files zero detections. Owner confirms visible light animation and corrected horizontal timing: 220/530 nodes/draws unrestricted, 63/159 optimized; 143–144 FPS. See M4_ACCEPTANCE.md for sample means and evidence limitations. No separate GPU_VERIFY output received.

## M5.1
Add collision_world extraction/transforms/empty/invalid/budget tests, expected 126 headless/127 full (1012 executions), seven Python tests. Blender shared mirrored plane fixture expects 2 sources/4 triangles; M4 diagnostic remains empty. Existing package/security gates retained. No local build or Blender run; CI pending.

## M5.2
M5.1 CI 46350270351 all 11 jobs passed, 126/127 tests, 7 Python tests, 2 collision sources/4 triangles; M4 empty collision world; 19 files scanned zero detections. M5.2 adds six collision_bvh tests (132/133 expected, 1060 executions), 500 analytical ray and brute-force AABB comparisons and actual Blender native ray/segment/box assertions. No local build yet; CI pending.

## M5.3
M5.2 CI 46352357621 all 11 jobs passed, 132/133 tests, 500 analytical ray and 500 brute-force box checks, mirrored Blender collision distance 1.8m, 19 scanned files zero detections. M5.3 adds eight collision_sweep tests, expected 140/141 (1124 executions), real Blender sphere/capsule hit and initial overlap/miss checks. No local compile or Blender execution; CI pending.

## M5.4
M5.3 CI 46353990983 all 11 jobs passed, 140/141 tests, seven Python tests, exported sphere/capsule fraction .5 and overlap -.2m, 19 files scanned zero detections. M5.4 adds nine collision_character tests (149/150 expected, 1196 executions), actual Blender floor simulation. No local build or hardware run; CI pending.

## M5.4.1
CI 46356070423 failed Blender integration before matrix builds: grounded=1, vertical=0, feet Y=-0.79936 instead of -0.79800 (floor -0.8). Shader job passed; matrix and security skipped. Grounded gravity increment consumes skin clearance. Skip gravity while pre-move probe confirms support, strengthen falling test; retain original native assertion and 149/150 expected counts. Retry pending; no local execution.

## Temporary Linux-only CI
Owner identified private-repository Actions allowance as cause of Windows jobs failing without execution steps/logs in CI 46356963423 attempts 1 and 2. M5.4.1 passed both Linux Debug/Release headless/full configurations, shaders and Blender integration; Windows remains unverified. At owner's request, restrict matrix.os to [ubuntu-latest] and set package-security job if: ${{ false }}. Keep all existing Linux, shader and Blender tests and artifact steps; Windows-specific package steps remain intact but unreachable. Expected 149 headless / 150 full, 598 C++ executions across four Linux builds, seven Python tests, six active jobs and one intentionally skipped security job. No new Windows executable or scanned Windows package in this mode. Linux also consumes Actions minutes; this change reduces usage but cannot restore exhausted allowance. Before M5.8 (or earlier when budget allows), restore matrix.os: [windows-latest, ubuntu-latest] and package-security if: github.event_name != 'pull_request'; verify all 11 jobs on the then-current commit, including Defender where available and mandatory ClamAV scan. Do not publish candidate artifacts or bypass scan. No engine changes; CI pending.

## Public pre-alpha preparation
Owner reports Linux-only CI also exhausted private Actions allowance and authorizes public source. Restore full Windows/Linux Debug/Release headless/full matrix and non-PR package-security gate; no engine changes. Expected 149/150 tests (1196 C++ executions), seven Python tests, eleven jobs for push. M5.4.1 Windows validation remains pending. Public standard hosted runner availability is subject to GitHub policy. Visibility must be changed by owner in repository settings; connector does not expose that operation.

## M5.5
Public visibility independently verified; CI 46448583872 attempt 2 on 4f0f1aa all 11 jobs passed, 149/150 C++ tests, seven Python tests, exact Blender floor clearance -0.79800 and 19 scanned files zero detections. M5.4.1 accepted. M5.5 adds six collision_character tests for step up/down, tall step, ceiling, disabled stepping, ramps, steep rejection; expected 155/156 tests (1244 executions). Existing floor integration assertion retained. No local build; CI pending.
