param([switch]$SkipTests)
$ErrorActionPreference = 'Stop'
$compilerBin = Join-Path $PSScriptRoot '..\Engineer\native-cpp\tools\llvm-mingw-20260616-ucrt-x86_64\bin'
if (!(Test-Path -LiteralPath (Join-Path $compilerBin 'clang++.exe'))) { throw 'Project-local LLVM compiler missing. See README.md.' }
$output = Join-Path $PSScriptRoot 'dist\Epsilon-Tactical-win-x64'
$build = Join-Path $PSScriptRoot 'build'
New-Item -ItemType Directory -Force $output, $build | Out-Null
Push-Location $PSScriptRoot
try {
    & "$compilerBin\x86_64-w64-mingw32-windres.exe" app.rc -O coff -o "$build\app.res"
    if ($LASTEXITCODE) { throw 'Resource build failed' }
    $flags = @('-std=c++20','-O2','-DNDEBUG','-Wall','-Wextra','-Wpedantic','-Werror','-static','-D_WIN32_WINNT=0x0A00','-DWINVER=0x0A00')
    & "$compilerBin\clang++.exe" @flags -municode -mwindows src/main.cpp "$build\app.res" -o "$output\Epsilon Tactical.exe" -ld2d1 -ldwrite -ldxgi -lwindowscodecs -lwinhttp -lole32 -lshell32 -luuid
    if ($LASTEXITCODE) { throw 'Tactical build failed' }
    if (!(Test-Path -LiteralPath "$output\config.json")) { Copy-Item config.json "$output\config.json" }
    foreach ($name in @('README.md','ADAPTER.md','VERIFICATION.md')) { if (Test-Path $name) { Copy-Item $name $output -Force } }
    Copy-Item assets/FONT-LICENSE.txt $output -Force
    Copy-Item (Join-Path $compilerBin '..\LICENSE.TXT') "$output\LLVM-LICENSE.txt" -Force
    New-Item -ItemType Directory -Force "$output\licenses" | Out-Null
    Copy-Item -Path (Join-Path $compilerBin '..\x86_64-w64-mingw32\share\mingw32\COPYING*') -Destination "$output\licenses" -Force
    [IO.File]::WriteAllText((Join-Path $output 'Start Tactical.cmd'), "@echo off`r`nstart `"`" `"%~dp0Epsilon Tactical.exe`"`r`n")
    if (!$SkipTests) {
        & "$compilerBin\clang++.exe" @flags src/tests.cpp -o "$build\core-tests.exe"
        if ($LASTEXITCODE) { throw 'Core test build failed' }
        & "$build\core-tests.exe"
        if ($LASTEXITCODE) { throw 'Core tests failed' }
        & "$compilerBin\clang++.exe" @flags -municode src/network-test.cpp -o "$build\network-test.exe" -lwinhttp
        if ($LASTEXITCODE) { throw 'Network test build failed' }
    }
    & (Join-Path $PSScriptRoot 'package.ps1')
    Write-Output "Built: $output\Epsilon Tactical.exe"
} finally { Pop-Location }
