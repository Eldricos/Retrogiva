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
