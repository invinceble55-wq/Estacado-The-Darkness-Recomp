# Linux and Steam Deck with Proton

This guide covers `linux-x86_64-proton.tar.gz`. For the separate
`linux-x86_64-native.tar.gz` download, follow the [native Linux guide](https://github.com/invinceble55-wq/Estacado-The-Darkness-Recomp/blob/main/docs/NATIVE_LINUX.md).

Leave **Graphics Quality > Graphics API** on **Automatic** to use DirectX 12
through VKD3D-Proton on a GPU. If Wine reports the llvmpipe software
renderer, Automatic uses Vulkan for that session to avoid a black screen.
Explicit choices take priority. Restart to switch. Use Safe mode to recover.
Gameplay on a physical Steam Deck has not been verified for this release.

The Proton archive includes a native launcher and the same Windows
player as the ZIP. Proton runs the player. VKD3D-Proton translates its
Direct3D 12 rendering to Vulkan. You need a Vulkan-capable driver, an AVX2
CPU, and your own game files. Proton and the game data are separate.

> **Linux test build.** The launcher requires x86-64 Linux with glibc 2.34
> or newer. Use a hardware Vulkan driver for gameplay. If the game window
> stays black after pressing Play, open Settings, go to **Graphics Quality**
> and then **Graphics API**, choose **Vulkan**, save and restart. Steam
> Deck gameplay is unverified. If you test it, please share your GPU,
> driver, Proton version and whether you reached gameplay in a
> [bug report](https://github.com/invinceble55-wq/Estacado-The-Darkness-Recomp/issues).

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

The Steam Deck preset uses a controller by default. Choose a gamepad
layout in Steam Input. If you use this preset with a keyboard, enable
**Controls → Keyboard / mouse** in Settings before pressing **Play**.

## When Play returns to Steam

If Settings accepted the game but the player reported `unable to open XEX`,
open the **same Settings shortcut** again. Mount the drive and check that
the prefix can read the selected game folder. Choose the folder containing
`default.xex`, `Content` and `System` again, then press **Play**. In 0.15.0
Settings passes the verified executable path directly to the game, including
when using Safe mode. A moved directory or unmounted drive can still make a
saved path unavailable. Keep your prefix and saves when fixing a path.

If `./estacado` exits before Settings, launch it in a terminal in Desktop
Mode. Run `./estacado --check` and check for missing permissions, a missing
runner or a Windows filesystem mount. The Linux helper requires a runner
even when Settings is already installed. When launched outside a terminal
it can display setup errors with `kdialog` or `zenity`. Set
`ESTACADO_NO_DIALOG=1` to keep messages on stderr only. The `--check`
option never opens a dialog. A Steam shortcut should target
`TheDarknessSettings.exe` directly with Proton enabled.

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
DXVK. Play opened the game from a path containing spaces, an ampersand
and non-ASCII characters. On this setup, the DirectX 12 renderer produced
black frames. With Vulkan, the player loaded a combat save and displayed
the game at 1280x800. We used keyboard and mouse controls for that test.
Gameplay, performance, suspend and controller support on a physical Steam
Deck still need testing.

## Offline-verified foundations

- The player in this package is a 64-bit Windows executable. It supports
  Direct3D 12 through VKD3D-Proton and Vulkan under Proton.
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

For hardware testing, use one Proton session
with the contained 800p preset and a dedicated writable user-data root. Record
startup/module identity, intro/audio cadence, menu/controller behavior, first
gameplay, present intervals, PSO/cache events, saves, suspend/resume, and one
checkpoint reload. Only those measurements may justify named 30/40/60 FPS
quality tiers.
