# TorX Helix Run for Unreal Engine 5.6

This is the C++ source project. The editor and a supported Visual Studio C++ toolchain are required to build it. The adjacent Windows prototype is a separate Direct3D executable. The source project has not been built on the authoring PC.

## First launch

1. With Unreal Engine 5.6 and its C++ prerequisites installed, run `./BuildEditor.ps1` in PowerShell in this folder. For a custom install, run `./BuildEditor.ps1 -EngineDir 'D:\Epic\UE_5.6'`. You can also generate Visual Studio project files from the .uproject and build the Development Editor target.
2. Keep the Python Script and Editor Scripting Utilities plugins enabled. Open the editor normally once. The included [startup script](Content/Python/init_unreal.py) imports textures and 30 mono effects and two stereo loops as Drive_00 to Drive_31, plus the supplied stereo Vorbis loop as Race_Music from SourceArt and creates fourteen material packages under `/Game/Helix`. Let import and shader compilation finish. The Output Log should show “TorX Helix Run content ready.” The script skips existing assets to preserve edits.
3. If the log lacks that line, run the startup script from the editor's Python console with `exec(open(unreal.Paths.project_content_dir() + 'Python/init_unreal.py', encoding='utf-8').read())`. Check the Output Log for import errors. Verify M_ArmorLit, M_RackLit, M_Deck, M_Vault and M_Suit0 through M_Suit4 and M_Face0 through M_Face4 before packaging.
4. Press Play in the default Entry level. AHelixMode creates the pawn, course, cameras and HUD at runtime. An empty level before Play is expected. Pick a runner with Left or Right and mode with Up or Down. Enter starts a round. Space jumps, Down ducks, V switches camera, P pauses, R retries, M toggles sound, N toggles music, F7 toggles the speed effects and H toggles rumble. In PIE the editor can consume Escape. Standalone Game passes Escape to the menu.

## Display tests

Use a DX12 GPU and the Windows SM6 target for the high profile. In Standalone Game use `r.SetRes 3840x2160f` and `stat unit`. The Windows profile starts at 67 percent internal resolution with TSR. Check `stat gpu`, reflections, ray tracing availability and the cost of rebuilding the moving mesh. The generated procedural geometry needs hardware and content validation for Lumen. The shadow-casting key, point and spot lights use the project's ray-traced shadows setting on supported hardware. The brighter armor and rack materials have new names so earlier local assets remain untouched. The profile is a tuning starting point. There is no measured performance guarantee.

For PC VR start an OpenXR runtime before opening VR Preview, or use `-vr` with a built game. Use A to start and jump, B to duck, X to cycle modes or pause and Y to cycle suits or recenter. The stereo view uses the simplified geometry, the world-space status panel and a level camera origin. The regular desktop camera switch is independent of VR.

The Android settings are an experimental starting point. Standalone Quest development still needs the compatible Android SDK, NDK, device manifest and packaging validation, headset-specific runtime configuration, signing and physical profiling. Enable Start in VR for a dedicated mobile build. Test the actual Touch mapping and the stereo renderer on device. No APK is included.

The [particle authoring notes](Effects/README.md) explain how to regenerate the three.quarks paths. The compiled path data ships with the project.

## Where to tune

* [HelixCore.h](Source/TorxHelix/HelixCore.h) controls the speed curve, response windows, hazard sequence, AI and rankings.
* [HelixPose.h](Source/TorxHelix/HelixPose.h) maps the five supplied turnarounds onto the articulated meshes and animates foot contact, jumps, crouches, the cape and ponytail. Suit0–4 and Face0–4 correspond to Seven, GV, Goose-Black, jICE and xtina in that order. The updated menu illustrations use the suffix `_Crew` to avoid loading older cached art.
* [HelixMesh.h](Source/TorxHelix/HelixMesh.h) and [HelixScene.h](Source/TorxHelix/HelixScene.h) create the spiral, tower, marker lights, rods, effects and stereo signs.
* [HelixMode.cpp](Source/TorxHelix/HelixMode.cpp) maps metres to Unreal centimetres, uploads geometry and manages feedback. [HelixDisplay.cpp](Source/TorxHelix/HelixDisplay.cpp) draws the flat HUD.
* [Epic's scripting guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/scripting-the-unreal-editor-using-python) covers editor startup. [Epic's OpenXR input guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/openxr-input-in-unreal-engine) covers controller profiles.
