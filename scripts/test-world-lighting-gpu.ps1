[CmdletBinding()]
param([switch]$Warp, [switch]$Dxr, [ValidateRange(-1,2147483647)][int]$Adapter=-1)
$ErrorActionPreference='Stop'
. "$PSScriptRoot/_common.ps1"
Initialize-DeveloperToolchain
$project=Split-Path -Parent $PSScriptRoot
$graphics="$project/external/ReXGlue/src/graphics"
$work="$project/build/tests/world-lighting"
[void][IO.Directory]::CreateDirectory($work)
Push-Location -LiteralPath $work
try {
    & clang-cl /nologo /std:c++20 /O2 /MT /EHsc /DNOMINMAX /W3 "/I$graphics/d3d12" "/I$graphics/shaders/bytecode/d3d12_5_1" "$project/tests/world_lighting_gpu.cpp" /Feworld_lighting_gpu.exe d3d12.lib dxgi.lib
    if ($LASTEXITCODE) { throw "Test build failed" }
    $flags=@()
    if ($Dxr) { $flags+='--dxr' }
    if ($Warp) { $flags+='--warp' }
    if ($Adapter -ge 0) { $flags+=@('--adapter',"$Adapter") }
    & ./world_lighting_gpu.exe @flags
    if ($LASTEXITCODE) { throw "Path tracing GPU test failed" }
} finally { Pop-Location }
