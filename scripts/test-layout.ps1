#requires -Version 7.0
param([string]$Exe=(Join-Path (Split-Path -Parent $PSScriptRoot) 'build/ascii/Release/FluxBar.exe'))
$ErrorActionPreference='Stop'
$Exe=(Resolve-Path -LiteralPath $Exe).Path
$output=Join-Path (Split-Path -Parent $PSScriptRoot) ('build/ascii/layout-checks/'+[guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $output -Force|Out-Null
function Run-Probe([string[]]$Arguments,[string]$Log,[double]$Scale=0) {
    $info=[Diagnostics.ProcessStartInfo]::new($Exe);$info.UseShellExecute=$false;$info.RedirectStandardError=$true;$info.RedirectStandardOutput=$true
    $info.Environment['QT_FORCE_STDERR_LOGGING']='1'
    $info.Environment.Remove('QT_SCALE_FACTOR')|Out-Null
    if($Scale -gt 0) {$info.Environment['QT_SCALE_FACTOR']=$Scale.ToString([Globalization.CultureInfo]::InvariantCulture)}
    foreach($arg in $Arguments) {$info.ArgumentList.Add($arg)}
    $process=[Diagnostics.Process]::Start($info);$err=$process.StandardError.ReadToEndAsync();$out=$process.StandardOutput.ReadToEndAsync()
    if(-not $process.WaitForExit(20000)) {$process.Kill();throw 'Layout probe timed out.'}
    ($err.Result+$out.Result)|Set-Content -LiteralPath $Log -Encoding utf8
    if($process.ExitCode -ne 0) {throw "Layout probe failed: $Log ($($process.ExitCode))"}
}
$desktop=Join-Path $output 'desktop.json'
Run-Probe @('--desktop-state',$desktop) (Join-Path $output 'desktop.log')
$nativeDpr=(Get-Content -LiteralPath $desktop -Raw|ConvertFrom-Json).dpr
$cases=@(@{kind='cpu';dpi=100},@{kind='cpu';dpi=125},@{kind='cpu';dpi=150},@{kind='cpu';dpi=200})
foreach($kind in @('ram','gpu','network','battery','music','clock','codex','happ')) {$cases+=@{kind=$kind;dpi=200}}
$cases+=@{kind='clock';dpi=150;language='en';theme='minimal'}
$cases+=@{kind='gpu';dpi=450;theme='fluent';overflow=$true}
$cases+=@{kind='clock';dpi=300;expand=$true}
$cases+=@{kind='cpu';dpi=200;islandOff=$true}
foreach($mode in @(0,2)){foreach($dpi in @(100,125,150,200)){$cases+=@{kind='cpu';dpi=$dpi;mode=$mode}}}
$results=@()
foreach($case in $cases) {
    $panelMode=if($case.ContainsKey('mode')){$case.mode}else{1}
    $name="$($case.kind)-$($case.dpi)-$($case.theme)-$($case.language)-mode$panelMode$(if($case.islandOff){'-island-off'}elseif($case.expand){'-expanded'})"
    $dir=Join-Path $output $name;New-Item -ItemType Directory -Path $dir|Out-Null
    $widgets=@{}
    foreach($id in @('launcher','cpu','ram','clock','gpu','network','battery','music','codex','happ')) {
        $widgets[$id]=@{enabled=($id -ne 'codex' -or $case.kind -eq 'codex')}
        if($case.overflow) {$widgets[$id].width=240}
    }
    $profile=Join-Path $dir 'settings.json'
    @{schema=1;theme= $(if($case.theme){$case.theme}else{'glass'});language=$(if($case.language){$case.language}else{'ru'});widgets=$widgets;islandEnabled=(-not $case.islandOff);visual=@{panelMode=$panelMode}}|ConvertTo-Json -Depth 5|Set-Content -LiteralPath $profile -Encoding utf8
    $arguments=@('--smoke-test','--config',$profile,'--smoke-kind',$case.kind,'--capture-dir',$dir)
    if($case.overflow) {$arguments+='--smoke-scroll'}
    if($case.expand) {$arguments+='--smoke-island-expanded'}
    Run-Probe $arguments (Join-Path $dir 'run.log') ($case.dpi/100.0/$nativeDpr)
    $layout=Get-Content -LiteralPath (Join-Path $dir 'layout.json') -Raw|ConvertFrom-Json
    $minimumRects=if($panelMode -eq 0){2}else{1}
    if([Math]::Abs($layout.dpr-$case.dpi/100.0) -gt 0.02 -or $layout.width -gt $layout.screenWidth -or $layout.bottomMargin -ne 3 -or $layout.monitorBottomGap -ne 0 -or $layout.width -ne $layout.screenWidth -or $layout.maskRects -lt $minimumRects -or -not $layout.layoutHealthy -or $layout.nativeBottomGap -ne 0 -or [Math]::Abs($layout.startCenter-$layout.width/2) -gt 1) {throw "Layout bounds/DPI/margin/mask failed: $name"}
    if($case.overflow -and ($layout.overflowWidgets -lt 1)) {throw 'Whole-item overflow was not produced.'}
    $results+=@{case=$name;passed=$true;dpr=$layout.dpr;overflow=($layout.overflowWidgets+$layout.overflowApps -gt 0)}
    Write-Output "LAYOUT_PASS $name"
}
$results|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $output 'results.json') -Encoding utf8
Write-Output "Layout reports: $output"
