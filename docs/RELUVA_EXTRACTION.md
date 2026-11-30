# Reluva3D extraction audit (M0.1, preliminary)

Pinned source: https://github.com/Eldricos/Reluva3D/tree/7b7266417432e418343005bd74ed7fd8b97f45d0

Inspected upstream root CMakeLists.txt and src/{common,graphics,image,audio,backends}/CMakeLists.txt; previous review of shared and game-specific headers. This is a build-target audit, not yet a verified transitive include closure.

| Batch | Candidate files (upstream relative) | Dependencies / notes |
|---|---|---|
| M1.1 | src/common/{types.h,bytes.h,stream.h,stream.cpp,log.h,log.cpp,fs.h,fs.cpp,config.h,config.cpp,text.h,text.cpp,serializer.h} | inspect includes and symbols individually; no SDL |
| M1.2 | src/common/{archive,zip,inflate,stb_image}.*; src/image/{image,bmp}.* | third_party/stb; image links graphics upstream |
| M1.3 | src/graphics/{gfx3d,gpu_compute,cursor,draw,font,palette,truetype,truetype_hinting}.* | common, stb_truetype; optional soft3d headers after include audit |
| M1.4 | src/audio/{mixer,sound,stream,decode,compressed,wav,mp3,prologic}.* | common, minimp3, stb, dr_flac; inspect codec dependencies; tracker/directmusic deferred |
| M1.5 | src/common/{system.h,events.h,headless_system.h,net.*}; src/backends/platform/sdl3/*; src/backends/graphics/sdl3/*; src/backends/networking/sockets/* | SDL3 release-3.4.14, graphics, common, sockets; Windows ws2_32/iphlpapi; preserve compiled shader headers |
| M2 | src/graphics/glide/{pixel,glide_utils,raster_setup,pipeline,textures}.* | extract selected math after dependency audit; avoid full API emulation |
| M4 | src/engines/unreal/{game/zones,render/lighting,render/level_view}.*; src/engines/idtech3/render/{world_renderer,light_grid}.* | reference/adapt; BSP and format coupling |
| M5 | src/engines/{unreal/game,idtech3}/collision.*; AWE game/camera.* | reference; collision tied to legacy BSP |
| M6 | src/engines/awe/{formats/model,formats/curves,game/animator,render/model_draw}.* | separate GR2 loaders from generic pose/skinning; new glTF import |
| M8 | src/engines/awe/game/walk_grid.*; src/engines/idtech3/botlib/* | reference; fixed grid and AAS constraints |
| M9 | src/engines/awe/render/{particles,sprite}.*; src/engines/unreal/audio/level_audio.* | adapt particle and sound logic, remove format/game dependencies |

Exclude by default: src/emulation, launcher, original game modules as complete targets, VM hosting, legacy installer/CD support, historical networking protocols, video codecs. Upstream build also fetches ImGui v1.92.9b; defer until viewer/debug UI needed.

For each imported file record exact path, pinned source revision, modifications and license; retain headers. Inspect third-party README/license files before copying. Verify include closure and build/tests per batch. No upstream implementation files have yet been copied.

## M1.1 import
All 15 files below copied unchanged from the pinned revision; GPL-3.0-or-later notices retained. The include closure adds md5.h/.cpp because fs.cpp uses Md5. No SDL or external libraries needed; logging uses platform standard headers and Threads::Threads.

- src/common/types.h
- src/common/bytes.h
- src/common/stream.h
- src/common/stream.cpp
- src/common/log.h
- src/common/log.cpp
- src/common/fs.h
- src/common/fs.cpp
- src/common/config.h
- src/common/config.cpp
- src/common/text.h
- src/common/text.cpp
- src/common/serializer.h
- src/common/md5.h
- src/common/md5.cpp

The original reluva namespace, INI global section and legacy path helpers remain intact for compatibility. MD5 is for non-security file identification only. Retrogiva's own settings schema will be defined separately. Tests cover representative functionality, not exhaustive malformed-input hardening.

## M1.2 import
Unchanged GPL-3.0-or-later files: src/common/{archive.h,archive.cpp,zip.h,zip.cpp,inflate.h,inflate.cpp,stb_image.cpp}, src/image/{image.h,image.cpp,bmp.h,bmp.cpp}, src/graphics/{palette.h,palette.cpp}. The BMP loader requires Palette, imported early rather than pulling the full graphics library. stb_image.h and LICENSE copied from pinned third_party/stb; README adapted to current subset. stb_image v2.30, dual MIT/public domain, compiled once in retrogiva_core. Separate retrogiva_image target links core and includes palette.cpp; later graphics integration must avoid duplicate symbols. ZIP is read-only, stored/DEFLATE, CRC checked, no Zip64/encryption. Directory archives index on open. No comprehensive hostile-file hardening or allocation budget yet; use trusted assets and add limits before accepting untrusted packs.

## M1.3 import
Unchanged GPL-3.0-or-later source from pinned revision: src/graphics/{gfx3d,gpu_compute,draw,cursor,font,truetype,truetype_hinting}.{h,cpp}, src/graphics/soft3d/{rasterizer,view3d}.h. stb_truetype.h v1.26 copied unchanged; existing stb license applies. All depend on core or standard C++; no SDL dependency. Palette moved from retrogiva_image to retrogiva_graphics; image links graphics, no duplicate compilation. Software utilities are header-only, not a full Renderer3D backend; their Z-up world and positive view depth differ from gfx camera convention (negative view Z). GPU compute is only a factory/interface until M1.5. Glide implementation deferred M2. TrueType loader is for trusted fonts; upstream stb is not a hardened untrusted-font parser. Valid font raster/hinting fixtures and GPU shader parity remain unverified.

## M1.4 import
Unchanged GPL-3.0-or-later files: src/audio/{mixer,stream,wav,mp3,compressed,decode,prologic}.{h,cpp}, src/audio/sound.h, src/common/{system,events,net,headless_system}.h. Mixer needs System and Pro Logic; pulled interface headers forward from M1.5. net.h is interface only; net.cpp and actual sockets deferred. Audio links core and graphics (System includes gfx and cursor), no SDL. Vendored unchanged stb_vorbis v1.22, minimp3 (CC0, pinned commit in its README), dr_flac v0.13.5 (public domain/MIT-0), with upstream licenses and READMEs. Legacy EA codecs, tracker, DirectMusic, DLS and synth deferred. Modern compressed decoders decode whole files, not incremental compressed streaming. Use trusted assets; allocation limits and full malformed-input hardening deferred.

## M1.5 import
15 unchanged upstream files: src/common/net.cpp; src/backends/platform/sdl3/{sdl_system,sdl_controller}.{h,cpp}; src/backends/networking/sockets/socket_net.{h,cpp}; src/backends/graphics/sdl3/{sdl_gpu,sdl_compute}.{h,cpp}; src/backends/graphics/sdl3/shaders/{build.sh,compiled.h,draw.frag,draw.vert}. Preserve GPL notices and shader generation inputs. SDL fetched at release-3.4.14 (same as pinned Reluva3D); optional system SDL >=3.4.14. SDL license retained in downloaded dependency; distribution notices to be assembled for packages. GPU uses SPIR-V/Vulkan or MSL/Metal, not D3D12. Socket backend linked only in full build; common net loopback available headlessly. New main initializes SDL, displays a flat 640x480 surface, starts silent mixer output, registers compute factory, and shuts down in correct order. No 3D demo yet. No networking initiated by runtime. Headless remains default for offline builds; full build explicit.

## M2.6.5 inherited backend modification
src/backends/platform/sdl3/sdl_system.cpp: check SDL_ResumeAudioStreamDevice and SDL_PutAudioStreamData return values, log device and driver; preserve upstream notices. No change to upstream repository. Audio callback telemetry lives in Retrogiva demo.

## M2.6.7 inherited backend changes
src/backends/platform/sdl3/sdl_system.cpp: check VSync setter and getter, apply after fullscreen transition; src/backends/graphics/sdl3/sdl_gpu.cpp: check SDL_RenderPresent return. Upstream unchanged. Timing telemetry is demo-only.

## M4.6 inherited shader modification
src/backends/graphics/sdl3/shaders/draw.vert: inverse transpose for world normals when determinant safely nonzero; existing fallback for near-singular transforms. Preserve upstream notices. Shader generation and validation gates retained.
