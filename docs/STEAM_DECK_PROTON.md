# Linux and Steam Deck with Proton

Leave **Graphics Quality > Graphics API** on **Automatic** for the default
DirectX 12 path through VKD3D-Proton. The experimental Vulkan option still
runs under Proton. Restart to switch. Use Safe mode to recover. Gameplay
on Steam Deck has not been verified for this release.

The Linux x86-64 archive includes a native launcher and the same Windows
player as the ZIP. Proton runs the player. VKD3D-Proton translates its
Direct3D 12 rendering to Vulkan. You need a Vulkan-capable driver, an AVX
CPU, and your own game files. Proton and the game data are separate.

> **Linux test build.** The launcher requires x86-64 Linux with glibc 2.34
> or newer. In Ubuntu under WSL with UMU-Proton 11 and Mesa llvmpipe,
> Settings rendered, but the game image stayed black after startup. The
> game needs a hardware Vulkan driver. Gameplay on a Linux GPU or Steam
> Deck has yet to be verified for this release. If you test it, please
> share your GPU, driver, Proton version and whether you reached gameplay
> in [issue #39](https://github.com/invinceble55-wq/Estacado-The-Darkness-Recomp/issues/39).

## Linux desktop

1. Install [umu-launcher](https://github.com/Open-Wine-Components/umu-launcher)
   for your distribution. Make sure `umu-run` is on your PATH. Its first
   launch can download a runtime and Proton.
2. Extract the entire archive into a writable folder on a Linux filesystem.
   Use your Linux home directory if possible. Starting the player from
   a Windows-mounted drive failed in our WSL test.
3. Open a terminal in the extracted Estacado folder. Run `./estacado --check`
   to verify the required file paths and find the runner. This does not
   test your GPU or start Proton.
4. Run `./estacado`. Choose your disc image or extracted game folder in
   Settings. Select a preset and press **Play**. Once configured, use
   `./estacado --play` to start the player directly.

To use an existing UMU-Proton installation without umu-run, use
`./estacado --proton "/absolute/path/to/proton"`. This runs the Proton
script directly and relies on your system libraries. You can combine
this option with `--check` or `--play`.

The launcher keeps its Proton environment in `$XDG_DATA_HOME/Estacado`
(default `~/.local/share/Estacado`). Set `ESTACADO_DATA_DIR` to an absolute
path to use another dedicated directory. Saves normally live under
`pfx/drive_c/users/steamuser/Saved Games/Estacado` inside that directory.
Keep the directory when updating and back it up before moving between
prefixes. Extract the new archive over the old installation with the
launcher and player closed. If you use portable mode, keep your game
folder, `portable.txt`, settings and saves.

## Steam Deck and existing Steam shortcuts

In Desktop Mode, add `TheDarknessSettings.exe` as a non-Steam game. In
its properties, enable compatibility with Proton. Launch it through Steam,
choose the Steam Deck preset and press **Play**. Steam creates its own
prefix for each shortcut. Keep your existing shortcut and extraction
location when upgrading so that your saves stay available.

## Building the Linux launcher

From the source tree, run the following on Linux x86-64. Put the resulting
`estacado` executable beside both Windows executables in the player package.

```sh
cc -std=c11 -Wall -Wextra -O2 -fstack-protector-strong -D_FORTIFY_SOURCE=2 -Wl,-z,relro,-z,now -s -o estacado tools/linux/estacado.c
python3 tools/linux/test_launcher.py ./estacado
```

## Validation

The launcher tests check paths containing spaces, argument handling,
prefix selection and runner invocation. The Settings window rendered with
UMU-Proton 11 on Ubuntu under WSL using a virtual 60 Hz display and Mesa
software rendering. A virtual display reporting no refresh rate failed in
DXVK. Hardware gameplay, performance,
suspend and controller support on Steam Deck still need device testing.

## Offline-verified foundations

- The generated runtime is a 64-bit Windows executable and ReXGlue presents
  through D3D12. Steam Deck must therefore use Proton for this phase.
- The runtime's required `/arch:AVX` contract is compatible with Steam Deck's
  Zen 2 CPU, but remains a declared host requirement.
- Controller input uses the Windows XInput 1.4 contract, preserving the same
  guest packet, button, stick, trigger, and vibration semantics validated on
  Windows. Proton controller mapping still requires live validation.
- The title continues to see its verified 1280x720 widescreen mode. The new
  `steam_deck_800p_compatibility.toml` preset selects a 1280x800 host surface
  and contains the complete 16:9 image without stretching or cropping.
- The preset deliberately leaves `frame_limit = 0`. It does not advertise a
  30, 40, or 60 FPS Deck tier before title-side frame production and actual
  device performance are measured.
- PC configuration, mod configuration, and original extracted content remain
  separately selected. The filesystem override system is deterministic and
  default-disabled.
- Since 0.9.1 save/profile/achievement data and the settings default to the
  user's Saved Games folder (`Saved Games\Estacado`, inside the Proton prefix
  on a Deck: `steamuser/Saved Games/Estacado`), with a one-time verified copy
  from a 0.9.0 game folder (`runtime_data`). A folder set up on Windows and
  copied to a Deck therefore starts without its Windows saves unless it holds
  `portable.txt` (everything stays in the game folder, as in 0.9.0) or the
  saves are copied into the prefix. `--user-data-root <path>` still selects a
  managed writable directory (its settings file included). All guest save
  operations remain confined to the selected root.
- Graphics shader/pipeline cache storage prefers `%LOCALAPPDATA%`, which Proton
  maps inside its prefix, and retains the title/XEX/settings identity checks.
- V40 provides `--print-paths` and `--list-presets` as read-only launcher
  actions. They report the exact Proton-visible XEX, PC/mod configuration,
  writable/content roots, and the packaged presets without initializing the
  guest, GPU, audio, or input. Default XEX discovery is executable-anchored and
  no longer changes with Proton's launch working directory.
- `--preset steam_deck_800p_compatibility` selects that packaged preset by
  contained name. Unknown names, path components, and conflicts with an
  explicit configuration fail before guest startup; no current-directory copy
  or launcher-side path assembly is required.
- V75 resolves verified ASCII Xbox path components case-insensitively beneath
  canonical extracted-content, loose-overlay, and portable-mount roots. Direct
  host spellings remain the fast path; a casing miss requires one unique
  fallback match, and writable creation may append only one missing final leaf
  beneath an already resolved portable parent.

## Unverified Proton-specific gates

The following are not claimed complete without a real Steam Deck/Proton run:

1. D3D12/VKD3D-Proton feature support, swapchain flags, VSync, VRR, and
   fullscreen behavior.
2. WinMM `waveOut` device cadence, audible channel layout, and suspend/resume
   recovery.
3. XInput hot-plug, Steam Input mapping, vibration, glyph expectations, and
   controller-only navigation.
4. Real mounted-corpus behavior through Wine's filesystem translation. The
   offline resolver removes the known host-casing dependency, but the complete
   extracted tree, overlays, and portable saves still require a Proton run.
5. Device suspend/resume. Guest monotonic clocks, audio queues, GPU resources,
   and the persistent cache must be checked across a real sleep cycle.
6. CPU, GPU, VRAM, memory, power, battery, and traversal-stutter measurements.

## First consolidated Deck validation

After the Windows Phase 1 candidate is live-validated, use one Proton session
with the contained 800p preset and a dedicated writable user-data root. Record
startup/module identity, intro/audio cadence, menu/controller behavior, first
gameplay, present intervals, PSO/cache events, saves, suspend/resume, and one
checkpoint reload. Only those measurements may justify named 30/40/60 FPS
quality tiers.
