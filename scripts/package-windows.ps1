# SPDX-License-Identifier: GPL-3.0-or-later
# Windows CI candidate preparation. Final publication requires Linux ClamAV.
param([string]$Build = "build", [string]$Output = "package")
$ErrorActionPreference = "Stop"
$exe = (Resolve-Path "$Build/Release/retrogiva.exe").Path
$root = (Resolve-Path ".").Path
if (Test-Path $Output) { throw "Package directory already exists; use a fresh build directory" }
New-Item -ItemType Directory -Path $Output | Out-Null
$dest = (Resolve-Path $Output).Path
Copy-Item $exe "$dest/retrogiva.exe"
Copy-Item "$Build/Release/retrogiva-tool.exe" "$dest/retrogiva-tool.exe"
Copy-Item "generated/steampunk-diagnostic.glb" "$dest/steampunk-diagnostic.glb"
& "$dest/retrogiva-tool.exe" --validate-glb "$dest/steampunk-diagnostic.glb"
if ($LASTEXITCODE -ne 0) { throw "Packaged diagnostic asset failed" }
Copy-Item "generated/walk-diagnostic.glb" "$dest/walk-diagnostic.glb"
& "$dest/retrogiva-tool.exe" --validate-glb "$dest/walk-diagnostic.glb"
if ($LASTEXITCODE -ne 0) { throw "Packaged walk asset failed" }
& "$dest/retrogiva-tool.exe" --inspect-collision "$dest/walk-diagnostic.glb"
if ($LASTEXITCODE -ne 0) { throw "Packaged walk collision failed" }
Copy-Item "generated/avatar.glb" "$dest/avatar.glb"
& "$dest/retrogiva-tool.exe" --validate-avatar "$dest/avatar.glb"
if ($LASTEXITCODE -ne 0) { throw "Packaged avatar failed" }
Copy-Item "generated/blender-avatar.glb" "$dest/blender-avatar.glb"
& "$dest/retrogiva-tool.exe" --validate-weighted-avatar "$dest/blender-avatar.glb"
if ($LASTEXITCODE -ne 0) { throw "Packaged Blender avatar failed" }
& "$dest/retrogiva-tool.exe" --validate-avatar "$dest/blender-avatar.glb"
if ($LASTEXITCODE -ne 0) { throw "Packaged Blender animation playback failed" }
Copy-Item "generated/interaction-diagnostic.glb" "$dest/interaction-diagnostic.glb"
& "$dest/retrogiva-tool.exe" --inspect-entities "$dest/interaction-diagnostic.glb"
if ($LASTEXITCODE -ne 0) { throw "Packaged interaction asset failed" }
Copy-Item "generated/combined-diagnostic.glb" "$dest/combined-diagnostic.glb"
& "$dest/retrogiva-tool.exe" --validate-combined "$dest/combined-diagnostic.glb"
if ($LASTEXITCODE -ne 0) { throw "Packaged combined level failed" }
Copy-Item "generated/combat-diagnostic.glb" "$dest/combat-diagnostic.glb"
& "$dest/retrogiva-tool.exe" --validate-combat "$dest/combat-diagnostic.glb"
if ($LASTEXITCODE -ne 0) { throw "Packaged combat diagnostic failed" }
Copy-Item "generated/automaton.glb" "$dest/automaton.glb"
Copy-Item "generated/enemy-diagnostic.glb" "$dest/enemy-diagnostic.glb"
& "$dest/retrogiva-tool.exe" --validate-enemy "$dest/enemy-diagnostic.glb"
if ($LASTEXITCODE -ne 0) { throw "Packaged enemy diagnostic failed" }
Copy-Item "generated/navigation-diagnostic.glb" "$dest/navigation-diagnostic.glb"
& "$dest/retrogiva-tool.exe" --validate-navigation "$dest/navigation-diagnostic.glb"
if ($LASTEXITCODE -ne 0) { throw "Packaged navigation diagnostic failed" }
Copy-Item "generated/route-diagnostic.glb" "$dest/route-diagnostic.glb"
& "$dest/retrogiva-tool.exe" --validate-navigation "$dest/route-diagnostic.glb"
if ($LASTEXITCODE -ne 0) { throw "Packaged route diagnostic failed" }
Copy-Item "generated/behaviour-diagnostic.glb" "$dest/behaviour-diagnostic.glb"
& "$dest/retrogiva-tool.exe" --validate-behaviour "$dest/behaviour-diagnostic.glb"
if ($LASTEXITCODE -ne 0) { throw "Packaged behaviour diagnostic failed" }
Copy-Item "generated/integrated-diagnostic.glb" "$dest/integrated-diagnostic.glb"
& "$dest/retrogiva-tool.exe" --validate-integrated "$dest/integrated-diagnostic.glb"
if ($LASTEXITCODE -ne 0) { throw "Packaged integrated diagnostic failed" }
Copy-Item "generated/crossroom-diagnostic.glb" "$dest/crossroom-diagnostic.glb"
& "$dest/retrogiva-tool.exe" --validate-navigation "$dest/crossroom-diagnostic.glb"
if ($LASTEXITCODE -ne 0) { throw "Packaged cross-room diagnostic failed" }
Copy-Item "generated/refined-diagnostic.glb" "$dest/refined-diagnostic.glb"
Copy-Item "generated/automaton-refined.glb" "$dest/automaton-refined.glb"
& "$dest/retrogiva-tool.exe" --validate-refined "$dest/refined-diagnostic.glb"
if ($LASTEXITCODE -ne 0) { throw "Packaged refined diagnostic failed" }
& "$dest/retrogiva-tool.exe" --validate-particles
if ($LASTEXITCODE -ne 0) { throw "Packaged particle validation failed" }
Copy-Item "generated/effects-diagnostic.glb" "$dest/effects-diagnostic.glb"
& "$dest/retrogiva-tool.exe" --validate-effects "$dest/effects-diagnostic.glb"
if ($LASTEXITCODE -ne 0) { throw "Packaged effects diagnostic failed" }
Copy-Item "generated/audio-diagnostic.glb" "$dest/audio-diagnostic.glb"
& "$dest/retrogiva-tool.exe" --validate-spatial
if ($LASTEXITCODE -ne 0) { throw "Packaged spatial validation failed" }
& "$dest/retrogiva-tool.exe" --validate-audio-scene "$dest/audio-diagnostic.glb"
if ($LASTEXITCODE -ne 0) { throw "Packaged audio scene failed" }
Copy-Item "generated/game-audio-diagnostic.glb" "$dest/game-audio-diagnostic.glb"
& "$dest/retrogiva-tool.exe" --validate-game-audio "$dest/game-audio-diagnostic.glb"
if ($LASTEXITCODE -ne 0) { throw "Packaged gameplay audio failed" }
& "$dest/retrogiva-tool.exe" --validate-save-filesystem
if ($LASTEXITCODE -ne 0) { throw "Packaged save filesystem failed" }
& "$dest/retrogiva-tool.exe" --validate-save-codec
if ($LASTEXITCODE -ne 0) { throw "Packaged save codec failed" }
& "$dest/retrogiva-tool.exe" --validate-save-scene "$dest/game-audio-diagnostic.glb"
if ($LASTEXITCODE -ne 0) { throw "Packaged save scene failed" }
Copy-Item docs/SAVE.md "$dest/SAVE.md"
Copy-Item "generated/vertical-slice.glb" "$dest/vertical-slice.glb"
& "$dest/retrogiva-tool.exe" --validate-vertical-slice "$dest/vertical-slice.glb"
if ($LASTEXITCODE -ne 0) { throw "Packaged vertical slice failed" }
Copy-Item docs/VERTICAL_SLICE.md "$dest/VERTICAL_SLICE.md"
Copy-Item docs/M9_INTEGRATION.md "$dest/M9_INTEGRATION.md"
Copy-Item docs/M9_ACCEPTANCE.md "$dest/M9_ACCEPTANCE.md"
Copy-Item docs/BENCHMARK.md "$dest/BENCHMARK.md"
Copy-Item scripts/run-benchmark.ps1 "$dest/run-benchmark.ps1"
& "$dest/retrogiva-tool.exe" --validate-hud
if ($LASTEXITCODE -ne 0) { throw "Packaged HUD validation failed" }
Copy-Item docs/HUD.md "$dest/HUD.md"
Copy-Item docs/SPATIAL_AUDIO.md "$dest/SPATIAL_AUDIO.md"
Copy-Item docs/PARTICLES.md "$dest/PARTICLES.md"
Copy-Item docs/COMBAT.md "$dest/COMBAT.md"
Copy-Item docs/M8_ACCEPTANCE.md "$dest/M8_ACCEPTANCE.md"
Copy-Item docs/ENTITIES.md "$dest/ENTITIES.md"
Copy-Item docs/M7_ACCEPTANCE.md "$dest/M7_ACCEPTANCE.md"
Copy-Item docs/M6_ACCEPTANCE.md "$dest/M6_ACCEPTANCE.md"
Copy-Item docs/ANIMATION.md "$dest/ANIMATION.md"
Copy-Item LICENSE "$dest/LICENSE"
Copy-Item docs/HARDWARE_VALIDATION.md "$dest/README.md"
Copy-Item docs/M5_ACCEPTANCE.md "$dest/M5_ACCEPTANCE.md"
foreach ($dep in @("stb","minimp3","dr_flac","cgltf")) {
    New-Item -ItemType Directory -Force "$dest/licenses/$dep" | Out-Null
    Copy-Item "third_party/$dep/LICENSE" "$dest/licenses/$dep/LICENSE"
    Copy-Item "third_party/$dep/README.md" "$dest/licenses/$dep/README.md"
}
$sdl = (Resolve-Path "$Build/_deps/sdl3-src").Path
Copy-Item "$sdl/LICENSE.txt" "$dest/licenses/SDL3-LICENSE.txt"
$commit = (git rev-parse HEAD).Trim()
if ($LASTEXITCODE -ne 0) { throw "Cannot identify source commit" }
$sdlCommit = (git -C $sdl rev-parse HEAD).Trim()
if ($LASTEXITCODE -ne 0 -or $sdlCommit -ne "147a8ee32dbf9ac02f3794964490687b6bbda1bc") { throw "Unexpected SDL source revision" }
$commit | Set-Content "$dest/COMMIT.txt"
$binary = "$dest/retrogiva.exe"
$hash = (Get-FileHash $binary -Algorithm SHA256).Hash.ToLowerInvariant()
$version = (Get-Item $binary).VersionInfo
if ($version.ProductName -ne "Retrogiva" -or $version.FileVersion -ne "0.1.0-dev") { throw "Missing executable version metadata" }
$sig = Get-AuthenticodeSignature $binary
# Dumpbin from the installed VS toolchain; do not execute arbitrary dependency files.
$vswhere = "${env:ProgramFiles(x86)}/Microsoft Visual Studio/Installer/vswhere.exe"
$vs = & $vswhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (-not $vs) { throw "MSVC tools unavailable" }
$dumpbin = Get-ChildItem "$vs/VC/Tools/MSVC/*/bin/Hostx64/x64/dumpbin.exe" | Sort-Object FullName -Descending | Select-Object -First 1
if (-not $dumpbin) { throw "dumpbin unavailable" }
$deps = & $dumpbin.FullName /DEPENDENTS $binary 2>&1
if ($LASTEXITCODE -ne 0) { throw "Dependency inspection failed" }
$deps | Set-Content "$dest/DEPENDENCIES.txt"
$deps | Write-Host
$toolDeps = & $dumpbin.FullName /DEPENDENTS "$dest/retrogiva-tool.exe" 2>&1
if ($LASTEXITCODE -ne 0) { throw "Tool dependency inspection failed" }
$toolDeps | Add-Content "$dest/DEPENDENCIES.txt"
# An unavailable Defender is recorded, not treated as a clean scan.
# Linux ClamAV is mandatory for final artifact publication.
$status = $null
$defender = "unavailable"
$code = $null
if (Get-Command Get-MpComputerStatus -ErrorAction SilentlyContinue) {
    try { $status = Get-MpComputerStatus } catch { Write-Warning "Cannot query Defender status: $_" }
}
if ($status -and $status.AntivirusEnabled -and $status.RealTimeProtectionEnabled) {
    $scanner = Get-ChildItem "$env:ProgramData/Microsoft/Windows Defender/Platform/*/MpCmdRun.exe" -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if (-not $scanner) { $scanner = Get-Item "$env:ProgramFiles/Windows Defender/MpCmdRun.exe" -ErrorAction SilentlyContinue }
    if (-not $scanner) { throw "Active Defender scanner unavailable" }
    & $scanner.FullName -SignatureUpdate
    if ($LASTEXITCODE -ne 0) { throw "Defender signature update failed: $LASTEXITCODE" }
    $status = Get-MpComputerStatus
    $scan = & $scanner.FullName -Scan -ScanType 3 -File $dest -DisableRemediation 2>&1
    $code = $LASTEXITCODE
    $scan | Write-Host
    if ($code -ne 0) { throw "Defender scan unsuccessful or threat detected: $code" }
    $scan | Set-Content "$dest/DEFENDER-SCAN.txt"
    $defender = "clean"
} else {
    "Defender unavailable; no Defender scan performed. Mandatory ClamAV gate pending." | Set-Content "$dest/DEFENDER-SCAN.txt"
}
if (-not (Test-Path $binary) -or (Get-FileHash $binary -Algorithm SHA256).Hash.ToLowerInvariant() -ne $hash) { throw "Executable changed during preparation" }
@{
    repository=$env:GITHUB_REPOSITORY; commit=$commit; run_id=$env:GITHUB_RUN_ID;
    run_attempt=$env:GITHUB_RUN_ATTEMPT; runner_image=$env:ImageVersion;
    sdl_commit=$sdlCommit; executable_sha256=$hash;
    tool_sha256=(Get-FileHash "$dest/retrogiva-tool.exe" -Algorithm SHA256).Hash.ToLowerInvariant();
    scene_sha256=(Get-FileHash "$dest/steampunk-diagnostic.glb" -Algorithm SHA256).Hash.ToLowerInvariant();
    walk_scene_sha256=(Get-FileHash "$dest/walk-diagnostic.glb" -Algorithm SHA256).Hash.ToLowerInvariant();
    avatar_sha256=(Get-FileHash "$dest/avatar.glb" -Algorithm SHA256).Hash.ToLowerInvariant();
    blender_avatar_sha256=(Get-FileHash "$dest/blender-avatar.glb" -Algorithm SHA256).Hash.ToLowerInvariant();
    vertical_slice_sha256=(Get-FileHash "$dest/vertical-slice.glb" -Algorithm SHA256).Hash.ToLowerInvariant();
    game_audio_scene_sha256=(Get-FileHash "$dest/game-audio-diagnostic.glb" -Algorithm SHA256).Hash.ToLowerInvariant();
    audio_scene_sha256=(Get-FileHash "$dest/audio-diagnostic.glb" -Algorithm SHA256).Hash.ToLowerInvariant();
    effects_scene_sha256=(Get-FileHash "$dest/effects-diagnostic.glb" -Algorithm SHA256).Hash.ToLowerInvariant();
    refined_scene_sha256=(Get-FileHash "$dest/refined-diagnostic.glb" -Algorithm SHA256).Hash.ToLowerInvariant();
    refined_rig_sha256=(Get-FileHash "$dest/automaton-refined.glb" -Algorithm SHA256).Hash.ToLowerInvariant();
    crossroom_scene_sha256=(Get-FileHash "$dest/crossroom-diagnostic.glb" -Algorithm SHA256).Hash.ToLowerInvariant();
    integrated_scene_sha256=(Get-FileHash "$dest/integrated-diagnostic.glb" -Algorithm SHA256).Hash.ToLowerInvariant();
    behaviour_scene_sha256=(Get-FileHash "$dest/behaviour-diagnostic.glb" -Algorithm SHA256).Hash.ToLowerInvariant();
    route_scene_sha256=(Get-FileHash "$dest/route-diagnostic.glb" -Algorithm SHA256).Hash.ToLowerInvariant();
    navigation_scene_sha256=(Get-FileHash "$dest/navigation-diagnostic.glb" -Algorithm SHA256).Hash.ToLowerInvariant();
    automaton_sha256=(Get-FileHash "$dest/automaton.glb" -Algorithm SHA256).Hash.ToLowerInvariant();
    enemy_scene_sha256=(Get-FileHash "$dest/enemy-diagnostic.glb" -Algorithm SHA256).Hash.ToLowerInvariant();
    combat_scene_sha256=(Get-FileHash "$dest/combat-diagnostic.glb" -Algorithm SHA256).Hash.ToLowerInvariant();
    combined_scene_sha256=(Get-FileHash "$dest/combined-diagnostic.glb" -Algorithm SHA256).Hash.ToLowerInvariant();
    interaction_scene_sha256=(Get-FileHash "$dest/interaction-diagnostic.glb" -Algorithm SHA256).Hash.ToLowerInvariant();
    signature_status=$sig.Status.ToString();
    defender_status=$defender; defender_engine=$status.AMEngineVersion; defender_signatures=$status.AntivirusSignatureVersion;
    defender_scan_exit_code=$code; prepared_utc=(Get-Date).ToUniversalTime().ToString("o")
} | ConvertTo-Json | Set-Content "$dest/BUILD-PROVENANCE.json"
& $binary --version
if ($LASTEXITCODE -ne 0) { throw "Packaged executable failed" }
@(Get-ChildItem $dest -File -Recurse | Sort-Object FullName | ForEach-Object {
    $relative = [IO.Path]::GetRelativePath($dest,$_.FullName).Replace('\','/')
    "$((Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant())  $relative"
}) | Set-Content "$dest/SHA256SUMS.txt" -Encoding ascii
