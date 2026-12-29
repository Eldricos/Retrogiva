# SPDX-License-Identifier: GPL-3.0-or-later
param([string]$Output = ("benchmark-" + (Get-Date -Format "yyyyMMdd-HHmmss")),
      [ValidateRange(1,5)][int]$Repeats=1,
      [ValidateRange(0,60)][int]$Warmup=10,
      [ValidateRange(1,120)][int]$Seconds=30,
      [switch]$SpawnOnly,
      [ValidateSet("fresh","reuse","ab")][string]$QueueMode="reuse",
      [ValidateSet("fast","map","ab")][string]$PipelineMode="fast",
      [ValidateSet("off","on","ab")][string]$SamplerMode="off",
      [ValidateSet("off","on","ab")][string]$UniformMode="off",
      [ValidateSet("off","on","ab")][string]$ScheduleMode="off")
$ErrorActionPreference="Stop"
if(@($QueueMode,$PipelineMode,$SamplerMode,$UniformMode,$ScheduleMode | Where-Object {$_ -eq "ab"}).Count -gt 1){throw "Compare one optimisation at a time"}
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
    $passNames=@("Other","OpaqueBase","CutoutBase","TranslucentBase","AdditiveBase","Lightmap","LocalLight","Environment","Emissive","FogOverlay")
    $passFields=@(foreach($p in $passNames){"totalPassDraws$p"};foreach($p in $passNames){"totalPassInitialBinds$p"};foreach($from in $passNames){foreach($to in $passNames){"totalPassSwitch${from}To${to}"}})
    foreach($run in 1..$Repeats){
        foreach($workload in $workloads){
            $matrix=@(@("640x480","off"),@("640x480","on"),@("800x600","off"),@("800x600","on"))
            if($run%2 -eq 0){[array]::Reverse($matrix)}
            foreach($case in $matrix){
                $queueModes=@($QueueMode)
                if($QueueMode -eq "ab"){
                    $queueModes=@("fresh","reuse");if($run%2 -eq 0){[array]::Reverse($queueModes)}
                }
                $pipelineModes=@($PipelineMode)
                if($PipelineMode -eq "ab"){
                    $pipelineModes=@("map","fast");if($run%2 -eq 0){[array]::Reverse($pipelineModes)}
                }
                $samplerModes=@($SamplerMode)
                if($SamplerMode -eq "ab"){
                    $samplerModes=@("off","on");if($run%2 -eq 0){[array]::Reverse($samplerModes)}
                }
                $uniformModes=@($UniformMode)
                if($UniformMode -eq "ab"){
                    $uniformModes=@("off","on");if($run%2 -eq 0){[array]::Reverse($uniformModes)}
                }
                $scheduleModes=@($ScheduleMode)
                if($ScheduleMode -eq "ab"){
                    $scheduleModes=@("off","on");if($run%2 -eq 0){[array]::Reverse($scheduleModes)}
                }
                foreach($queue in $queueModes){
                    foreach($pipeline in $pipelineModes){
                        foreach($sampler in $samplerModes){
                            foreach($uniform in $uniformModes){
                                foreach($schedule in $scheduleModes){
                                    $name="$workload-$($case[0])-$($case[1])-queue-$queue-pipeline-$pipeline-sampler-$sampler-uniform-$uniform-schedule-$schedule-r$run"
                                    $csv=Join-Path $root.FullName "$name.csv"
                                    # Windows PowerShell 5.1 wraps native stderr as ErrorRecord.
                                    # SDL uses stderr for ordinary diagnostics. Keep strict handling
                                    # elsewhere and check the native exit code explicitly.
                                    $previousPreference=$ErrorActionPreference
                                    try {
                                        $ErrorActionPreference="Continue"
                                        & $exe --benchmark vertical-slice.glb blender-avatar.glb $case[0] $case[1] $Warmup $Seconds $csv $workload "queue-$queue" "pipeline-$pipeline" "sampler-$sampler" "uniform-$uniform" "schedule-$schedule" 2>&1 | ForEach-Object { $_.ToString() } | Tee-Object -FilePath (Join-Path $root.FullName "$name.log")
                                        $exitCode=$LASTEXITCODE
                                    } finally {
                                        $ErrorActionPreference=$previousPreference
                                    }
                                    if($exitCode -ne 0){throw "Benchmark failed: $name (exit $exitCode)"}
                                    if(!(Test-Path -LiteralPath $csv) -or !(Test-Path -LiteralPath (Join-Path $root.FullName "$name.json")) -or !(Test-Path -LiteralPath (Join-Path $root.FullName "$name.log"))){throw "Benchmark output missing: $name"}
                                    $m=Get-Content (Join-Path $root.FullName "$name.json") -Raw | ConvertFrom-Json
                                    if($m.schema -ne 14 -or $null -eq $m.queueReuse -or $m.queueReuse -ne ($queue -eq "reuse") -or $null -eq $m.pipelineFastPath -or $m.pipelineFastPath -ne ($pipeline -eq "fast") -or $null -eq $m.samplerReuse -or $m.samplerReuse -ne ($sampler -eq "on") -or $null -eq $m.uniformReuse -or $m.uniformReuse -ne ($uniform -eq "on") -or $null -eq $m.passScheduling -or $m.passScheduling -ne ($schedule -eq "on")){throw "Benchmark schema or mode mismatch: $name"}
                                    foreach($field in @("meanBeginFrameMs","meanDrawPrepareMs","meanDrawFlushMs","meanDrawPipelineMs","meanDrawBindingMs","meanUniformPackMs","meanUniformPushMs","meanDrawEncodeMs")){if($null -eq $m.$field){throw "Benchmark submission timing missing: $name ($field)"}}
                                    foreach($field in @("totalPipelineLookups","totalPipelineFastHits","totalPipelineMapHits","totalPipelineCreates","totalPipelineBinds")){if($null -eq $m.$field){throw "Benchmark pipeline count missing: $name ($field)"}}
                                    foreach($field in @("totalVertexBinds","totalVertexRepeatSamePipeline","totalVertexRepeatAcrossPipeline","totalIndexBinds","totalIndexRepeatSamePipeline","totalIndexRepeatAcrossPipeline","totalPaletteBinds","totalPaletteRepeatSamePipeline","totalPaletteRepeatAcrossPipeline","totalSamplerBinds","totalSamplerRepeatSamePipeline","totalSamplerRepeatAcrossPipeline")){if($null -eq $m.$field){throw "Benchmark resource binding count missing: $name ($field)"}}
                                    foreach($field in @("totalSamplerSkipSamePipeline","totalSamplerSkipAcrossPipeline")){if($null -eq $m.$field){throw "Benchmark sampler skip count missing: $name ($field)"}}
                                    if($sampler -eq "off" -and ($m.totalSamplerSkipSamePipeline -ne 0 -or $m.totalSamplerSkipAcrossPipeline -ne 0)){throw "Reference sampler path skipped a bind: $name"}
                                    $row=[pscustomobject]@{case=$name;workload=$m.workload;width=$m.width;height=$m.height;visibility=$m.visibility;repeat=$run;frames=$m.frames;wallFps=$m.wallFps;processingFps=$m.processingFps;p99Ms=$m.p99Ms;low1Fps=$m.low1Fps;schema=$m.schema;meanVisibilityMs=$m.meanVisibilityMs;meanMaskMs=$m.meanMaskMs;meanSceneDrawMs=$m.meanSceneDrawMs;meanExtraDrawMs=$m.meanExtraDrawMs;meanSubmitMs=$m.meanSubmitMs;meanLightingMs=$m.meanLightingMs;meanMaterialMs=$m.meanMaterialMs;meanOrderingMs=$m.meanOrderingMs;queueReuse=$m.queueReuse;meanBeginFrameMs=$m.meanBeginFrameMs;meanDrawPrepareMs=$m.meanDrawPrepareMs;meanDrawFlushMs=$m.meanDrawFlushMs;meanDrawPipelineMs=$m.meanDrawPipelineMs;meanDrawBindingMs=$m.meanDrawBindingMs;meanUniformPackMs=$m.meanUniformPackMs;meanUniformPushMs=$m.meanUniformPushMs;meanDrawEncodeMs=$m.meanDrawEncodeMs;pipelineFastPath=$m.pipelineFastPath;totalPipelineLookups=$m.totalPipelineLookups;totalPipelineFastHits=$m.totalPipelineFastHits;totalPipelineMapHits=$m.totalPipelineMapHits;totalPipelineCreates=$m.totalPipelineCreates;totalPipelineBinds=$m.totalPipelineBinds;totalVertexBinds=$m.totalVertexBinds;totalVertexRepeatSamePipeline=$m.totalVertexRepeatSamePipeline;totalVertexRepeatAcrossPipeline=$m.totalVertexRepeatAcrossPipeline;totalIndexBinds=$m.totalIndexBinds;totalIndexRepeatSamePipeline=$m.totalIndexRepeatSamePipeline;totalIndexRepeatAcrossPipeline=$m.totalIndexRepeatAcrossPipeline;totalPaletteBinds=$m.totalPaletteBinds;totalPaletteRepeatSamePipeline=$m.totalPaletteRepeatSamePipeline;totalPaletteRepeatAcrossPipeline=$m.totalPaletteRepeatAcrossPipeline;totalSamplerBinds=$m.totalSamplerBinds;totalSamplerRepeatSamePipeline=$m.totalSamplerRepeatSamePipeline;totalSamplerRepeatAcrossPipeline=$m.totalSamplerRepeatAcrossPipeline;samplerReuse=$m.samplerReuse;totalSamplerSkipSamePipeline=$m.totalSamplerSkipSamePipeline;totalSamplerSkipAcrossPipeline=$m.totalSamplerSkipAcrossPipeline;uniformReuse=$m.uniformReuse;passScheduling=$m.passScheduling}
                                    foreach($field in @("totalScheduleEligibleGroups","totalScheduleGroupedGroups","totalScheduleBatches","totalScheduleGroupedDraws")){
                                        if($null -eq $m.$field -or ($schedule -eq "off" -and $m.$field -ne 0)){throw "Benchmark scheduling counter mismatch: $name ($field)"}
                                        $row | Add-Member -NotePropertyName $field -NotePropertyValue $m.$field
                                    }
                                    foreach($field in $passFields){
                                        if($null -eq $m.$field){throw "Benchmark material pass count missing: $name ($field)"}
                                        $row | Add-Member -NotePropertyName $field -NotePropertyValue $m.$field
                                    }
                                    $results+=$row
                                    $results | Export-Csv -NoTypeInformation (Join-Path $root.FullName "summary.csv")
                                }
                            }
                        }
                    }
                }
            }
        }
    }
} finally {Pop-Location}
