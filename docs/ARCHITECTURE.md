# Architecture

Retrogiva is a native original-game engine, not a compatibility layer.

Layers: game -> gameplay (entities, camera, combat, inventory, AI) -> high-level engine (world, materials, animation, collision, navigation, particles, spatial audio) -> shared core (streams, archives, logging, image, mixer, graphics) -> SDL3 platform and GPU backend.

Keep shared libraries SDL-independent. Use a standalone application entry point and fixed-timestep simulation (planned). Start with simple components; avoid premature generic frameworks. Preserve upstream namespace and include paths during extraction to minimize diffs; public Retrogiva interfaces can be introduced deliberately.

Blender is primary content authoring tool. Runtime GLB first; optional offline compiler later. Rooms and static mesh batches with frustum culling first; portals later. Collision library choice remains open. No original-game runtime required.
