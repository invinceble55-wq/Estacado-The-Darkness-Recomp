[CmdletBinding()]
param(
    [switch]$Configure,
    # Build without the GPU profile-guided optimization profile.
    [switch]$NoPgo,
    # Check the checkout against the pinned upstream ReXGlue commit (the
    # original development tree); a fork checkout skips this.
    [switch]$VerifyProvenance,
    # Player package with OpenXR disabled. Streamline is opt-in.
    # Keep machine-specific paths out of the DLLs, in separate
    # trees (out/build/win-amd64-player, out/win-amd64-player/Release).
    [switch]$Player,
    # Build both graphics APIs in an isolated player tree.
    [switch]$Vulkan,
    [switch]$FrameGeneration
)

. "$PSScriptRoot/_common.ps1"
$root = Get-ProjectRoot
Initialize-DeveloperToolchain

$source = Join-Path $root 'external/ReXGlue'
if ($Vulkan) { $Player = $true }
$tree = if ($Vulkan) { 'win-amd64-dual' } elseif ($Player) { 'win-amd64-player' } else { 'win-amd64' }
$binary = Join-Path $source "out/build/$tree"
$cache = Join-Path $binary 'CMakeCache.txt'
if (-not (Test-Path -LiteralPath $source -PathType Container)) {
    throw "ReXGlue source not found: $source (git submodule update --init --recursive)"
}

# The project's configuration: ThinLTO, the GPU PGO profile when present,
# player builds without diagnostics, Direct3D 12 plus optional Vulkan, no ReXGlue tests, the
# FidelityFX API from build/deps (scripts/fetch-sdks.ps1) instead of a fetch.
$profile = Join-Path $root 'config/pgo/rexgpu-v529.profdata'
$pgo = 'OFF'
if (-not $NoPgo -and (Test-Path -LiteralPath $profile -PathType Leaf)) { $pgo = 'USE' }
$options = @(
    '-D', 'REXGLUE_GPU_THINLTO=ON',
    '-D', "REXGLUE_GPU_PGO=$pgo",
    '-D', 'REXGLUE_GPU_DIAGNOSTICS=OFF',
    '-D', ('REXGLUE_USE_VULKAN=' + $(if ($Vulkan) { 'ON' } else { 'OFF' })),
    '-D', 'REXGLUE_BUILD_TESTS=OFF',
    '-D', 'REXGLUE_ENABLE_FIDELITYFX=OFF',
    '-D', 'REXGLUE_ENABLE_SANITIZERS=OFF',
    '-D', ('REXGLUE_OUTPUT_DIR=' + ((Join-Path $source "out/$tree") -replace '\\', '/'))
)
if ($pgo -eq 'USE') { $options += @('-D', ('REXGLUE_GPU_PGO_PROFILE=' + ($profile -replace '\\', '/'))) }
if ($Player) {
    $streamline = if ($FrameGeneration) { 'build/deps/Streamline_2.14.1' } else { 'build/deps/no-streamline-in-player-packages' }
    if ($FrameGeneration -and !(Test-Path (Join-Path $root "$streamline/include/sl.h"))) { throw 'Missing Streamline SDK' }
    # The preset's flags plus repository-relative __FILE__ and debug paths.
    $prefix = "/clang:-ffile-prefix-map=$root\= /clang:-ffile-prefix-map=$($root -replace '\\', '/')/="
    $options += @(
        '-B', $binary,
        # 0.9.8+: DLSS Super Resolution ships (owner, 2026-10-12; the runtime
        # is a separately licensed NVIDIA binary, licenses/NVIDIA_DLSS_*).
        '-D', ('REXGLUE_DLSS_SDK_DIR=' + ((Join-Path $root 'build/deps/DLSS') -replace '\\', '/')),
        '-D', 'REXGLUE_ENABLE_OPENXR=OFF',
        '-D', ('REXGLUE_STREAMLINE_SDK_DIR=' + ((Join-Path $root $streamline) -replace '\\', '/')),
        '-D', "CMAKE_C_FLAGS=/clang:-march=x86-64-v3 $prefix",
        '-D', "CMAKE_CXX_FLAGS=/clang:-march=x86-64-v3 $prefix")
}

# A player tree configured before an SDK option existed would take that
# option's default (the SDK) on CMake's automatic re-run; configure it again.
$configureNeeded = $Configure -or -not (Test-Path -LiteralPath $cache -PathType Leaf)
if ($Player -and -not $configureNeeded -and
    -not (Select-String -LiteralPath $cache -Pattern ('^REXGLUE_STREAMLINE_SDK_DIR:[^=]+=.*/' + [regex]::Escape($streamline) + '$') -Quiet)) {
    $configureNeeded = $true
}

Push-Location $source
try {
    if ($configureNeeded) {
        Write-CommandLine ('cmake --preset win-amd64 ' + ($options -join ' '))
        & cmake --preset win-amd64 @options
        if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }

    if ($Player) {
        Write-CommandLine "cmake --build $binary --config Release"
        & cmake --build $binary --config Release
    } else {
        Write-CommandLine 'cmake --build --preset win-amd64-release'
        & cmake --build --preset win-amd64-release
    }
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
} finally {
    Pop-Location
}

& (Join-Path $root 'scripts/verify-rexglue-release-policy.ps1') -BuildDirectory "external/ReXGlue/out/build/$tree" |
    Out-Host
if ($VerifyProvenance) {
    & (Join-Path $root 'scripts/verify-rexglue-provenance.ps1') |
        Out-Host
}
