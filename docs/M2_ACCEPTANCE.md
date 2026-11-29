# M2 acceptance record — 2026-11-29

Accepted for continuation to M3 on the tested Windows configuration; not a general hardware compatibility certification.

- Accepted engine revision: df57a8722766855f28f9229a7ae098d6dca3fbe2.
- CI run 46306104485: all ten jobs successful, 69 headless and 70 full tests per configuration (556 planned executions across eight builds); ClamAV 15 files scanned, zero detections; PACKAGE_SECURITY PASS.
- Final scanned executable SHA256: 265953c2ed70996911f002ad4c4faccdde00ae8fe0685321cc5ea5750bea8981.
- Owner hardware: Windows, NVIDIA GeForce RTX 2080, Vulkan, driver 610.74.0.0.
- Earlier M2.6.3 hardware GPU_VERIFY PASS: exact CPU/GPU agreement for all 4096 pixels in each of RGBA8888, RGB565 and ordered-dither RGB565 (12,288 pixels total).
- M2.6.5 owner confirmed audio and all isolated visual diagnostics, including texture quantization, filtering/mipmaps and culling. Original silent tone cause unknown; not reproduced on retest. Industrial demo approximately 143 FPS.
- Owner confirmed remaining presentation checklist: scaling, smoothing, fullscreen, resizing/aspect ratio, profiles, PPM capture, INI creation and persistence, 800x600 mode.
- M2.6.7 owner logs: VSync requested/accepted/confirmed 1/1/1, 0/1/0, 1/1/1. Explicit demo delay 1/0/1 ms. Typical FPS 143.84 on and 143.83 off; frame duration 6.95 ms in both; endFrame 5.34 ms on and 6.77 ms off. SDL interval control accepted; actual uncapped scanout unverified. EndFrame includes submission, overlay and presentation; cannot isolate physical swap timing. Treat external or backend pacing cause as unresolved, non-blocking for M3, revisit during optimization if needed.
- Original browser download warning remains unexplained. Revised M2.6.3 package accepted by browser; later owner tests completed. Mandatory package scanner/integrity gate retained. No code signing or broad malware-safety guarantee.

Deferred: other GPU/OS hardware validation, physical uncapped presentation, full vulnerability audit, cryptographic build attestation/code signing, production optimization. Next milestone M3: static Blender GLB/glTF assets, material/UV/texture mapping and metadata; no M3 implementation in this acceptance commit.
