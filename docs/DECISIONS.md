# Decisions

- 001: Retrogiva name (Retro Engine Technology for Rendering Original Games Inspired by Vintage Aesthetics); game unnamed.
- 002: Separate GPL-3.0-or-later repository, private until stable and owner approves publication.
- 003: C++20/CMake/SDL3 GPU, Windows first, Linux headless tests.
- 004: Blender/glTF, no historical game resource dependency.
- 005: 3Dfx-inspired late-1990s rendering, room-based indoor world, simple original-game components.
- 006: Pin Reluva3D 7b7266417432e418343005bd74ed7fd8b97f45d0; incremental extraction, retain notices and initially preserve imported include paths and namespace.
- 007: Assistant-side tests and CI first; owner tests at milestones. Standalone dependency-free bootstrap before SDL integration. Physics and glTF library selections deferred.

- 008: Close M2 on tested Windows RTX 2080/Vulkan configuration; SDL VSync state changes confirmed, uncapped physical presentation remains a non-blocking limitation. Preserve security gate. See M2_ACCEPTANCE.md. Begin M3 next.

- 009: Select cgltf v1.15 MIT, pinned and vendored, for SDL-independent glTF parsing. Retain existing image and graphics subsystems. First batch metadata-only, no untrusted asset support claim.

- 010: Opt-in RGB baked lightmap convention RG_LM_ material prefix plus core occlusionTexture on TEXCOORD_1, strength 1; use independent clamp/bilinear/no-mip texture slot, share source image. Provisional until Blender exporter integration. Ordinary glTF AO is not a lightmap.

- 011: Versioned flat rg_ node extras schema, explicit stable IDs and active-scene typed references; renderInstances separate from all mesh instances. No gameplay interpretation yet.

- 012: Legacy installable Blender add-on with versioned metadata editor, static export preflight and independent native validator. Distro Blender smoke CI first; Blender GUI and lightmap export acceptance deferred.

- 013: M3.8 scene viewer uses visible instance list, shared GPU resources, per-instance mirrored cull, free-fly camera, imported sampler settings. Preserve demo and existing scan gate. Hardware acceptance required.

- 014: Accept M3 static asset pipeline and viewer on owner-reported Windows functional tests, CI 46322807196. No FPS/device log, Blender GUI or RGB lightmap fidelity claim; carry remaining checks into M4. See M3_ACCEPTANCE.md.

- 015: SDL-independent indoor world index on resolved scene nodes, explicit primary room membership, dense runtime IDs and persistent authored IDs; unassigned render geometry stays global. Defer spatial inference and connectivity.

- 016: Room boundary is transformed mesh-local box, full affine inverse, 1 mm minimum face separation, 2 cm previous-room exit hysteresis, smallest volume then dense ID overlap tie break. Invalid world disables room diagnostics, never hides geometry. Arbitrary concave volumes deferred.

- 017: Portal helper is a small convex planar triangulated disk on common room boundary, oriented source to destination, bidirectional runtime graph with open/closed state. Geometry and connectivity only; no rendering restrictions until M4.4.

- 018: Conservative screen-space portal rectangles with monotonic union/requeue, budget and ambiguous-room fallback; preserve unassigned and out-of-room geometry. Viewer optimization opt-in until hardware acceptance; exact clipping and occlusion deferred.

- 019: Explicit material extras.rg_lightmap_texture points to embedded 8-bit RGB/RGBA PNG on UV2. Blender exporter embeds source bytes from rg_lightmap_png, removes local path, shares file path atlas; legacy AO convention still supported. No automatic baking or packing.

- 020: Point lights are explicit Empty node extras, room-filtered six-light budget per object, additive diffuse layer after baked lightmap before emission and fog. No HDR, shadows or Blender watt conversion. Authored emissive animation deferred.

- 021: Original procedural nine-room diagnostic, synthetic RGB atlas, named diagnostic shutter with portal toggle, CPU timing telemetry. Bundle GLB into scanned Windows package; no gameplay door binding or GPU timing claims.

- 022: Retain general glTF local -Z camera convention; fix diagnostic Blender Empty identity orientation and test actual imported camera. Diagnostic-only exact indicator/light ID pairing, not general gameplay binding. Shared selection and timing metadata improve acceptance reproducibility.

- 023: Accept M4 indoor world functionality on owner checklist and corrected M4.8.1 lighting/benchmark evidence; GPU_VERIFY output not supplied, carry into next hardware session. Keep optimization opt-in; M5 next. See M4_ACCEPTANCE.md.

- 024: Explicit static collision helpers expanded into CPU world-space two-sided triangles with source provenance and AABBs; no automatic render mesh collision or legacy BSP dependency. Empty world valid, strict transactional validation. Spatial queries and movement deferred.

- 025: Static owning BVH snapshot, median centroid split, eight-triangle leaves, broad-phase AABB candidates and finite two-sided nearest ray/segment queries with stable source IDs. No external physics library or dynamic refitting. Coplanar and zero-length policy explicit; sweeps next.

- 026: Sphere/capsule continuous translation via segment-triangle closest features and conservative supporting-plane advancement, bounded iterations with explicit conservative stop, static BVH candidates. No rotating sweeps, exact TOI claims or depenetration. Resting tangent/separating contact ignored; initial penetration reported.

- 027: Kinematic upright capsule with feet anchor, 120Hz fixed simulation, bounded sweep/slide and penetration recovery, feasible contact cone, ground face classification, no external physics dependency. World-space input; camera-relative input and stairs deferred.

- 028: Confirmed ground support suppresses gravity for that tick; post-movement probe clears support on ledges. Maintain skin clearance rather than relaxing the exported floor regression.

- 029: Owner-approved temporary Linux-only CI due to private-repository Actions allowance. Preserve full Linux matrix, Blender/shaders, Windows package implementation and security gate; skip Windows execution and security job until Windows matrix restored. M5.4.1 provisionally Linux-validated, Windows deferred to milestone acceptance. No repository visibility change.

- 030: Owner authorizes early public pre-alpha source due to exhausted private Actions allowance. Restore full CI and package security; no production release or visibility change performed through connector. Keep game content separate. Publication review is preliminary, not a complete secret/history audit.

- 031: Grounded-only bounded step candidate using up/forward/down sweeps and tread identification, no extra horizontal movement; temporary rounded tread-edge support, explicit walkable plane following and bounded post-move step-down. Default step height/down .25m. Preserve fixed timestep and rollback. M5.4.1 fully CI-validated after public conversion.
