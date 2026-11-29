# SPDX-License-Identifier: GPL-3.0-or-later
# Windows CI packaging. Fail closed on missing scanner, detection, or scan error.
param([string]$Build = "build", [string]$Output = "package")
$ErrorActionPreference = "Stop"
$exe = (Resolve-Path "$Build/Release/retrogiva.exe").Path
$root = (Resolve-Path ".").Path
if (Test-Path $Output) { throw "Package directory already exists; use a fresh build directory" }
New-Item -ItemType Directory -Path $Output | Out-Null
$dest = (Resolve-Path $Output).Path
Copy-Item $exe "$dest/retrogiva.exe"
Copy-Item LICENSE "$dest/LICENSE"
Copy-Item docs/HARDWARE_VALIDATION.md "$dest/README.md"
foreach ($dep in @("stb","minimp3","dr_flac")) {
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
# Defender must be active and report a successful custom scan. Do not
# disable protection, add exclusions, suppress detections, or force-enable
# services on a runner where the provider has disabled them.
$status = Get-MpComputerStatus
if (-not $status.AntivirusEnabled -or -not $status.RealTimeProtectionEnabled) { throw "Defender protection unavailable on this runner" }
$scanner = Get-ChildItem "$env:ProgramData/Microsoft/Windows Defender/Platform/*/MpCmdRun.exe" -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1
if (-not $scanner) { $scanner = Get-Item "$env:ProgramFiles/Windows Defender/MpCmdRun.exe" -ErrorAction SilentlyContinue }
if (-not $scanner) { throw "Defender scanner unavailable" }
& $scanner.FullName -SignatureUpdate
if ($LASTEXITCODE -ne 0) { throw "Defender signature update failed: $LASTEXITCODE" }
$status = Get-MpComputerStatus
$scan = & $scanner.FullName -Scan -ScanType 3 -File $dest -DisableRemediation 2>&1
$code = $LASTEXITCODE
$scan | Write-Host
if ($code -ne 0) { throw "Defender scan unsuccessful or threat detected: $code" }
if (-not (Test-Path $binary) -or (Get-FileHash $binary -Algorithm SHA256).Hash.ToLowerInvariant() -ne $hash) { throw "Executable changed during scan" }
# Scan output and version are evidence of this scan, not a guarantee.
$scan | Set-Content "$dest/DEFENDER-SCAN.txt"
@{
    repository=$env:GITHUB_REPOSITORY; commit=$commit; run_id=$env:GITHUB_RUN_ID;
    run_attempt=$env:GITHUB_RUN_ATTEMPT; runner_image=$env:ImageVersion;
    sdl_commit=$sdlCommit; executable_sha256=$hash;
    signature_status=$sig.Status.ToString();
    defender_engine=$status.AMEngineVersion; defender_signatures=$status.AntivirusSignatureVersion;
    scan_exit_code=$code; scan_utc=(Get-Date).ToUniversalTime().ToString("o")
} | ConvertTo-Json | Set-Content "$dest/BUILD-PROVENANCE.json"
& $binary --version
if ($LASTEXITCODE -ne 0) { throw "Packaged executable failed" }
Get-ChildItem $dest -File -Recurse | Sort-Object FullName | ForEach-Object {
    $relative = [IO.Path]::GetRelativePath($dest,$_.FullName).Replace('\','/')
    "$((Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant())  $relative"
} | Set-Content "$dest/SHA256SUMS.txt" -Encoding ascii
