param([string]$QtDir = 'C:\Qt\6.8.3\msvc2022_64', [ValidatePattern('^[F-Z]$')][string]$Drive = 'F')
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
. "$PSScriptRoot\source-path.ps1"
$source = Resolve-FluxBarSource -Root $projectRoot -Drive $Drive -Create
$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $cmake) { $cmake = "$env:APPDATA\Python\Python312\Scripts\cmake.exe" }
if (-not (Test-Path -LiteralPath $cmake)) { throw 'Install CMake >=3.24 and add it to PATH.' }
$buildDir = "$source/build/ascii"
& $cmake -S $source -B $buildDir -G 'Visual Studio 17 2022' -A x64 "-DCMAKE_PREFIX_PATH=$QtDir" -DBUILD_TESTING=ON
if ($LASTEXITCODE -ne 0) { throw 'CMake configuration failed.' }
& $cmake --build $buildDir --config Release --parallel 4
if ($LASTEXITCODE -ne 0) { throw 'Build failed.' }
$env:PATH = "$QtDir\bin;$env:PATH"
$ctest = Join-Path (Split-Path $cmake) 'ctest.exe'
& $ctest --test-dir $buildDir -C Release --output-on-failure
if ($LASTEXITCODE -ne 0) { throw 'Tests failed.' }
Write-Output "Build and tests passed. Source alias $source is retained until sign-out/reboot or subst /d."
