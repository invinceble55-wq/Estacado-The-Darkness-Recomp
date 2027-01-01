# Estacado for native Linux

This build runs the game directly on Linux using Vulkan. It is an experimental
x86-64 player. The Windows settings launcher, Direct3D 12 lighting features,
frame generation, mod manager and automatic Windows updater are separate.
Keep using the [Proton package](https://github.com/invinceble55-wq/Estacado-The-Darkness-Recomp/blob/main/docs/STEAM_DECK_PROTON.md)
if you depend on the Windows launcher or its profile.

## Start the game

1. Extract the **native Linux** archive on a Linux filesystem. Keep `estacado`
   and `lib` together in the resulting `Estacado-Native` directory.
2. Supply your own supported, extracted game. Select the directory containing
   `default.xex`, `Content` and `System`. A disc image alone cannot be opened
   in this player. If you have already extracted it using the Windows
   launcher, you can select that same game directory.
3. Start `./estacado` in a terminal. The first launch opens a folder picker.
   If the desktop has no folder picker, pass the directory directly.
   The game remembers a valid choice. Use `./estacado --select` to change it.

```sh
cd Estacado-Native
./estacado --check "/path/to/extracted game"
./estacado "/path/to/extracted game"
```

`--check` checks the directory and executable before graphics startup.
It cannot test the Vulkan driver or guarantee that every asset is present.
Keep the original filenames, directory structure and all files together.
When more than one file differs only in case, use the exact original spelling.

## Portable folders

Create an empty `portable.txt` beside `estacado` before starting it.
Put your extracted game in `game/` there, including `default.xex`, `System`
and `Content`. Saves, screenshots and player settings use `runtime_data/`.
Close the game and move the whole directory. No change to the working
directory or drive mount point is required. Folders selected outside this
installation still need to be accessible at their original path.

Use a Linux filesystem with owner-only write permissions for the save
folder. The native profile is separate from Proton. Enabling the marker
starts a local profile and leaves existing per-user saves in place.

## In-game settings and Photo Mode

Use **Options > PC Settings** on the title or pause screen to change output
size, window mode, internal scale, aspect ratio, frame limit, mouse look
and the controller shortcut. Changes take effect at the next launch.
Settings live in the native profile's `pc-settings` file. Launch parameters
and environment overrides take priority for that session. Safe mode
ignores the saved file and leaves it intact. Fill Screen is available only
at 1280×800 and 2560×1080.

Use **Pause > Photo Mode**, **F6** or click both sticks together to
freeze a scene. Use WASD and Q/E or the left stick and bumpers to move.
Right-drag or use the right stick to look around. H or Y hides the panel.
With controls hidden, zoom with the mouse wheel, arrow keys or D-pad left/right.
Press F12 or X to save a BMP in the profile's `screenshots` directory.
B or F6 exits. Depth of field and color filters require DirectX 12.

## Steam Deck

In Desktop Mode, launch once from a terminal as above. After choosing your
game directory, add **estacado** from **Estacado-Native** to Steam as a
non-Steam game. Set **Start In** to that directory, leave forced Proton
compatibility disabled and put `--steam-deck` in **Launch Options**.
Use a gamepad layout in Steam Input.

This preset requests a borderless 1280×800 display, a 1× internal scale,
16:10 framing and a 40 FPS limit for this session. A limit is a ceiling.
Physical Steam Deck performance and controls are unverified. Try
`--safe-mode` on its own to recover the default 720p window. For a 30 FPS
limit with the same framing, replace the preset with the following line.

```text
ESTACADO_OUTPUT=1280x800 ESTACADO_WINDOW_MODE=borderless ESTACADO_FILL_SCREEN=1 ESTACADO_FPS=30 %command%
```

## Controls and display

Use a gamepad recognized by SDL. With no gamepad connected, use the fallback
keys below. The game shows its original controller prompts.

| Controller | Keyboard |
| --- | --- |
| Left and right sticks | WASD and IJKL |
| D-pad | Arrow keys |
| Start and Back | Enter and Tab |
| A, B, X, Y | Space, Escape, R, F |
| Left and right triggers | U and O |
| Left and right bumpers | Q and E |
| Left and right stick clicks | Left Shift and Left Ctrl |

Use environment variables for per-launch overrides. For example, this runs
in a 1080p window with a 60 FPS ceiling and 2× internal scaling.

```sh
ESTACADO_OUTPUT=1080p ESTACADO_FPS=60 ESTACADO_RENDER_SCALE=2 ./estacado
```

| Variable | Choices |
| --- | --- |
| `ESTACADO_OUTPUT` | `720p` (default), `1280x800`, `900p`, `1080p`, `1440p`, `2160p`, `2560x1080`, `native` |
| `ESTACADO_RENDER_SCALE` | `1` (default), `2`, `3`. Larger grids require more GPU memory. |
| `ESTACADO_WINDOW_MODE` | `windowed` (default), `borderless` |
| `ESTACADO_FILL_SCREEN` | Set to `1` with `1280x800` or `2560x1080` to use the full frame. |
| `ESTACADO_FPS` | `original` (default) or a whole number from 20 to 240 |
| `ESTACADO_PHOTO_STICKS` | Set to `0` to disable the L3 + R3 shortcut. |
| `ESTACADO_MOUSE_LOOK` | Set to `1` to enable mouse aiming with keyboard controls. Escape releases the pointer. |
| `ESTACADO_FRAME_STATS` | Set to `1` to print periodic frame timing to the terminal. |

## Saves and updates

Saves live under `$XDG_DATA_HOME/estacado-native/content`, normally
`~/.local/share/estacado-native/content`. The file `game-directory` in the
parent directory stores the selected path. Only one player can use this
profile at a time. Keep a backup of the entire profile before updating.
Close the game and extract the new package into a fresh folder. Launch
the new executable or update your Steam shortcut. The native player
keeps a separate profile from Proton and never imports or deletes Proton saves.

## Requirements and troubleshooting

- The packaged executable requires an x86-64-v3 CPU, glibc 2.35 or newer,
  libstdc++ providing GLIBCXX_3.4.30, X11 or XWayland, libX11-xcb and a
  working 64-bit Vulkan driver. Use a current driver for your GPU.
- If double-clicking seems to do nothing, run `./estacado --version` and
  `./estacado --check "/path/to/game"` in a terminal. If necessary, use
  `chmod +x ./estacado` on a filesystem where programs can run.
- If the directory cannot be opened, check the mount and read permissions,
  especially on a removable drive. Try `--select` after moving files.
  If using Proton, open **TheDarknessSettings.exe** in the same prefix
  as the game and choose the folder again.
- If the game fails after changing display settings, run `./estacado --safe-mode`.
  A WSL Vulkan-to-D3D12 translation driver can produce incomplete frames.
  For native play use your Linux GPU driver.
- When [reporting a problem](https://github.com/invinceble55-wq/Estacado-The-Darkness-Recomp/issues),
  include which download you used, your distro or SteamOS version, GPU,
  driver, launch options and the first error. Remove personal paths and
  never attach game files.
