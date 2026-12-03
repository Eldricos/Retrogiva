# Roadmap

- M0: Repository, architecture, dependency audit, testing bootstrap (complete).
- M1: Extract platform-independent core, image, audio, SDL3 platform/GPU and standalone render smoke test (complete).
- M2: Retro materials, filtering, RGB565/dither, selectable internal resolution (accepted on tested Windows hardware; see docs/M2_ACCEPTANCE.md).
- M3: Blender GLB/glTF assets and metadata (accepted; see docs/M3_ACCEPTANCE.md).
- M4: Indoor world, baked lightmaps, room visibility (functionally accepted on tested Windows setup; standalone GPU verification subsequently passed during M5.8, see docs/M4_ACCEPTANCE.md and docs/M5_ACCEPTANCE.md).
- M5: Collision, movement, third-person camera (accepted on tested Windows hardware; further third-person camera validation deferred until visible character integration, see docs/M5_ACCEPTANCE.md).
- M6: Skeletal animation, glTF skinning and blending (accepted on tested Windows hardware; see docs/M6_ACCEPTANCE.md and docs/ANIMATION.md).
- M7: Entities, doors, elevators, keycards, triggers and inventory (accepted on tested Windows hardware; see docs/ENTITIES.md and docs/M7_ACCEPTANCE.md).
- M8: Combat, navigation and enemy AI (accepted on tested Windows hardware; see docs/COMBAT.md and docs/M8_ACCEPTANCE.md).
- M9: Navigation refinement, particles, spatial audio, HUD, save/load and vertical slice (M9.1–M9.10 accepted on tested Windows hardware; see docs/COMBAT.md, docs/PARTICLES.md, docs/SPATIAL_AUDIO.md, docs/HUD.md, docs/SAVE.md, docs/VERTICAL_SLICE.md and docs/M9_ACCEPTANCE.md).
- M10: Optimization, packaging, tools and production readiness (M10.1 benchmark infrastructure in progress; see docs/BENCHMARK.md).

No game title selected. Avoid claiming completion until acceptance tests pass.
