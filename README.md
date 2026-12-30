# TorX Helix Run

For the Windows prototype, download and extract the Windows x64 ZIP from the GitHub Releases tab, then run `HelixRun.exe` inside the extracted folder. A local source build places the executable in `Play`. Use the arrow keys to choose a runner and mode, then press Enter. Use the approaching rod and its sound cue to judge timing. Press **Space or A to jump** over amber or **Down or B to duck** under cool white. Press V for first person. The [controls and Quest guide](Play/Read%20me.txt) covers the other inputs.

The PC build has one local player, five selectable runners, three AI behavior profiles and three modes. All competitors face the same rods. After the opening bars, each round varies the spacing, jump and duck sequences, and special hazards. A seventh miss eliminates a runner. Knockout ends once at most one remains, Practice carries on with the last survivor, and Solo runs without opponents. The design uses an original industrial arena, characters adapted from the supplied sheets, score display and effects.

Press **C** on the Windows menu to toggle a slow-motion preview. Press **Z** for a facial close-up. Use **Left / Right** to switch between [Seven](Captures/Seven.png), [GV](Captures/GV.png), [Goose-Black](Captures/Goose-Black.png), [jICE](Captures/jICE.png) and [xtina](Captures/xtina-preview.png). Each preview uses the same geometry, suit textures and poses as the race. The illustrations show all five together. Each competitive round has four lanes.

A missed obstacle [knocks the runner back](Captures/Impact.png) by 1.24 metres along the spiral. The loss lasts for the rest of the round. [After six hits](Captures/Trailing.png), a runner is 7.44 metres behind their starting alignment. The camera pulls back, and each runner meets the same rod at their own time. Follow the rods in your lane. A new run resets every lane.
 
## Desktop graphics

F2 opens and closes the graphics panel and pauses active play. F3 cycles scene resolution between 100%, 75% and 50%. F4 switches floor reflections, F5 toggles bloom at full resolution and F6 switches VSync. F7 toggles zoom effects, camera shake and [speed streaks](Captures/Speed.png). F8 toggles ray-traced shadows on the deck. F9 toggles fast approximate anti-aliasing. The Windows shader also filters the lane dividers as they become smaller than a pixel. Turn those off first if the new lighting costs too many frames. A brief pulse marks each whole metre per second starting at 7 m/s. The amber rails carry traveling bands of blue and green light that reflect on the deck. The headset skips shake and screen streaks. The chase camera eases both ways even with effects off. The visor skips zoom effects. Settings last until exit. The desktop build prefers the hardware adapter reporting the most dedicated video memory. OpenXR chooses its own adapter.

## Gameplay sound

M toggles all sound. N toggles the supplied synthwave soundtrack independently. It loops at the cut point and dips slightly for warnings, hits and eliminations. The arrows on the rods tell you which move to use. Two soft taps signal a jump and a low buzz signals a duck. A clean pass makes a brief rush of air. The seventh miss triggers the supplied KO recording. It plays louder for the player or a round-ending elimination. Charged rods and shock impacts each use a rotating set of three cuts from the supplied electricity recording.

 Two soft taps call for a jump. A short rush of air follows takeoff. A single low buzz calls for a duck. The occasional [charged bar](Captures/Speed.png) adds an electrical crackle, bright arcs and reflected blue light. Contact triggers a [shock reaction](Captures/Shock.png) with a heavier zap and blue-white arcs that travel along the limbs as the runner recoils. The charge fades over 0.82 seconds, with the last arcs visible after the rod passes. First person shows the charge on the forearms. On an ordinary hit the runner loses balance and takes a recovery step. A new jump or duck takes priority. The arrows, timing, scoring and knockback rules stay the same. The mix lowers background detail around those warnings. Boot impacts follow the animation cycle, with separate sounds for landings, passing rods and impacts. The Windows build uses X3DAudio for positions and a mastering limiter where available. The 48 kHz bank combines original Sound-generated music, industrial ambience, boot, crash, electrical and pneumatic effects with custom synthesis, EQ and room reflections.

## Earlier performance checks

The earlier desktop test used the GeForce GTX 1660 Ti Max-Q. For 4K output at a target of 60 FPS, use the Performance launcher. In 180 offscreen frames it averaged 63.6 FPS with a 1080p scene. Native 4K averaged 32.3 FPS. Default 1080p averaged 64.3 FPS. These results exclude display presentation and VR streaming.

## Choose a build

| Entry point | What runs |
| --- | --- |
| `HelixRun.exe` in the Windows release ZIP | Direct3D 11 at 1920 × 1080 with XAudio2, X3DAudio and XInput |
| [4K Performance](Play/4K%20Performance.cmd) | 1920 × 1080 scene upscaled to 3840 × 2160, native 4K HUD, bloom off |
| [Native 4K](Play/4K.cmd) | 3840 × 2160 scene and HUD |
| [720p](Play/720p.cmd) | 1280 × 720 for lower powered PCs |
| [Quest Link](Play/Quest%20Link.cmd) | Experimental stereo PC VR through OpenXR. Requires the Windows PC, an active runtime, headset and Touch controllers |
| [Unreal Engine project](TorxHelix/TorxHelix.uproject) | C++ source for UE 5.6. See [editor setup and content generation](TorxHelix/README.md) |

The executable uses a separate Windows renderer. It shares the C++ rules, timing, animation, course, VR signage and sounds with Unreal. The UE project builds its content on the first editor launch. Unreal Editor was unavailable during development here, so the UE module, generated assets, ray tracing, lighting and packaging need validation. No standalone Quest APK is included. Head tracking, physical feedback and spatial playback have not been checked on actual controllers or a headset.

## Look and design

* [Game design document](Design/Helix%20Run%20-%20Game%20Design.docx) covers scoring, movement, rival behavior, pacing and acceptance tests. The [supplied video](https://www.youtube.com/watch?v=Oi5jWuJHZUo&t=6s) informed the shared crossing and late-game pressure.
* [Arena concept](Art/Helix-Run.png) and [runner concepts](Art/Runners.png) set the visual target. [Art direction](Art/Direction.md) includes the built-in image generation prompts. The in-game runners use the supplied sheets for portraits and surface detail on articulated meshes. The leg solver, counter-rotation of the shoulders, jump extension, crouch and landing are procedural. The cape and ponytail follow the stride. The latest build blends 15 captured takes with these controls. See the [take assignments](TorxHelix/Motion/README.md) and [editable GLB rigs](TorxHelix/Rigs). Each rig includes six facial blendshapes. The running game also simulates fabric around the waist, Goose-Black’s cape and jICE’s ponytail. Close-ups use more hair strands and finer facial geometry. Hair ribbons and projected sheet textures still show seams at some angles.
* [Jump](Captures/Jump.png), [duck](Captures/Duck.png), [desktop first person](Captures/FirstPerson.png) and [native 4K](Captures/Helix-4K.png) are actual Windows renderer frames from scripted play. [Visor layout](Captures/VisorRun.png) is a flat simulation of the lighter stereo layout.
* The wet deck reflects sparks, rail lights and electric arcs. A roughness-aware mirror pass uses simplified lighting, while local electrical spill dims in shadow. The Windows renderer traces rays from the deck to the main spotlight using 12 capsule shapes per runner and one per rod. These move with the animation. This analytic shader runs on Direct3D 11. The directional light still uses a shadow map. The Unreal profile enables hardware ray-traced shadows on supported DX12 systems. The headset skips these extra shadow passes.
* [Three.quarks effects](TorxHelix/Effects/README.md) include rail sparks, showers from rack vents, cool droplets, and electrical bursts. A growing discharge connects the rod to a runner, travels from the struck limb, forks across the suit and briefly spreads over the wet surface. Neither sparks nor light effects change the hit window.

## Earlier integrated GPU checks

Direct3D 11 on an AMD Radeon RX Vega 10, 180 measured frames per preset after 12 warm-up frames. The benchmark runs the opening chase camera and HUD offscreen with one frame in flight and waits for GPU completion. It excludes presentation, headset streaming and extended thermal load. These short tests cannot establish sustained frame rate on a display.

| Preset | Mean frame time | 95th percentile | Mean FPS equivalent |
| --- | ---: | ---: | ---: |
| Native 4K | 34.98 ms | 37.04 ms | 28.6 |
| 4K Performance | 12.60 ms | 14.10 ms | 79.4 |
| 1080p | 12.38 ms | 13.88 ms | 80.8 |
| 720p | 8.02 ms | 9.31 ms | 124.7 |

The five runners passed texture-coordinate and material checks across 720 poses. Additional checks covered the sixth and seventh hits, perfect clears across 15,000 obstacles, held ducking, ties, score reset and both multiplayer-style endings. AI results matched at 24 and 144 simulation steps per second across 200 seeds. Both mesh detail levels passed 1,500 frames of index and finite-value checks each. The game also rendered a 3840 × 2160 frame and exercised a hidden Windows swap chain and simulated visor. None of these measurements is an Unreal or headset benchmark.

## Rebuild on Windows

Use an x64 Visual Studio Developer PowerShell with the Windows SDK and MSVC C++17. From this folder run `./Desktop/Build.ps1 -RunTests`. Close the executable first. The script rebuilds the included [Khronos OpenXR SDK 1.1.67](https://github.com/KhronosGroup/OpenXR-SDK/releases/tag/release-1.1.67) loader and application offline. Third-party notices are in Play. BuildWork holds temporary output. The benchmark source is [Tests/Benchmark.cpp](Tests/Benchmark.cpp). To benchmark after building, run `./Tests/Measure.ps1` from the same shell.
