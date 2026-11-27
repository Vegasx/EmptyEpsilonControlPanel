$ErrorActionPreference = 'Stop'
$release = Join-Path $PSScriptRoot 'dist\Epsilon-Tactical-win-x64'
$stage = Join-Path $PSScriptRoot 'build\package\Epsilon-Tactical-win-x64'
New-Item -ItemType Directory -Force $stage | Out-Null
# Stage only deliverables. A running Windows image can leave an inaccessible
# linker .tmp file behind after replacement; it is never a package input.
foreach ($name in @('Epsilon Tactical.exe','config.json','Start Tactical.cmd','README.md','ADAPTER.md','VERIFICATION.md','FONT-LICENSE.txt','LLVM-LICENSE.txt')) {
    $file = Join-Path $release $name
    if (Test-Path -LiteralPath $file) { Copy-Item -LiteralPath $file -Destination $stage -Force }
}
foreach ($name in @('licenses','artifacts')) {
    $directory = Join-Path $release $name
    if (Test-Path -LiteralPath $directory) { Copy-Item -LiteralPath $directory -Destination $stage -Recurse -Force }
}
Compress-Archive -LiteralPath $stage -DestinationPath (Join-Path $PSScriptRoot 'dist\Epsilon-Tactical-win-x64.zip') -Force
