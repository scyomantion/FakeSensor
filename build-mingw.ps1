# Builds dcxmtr.dll and dc24mtr.dll (stdcall wrappers for JVC Autocal 14) and the test programs with llvm-mingw.
#   .\build-mingw.ps1 [-LlvmMingw C:\Tools\llvm-mingw]
# Output: build-mingw\
param(
    [string]$LlvmMingw = 'C:\Tools\llvm-mingw'
)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$out = Join-Path $root 'build-mingw'
$bin = Join-Path $LlvmMingw 'bin'
$cxx = Join-Path $bin 'i686-w64-mingw32-clang++.exe'
$readobj = Join-Path $bin 'llvm-readobj.exe'
$csc = 'C:\Windows\Microsoft.NET\Framework\v4.0.30319\csc.exe'

New-Item -ItemType Directory -Force $out | Out-Null
$src = Join-Path $root 'source'
$common = @('-O2', '-std=c++17', '-Wall', '-static', '-static-libgcc', '-static-libstdc++', "-I$src")

function Invoke-Native {
    param([string]$Exe, [string[]]$Arguments)
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Exe failed ($LASTEXITCODE)" }
}

Write-Host '== dcxmtr.dll'
Invoke-Native $cxx ($common + @('-shared', '-DFS_NO_DC_EXPORT', '-o', "$out\dcxmtr.dll",
    "$src\dcxmtr.cpp", "$src\dccmtr.cpp", "$src\Process.cpp", "$src\fslog.cpp", "$src\dllmain.cpp",
    '-Wl,--kill-at'))

Write-Host '== dc24mtr.dll (Spyder PRO, for Autocal 14 v2.0)'
Invoke-Native $cxx ($common + @('-shared', '-DFS_NO_DC_EXPORT', '-DFS_DC24', '-o', "$out\dc24mtr.dll",
    "$src\dcxmtr.cpp", "$src\dccmtr.cpp", "$src\Process.cpp", "$src\fslog.cpp", "$src\dllmain.cpp",
    '-Wl,--kill-at'))

Write-Host '== fake-spotread.exe'
Invoke-Native $cxx ($common + @('-o', "$out\fake-spotread.exe", "$root\test\fake-spotread.cpp"))

Write-Host '== stackprobe.dll'
Invoke-Native (Join-Path $bin 'i686-w64-mingw32-clang.exe') @('-O2', '-shared', '-static', '-o', "$out\stackprobe.dll",
    "$root\test\stackprobe.c", '-Wl,--kill-at')

Write-Host '== AutocalSensorTest.exe'
Invoke-Native $csc @('/nologo', '/platform:x86', '/optimize+', "/out:$out\AutocalSensorTest.exe", "$root\test\AutocalSensorTest.cs")

function Test-Dll([string]$Name, [string[]]$Expected) {
    Write-Host "== Exports $Name"
    $exports = & $readobj --coff-exports "$out\$Name" | Select-String 'Name: ' | ForEach-Object { ($_ -split 'Name: ')[1].Trim() }
    $exports
    if (Compare-Object ($exports | Sort-Object) ($Expected | Sort-Object)) { throw "Unexpected exports in $Name" }
    Write-Host "== Imports $Name"
    $imports = & $readobj --coff-imports "$out\$Name" | Select-String 'Name: ' | ForEach-Object { ($_ -split 'Name: ')[1].Trim() } | Where-Object { $_ -match '\.dll$' }
    $imports
    $bad = $imports | Where-Object { $_ -notmatch '^(KERNEL32|USER32|ADVAPI32|api-ms-win-crt-.*)\.dll$' }
    if ($bad) { throw "Unexpected DLL dependencies in ${Name}: $($bad -join ', ')" }
}
$fns = 'Authorize', 'GetDetailedError', 'GetXYZ', 'ReadAmbientLightLevel', 'Shutdown', 'Startup', 'UseCalibration'
Test-Dll 'dcxmtr.dll' ($fns | ForEach-Object { "DCX_$_" })
Test-Dll 'dc24mtr.dll' (($fns + 'HasHighBrightness') | ForEach-Object { "DC24_$_" })

Write-Host 'OK'
