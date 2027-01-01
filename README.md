# Estacado: a native PC recompilation of The Darkness (Xbox 360)

Estacado is an unofficial fan port of *The Darkness* (Xbox 360, 2007).
It uses [XenonRecomp](https://github.com/hedge-dev/XenonRecomp)
to translate PowerPC code to C++ and [ReXGlue](https://github.com/rexglue/rexglue-sdk)
for graphics and runtime support. The game runs natively on Windows and Linux.

This is a free, non-commercial fan project. **No game data is included:** you
need your own copy of the game (see [Game files](#game-files) and
[Legal](#legal)).

Estacado is and will stay free. If you enjoy it and want to support my work:
[ko-fi.com/invinceble55wq](https://ko-fi.com/invinceble55wq)

## Choose a download

Get a package from [Releases](../../releases). Use your own game files.

| Package | How to start |
| --- | --- |
| **Windows x64** (`windows-x64.zip`) | Extract the ZIP and open `TheDarknessSettings.exe`. See [Windows installation](#windows-installation). |
| **Linux x86-64 native** (`linux-x86_64-native.tar.gz`) | Extract it, run `./estacado` and choose an **extracted** game folder. Uses Vulkan and a separate save directory. See [Native Linux](docs/NATIVE_LINUX.md). |
| **Linux x86-64 with Proton** (`linux-x86_64-proton.tar.gz`) | Use the Windows settings launcher and player through Proton. See [Proton setup, prefixes and saves](docs/STEAM_DECK_PROTON.md). |

On **Steam Deck**, try the native executable with `--steam-deck` and forced
Proton disabled, or use the Windows settings launcher in a Proton prefix.
Keep your existing prefix when updating. The two players keep independent
profiles. Back up saves before switching.

> **Pre-release.** Tested on one Windows PC with an NVIDIA GPU and under
> Linux in WSL with software Vulkan. Physical Steam Deck controls,
> performance and suspend/resume still need device testing.

## Windows and Proton features

In **Graphics Quality > Graphics API**, Automatic selects DirectX 12
on hardware. Under Wine with the llvmpipe software renderer, it uses
Vulkan to avoid a black screen. You can still choose either API explicitly.
Vulkan is experimental. Restart after switching. Safe mode restores
conservative settings. With Vulkan, select 2× or 3× internal scale
(4K at 16:9) explicitly on compatible hardware. DirectX 12 supports
[scene lighting](#photo-mode-performance-and-graphics), HD textures,
upscaling and frame generation.

- **Frame rates beyond 30**: 60, your display's refresh rate (120/144/240),
  a custom limit or uncapped, with the game's timing kept correct (scripted
  scenes, physics and audio run at their original speed).
- **Resolution**: the 3D scene at 1x, 2x or 3x the console's 1280 x 720, or
  automatic (the launcher measures your graphics card once), fitted to any
  output resolution; windowed, borderless or automatic.
- **Anti-aliasing**: SMAA (default) or FXAA; AMD FSR 1 or CAS sharpening when
  the image is fitted to your screen. The game's own 4x MSAA stays on all the
  time by default (the console dropped to 2x when it ran slowly).
- **Widescreen (experimental)**: fills 21:9, 32:9 and 16:10 screens with more
  view at the sides; menus stay centred.
- **Controls**: keyboard and mouse with native mouse look and rebindable
  keys (on-screen prompts show your keys), or a controller; adjustable field
  of view.
- **Settings** in a launcher (presets: Enhanced, Performance, Original, Steam
  Deck) and in an overlay over the running game (F1), in English or Russian.
- **Achievements** with an in-game notification, saved where achievement
  trackers find them; the launcher tells you when a new version is out.
- **Home** uses the original title, portrait and menu music from your own
  game folder. Use **Music** and the volume slider to control playback.
  The launcher falls back to an illustrated skyline when the video decoder
  or game files are unavailable. **Gallery** shows your Photo Mode and
  F12 screenshots.
- **Profiles & saves** gives you three custom profiles, a 30 FPS Steam Deck
  battery preset and a way to reload settings from the last clean exit.
  The game backs up existing saves at startup and keeps the latest five
  snapshots. Restoring a snapshot also saves the progress it replaces.
- In **Display**, choose larger dialogue subtitles, a dark background or
  **Skip startup logos**. Enable subtitles in the game for the text options.
  **Controls > Button prompts** now includes PlayStation symbols.
- Press **F3** to see performance stats, including GPU load and graphics
  memory where the driver provides them.
- For sharper surfaces without installing a pack, choose **Graphics Quality >
  Automatic HD textures > 2x** in the launcher and press **Play**. The game
  builds eligible textures locally while you play. **4x** uses more memory.
  **4x Detail** also enhances local contrast on eligible original surfaces,
  so the effect can be visible farther from the camera. It uses the player's
  own textures. The default is **Off**. Restart the game after changing it.
- **Motion blur on/off** and support for **HD texture packs**: folder-based
  replacements made by players. No pack is included or provided (the game's
  textures belong to its publisher); [docs/HD_TEXTURE_PACKS.md](docs/HD_TEXTURE_PACKS.md)
  explains how to install one and how to make one.

## Screenshots

Our own captures from test runs of this port.

![The Chinatown street at 2x internal resolution (2560 x 1440)](docs/screenshots/chinatown-street.jpg)

![Fulton Street subway station](docs/screenshots/fulton-street-station.jpg)

![The launcher: Graphics Quality settings](docs/screenshots/launcher.jpg)

## Windows requirements

- Windows 10 or 11, 64-bit.
- A CPU with AVX2 (Intel Haswell / AMD Zen or newer).
- A Direct3D 12 graphics card with current drivers.
- [Microsoft Visual C++ 2015-2022 Redistributable (x64)](https://aka.ms/vs/17/release/vc_redist.x64.exe).
- About 8 GB of free disk space if you use a disc image (it is extracted
  once).

## Game files

The recompiled code is that of this version, the one we own and test:

| | |
|---|---|
| Game | *The Darkness*, Xbox 360, USA/Europe disc (En, Fr, De, Es, It), title ID 545407EE |
| Disc image (Redump) | `Darkness, The (USA, Europe) (En,Fr,De,Es,It).iso`, SHA-256 `46f7305c1e1972e888d3624f15b0ed483923aeeb50ecad0c6bf5b42f69d52a90` |
| `default.xex` | SHA-256 `aace35a8f9bcdc7f28aeab9ff8cf3bdf200353f5c83705f6284487347acb3c5f` |

**Other releases** are accepted when they contain the same code. The launcher
decides this itself: it decrypts your `default.xex` and compares its code,
its structure and the data the code depends on with the version above. Text,
fonts and the game's own strings may differ, so a localised release that only
replaces those works and shows its own language. We can only fully test the
version we own: we checked a Russian release this way (same code, only text
and font data differ) but have not played it through.

A release with different code (another build of the game, or a title update)
does not run yet. The launcher says so plainly and saves a detailed report,
`game_version_report.txt` in the `logs` folder (names, sizes and hashes only,
no game data), that you can attach to an issue if you like. Never upload game
files.

Dump the game from your own disc; this project does not provide or link to
game files.

## Windows installation

Download the zip from the [Releases](../../releases) page and extract it to a
folder of your choice (not inside *Program Files*). Or build it yourself: see
[BUILDING.md](BUILDING.md).

### First start

1. Run `TheDarknessSettings.exe` (the launcher).
2. On the first start it asks for your game: **Choose disc image...** (your
   `.iso`) or **Choose game folder...** (a folder with the extracted files, the
   one that contains `default.xex`). In **Standard** mode, select **Change
   extraction folder...** to put the extracted `game` folder on another drive.
   The default is `%LOCALAPPDATA%\Estacado\game`. Already extracted folders
   stay in place. **Portable** copies or extracts the game beside the launcher.
   Setup checks the selected drive for free space before copying.
3. Pick a preset (Enhanced is recommended), adjust anything you like and press
   **Play**.

The launcher's **About** button shows the version and where your saves are,
and opens the licence texts and the `logs` folder.

### Updating

With update checks enabled in **About**, click **Update available** while
the game is closed. Starting with 0.12.0, the Windows launcher downloads
the ZIP from this project's GitHub release, checks its SHA-256 and package
manifest, installs it and restarts. You can cancel before installation.
The updater replaces only distributed files. It leaves saves, settings,
photos, mods and imported game files in place. A failed file swap or
launcher start triggers rollback. Keep the folder writable and let the
update finish before shutting down.

For Linux and Steam Deck, follow the update instructions for your package
under [Choose a download](#choose-a-download).

**Coming from 0.11.0 or earlier?** The old button still opens GitHub.
Download the Windows ZIP once, close the game and launcher, and extract
it over your existing installation. Keep your portable files. The next
compatible release can be installed with one click.

### Saves and settings

Your saves and settings are kept in your Saved Games folder,
`%USERPROFILE%\Saved Games\Estacado` (settings: `TheDarkness.pc.toml`; saves:
`content`), apart from the program. An update can go into a new folder or
over the old one without touching your progress.

- **Coming from 0.9.0:** extract the new version over your old folder (or
  into it). On its first start it copies that folder's saves, settings and
  screenshots to Saved Games, checks every copied file, and leaves the
  originals untouched as a backup (a note, `SAVES_MOVED.txt`, says so). If
  the copy cannot be made, the game keeps using the old folder and tries again
  at the next start.
- **0.9.0 in another folder:** in the launcher, **About**, then **Import
  saves...**, and choose the old folder. Saves already in Saved Games are kept
  under a new name, never overwritten.
- **Portable** keeps your settings, profiles, saves, screenshots, graphics cache
  and game files together. Select it during setup, or choose **Profiles & saves
  > Convert to portable mode... > Copy and switch** in an existing installation.
  Allow room for a second copy. The originals remain available, and setup stops
  if it would overwrite files. Close Estacado, then move the entire folder.
  The `portable.txt` marker enables this mode. The local `game` path follows
  the launcher when the drive letter changes.

## Settings overview

Choose **Options > PC Settings** on the title screen or in the pause menu.
These pages use the game's own controls and show the selected value and
when it takes effect. Settings marked **DX12** require DirectX 12. Select
a value to save it and return to the previous page. Back leaves a page
without making a new selection.

On Windows, **All PC Settings** or **F1** opens the full panel with
advanced options. The launcher uses the same preferences. On native Linux
the game offers [Vulkan player settings](docs/NATIVE_LINUX.md).

- **Performance / Frame Rate**: *Frame rate* (Original 30, 60, display
  refresh, custom, uncapped), *VSync* (VSync, VRR/G-SYNC/FreeSync,
  immediate), *Menu frame rate*, *Game simulation rate*
  (30 world updates per second by default). The optional 60 and 120 settings
  change simulation timing on restart. Keep a backup of your saves while
  testing. If a scripted event misbehaves, return to 30 and restart.
- **Display**: output resolution, window mode, monitor, *Fill wide and tall
  screens* (widescreen, experimental).
- **Graphics Quality**: resolution scale, anti-aliasing, upscaling, motion
  blur, HD texture packs.
- **Camera**: field of view.
- **Controls / Key bindings**: keyboard and mouse, mouse look, sensitivity,
  button prompts (automatic, Xbox buttons or keyboard keys), controller
  options.
- **Audio**: master volume and optional 5.1 surround sound. For six-channel
  PCM, configure 5.1 speakers in your operating system, enable **5.1 surround
  sound** and restart the game. If the output device rejects both 5.1 layouts,
  the game tries stereo. Stereo remains the default.
- **Achievements**: the in-game notification.
- **Language**.

## Languages

English, French, German, Italian and Spanish: the game's own languages, for
its text and speech. Set *Language* in the launcher; *Automatic* follows the
Windows display language.

The launcher and the F1 settings are in English or Russian (they follow the
Windows display language; the picker beside *About* chooses by hand). Each
interface language is one file in the `languages` folder
(`languages/ru.toml`: English text = translation), so corrections and new
languages need no programming: edit or add a file and open an issue or a pull
request with it.

## Known issues

- Tested on one PC only (see the note at the top).
- The whole campaign is playable on PC from start to finish (details in
  [docs/WHOLE_GAME_AUDIT.md](docs/WHOLE_GAME_AUDIT.md)). If the game stops
  anyway, it shows a message and saves a crash report: please send it.
- Multiplayer: the menus work, but there is no online or local network play.
  The port behaves like a console without a network connection: the Xbox
  LIVE modes and leaderboards ask for an Xbox LIVE sign-in and stay on the
  menu, and System Link finds no games.
- Widescreen (experimental): at 21:9 and wider, subtitles are drawn larger
  than at 16:9 and two-line subtitles can overlap.
- **Give all** permanently changes your save. Unlocking powers before their
  story events can interfere with Darkling summons and weapon visuals.
  Keep a backup from before enabling it. Turning it off does not undo a save.
- Shaders the release's list does not cover yet (mostly later levels) are
  compiled for your graphics card the first time they appear, which can
  stutter briefly; later sessions reuse them.
- Black flickering on some cards
  ([#20](https://github.com/invinceble55-wq/Estacado/issues/20)): probably
  the same cause as the black dots and flickering squares of
  [#16](https://github.com/invinceble55-wq/Estacado/issues/16), fixed in
  0.9.6; confirmation pending. If the glow looks wrong on your graphics
  card, *Graphics Quality > Glow reconstruction > Off* draws it as in 0.9.0.
- Being looked into: green glitches in the Otherworld until a restart
  ([#14](https://github.com/invinceble55-wq/Estacado/issues/14)) and face
  shading that flickers in some conversations
  ([#4](https://github.com/invinceble55-wq/Estacado/issues/4)).
- HDR output is unavailable.

## Photo Mode, performance and graphics

- Select **Pause > Photo Mode**. From live gameplay, press **F6** or
  click both sticks together (**L3 + R3**). No launcher is needed.
  On Windows, change the key or disable the stick shortcut in
  **Options > PC Settings > Controls**. Restart to apply the binding.
- Gameplay freezes while the camera moves. Move with **WASD**, rise or
  descend with **E/Q** and hold the right mouse button to look around.
  On a pad use both sticks and the shoulder buttons. Press **H/Y** to
  hide controls or **R** to reset. With controls hidden, zoom with the mouse
  wheel, arrow keys or D-pad left/right. Use **Save photo**, **F12** or **X**
  to save a clean BMP. Exit with **Back**, **B** or the toggle shortcut.
- Pull the camera away from the player to see the full character. Visibility
  follows the camera within the loaded area. The camera cannot load another
  room or create surfaces the original level never contained.
- On DirectX 12, adjust focus, depth of field, filters, exposure,
  saturation, contrast and vignette. **Near clip** can also hide the nearby
  environment. Leave it at zero for normal framing. Vulkan supports camera
  movement, rotation, zoom and capture without these depth and color effects.
- **Performance / Frame Rate** adds experimental frame generation.
  Leave it off or try 2x on supported GeForce RTX 40 and 50 cards.
  3x and 4x need compatible RTX 50 hardware. Restart to apply.
  Extra displayed frames do not speed up the simulation. Fast movement
  can smear HUD elements and subtitles.
- **Graphics Quality > Ray tracing (screen-space AO)** adds optional
  contact shadows. Low and High trace rays against visible depth only.
  Off is the default.
- **Graphics Quality > Environment reflections** uses screen depth and
  a 3D cache of nearby surfaces. **Path tracing (DirectX 12)** adds
  indirect lighting from recent views on Low (one bounce) and High
  (two bounces). Both options start off. Restart after changing them.
- **Full (scene lighting, 3 bounces)** loads level geometry, materials
  and lights from your game files while you play. It traces six paths
  per lighting sample with up to three bounces, shadows and off-screen
  reflections. It uses DXR 1.1 when available and a slower compute
  fallback otherwise. The original game still draws the main image.
  Full can reduce frame rate substantially. Try 1× scale first.
  See [lighting options and limitations](docs/LIGHTING.md).
- Reduced graphics memory use with temporal upscaling. The Low Power
  preset and a 30 FPS menu limit are available for lighter systems.

## Reporting a problem

Please open an issue with the **Bug report** template. It asks for:

- your CPU, graphics card, driver version, Windows version and screen
  resolution/refresh rate;
- your `TheDarkness.pc.toml` (settings, in `Saved Games\Estacado`) and what
  you did when the problem happened;
- the `logs` folder (launcher: **About**, then **Logs**; usually
  `%LOCALAPPDATA%\Estacado\logs`, or next to `TheDarkness.exe` in a portable
  copy): `runtime_crash.log` and any `TheDarkness_fatal_*.dmp` and
  `TheDarkness_stall_*.dmp` files.

For a visual glitch, press **F9** while it is on screen: the game saves a
screenshot and a small text file describing that frame in
`Saved Games\Estacado\screenshots`; attach both. For input or other
problems without a crash, create an empty file named `session_log.txt` next
to `TheDarkness.exe`, play until the problem happens, and attach the
`session_*.log` it writes in the `logs` folder.

Never attach game files (disc images, extracted files) to an issue.

## Building from source

See [BUILDING.md](BUILDING.md). In short: one script checks your game files,
recompiles your own `default.xex`, builds the runtime and packages it.

## Legal

- **Unofficial.** Estacado is a fan project. It is not affiliated with,
  endorsed or sponsored by 2K Games, Take-Two Interactive, Starbreeze
  Studios, Top Cow Productions or Microsoft.
- **Trademarks** belong to their owners. *The Darkness* and related names are
  trademarks of their respective owners; *Xbox* and *Xbox 360* are trademarks
  of Microsoft. They are used here only to name the game this project works
  with.
- **No game data.** Neither this repository nor its releases contain any of
  the game's data: no textures, models, audio, video, text or other files
  from the disc.
- **What the download contains.** `TheDarkness.exe` contains the game's
  program code in translated form: the original PowerPC code converted into
  native code by static recompilation. It does nothing on its own. It needs
  your own, legally obtained copy of the game, which the launcher checks and
  prepares on your computer. The game's files and everything made from them
  (extracted files, shader caches, saves) stay on your computer: do not share
  them.
- **Non-commercial.** This project is free. It sells nothing and accepts no
  donations or sponsorships.
- **Local game media.** The launcher displays the title and portrait and
  plays menu music from each player's own game files. The artwork, movies
  and audio are excluded from the download.
- **Licences.** Our source code is released under the MIT licence
  ([LICENSE](LICENSE)). The licence covers the source code of this
  repository only: it does not cover the game *The Darkness* or anything
  derived from it, such as the game's files or its recompiled code.
  Third-party components keep their own licences
  ([THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)).
- **Rights holders** with a concern about this project: please open an issue
  and we will respond.

## Credits

- [djanice1980](https://github.com/djanice1980): the bloom fix at higher
  internal resolutions (the cause in
  [#11](https://github.com/invinceble55-wq/Estacado/issues/11), the fix in
  [#15](https://github.com/invinceble55-wq/Estacado/pull/15) and
  [Estacado-ReXGlue #1](https://github.com/invinceble55-wq/Estacado-ReXGlue/pull/1)),
  the Quit game button, and the idea of keeping saves outside the program
  folder ([#7](https://github.com/invinceble55-wq/Estacado/issues/7)).
- [blax434-ctrl](https://github.com/blax434-ctrl): the patient testing that
  found the cause of the black dots and flickering squares
  ([#16](https://github.com/invinceble55-wq/Estacado/issues/16)).
- The [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) and the
  [Xenia](https://github.com/xenia-project/xenia) project, whose work this
  port's system and graphics layer builds on.
- [XenonRecomp](https://github.com/hedge-dev/XenonRecomp) (hedge-dev).
- Upscaling: NVIDIA DLSS (NVIDIA DLSS SDK, used under the NVIDIA RTX SDKs
  License; this product uses NVIDIA DLSS - NVIDIA, GeForce RTX and DLSS are
  trademarks of NVIDIA Corporation), AMD FidelityFX Super Resolution 3.1 and
  Intel XeSS. Their runtimes are separately licensed binaries
  (`licenses/`), not covered by this project's MIT licence.
- SMAA (Jimenez et al.), AMD FidelityFX FSR 1 and CAS, Dear ImGui, SDL, and
  the other libraries listed in
  [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
