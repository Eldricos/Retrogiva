# Retrogiva

**Retro Engine Technology for Rendering Original Games Inspired by Vintage Aesthetics**

Modern technology. Vintage graphics.

GPL-3.0-or-later engine for original retro 3D games. Initial target: 1997–2000 PC hardware-accelerated aesthetics, especially 3Dfx. C++20, CMake, SDL3 GPU (planned), Blender/glTF (planned). Windows first; Linux headless validation.

Current status: M0 bootstrap, not a playable engine. See [roadmap](ROADMAP.md), [architecture](docs/ARCHITECTURE.md), [extraction audit](docs/RELUVA_EXTRACTION.md) and [testing](docs/TESTING.md).

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

Upstream: https://github.com/Eldricos/Reluva3D. Retain upstream copyright and license notices. Private during early development.
