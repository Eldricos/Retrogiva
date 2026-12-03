# SPDX-License-Identifier: GPL-3.0-or-later
param([string]$Output = ("benchmark-" + (Get-Date -Format "yyyyMMdd-HHmmss")),
      [ValidateRange(1,5)][int]$Repeats=1,
      [ValidateRange(0,60)][int]$Warmup=10,
      [ValidateRange(1,120)][int]$Seconds=30,
      [switch]$SpawnOnly)
$ErrorActionPreference="Stop"
if(Test-Path -LiteralPath $Output){throw "Output directory exists"}
$root=New-Item -ItemType Directory -Path $Output
$exe=Join-Path $PSScriptRoot "retrogiva.exe"
if(!(Test-Path -LiteralPath $exe)){throw "Run from packaged build"}
Push-Location $PSScriptRoot
try {
    $revision=if(Test-Path COMMIT.txt){(Get-Content COMMIT.txt -Raw).Trim()}else{"unknown"}
    $machine=[ordered]@{revision=$revision; executableSha256=(Get-FileHash $exe -Algorithm SHA256).Hash;
        cpu=@(Get-CimInstance Win32_Processor | Select-Object Name,NumberOfCores,NumberOfLogicalProcessors);
        gpu=@(Get-CimInstance Win32_VideoController | Select-Object Name,DriverVersion);
        os=(Get-CimInstance Win32_OperatingSystem | Select-Object Caption,Version);
        ramBytes=(Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory;
        assets=@(Get-FileHash vertical-slice.glb,blender-avatar.glb,automaton-refined.glb -Algorithm SHA256 | Select-Object Path,Hash)}
    $machine | ConvertTo-Json -Depth 6 | Set-Content -Encoding UTF8 (Join-Path $root.FullName "machine.json")
    $workloads=@("spawn");if(!$SpawnOnly){$workloads+= "sweep"}
    $results=@()
    foreach($run in 1..$Repeats){
        foreach($workload in $workloads){
            $matrix=@(@("640x480","off"),@("640x480","on"),@("800x600","off"),@("800x600","on"))
            if($run%2 -eq 0){[array]::Reverse($matrix)}
            foreach($case in $matrix){
                $name="$workload-$($case[0])-$($case[1])-r$run"
                $csv=Join-Path $root.FullName "$name.csv"
                & $exe --benchmark vertical-slice.glb blender-avatar.glb $case[0] $case[1] $Warmup $Seconds $csv $workload 2>&1 | Tee-Object -FilePath (Join-Path $root.FullName "$name.log")
                if($LASTEXITCODE -ne 0){throw "Benchmark failed: $name"}
                $m=Get-Content (Join-Path $root.FullName "$name.json") -Raw | ConvertFrom-Json
                $results+= [pscustomobject]@{case=$name;workload=$m.workload;width=$m.width;height=$m.height;visibility=$m.visibility;repeat=$run;frames=$m.frames;wallFps=$m.wallFps;processingFps=$m.processingFps;p99Ms=$m.p99Ms;low1Fps=$m.low1Fps}
                $results | Export-Csv -NoTypeInformation (Join-Path $root.FullName "summary.csv")
            }
        }
    }
} finally {Pop-Location}
