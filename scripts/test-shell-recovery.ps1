#requires -Version 7.0
param([string]$Exe = (Join-Path (Split-Path -Parent $PSScriptRoot) 'build\ascii\Release\FluxBar.exe'), [switch]$RestartExplorer,[string[]]$Cases=@('normal','crash'),[switch]$StartupReplacement)
$ErrorActionPreference='Stop'
$Exe=(Resolve-Path -LiteralPath $Exe).Path
$projectRoot=Split-Path -Parent $PSScriptRoot
$output=Join-Path $projectRoot ('build\ascii\shell-checks\'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $output -Force | Out-Null
if(Get-Process FluxBar -ErrorAction SilentlyContinue) {throw 'Close FluxBar before running real shell recovery checks.'}
function Start-FluxProcess([string[]]$Arguments) {
    $info=[Diagnostics.ProcessStartInfo]::new($Exe)
    $info.UseShellExecute=$false; $info.RedirectStandardError=$true; $info.RedirectStandardOutput=$true
    $info.Environment['QT_FORCE_STDERR_LOGGING']='1'
    foreach($arg in $Arguments) {$info.ArgumentList.Add($arg)}
    $process=[Diagnostics.Process]::Start($info)
    $process | Add-Member -NotePropertyName ErrorTask -NotePropertyValue $process.StandardError.ReadToEndAsync()
    $process | Add-Member -NotePropertyName OutputTask -NotePropertyValue $process.StandardOutput.ReadToEndAsync()
    return $process
}
function Desktop-State {
    $file=Join-Path $output ('desktop-'+[guid]::NewGuid().ToString('N')+'.json')
    $process=Start-FluxProcess @('--desktop-state',$file)
    if(-not $process.WaitForExit(10000)) {$process.Kill();throw 'Desktop snapshot timed out.'}
    if($process.ExitCode -ne 0) {throw 'Desktop snapshot failed.'}
    return Get-Content -LiteralPath $file -Raw | ConvertFrom-Json
}
function Visible-Primary($snapshot) {return @($snapshot.taskbars | Where-Object { $_.class -eq 'Shell_TrayWnd' -and $_.visible }).Count -gt 0}
$baseline=Desktop-State
if(-not (Visible-Primary $baseline)) {throw 'The standard Windows taskbar must be visible before this test.'}
$modes=$Cases; if($RestartExplorer) {$modes+= 'explorer'}
$results=@()
foreach($mode in $modes) {
    $report=Join-Path $output ($mode+'.json'); $profile=Join-Path $output ($mode+'-settings.json')
    $process=$null; $maximizedFixture=$null; $armed=$false; $stoppedExplorer=$false
    try {
        if($mode -eq 'crash') {@{schema=1;islandEnabled=$true;islandReserve=$true}|ConvertTo-Json|Set-Content -LiteralPath $profile -Encoding utf8}
        if($mode -eq 'state') {@{schema=1;height=44;bottomMargin=0}|ConvertTo-Json|Set-Content -LiteralPath $profile -Encoding utf8}
        $arguments=@('--config',$profile,'--shell-probe',$mode,'--probe-report',$report)
        if($StartupReplacement){$arguments+='--replace-taskbar'}
        $process=Start-FluxProcess $arguments
        $clock=[Diagnostics.Stopwatch]::StartNew(); $state=$null
        while($clock.Elapsed.TotalSeconds -lt 20) {
            if(Test-Path -LiteralPath $report) {$state=Get-Content -LiteralPath $report -Raw | ConvertFrom-Json; if($state.phase -eq 'active') {break}}
            if($process.HasExited) {throw "Probe exited before activation ($($process.ExitCode))."}
            Start-Sleep -Milliseconds 100
        }
        if(-not $state -or -not $state.replacementActive -or $state.pid -ne $process.Id) {throw "Probe did not arm: $mode"}
        $armed=$true
        if($mode -eq 'state' -and -not $state.modifiersReleased){throw 'Show Desktop left a modifier pressed.'}
        if($mode -eq 'state' -and -not $state.stateChangeExercised){throw 'Shell mode change was not exercised.'}
        $journal=Join-Path $env:LOCALAPPDATA 'FluxBar/FluxBar/active-recovery.json'
        if(Test-Path -LiteralPath $journal){Copy-Item -LiteralPath $journal -Destination (Join-Path $output ($mode+'-captured.json'))}
        $workBottom=$state.workY+$state.workHeight
        if([Math]::Abs($state.panelTop-$workBottom) -gt 1 -or [Math]::Abs($state.panelBottom-($state.monitorY+$state.monitorHeight)) -gt 1) {throw 'Panel/work-area edge mismatch or extra reserved strip.'}
        if($mode -eq 'crash') {
            if(-not $state.islandReservationActive) {throw 'Top island reservation was not activated.'}
            $maxReport=Join-Path $output 'maximized.json'
            $fixtureInfo=[Diagnostics.ProcessStartInfo]::new((Join-Path (Split-Path $Exe) 'FluxBarWindowFixture.exe'));$fixtureInfo.UseShellExecute=$false;$fixtureInfo.ArgumentList.Add('--maximize');$fixtureInfo.ArgumentList.Add($maxReport)
            $maximizedFixture=[Diagnostics.Process]::Start($fixtureInfo)
            $maxClock=[Diagnostics.Stopwatch]::StartNew()
            while(-not (Test-Path -LiteralPath $maxReport) -and $maxClock.Elapsed.TotalSeconds -lt 5) {Start-Sleep -Milliseconds 100}
            if(-not (Test-Path -LiteralPath $maxReport)) {throw 'Maximized fixture timed out.'}
            $maxBounds=Get-Content -LiteralPath $maxReport -Raw|ConvertFrom-Json
            if([Math]::Abs($maxBounds.bottom-$state.panelTop) -gt 1) {throw 'Maximized window did not end at the FluxBar top edge.'}
            $maximizedFixture.Kill();$maximizedFixture.WaitForExit(3000)|Out-Null
        }
        if(@($state.taskbars | Where-Object { $_.class -eq 'Shell_TrayWnd' -and -not $_.visible }).Count -eq 0) {throw 'Taskbar was not hidden during the probe.'}
        if($mode -eq 'crash') {$process.Kill()}
        if($mode -eq 'explorer') {
            $beforeRestart=Desktop-State
            if($beforeRestart.explorerFolders -gt 0 -or $beforeRestart.explorerDialogs -gt 0) {throw 'Explorer has open folder or operation windows. Restart was not attempted.'}
            $explorerProcessId=[int](@($beforeRestart.taskbars | Where-Object class -eq 'Shell_TrayWnd')[0].pid)
            $shell=Get-Process -Id $explorerProcessId
            if($shell.Path -ine (Join-Path $env:WINDIR 'explorer.exe') -or $shell.SessionId -ne (Get-Process -Id $PID).SessionId) {throw 'Explorer identity/session did not match.'}
            Stop-Process -Id $explorerProcessId -Force; $stoppedExplorer=$true
            Start-Sleep -Milliseconds 1200
            if(-not (Get-Process explorer -ErrorAction SilentlyContinue | Where-Object SessionId -eq $shell.SessionId)) {Start-Process -FilePath (Join-Path $env:WINDIR 'explorer.exe') | Out-Null}
        }
        if(-not $process.WaitForExit(20000)) {throw "Probe did not finish: $mode"}
        if($mode -ne 'crash' -and $process.ExitCode -ne 0) {throw "Probe failed: $mode ($($process.ExitCode))."}
        $clock.Restart(); $after=$null
        do {
            $after=Desktop-State
            if((Visible-Primary $after) -and $after.workHeight -eq $baseline.workHeight -and $after.workWidth -eq $baseline.workWidth) {break}
            Start-Sleep -Milliseconds 200
        } while($clock.Elapsed.TotalSeconds -lt 15)
        # A first successful shell reply is insufficient: dead AppBar cleanup
        # can finish afterwards. Require the state to remain restored.
        Start-Sleep -Milliseconds 500
        $after=Desktop-State
        if(-not (Visible-Primary $after)) {throw 'Taskbar did not become visible.'}
        if($after.workHeight -ne $baseline.workHeight -or $after.workWidth -ne $baseline.workWidth) {throw 'AppBar workspace did not return to baseline.'}
        $originalTaskbarState=@($baseline.taskbars|Where-Object class -eq 'Shell_TrayWnd')[0].taskbarState
        $restoredTaskbarState=@($after.taskbars|Where-Object class -eq 'Shell_TrayWnd')[0].taskbarState
        if($originalTaskbarState -ne $restoredTaskbarState) {throw 'Taskbar autohide state did not return to baseline.'}
        if($mode -eq 'explorer') {
            $state=Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
            if($state.phase -ne 'restored' -or -not $state.appBarActive) {throw 'Explorer recovery/re-registration was not confirmed.'}
        }
        $results += [pscustomobject]@{mode=$mode;passed=$true;taskbarRestored=$true;workspaceRestored=$true;autohideRestored=$true;panelAtMonitorBottom=$true;workAreaAtPanelTop=$true}
        Write-Output "REAL_SHELL_PASS $mode"
    } finally {
        if($maximizedFixture -and -not $maximizedFixture.HasExited) {$maximizedFixture.Kill();$maximizedFixture.WaitForExit(3000)|Out-Null}
        if($process -and -not $process.HasExited) {$process.Kill();$process.WaitForExit(5000)|Out-Null}
        if($stoppedExplorer -and -not (Get-Process explorer -ErrorAction SilentlyContinue | Where-Object SessionId -eq (Get-Process -Id $PID).SessionId)) {Start-Process -FilePath (Join-Path $env:WINDIR 'explorer.exe') | Out-Null}
        if($armed) {
            $restore=Start-FluxProcess @('--restore-taskbar')
            $restore.WaitForExit(8000)|Out-Null
        }
        if($process -and $process.HasExited) {$process.ErrorTask.Result | Set-Content -LiteralPath (Join-Path $output ($mode+'-stderr.log')) -Encoding utf8}
    }
}
$results | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $output 'results.json') -Encoding utf8
Write-Output "Shell recovery reports: $output"
