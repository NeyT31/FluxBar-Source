param([string]$QtDir = $env:FLUXBAR_QT_DIR, [ValidatePattern('^[F-Z]$')][string]$Drive = 'F', [string]$MsvcCrtDir)
$ErrorActionPreference = 'Stop'
if (-not $QtDir) { $QtDir = 'C:\Qt\6.8.3\msvc2022_64' }
$projectRoot = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $projectRoot 'build\ascii\Release\FluxBar.exe'
$destination = Join-Path $projectRoot 'dist\FluxBar'
if (-not (Test-Path -LiteralPath $exe)) { throw 'Build Release first.' }
New-Item -ItemType Directory -Path $destination -Force | Out-Null
Copy-Item -LiteralPath $exe -Destination $destination -Force
foreach ($helper in @('FluxBarWatchdog.exe','FluxBarRecoveryHost.exe','FluxBarRecoveryCheck.exe','FluxBarShellHelper.exe','FluxBarNativeControlsHost.exe','FluxBarPluginHost.exe')) {
    Copy-Item -LiteralPath (Join-Path $projectRoot "build\ascii\Release\$helper") -Destination $destination -Force
}
# Qt command-line tools in 6.8 may mishandle non-ASCII source paths.
. "$PSScriptRoot\source-path.ps1"
$deployRoot = Resolve-FluxBarSource -Root $projectRoot -Drive $Drive
& "$QtDir\bin\windeployqt.exe" --release --verbose 0 --no-compiler-runtime --no-system-dxc-compiler --skip-plugin-types qmltooling --no-translations --qmldir "$deployRoot\qml" "$deployRoot\dist\FluxBar\FluxBar.exe"
if ($LASTEXITCODE -ne 0) { throw "windeployqt failed: $LASTEXITCODE" }
if (-not $MsvcCrtDir) {
    $redistRoot = if ($env:VCToolsRedistDir) { $env:VCToolsRedistDir } else {
        (Get-ChildItem 'C:\BuildTools\VC\Redist\MSVC' -Directory | Where-Object Name -Match '^\d' | Sort-Object Name -Descending | Select-Object -First 1).FullName
    }
    $MsvcCrtDir = Join-Path $redistRoot 'x64\Microsoft.VC143.CRT'
}
if (-not (Test-Path -LiteralPath "$MsvcCrtDir\vcruntime140.dll")) { throw 'Pass -MsvcCrtDir pointing to the x64 Microsoft.VC143.CRT directory.' }
Copy-Item -Path "$MsvcCrtDir\*.dll" -Destination $destination -Force
Write-Output "Local QA build: $destination\FluxBar.exe"
