# Lighting on DirectX 12

Open **Graphics Quality** in the Windows launcher or the game's PC Settings.
Keep **Graphics API** on **Automatic** or **DirectX 12**. Choose a setting
and restart the game. All of these effects start off. The native Linux
player and the Vulkan renderer use the original game lighting.

| Option | What it changes |
| --- | --- |
| Ray tracing (screen-space AO) | Adds contact shading from the depth of visible surfaces. |
| Environment reflections | Combines screen depth with a cache of surfaces from recent views. |
| Path tracing · Low | Two paths, one bounce, using that cache for indirect light. |
| Path tracing · High | Four paths, up to two bounces, using the same cache. |
| Path tracing · Full | Six paths per lighting sample, up to three bounces, direct shadows and reflections against level geometry. Full includes reflections regardless of the separate reflection setting. |

## How Full works

When entering a level the player reads meshes, surface colours and light
sources from your local game files. A background thread builds a spatial
index in memory. The game uses High while loading, and if the level is
unavailable. Changing maps discards the old scene. No lighting pack or
separate texture download is needed.

The tracer can follow rays outside the camera view. It tests alpha cutouts
on supported materials, collects selected animated meshes each frame and
supplements them with visible depth. DirectX Raytracing 1.1 cards can use
hardware acceleration. Other supported DirectX 12 cards use a compute shader
that walks a tree of triangles. Both paths share the same lighting model.

The game still draws the original main image, effects and interface.
Lighting is sampled on a reduced grid. At every resolution scale, Full
uses depth to find nearby samples on the same surface. It combines their
lighting with fine detail from the original full-resolution material,
including eligible Auto HD textures. This keeps texture grain and small
edges visible without tracing extra paths. A 4K frame does not trace six paths
at every output pixel. Translucent effects, unrecognised materials, some
animated objects and geometry absent from the level data can give incomplete
shadows or reflections. Very thin surfaces and fast motion can show noise,
gaps or trails. Camera changes and the first frames of a new area can
briefly change the lighting.

When temporal anti-aliasing shifts the scene by a fraction of a pixel,
the lighting pass accounts for the shift in both directions. Camera rays
use the sample position of the current depth buffer. Reflections and other
depth lookups project back to that same position. This keeps shallow
surfaces such as distant roads from flashing between lighting methods.

In Full mode, lighting on a shallow road can still match its traced
surface when depth rounding moves a hit a few inches along the same plane.
A gap between the ranges of street lamps no longer forces the entire
surface back to baked lighting. Static light samples can reuse the previous
frame when the camera and surface agree. Reuse stops across cuts, depth
changes, photo transitions and level changes. Material detail still comes
from the current frame. Painted lines can shimmer during motion.

## Performance and troubleshooting

- Try Full at 1× internal scale before raising resolution. Lower the scale
  or choose High, Low or Off if frame times or memory usage increase too much.
- The first visit to each level can involve extra CPU work, allocations
  and shader compilation. There is no persistent copy of the level meshes.
- To compare with the original look, turn off all three options and restart.
  If the game won't start, use **Safe mode**.
- When reporting problems, include the level, settings, GPU, driver and a
  screenshot. Include the `WORLD_READY` or `WORLD_UNAVAILABLE` and
  `REX_WORLD_TRACE` lines from the log if available. A value of `dxr=1`
  means hardware acceleration was used. `stride` is the spacing between
  lighting samples, in internal pixels. Please omit personal paths and
  never upload your game data.
