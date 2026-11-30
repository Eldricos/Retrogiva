# Retrogiva

**Retro Engine Technology for Rendering Original Games Inspired by Vintage Aesthetics**

Modern technology. Vintage graphics.

Retrogiva is a GPL-3.0-or-later engine for original retro 3D games, targeting the hardware-accelerated PC aesthetics of 1997–2000, particularly 3Dfx-inspired visuals. It is written in C++20 with CMake, SDL3 GPU and a Blender/glTF asset pipeline.

**Status: pre-alpha, active development.** The engine is not production-ready. No finished game or supported public binary release is available. Current work is on M5 (character collision, movement and third-person camera); the static environment viewer is functional, but interactive character gameplay is not yet integrated.

## Current capabilities

- Retro rendering profiles, selectable internal resolution, RGB565/dithering, texture filtering, fog and layered lighting.
- Static Blender GLB import, authored object metadata, embedded RGB lightmaps, and an exporter add-on.
- Indoor rooms, portals, conservative visibility and animated local lights.
- CPU collision geometry, BVH, ray/segment and sphere/capsule sweep queries, and a fixed-step character controller (under validation).
- Automated tests on Linux and Windows, with separate Blender integration and shader validation.

## Build from source

CMake 3.24 or later, a C++20 compiler and Git are required. Headless is the default and does not require SDL3.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DRETROGIVA_HEADLESS=ON
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

For the graphical viewer, configure with `-DRETROGIVA_HEADLESS=OFF` in a separate build directory. The full build needs SDL3 and shader generation tools (Python 3, glslangValidator, spirv-val, spirv-cross); Linux also needs SDL development dependencies. See [development](docs/DEVELOPMENT.md), [CI workflow](.github/workflows/build.yml) and [hardware validation](docs/HARDWARE_VALIDATION.md). Assets must be trusted and authored for the engine; untrusted-input hardening is incomplete.

`develop` is the active integration branch. `main` is the stable branch; no production release is implied. See the [roadmap](ROADMAP.md), [architecture](docs/ARCHITECTURE.md), [testing](docs/TESTING.md), [asset pipeline](docs/ASSET_PIPELINE.md) and [package security](docs/PACKAGE_SECURITY.md).

## License and attribution

Engine code is GPL-3.0-or-later; see [LICENSE](LICENSE). Retrogiva derives from [Reluva3D](https://github.com/Eldricos/Reluva3D). Original copyright notices are retained; the pinned revision, imported files and modifications are documented in [the extraction audit](docs/RELUVA_EXTRACTION.md). Vendored dependencies have their own notices in [third_party](third_party/); SDL3 is fetched at a pinned revision. No original commercial game data is required or distributed with the source. Diagnostic environments are generated from source.

Pre-alpha development artifacts are not official releases. Do not run unvalidated Windows candidates or bypass security warnings.
