# Retrogiva development instructions

- Work on develop (or a feature branch based on develop); keep main stable. Do not publish releases or change visibility without owner approval.
- Read ROADMAP.md, docs/RELUVA_EXTRACTION.md, docs/DECISIONS.md and CHANGELOG.md before starting; preserve continuity.
- C++20, CMake, Windows/MSVC first; also Linux GCC/Clang headless. SDL3 GPU and Blender/glTF planned.
- Preserve GPL-3.0-or-later and all upstream notices; record source revision, paths, changes and third-party licenses. Never alter upstream Reluva3D.
- Prefer small coherent changes and synthetic test assets; no original commercial game data.
- Run builds/tests when possible before committing; explicitly distinguish local, CI and unverified results. Batch work so the owner only needs milestone or hardware tests.
- Keep engine independent of game code; no legacy executable emulation or original game loaders unless explicitly justified.
- Record decisions, results, limitations and next task in repository docs. Do not claim tests not actually run.
