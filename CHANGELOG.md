# Changelog

## 0.16.1 (pre-release)

- Choose where to extract your disc on Windows or Proton. The launcher
  checks free space at the destination and stages the installation there.
- Select Portable during setup or convert an existing installation from
  Profiles & saves. Local paths follow the folder when you move it.
  The native Linux player also recognises the portable.txt marker.
- Direct3D 12 and Vulkan can load supported high-resolution colour and depth
  surfaces without an intermediate copy. Other formats keep the original path.
- Preserve fractional mouse movement and smooth very slow right-stick turns.
- Reduce grain from Automatic HD textures, protect likely normal maps in
  every preset and add launcher controls to open and rescan the pack folder.

## 0.16.0 (pre-release)

- Added native PC Settings pages to the title and pause menus. The full
  Windows panel remains available separately.
- Added Photo Mode to Pause and a dual stick click shortcut. Camera movement
  now updates scene visibility and shows the complete player model when
  detached. The paused world stays frozen during framing and capture.
- Added native Linux settings for the Vulkan player, including session
  overrides and a saved profile. Vulkan Photo Mode supports movement, zoom
  and clean screenshots.
- Improved lighting continuity on grazing surfaces in Full path tracing,
  with depth-checked reuse of static light and a smaller light buffer at 4K.
- Added optional 4x Detail for eligible Auto HD textures on DirectX 12.
  The texture worker adjusts local contrast once before upscaling and
  keeps the original distant mip levels. Existing modes keep their
  previous behavior.

## 0.15.2 (pre-release)

- Fixed a repeating flash on distant surfaces such as the road in Chinatown
  when using Full path tracing with temporal anti-aliasing or DLAA on
  DirectX 12. Lighting now follows the same subpixel offsets as scene depth.
  No settings changes are needed.
- Avoided extra ambient occlusion rays on fully relit surfaces when
  rounding made the lighting weight fall just below one.
- The native Linux package carries the updated version and changelog.
  Vulkan keeps the original lighting.

## 0.15.1 (pre-release)

- Fixed flat, soft surfaces with **Path tracing > Full** on DirectX 12.
  Plaster, wood and road markings now retain fine detail from the original
  material or Auto HD while keeping the traced lighting and reflections.
  This applies at 1×, 2× and 3× resolution scale.
- Skipped redundant screen-space occlusion rays on pixels where the traced
  lighting fully replaces the original shading. The path count, bounce limit
  and reflection settings are unchanged.
- Vulkan and native Linux keep the original lighting. No settings changes
  are needed.

## 0.15.0 (pre-release)

- Added an experimental native Linux x86-64 player with Vulkan, a game
  folder picker, a separate save profile, gamepad and keyboard controls,
  mouse aiming, resolution and frame limits. Use `--steam-deck` to request
  1280×800 and a 40 FPS cap. The Proton package remains available.
- Fixed a launch failure when the Windows player could not find the game
  chosen in Settings under Proton (#46). Play and Safe mode now pass the
  selected executable path. The Linux helper can show a desktop message
  when the Proton runner or package files are missing.
- Added **Path tracing (DirectX 12) > Full**. It builds scene data from the
  player's own files for shadows, off-screen reflections and indirect light
  with up to three bounces. DXR 1.1 acceleration and a compute fallback are
  included. Lighting options remain off by default.
- Improved Vulkan scheduling at 3× scale, high-resolution memory handling
  on constrained drivers, multisample format checks and shader validation.
- Fixed packed vertex decoding for animated geometry. Updated Russian
  translations for graphics options.

## 0.14.0 (pre-release)

- **Graphics Quality > Graphics API** now offers experimental Vulkan in the
  launcher and in-game PC Settings. Restart after switching. Automatic
  keeps DirectX 12. Use Safe mode if the game fails to start.
- Vulkan reuses compiled pipelines and batches work at higher resolutions.
  Automatic internal scale starts at 1x. Select 2x or 3x (4K at 16:9)
  explicitly on compatible hardware. Keep DirectX 12 for HD textures,
  advanced lighting, upscaling and frame generation. Your choices are saved.
- Corrected bloom sampling with ultrawide Fill at 2560x1080 (#44) and
  Cyrillic text in Russian achievement notifications (#45).
- Fixed packed texture mip handling and improved shutdown of worker threads.

## 0.13.0 (pre-release)

- **Automatic HD textures** are available in **Graphics Quality** in the
  launcher and under **Options > PC Settings** in the game. Start with
  **2x**. Try **4x** for more close-up detail if you have graphics memory
  to spare. Restart after changing this setting. The default is **Off**.
  A small neural network upscales eligible opaque surfaces locally as you
  play. No texture pack or internet connection is needed.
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

## 0.12.0 (pre-release)

- **Photo Mode now pauses gameplay.** Press **F6** in play or select
  **Options > PC Settings > Photo Mode on resume** while paused and
  return to play. Move with WASD, change height with Q/E and drag the
  right mouse button to look. On a controller use both sticks and the
  shoulder buttons. Use **Near clip** to cut away nearby objects,
  including weapons. This can also hide parts of the environment.
  Adjust the lens, focus, depth of field, filter, exposure, saturation,
  contrast and vignette. **Save photo** or **F12** writes a BMP to your
  screenshots folder. Press **F6** or **Back** to resume. Moving beyond
  the original view can reveal missing geometry.
- Under **Graphics Quality**, **Environment reflections** uses screen
  depth and a 3D cache of nearby surfaces. **Path tracing (indirect light)**
  samples light from this cache with one bounce on Low and two on High.
  Both are experimental, off by default and require a restart. They can
  reduce performance. The cache only knows surfaces seen recently, so
  reflections can have gaps and moving objects can leave trails. The
  game still uses its original renderer for the main image.
- **One-click Windows updates** are available for future compatible
  releases. Install 0.12.0 manually once when upgrading from an older launcher.

## 0.11.0 (pre-release)

- Open **Options > PC Settings** at the title or while paused. Adjust
  frame limits, display, graphics, audio and controls there. The launcher
  and the in-game panel share settings. Some changes require a restart.
- Press **F6** during gameplay, or pause and select **Options > PC
  Settings > Photo Mode on resume**, then return to play. The camera
  runs live. Choose a safe spot because enemies can still move.
  Move with WASD, change height with Q/E and look by dragging the right
  mouse button. Use the sliders to move with a controller, adjust the lens,
  change focus and depth of field, or tune filters, exposure, saturation,
  contrast and vignette. **Save photo** or **F12** writes a BMP to the
  screenshots folder under your user data. Press **F6** to return to play.
  Camera travel is limited to the nearby scene. Moving behind a wall
  or turning far from the original view can reveal missing geometry.
- **Performance / Frame Rate** adds experimental frame generation.
  Leave it off or try 2x on supported GeForce RTX 40 and 50 cards.
  3x and 4x need compatible RTX 50 hardware. Restart to apply.
  Extra displayed frames do not speed up the simulation. Fast movement
  can smear HUD elements and subtitles.
- **Graphics Quality > Ray tracing (screen-space AO)** adds optional
  contact shadows. Low and High trace rays against visible depth only.
  Off is the default. This effect does not trace reflections or account
  for objects outside the view.
- Reduced graphics memory use with temporal upscaling. The Low Power
  preset and a 30 FPS menu limit are available for lighter systems.

## 0.10.0 (pre-release)

- Added optional six-channel PCM output for 5.1 systems (#34). Enable it in
  Audio and restart. Stereo remains the default and fallback.
- Added 60 and 120 world updates per second as experimental options. The
  original 30 remains the default. Thanks to twisted89 for #43.
- Added a Linux x86-64 package with a native launcher for Proton (#39).
  The player uses Direct3D 12 through VKD3D-Proton.

## 0.9.9 (pre-release)

- Fixed a startup crash when Windows cannot open the playback device (#32).
  The mixer runs silently until the next launch.
- Removed duplicate English action words from keyboard prompts on the two
  recognized Russian game builds (#28). Thanks to BorisThoris for the
  encoding fix and expanded prompt tests (#41).
- Setup now shows the actual ISO extraction destination, including portable
  installs. Corrected the installation and update instructions (#36).
- Added a warning about the persistent effects of Give All (#30) and
  instructions for comparing texture IDs across runs (#35).

## 0.9.8 (pre-release)

- **Temporal upscaling** ([#23](https://github.com/invinceble55-wq/Estacado-The-Darkness-Recomp/issues/23), [#3](https://github.com/invinceble55-wq/Estacado-The-Darkness-Recomp/issues/3)): settings
  `graphics.upscaler` (off, dlss on NVIDIA RTX cards, fsr, xess; the player
  package ships nvngx_dlss.dll, amd_fidelityfx_dx12.dll and libxess.dll as
  separately licensed binaries with their licences; the launcher shows the
  NVIDIA DLSS attribution on its start screen and in About) and `graphics.upscale_mode` (native, quality 1.5x, balanced
  1.7x, performance 2x, ultra_performance 3x of the internal resolution).
  Unlike the shelved scene TAA it works on the finished frame: at the title's
  final composite the scene is drawn jittered and its depth and camera motion
  are kept; the frame right after the composite draw (no HUD yet) is copied;
  at the swap the SDK upscales that HUD-less frame (display-ready colour) and
  the HUD and subtitles (pixels where the finished frame differs from the
  HUD-less one) are laid over it filtered spatially, so they never smear. An
  upscaler that can't start leaves the frame as with Off (never the scene
  TAA). The runtime maps the two settings to ReXGlue's `graphics_temporal_aa`
  and `graphics_upscale_mode` (`RuntimePcConfigWithUpscaler`).
  Two colour faults of the shared jitter path, found in pre-release testing
  and fixed before 0.9.8 shipped (they also affected the shelved scene
  TAA): (1) the scene render target was learned from the LAST colour
  resolve into the scene texture of a frame; with the Darkness out, and in
  the title menu, a post-process on another surface copies back into that
  texture, so the next frame jittered that post-process's depth-tested
  passes, the colour grading among them: red and green casts alternating
  frame to frame. Now the first resolve of the frame wins. (2) The jitter
  moved the D3D12 viewport, which left the last pixel row and column
  uncovered (stale render-target content that the upscalers smeared into
  bright streaks along the right and bottom edges); it is now an NDC offset
  in the system constants. New check `scripts/check-upscaler-colour.ps1`
  (street with the Darkness and every power, title menu; every upscaler
  and mode against native) is part of the release gate.
- **Cheats**: the developers' god mode and give-all impulse commands
  (`cheats.god_mode`, `cheats.give_all`), let through their shared retail
  gate stub only at those two call sites; god mode is kept equal to the
  setting through the character's state bit 0x200 (the death routine is
  skipped by that bit). Achievements unlock as usual while cheats are on.
- GPU PGO profile retrained (`config/pgo/rexgpu-v529.profdata`).

## 0.9.7 (pre-release)

- **Crash in the cemetery fixed** ([#25](https://github.com/invinceble55-wq/Estacado-The-Darkness-Recomp/issues/25)): the dump showed
  `std::bad_alloc` while opening a game file. The runtime's file system copied
  every opened game file into memory whole (the voice archive
  Streamed_Vo.xwc is 424 MB and the animation archive All.xac 204 MB; the
  Chapter 1 opening alone opens them 9 and 11 times). Open files now keep a
  host handle and are read at explicit offsets on demand, outside the file
  system lock.
- **Late voice lines**: probably the same cause (each open of the voice
  archive read all 424 MB before the line could play); opens are now instant.
- **Blinking prompt fixed** ([#18](https://github.com/invinceble55-wq/Estacado-The-Darkness-Recomp/issues/18)): keyboard keycaps replace the
  controller icon textures once per frame; a newly loaded or reloaded icon
  texture drew the controller icon for its first frame. The keycap is now
  shown from the load itself.
- **Achievements** ([#22](https://github.com/invinceble55-wq/Estacado-The-Darkness-Recomp/issues/22)): in-game "Achievement unlocked" toast
  (setting `general.achievement_notifications`, live); unlocks stored in
  `content/achievements/545407EE.toml` in ReXGlue's format
  (`[unlocked.<id>] filetime = ...`), migrated from and still mirrored to the
  legacy `content/545407EE/Profile/achievements.txt`.
- **Update check** ([#24](https://github.com/invinceble55-wq/Estacado-The-Darkness-Recomp/issues/24)): the launcher reads the public release list
  once in the background and offers the release page of a newer version; can
  be turned off in About (`launcher_prefs.toml`).
- **Interface languages from files**: `languages/<code>.toml` (English text ->
  translation) for the launcher and the F1 overlay, chosen automatically
  from the Windows display language or by hand in the launcher; Russian
  (`languages/ru.toml`) is the first. `scripts/extract-ui-strings.py
  --missing` lists texts a language file lacks.
- GPU PGO profile retrained (`config/pgo/rexgpu-v525.profdata`).

## 0.9.6 (pre-release)

- **Black dots and flickering squares fixed**
  ([#16](https://github.com/invinceble55-wq/Estacado/issues/16)): the
  reporter's tests showed that they follow the extra glow smoothing that
  0.9.1 to 0.9.5 add above internal scale 1x, not the MSAA mode. That
  smoothing ran inside the game's glow shaders: a modified version of each
  glow shader rebuilt the console-resolution glow from the higher-resolution
  images while it drew. Now the game's own, unmodified glow shaders read
  console-size copies of the glow images: before a glow pass or a glow
  composite reads a higher-resolution image, each console pixel is averaged
  from its block of high-resolution pixels into a separate image in its own
  video memory, and the graphics card filters that image as the console
  does. The result is the same smooth glow, at the same speed. Thanks to
  [@blax434-ctrl](https://github.com/blax434-ctrl) for the patient testing
  that found the cause.
- New setting *Settings > Graphics Quality > Glow reconstruction*
  (`graphics.glow_reconstruction`): **On** (the default) is the new glow,
  **Off** the 0.9.0 glow (a little banding in bright flashes), as a fallback
  if the glow looks wrong on your graphics card; it applies at once. Settings
  files from the #16 test builds with *Test A* (`dedicated`) are updated to
  `on` when the game starts; a choice of *Off* stays.
- The 0.9.1 to 0.9.5 smoothing shader is no longer used by the game.
- **Speed:** the same as 0.9.5 at internal scales 1x to 4x (Chinatown street
  on the test PC, arrival and heaviest view, native, 1080p and 4K output,
  motion blur on and off: within 1.5%).
- **Building from source:** the repository now includes the GPU optimization
  profile the release is built with (`config/pgo/rexgpu-v519.profdata`), so
  builds from source match the release's speed.

## 0.9.5 (pre-release)

- **Black dots and flickering squares**
  ([#16](https://github.com/invinceble55-wq/Estacado/issues/16), probably
  also [#20](https://github.com/invinceble55-wq/Estacado/issues/20)): they
  come with the game's own switch from 4x to 2x anti-aliasing. Every frame
  the game takes the slowest of its last 10 frames: below 32 FPS it switches
  to 2x MSAA (2 screen tiles instead of 3), and only above 38 FPS does it
  switch back. The console did this to save graphics time on heavy frames;
  on PC the game reads its graphics card as fully busy every frame, so a
  loading hitch is enough to drop to 2x, a capped 30 FPS stays there, and a
  menu at 37.5 FPS (half of a 75 Hz refresh) never gets back above 38. In a
  two-minute test at 40 FPS the game switched 19 times, mostly around
  loading. New setting *Settings > Graphics Quality > Multisampling (MSAA)*
  (`graphics.msaa_mode`): **Always 4x** (the default) keeps the console's
  normal quality all the time, *Automatic (game)* is the game's own switch,
  *Always 2x* always uses the 2x mode; it applies at once. The game's choice
  is replaced where it hands it to its renderer (a checked hook on the
  renderer's option call); the frame-rate measurement itself is untouched.
- **2x mode:** whenever the game draws a frame in 2x, the bloom fix leaves
  out its extra smoothing of the glow (the setup the reporter's tests showed
  clean); the glow can then show some of the 0.9.0 banding.
  `draw_resolution_scale_native_grid_2x_msaa_filters = true` keeps the
  smoothing there for comparison.
- **The 0.9.4 glow change is undone:** the glow passes render on the
  console's grid again, as in 0.9.2 to 0.9.3.1. Drawing them at the internal
  resolution made the dots worse on the reporter's card and cost 3 to 9% GPU
  time at 3x and 4x. Settings files with the 0.9.4 rules are updated when the
  game starts.
- **Speed:** Always 4x is the console's normal mode, and on PC it is also the
  faster one above internal scale 1x: here the game's 2x mode needs about
  twice the graphics time (Chinatown street on the test PC, arrival and
  heaviest view: 1440p at 2x 209 / 160 FPS in 4x against 125 / 98 in 2x; 4K
  at 3x 112 / 105 against 56 / 44; 4K at 4x 65 / 62 against 32 / 25). So a
  card that dipped below 32 FPS once could get stuck at half its frame rate
  with the game's own switch. At 1x the 2x mode is about 10% faster (fewer
  screen tiles to process). Against 0.9.4, frame rates are unchanged at 1x
  and 2x and 3 to 7% higher at 3x and 4x (both run orders).

## 0.9.4 (pre-release)

- **Black dots and flickering squares above internal scale 1x** on some
  NVIDIA RTX 20 and 30 series cards
  ([#16](https://github.com/invinceble55-wq/Estacado/issues/16), probably
  also [#20](https://github.com/invinceble55-wq/Estacado/issues/20)): the
  bloom fix drew the glow passes (downsample and blurs) at the console's
  resolution inside the scaled frame. Those console-resolution images share
  video memory with the game's scaled image, so parts of the image were
  copied between the two resolutions every frame, in menus and gameplay,
  most of all while the game uses its 2x anti-aliasing (it switches from 4x
  to 2x when the frame rate drops). Of the four test switches in 0.9.3, only
  turning the bloom rules off removed the dots on the reporter's card; the
  test PC never showed them. The glow passes now render at the internal
  resolution and sample with the console's footprint, so nothing is copied
  between resolutions, and the glow stays smooth (main-menu glow at 2x:
  banding index 0.395, against 0.378 in 0.9.3.1 and 0.457 without the
  bloom fix; lower is smoother). Settings files with the 0.9.2 to 0.9.3.1
  rules are updated when the game starts; the old rules can still be set
  by hand for comparison.
- **Speed:** at internal 2x the frame's GPU time is 1 to 3% lower than in
  0.9.3.1 (the copies are gone); at 3x it is about 3% higher and at 4x about
  6 to 9% higher, because each glow pass now covers 9 or 16 times as many
  pixels as on the console and reads its source with the console's footprint
  (Chinatown street on the test PC, 1080p to 4K, both run orders).

## 0.9.3.1 (pre-release)

- **Launcher settings with the session log:** the optional session log
  (`session_log.txt` next to `TheDarkness.exe`) also took the output of the
  settings actions the launcher runs in the background (reading and saving
  settings, presets), so while the file was there the launcher showed every
  setting empty and the key bindings as "(none)" (0.9.2 and 0.9.3; the game
  and the settings file were not affected). The session log now covers game
  starts only.

## 0.9.3 (pre-release)

- **Dark triangles on characters under lamps** (Jenny's shoulder,
  [#6](https://github.com/invinceble55-wq/Estacado/issues/6)): the lamps that
  cast shadow maps rebuild each receiver's position from the resolved scene
  depth at the pixel centre, but a depth resolve of 2x MSAA copies one sample,
  a quarter pixel away. On surfaces at a steep angle to the camera that put the
  receiver behind the surface by about the shadow bias, so whole triangles
  shadowed themselves. Depth resolves of 2x MSAA buffers now store the mean of
  both samples where the pixel lies on one surface with its neighbours
  (`resolve_depth_pixel_center`, on); silhouettes keep the sample. The
  shadow pass's constant polygon offset is also applied as the absolute
  depth offset it is on the Xbox 360 (`d3d12_absolute_polygon_offset`).
- **Low latency (new, on by default):** with VSync the game stays at most two
  frames ahead of the display (frame queue 2, the wait ends half a frame
  before the awaited present): 144 Hz VSync at 144 FPS 24.9 -> 16.8 ms input
  to display in the Chapter 1 ride; no change at 60 FPS; off without VSync.
  *Settings > Performance / Frame Rate > Low latency*
  (`display.low_latency`).
- **Widescreen on 16:10 and 4:3 screens:** the bloom rules follow a taller
  guest mode (1280 x 800, 1280 x 960) with *Fill wide and tall screens* on
  ([#17](https://github.com/invinceble55-wq/Estacado/pull/17), thanks David
  Janice).
- **Installed copies:** logs, crash reports, the session log, language packs,
  an extracted disc image and the game-location file go to
  `%LOCALAPPDATA%\Estacado`, so copies under read-only folders work; a portable
  copy (`portable.txt`) keeps everything in its folder; packs and game
  locations set up by earlier versions are still found
  ([#19](https://github.com/invinceble55-wq/Estacado/pull/19), thanks David
  Janice).
- **"Settings unavailable" in the launcher** shows Windows' own reason when
  `TheDarkness.exe` cannot start, and what to do.
- **Bug reports:** session logs name the graphics card and its driver; a
  startup line `REX_GPU_TEST_SWITCHES` lists the GPU test switches in use.
- **Test switches for picture problems on some graphics cards**
  ([#16](https://github.com/invinceble55-wq/Estacado/issues/16),
  [#20](https://github.com/invinceble55-wq/Estacado/issues/20)):
  `d3d12_conservative_sync = true` puts a full GPU barrier before and after
  every clear, copy, dispatch, resolve and draw (slow; tells missing
  synchronisation apart from other causes); native-grid rule strings without
  the bloom rules turn the bloom fix off;
  `d3d12_render_target_uncompressed = true` creates single-sample colour
  render targets with simultaneous access, which keeps the graphics card from
  compressing them; `d3d12_transfer_stencil_clear_by_draw = true` (with the
  existing `depth_transfer_not_equal_test = false`) clears the stencil of
  depth buffer copies by drawing instead of a rectangle clear. The startup
  line `REX_GPU_TEST_SWITCHES` lists them. Developer diagnostic
  `d3d12_debug_gpu_spin` (off) delays every frame's GPU work to emulate a
  slower graphics card.
- ROV path (Intel): pixels rejected by depth/stencil, alpha test or alpha to
  coverage no longer count towards occlusion queries.
- GPU code built with a profile retrained on the current code
  (`config/pgo/rexgpu-v496.profdata`).

## 0.9.2 (pre-release)

Hotfix for regressions in 0.9.1
([#16](https://github.com/invinceble55-wq/Estacado/issues/16)).

- **Controller with *Keyboard / mouse* off:** 0.9.1 answered the game's
  "is a controller connected?" with no until a state poll had chosen a pad,
  and the game polls only connected controllers, so a controller worked only
  while keyboard and mouse were on. The answer now comes from the connected
  pads (the active one first, else the lowest connected port).
- **Bloom with motion blur on at 2x/3x/4x internal resolution:** shimmering
  squares and ripples in menus and gameplay and banded light flashes in the
  main menu. The final composite of the frame reads the console-resolution
  glow through texture fetch 1; 0.9.1 enlarged it smoothly only for the
  composite shader without motion blur (22FC55CE134777AC), not for the
  motion-blur one (A59B41D0BD79484B). Both have the rule now; settings files
  with the 0.9.0 or 0.9.1 rules are upgraded when the game starts. Main menu
  flash at 2x, motion blur on: the share of the brightness change made in the
  steepest tenth of rows fell from 0.27 to 0.19, the same as with motion
  blur off.
- **Button prompts with a controller:** mouse sensor jitter and small
  stick-mode mouse deflections switched the prompts to keyboard keys; now
  only deliberate mouse movement (40 counts within 300 ms) or a stick-mode
  deflection beyond 8000 counts does.
- **Enter acts as the A button** while no key binding uses it, so menus
  confirm with Enter as well as E (Space has been jump since 0.9.1).
- **Back + Start** on a controller opens and closes the in-game settings
  (F1); D-pad or stick, A, LB/RB and B navigate them; the game never sees the
  chord, a lone Start still pauses
  ([#7](https://github.com/invinceble55-wq/Estacado/issues/7)).
- **F9 snapshot** for bug reports: a screenshot plus a one-frame text
  description of the draws (shader hashes, render target, blend, depth and
  scissor state, texture fetch constants, resolves).
- **Opt-in session log:** an empty `session_log.txt` next to
  `TheDarkness.exe` sends the run's log to `logs\session_<date>_<time>.log`.
  New lines for input problems: keyboard focus changes and the first key
  presses (`REX_MNK_FOCUS`, `REX_MNK_KEY`, `REX_SDL_KEY`,
  `REX_INPUT_KEY_DROPPED`) and player 1's controller answer
  (`RUNTIME_INPUT_CAPABILITIES`).
- New release check before every release: keyboard and controller with
  real key presses (Windows `SendInput`, hardware scan codes) and a virtual
  controller (developer switch `DARKNESS_TEST_VIRTUAL_PAD=<port>`): fresh
  settings, keyboard/mouse off with and without a controller, both on, and a
  0.9.0 settings file.
- GPU code built with a profile retrained on the current code
  (`config/pgo/rexgpu-v467.profdata`).

## 0.9.1 (pre-release)

- **Bloom at 2x/3x/4x internal resolution** no longer bands or streaks around
  lights: the glow is made at the console's resolution and enlarged smoothly,
  in both of the game's anti-aliasing modes. By djanice1980
  ([#11](https://github.com/invinceble55-wq/Estacado/issues/11),
  [#15](https://github.com/invinceble55-wq/Estacado/pull/15),
  [Estacado-ReXGlue #1](https://github.com/invinceble55-wq/Estacado-ReXGlue/pull/1);
  fixes [#1](https://github.com/invinceble55-wq/Estacado/issues/1)).
- **Pause menu colours at 2x and 4x** internal resolution: the greenish haze
  over the paused game is gone. The pause menu's colour-grading table was
  drawn at the scaled resolution and read at the console's grid, which only
  lines up at odd scales; it is now drawn at the console's resolution like
  the game's other grading tables
  ([#10](https://github.com/invinceble55-wq/Estacado/issues/10)).
- **No more yellow flashes in the Chapter 1 car ride:** 0.9.0 showed single
  over-exposed yellow frames there (35 to 45 in each 140-second recording of
  the ride at 2x internal resolution); 0.9.1 showed none in four recordings.
- **Controllers on any port:** a controller that Windows, Steam Input or a
  virtual-pad driver puts on a port other than the first now plays as the
  player with the profile, so the profile and saves load and keyboard and
  controller can be switched freely
  ([#8](https://github.com/invinceble55-wq/Estacado/issues/8)).
- **Saves and settings in Saved Games** (`Saved Games\Estacado`), so updates
  never lose progress. The first start in a 0.9.0 folder copies its saves and
  settings there, checks every file and keeps the originals; the launcher can
  import saves from another folder; `portable.txt` keeps everything in the
  game folder. Suggested by djanice1980
  ([#7](https://github.com/invinceble55-wq/Estacado/issues/7)).
- **Other releases of the game** run when they contain the same code (for
  example localised releases): the launcher compares the decrypted
  executable, not the file. Other versions get a plain message and a local
  report ([#9](https://github.com/invinceble55-wq/Estacado/issues/9)).
- The launcher names any file missing from an incomplete extraction, and the
  zip now stores its folders explicitly
  ([#2](https://github.com/invinceble55-wq/Estacado/issues/2)).
- Folders and Windows user names with letters outside the system's code page
  work for settings and saves.
- **Quit game** button in the in-game settings (F1), with a confirmation
  (djanice1980, [#7](https://github.com/invinceble55-wq/Estacado/issues/7)).
- **Key bindings name each button's action** in the game's default controller
  layout, for example *Y button: jump* and *A button: use*, so a key can be
  moved to the action you want
  ([#12](https://github.com/invinceble55-wq/Estacado/issues/12)).
- **Jump is on Space and use on E** by default, as in most PC games (0.9.0 had
  them the other way round). Settings from 0.9.0 get the new keys if those two
  were never changed; keys you chose yourself stay as they are.
- **Button prompts follow your keys:** while you play with keyboard and mouse,
  the game's button icons show the keys you bound (for example *E*, *Space*,
  *Shift*, *LMB*) and prompt texts read like "Press E"; the Xbox buttons come
  back as soon as you use a controller. *Button prompts* in the settings
  (Automatic, Xbox buttons, Keyboard keys) changes this, also during play.
- **Less stutter in new areas on the first play:** the release now carries a
  data-free list of the game's shaders and pipelines: shader hashes, pipeline
  render states and, per shader, which shader of the game's own
  `System\Xenon\ProgramCache.xpc` it is plus the vertex-fetch bindings the
  console's Direct3D patches in (no shader code). At startup the shaders are
  rebuilt from the player's copy, each checked against its hash, and every
  pipeline the list names is compiled in the background, with a small
  progress note. First start with cold caches, spawn to the Chinatown street:
  16 compile waits (170 ms) before, 1 (2 ms) now. Shaders the game creates
  that are not on the list are still found in memory and compiled before
  their first draw when possible
  ([#5](https://github.com/invinceble55-wq/Estacado/issues/5)).
- Developer thread snapshots are no longer written to `logs` at every start.

## 0.9.0 (pre-release)

The first public pre-release. Tested on one Windows 11 PC with an NVIDIA RTX
graphics card; other hardware is untested, so reports are very welcome (see
[Reporting a problem](README.md#reporting-a-problem)).

- Native Windows port of *The Darkness* (Xbox 360, USA/Europe disc) by
  static recompilation, with a Direct3D 12 renderer.
- First start: the launcher takes your disc image or extracted game folder,
  checks that it is the supported version and prepares it.
- Frame rate: Original 30, 60, the display's refresh rate, a custom limit or
  uncapped, with scripted scenes, physics and audio at their original speed.
- Resolution: 1x/2x/3x internal scale or automatic, any output resolution,
  windowed or borderless.
- Anti-aliasing: SMAA (default) or FXAA; AMD FSR 1 or CAS when the image is
  fitted to the screen.
- Keyboard and mouse with native mouse look and rebindable keys; controller;
  field of view.
- Settings in the launcher and in an in-game overlay (F1); presets Enhanced,
  Performance, Original and Steam Deck.
- Motion blur on or off and HD texture packs.
- Languages: the game's five (English, French, German, Italian, Spanish).
- Widescreen for 21:9, 32:9 and 16:10 screens (experimental, off by default).
- Crash reports (log and minidump) in the `logs` folder.
