function Resolve-FluxBarSource {
    param([string]$Root, [string]$Drive = 'F', [switch]$Create)
    if ($Root -notmatch '[^\x00-\x7F]') { return $Root }
    if (-not ('FluxBarBuild.NativePaths' -as [type])) {
        Add-Type -TypeDefinition @'
using System;
using System.Text;
using System.Runtime.InteropServices;
namespace FluxBarBuild {
    public static class NativePaths {
        [DllImport("kernel32.dll", CharSet=CharSet.Unicode, SetLastError=true)]
        public static extern uint QueryDosDevice(string name, StringBuilder target, int length);
    }
}
'@
    }
    $buffer = New-Object System.Text.StringBuilder 32768
    $found = [FluxBarBuild.NativePaths]::QueryDosDevice("${Drive}:", $buffer, $buffer.Capacity)
    if ($found) {
        $expected = '\??\' + $Root.TrimEnd('\')
        if ($buffer.ToString().TrimEnd('\') -ne $expected) { throw "${Drive}: is in use; choose -Drive." }
    } elseif ($Create) {
        & subst.exe "${Drive}:" $Root
        if ($LASTEXITCODE -ne 0) { throw 'Could not create ASCII source alias.' }
    } else { throw 'Run scripts/build.ps1 first to create the source alias.' }
    return "${Drive}:/"
}
