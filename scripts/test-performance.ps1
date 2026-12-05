#requires -Version 7.0
param([string]$Baseline='F:/build/ascii/baseline-v005/FluxBar.exe',[string]$Candidate='F:/build/ascii/Release/FluxBar.exe',[string[]]$Modes=@('ultra','balanced','performance'))
$ErrorActionPreference='Stop'
if(Get-Process FluxBar -ErrorAction SilentlyContinue){throw 'Close FluxBar before the controlled performance comparison.'}
$output=Join-Path (Split-Path -Parent $PSScriptRoot) ('build/ascii/performance/'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $output -Force|Out-Null
$results=@()
foreach($mode in $Modes) {
    $exe=if($mode -eq 'baseline'){$Baseline}else{$Candidate}
    $profile=Join-Path $output ($mode+'.json')
    $quality=if($mode -eq 'ultra'){0}elseif($mode -eq 'performance'){2}else{1}
    @{schema=1;appBar=$false;replaceOnLaunch=$false;widgets=@{codex=@{enabled=$false}};visual=@{quality=$quality;powerSaving=($mode -eq 'performance');batterySaving=$false}}|ConvertTo-Json -Depth 5|Set-Content -LiteralPath $profile -Encoding utf8
    $info=[Diagnostics.ProcessStartInfo]::new((Resolve-Path -LiteralPath $exe).Path);$info.UseShellExecute=$false;$info.RedirectStandardError=$true;$info.RedirectStandardOutput=$true
    $info.ArgumentList.Add('--independent');$info.ArgumentList.Add('--config');$info.ArgumentList.Add($profile)
    $process=[Diagnostics.Process]::Start($info);$err=$process.StandardError.ReadToEndAsync();$out=$process.StandardOutput.ReadToEndAsync()
    try {
        Start-Sleep -Seconds 4
        if($process.HasExited){throw "Performance launch failed: $mode ($($process.ExitCode))"}
        $process.Refresh();$begin=$process.TotalProcessorTime.TotalSeconds;$clock=[Diagnostics.Stopwatch]::StartNew()
        $gpuSamples=@()
        foreach($sample in 1..4){
            Start-Sleep -Seconds 5
            try{$engines=@(Get-CimInstance Win32_PerfFormattedData_GPUPerformanceCounters_GPUEngine -ErrorAction Stop | Where-Object Name -Like "pid_$($process.Id)_*");if($engines.Count){$gpuSamples+=($engines|Measure-Object UtilizationPercentage -Maximum).Maximum}}catch{}
        }
        $process.Refresh();$elapsed=$clock.Elapsed.TotalSeconds;$cpu=$process.TotalProcessorTime.TotalSeconds-$begin
        $gpuAverage=if($gpuSamples.Count){($gpuSamples|Measure-Object -Average).Average}else{$null}
        $results+=[pscustomobject]@{mode=$mode;seconds=$elapsed;cpuCorePercent=100*$cpu/$elapsed;cpuMachinePercent=100*$cpu/$elapsed/[Environment]::ProcessorCount;workingSetMB=$process.WorkingSet64/1MB;privateMB=$process.PrivateMemorySize64/1MB;logicalProcessors=[Environment]::ProcessorCount;gpuSamples=$gpuSamples.Count;gpuBusiestEngineAveragePercent=$gpuAverage}
        Write-Output "PERFORMANCE_SAMPLED $mode"
    } finally {
        if(-not $process.HasExited){$process.Kill();$process.WaitForExit(5000)|Out-Null}
        ($err.Result+$out.Result)|Set-Content -LiteralPath (Join-Path $output ($mode+'.log')) -Encoding utf8
    }
}
$results|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $output 'results.json') -Encoding utf8
$results|Format-Table mode,cpuMachinePercent,workingSetMB,privateMB
Write-Output "Performance reports: $output"
