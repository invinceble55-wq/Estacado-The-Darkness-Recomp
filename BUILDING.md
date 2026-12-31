# Building Estacado from source

For the [native Linux player](#native-linux-player), see below.

## Windows player

Add `-Vulkan` to `scripts/build-all.ps1` to build a player with both DirectX 12
and experimental Vulkan. For separate steps use `build-rexglue.ps1 -Configure
-Vulkan`, pass `-DESTACADO_DUAL_RENDERER=ON` when configuring the runtime
and register tests, and pass `-Vulkan` when packaging.


You build the port on your own PC from your own copy of the game. The
recompiled code (`generated/ppc`) and the executable built from it are
derived from the game: keep them for your own use.

## What you need

- Windows 10 or 11, 64-bit, a CPU with AVX2, about 30 GB of free disk space.
- **Visual Studio 2022** (Community is fine) or the **Build Tools for Visual
  Studio 2022**, with:
  - "Desktop development with C++" (MSVC v143 toolset 14.44 or newer, Windows
    11 SDK), and
  - "C++ Clang tools for Windows" (clang-cl 18 or newer).
- **CMake 3.25 or newer** and **Ninja** (the Visual Studio installation
  includes both; `winget install Kitware.CMake Ninja-build.Ninja` also
  works).
- **Git** (with long paths enabled: `git config --global core.longpaths true`).
- An internet connection for the first build (the submodules are
  downloaded).
- Your game: *The Darkness*, Xbox 360, USA/Europe disc, as a disc image
  (`.iso`) or as the extracted files (see README, *Game files*).

## One command

In a PowerShell window:

```powershell
git clone --recursive https://github.com/invinceble55-wq/Estacado-The-Darkness-Recomp.git
cd Estacado-The-Darkness-Recomp
powershell -ExecutionPolicy Bypass -File scripts\build-all.ps1 -Game "D:\Path\To\Darkness.iso" -Package build\package
```

This:

1. checks that your `default.xex` is the supported version (SHA-256
   `aace35a8...3c5f`) and extracts a disc image next to the repository
   (a folder named `Darkness, The (USA, Europe) (En,Fr,De,Es,It)`), or links
   an extracted folder there;
2. builds XenonRecomp, analyses your `default.xex` and recompiles it into
   `generated/ppc`;
3. builds ReXGlue (`rexruntime.dll`, `rexgpu-xenos.dll`), the runtime
   (`TheDarkness.exe`, `TheDarknessSettings.exe`) and the tests, and runs the
   tests;
4. with `-Package <folder>`, writes a ready-to-play folder (`-Zip` also makes
   a zip for your own use).

Then start `TheDarknessSettings.exe` from the package (or from
`build\runtime`). The first build takes a while (the recompiled code is
large); later builds are incremental.

### Shelved: temporal AA and upscalers

Temporal anti-aliasing and the vendor upscalers (NVIDIA DLAA, AMD FSR 3.1,
Intel XeSS) are shelved in this release: the code is kept, but the settings
stay hidden and a saved choice is ignored unless the environment variable
`DARKNESS_EXPERIMENTAL=temporal_aa` is set when the launcher or the game
starts. The vendor SDKs are not part of this repository;
`scripts\build-all.ps1 ... -FetchSdks -AcceptSdkLicenses` downloads them
(after you read their licences) for such builds. Their licences apply to
builds you share.

## Pieces

| Script | What it does |
|---|---|
| `scripts/build-all.ps1` | everything above |
| `scripts/build.ps1`, `configure.ps1` | XenonRecomp and XenonAnalyse |
| `scripts/analyse.ps1` | switch tables of your XEX (`config/darkness_switch_tables.toml`) |
| `scripts/recomp-switch-correction.ps1` | recompilation with `config/darkness_recomp_switch_correction.toml` |
| `scripts/build-rexglue.ps1` | ReXGlue (`-NoPgo` builds without the GPU PGO profile) |
| `scripts/fetch-sdks.ps1` | vendor SDKs for the shelved temporal AA |
| `scripts/package.ps1` | player package from the build outputs |
| `tools/game_setup` | disc image check and extraction (also in the launcher) |


### Optional frame generation

For the Windows player, extract the production Streamline 2.14.1
SDK to `build/deps/Streamline_2.14.1` with its `include` and `bin/x64`
directories intact. Review the SDK terms first. Use
`scripts/build-rexglue.ps1 -Player -FrameGeneration`, then reconfigure
and rebuild the runtime in Release mode. This lets the settings launcher
link the player FFmpeg libraries with repository-relative diagnostic paths.
Pass
`-Player -FrameGeneration -Sdk dlss,fsr,xess` when packaging.
Without the production runtime files the frame generation selector
is unavailable. The game defaults to standard rendering.

### DirectX 12 lighting tests

The graphics submodule contains the compiled shaders. To rebuild them, use
`scripts/build-temporal-aa-shaders.ps1 -LightingOnly` with the Windows SDK
10.0.22621.0 FXC and DXC tools. The player's compute and DXR paths use
the same source with separate shader targets.

Run `scripts/test-world-lighting-gpu.ps1` for the compute path, add `-Warp`
to use the software adapter or `-Dxr` to exercise hardware ray queries on
a DXR 1.1 device. These tests have their own synthetic geometry.

## Native Linux player

Build on x86-64 Linux. Initialize both submodules and their dependencies
with `git submodule update --init --recursive`. For the player, first
generate `generated/ppc` from your game using the Windows analysis and
recompilation steps above. Keep those files local. The host tests can also
run without generating the game.

Use a recent C++23 toolchain (tested with Clang 19, LLD and libstdc++ 12
or 13), CMake 3.25 or later, Ninja,
Python 3, pkg-config, the Vulkan loader and X11/XCB development packages.
Install SDL's build dependencies for input, audio and desktop integration.
The release uses X11 with XWayland support, udev, D-Bus, ALSA, PulseAudio
and PipeWire. Use a working 64-bit Vulkan driver for graphics tests.

```sh
# Host checks without generated game code
CC=clang-19 CXX=clang++-19 BUILD_GUEST=OFF bash scripts/build-linux.sh
# Build and stage the full player, including the host tests
CC=clang-19 CXX=clang++-19 BUILD_GUEST=ON bash scripts/build-linux.sh
build/native-linux/player/estacado --check "/path/to/extracted game"
```

Set `PPC_DIR` to an absolute path for a separate directory of generated
sources. `CMAKE_BUILD_PARALLEL_LEVEL` defaults to four jobs. To include
display tests, run on an active X11 display with `TEST_PRESENTATION=ON`
and `TEST_X11_PIXELS=ON`. Set `ESTACADO_LINUX_BUILD` to use another build
directory. `scripts/package-native-linux.py` accepts the staged `player`
directory and a new `.tar.gz` path. It includes only the player, shared
libraries, notices and documentation. See [Native Linux](docs/NATIVE_LINUX.md)
for the runtime options and save location.
